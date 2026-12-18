#pragma once

#include <cstdint>
#include <cstdlib>
#include <map>
#include <unordered_map>
#include <vector>
#include <array>
#include <string>
#include <memory>
#include "pm4_mirror.h"
#include "texture_content.h"
#include "../graphics/guest/texture_capture.h"

namespace superman_returns::native {

struct CapturedTextureEntry {
  std::shared_ptr<const graphics::guest::TextureCapture> snapshot;
  uint64_t content_hash=0, checked_frame=~0ull;
  uint32_t watch_seq=0;
  CleanTextureWatchScan watch_scan;
  uint64_t next_check_frame=0;
  uint32_t stable_checks=0;
  uint64_t failed_frame=~0ull;
  std::string failure;
};

struct RingConstants {
  bool pixel;
  uint32_t start, count, ring_ptr;
};

// Hash of a texture's six fetch constant words (for the hash map of captured
// textures, CapturedTextureMapHashed).
struct FetchWordsHash {
  size_t operator()(const std::array<uint32_t,6>& f) const noexcept {
    uint64_t h=0x9E3779B97F4A7C15ull;
    for(uint32_t w:f) h=(h^w)*0xFF51AFD7ED558CCDull;
    return size_t(h^(h>>32));
  }
};

// SR_NATIVE_TEXTURE_HASH_MAP (Linux default on, =0 = the ordered map): where the
// captured texture entries are kept. Both hold the same entries; only the
// lookup cost differs.
inline bool CapturedTextureMapHashed() {
  static const bool enabled=[] {
    const char* value=std::getenv("SR_NATIVE_TEXTURE_HASH_MAP");
#if defined(__linux__)
    return !value || !*value || *value!='0';
#else
    return value && *value && *value!='0';
#endif
  }();
  return enabled;
}

// SR_NATIVE_TEXTURE_LOOKUP_CACHE (Linux default on; 0 = before, the Windows default; 2 = verification): a bound
// texture slot whose fetch words differ from the slot's previous draw went to the map of captured textures (hash of
// the six words, bucket walk, compare: ~8,000 slot lookups a frame in the street). A direct-mapped cache of 1,024
// (fetch words -> entry) lines now sits between the per-slot cache and the map. A line names the entry the map
// holds for exactly those words; entries are only removed by the pruning, which empties both caches first, so a hit
// is the map's own answer. 2 = every hit also asks the map and compares (counted, the map's entry is used).
inline int TextureLookupCacheMode() {
  static const int mode=[] {
    const char* value=std::getenv("SR_NATIVE_TEXTURE_LOOKUP_CACHE");
    if(value && *value) return *value=='0' ? 0 : (*value=='2' ? 2 : 1);
#if defined(__linux__)
    return 1;
#else
    return 0;
#endif
  }();
  return mode;
}

struct NativeFrontend {
  NativeFrontend()=default;
  NativeFrontend(const NativeFrontend&)=delete;
  NativeFrontend& operator=(const NativeFrontend&)=delete;
  NativeFrontend(NativeFrontend&&)=delete;
  NativeFrontend& operator=(NativeFrontend&&)=delete;
  Pm4Mirror mirror_;
  Pm4Mirror capture_mirror_;
  // SR_NATIVE_PM4_FRONT_FETCH_ONLY=2: a full mirror next to capture_mirror_ to compare against.
  std::unique_ptr<Pm4Mirror> capture_mirror_check_;
  uint64_t capture_serial_ = 0;
  bool capture_tiling_active_ = false;
  std::map<std::array<uint32_t,6>, CapturedTextureEntry> captured_textures_;
  std::unordered_map<std::array<uint32_t,6>, CapturedTextureEntry, FetchWordsHash> captured_textures_hashed_;
  // The entry of these fetch words (made empty on first use). References stay
  // valid until the entry is pruned (both containers keep node addresses).
  CapturedTextureEntry& CapturedTextureEntryFor(const std::array<uint32_t,6>& fetch) {
    return CapturedTextureMapHashed() ? captured_textures_hashed_[fetch] : captured_textures_[fetch];
  }
  size_t CapturedTextureCount() const {
    return CapturedTextureMapHashed() ? captured_textures_hashed_.size() : captured_textures_.size();
  }
  // Drops the entries not checked within the last `frames` frames.
  void PruneCapturedTextures(uint64_t front_frame, uint64_t frames) {
    const auto prune=[&](auto& entries) {
      for(auto it=entries.begin();it!=entries.end();) {
        if(it->second.checked_frame+frames<front_frame) it=entries.erase(it);
        else ++it;
      }
    };
    if(CapturedTextureMapHashed()) prune(captured_textures_hashed_); else prune(captured_textures_);
  }
  struct TextureSlotLookup {
    std::array<uint32_t,6> fetch{};
    CapturedTextureEntry* entry=nullptr;
  };
  std::array<TextureSlotLookup,32> texture_slot_lookups_{};
  struct TextureLookupLine {
    std::array<uint32_t,6> fetch{};
    CapturedTextureEntry* entry=nullptr;
  };
  std::unique_ptr<std::array<TextureLookupLine,1024>> texture_lookup_cache_;
  struct TextureLookupCacheStats { uint64_t hits=0, misses=0, verified=0, disagree=0; } texture_lookup_cache_stats_;
  CapturedTextureEntry& CachedTextureEntryFor(const std::array<uint32_t,6>& fetch) {
    const int mode=TextureLookupCacheMode();
    if(!mode) return CapturedTextureEntryFor(fetch);
    if(!texture_lookup_cache_) texture_lookup_cache_=std::make_unique<std::array<TextureLookupLine,1024>>();
    auto& line=(*texture_lookup_cache_)[FetchWordsHash{}(fetch)&1023u];
    if(line.entry && line.fetch==fetch) {
      ++texture_lookup_cache_stats_.hits;
      if(mode==2) {
        CapturedTextureEntry& mapped=CapturedTextureEntryFor(fetch);
        ++texture_lookup_cache_stats_.verified;
        if(&mapped!=line.entry) {++texture_lookup_cache_stats_.disagree;line.entry=&mapped;}
      }
      return *line.entry;
    }
    ++texture_lookup_cache_stats_.misses;
    line.fetch=fetch;line.entry=&CapturedTextureEntryFor(fetch);
    return *line.entry;
  }
  CapturedTextureEntry& CapturedTexture(uint32_t slot,const std::array<uint32_t,6>& fetch) {
    auto& lookup=texture_slot_lookups_[slot];
    if(!lookup.entry || lookup.fetch!=fetch) {
      lookup.entry=&CachedTextureEntryFor(fetch);lookup.fetch=fetch;
    }
    // Cache only the map lookup: callers still validate writes/content on every
    // use. std::map keeps node addresses stable while new entries are inserted.
    return *lookup.entry;
  }
  void InvalidateTextureSlotLookups() {
    for(auto& lookup:texture_slot_lookups_) lookup.entry=nullptr;
    if(texture_lookup_cache_) for(auto& line:*texture_lookup_cache_) line.entry=nullptr;
  }
  std::vector<uint32_t> mirror_snapshot_;
  uint32_t ring_last_ = 0;
  uint64_t ring_resyncs_ = 0;
  std::vector<RingConstants> pending_ring_constants_;
  uint64_t swap_number_ = 0;
  uint64_t profiled_texture_writes_ = 0;
  uint32_t pass_draw_index_[32] = {};
  uint32_t trace_draws_ = 0;
};

} // namespace superman_returns::native
