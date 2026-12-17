// sr_hud_edges: see hud_edges.h.
//
// APT layout used here (the game's ui.AST, 1280x720 stage; checked with
// tools/analysis/coop_apt_probe.py): Main_Hud places one sprite "Screen" (its
// export "Main_Hud") and on it the widgets below, each at a fixed depth. The
// in-game LetterBox component's sprite (export "LetterBox") holds the cinema
// bars mTop (depth 1, at the top) and mBottom (depth 3, at the bottom).
// Run-time APT nodes: +4 the character (source), +8 the affine (a b c d tx ty),
// +20 the depth (16 bits); a character's +4 is its movie; a movie starts with
// the word 9 and holds its character table at +28/+32 and its exports at +56/+60
// (name, character index).

#include "hud_edges.h"

#include "aspect_mode.h"

#include <array>
#include <chrono>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "generated/default/superman_returns_init.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/uio.h>
#include <unistd.h>
#endif

REXCVAR_DEFINE_BOOL(sr_hud_edges, true, "Superman Returns",
                    "16:10 only: draw the gameplay HUD at the real top and bottom of the screen (true) or "
                    "inside the centred 16:9 area like the menus (false)");

namespace superman_returns::hud {
namespace {

enum Movie : uint8_t { kNone = 0, kMainHud = 1, kLetterBox = 2, kLetterBoxFe = 3, kRadar = 0xFE };
struct Widget { uint16_t depth; uint8_t edge; const char* name; };
// Main_Hud's Screen: the widget's depth, its edge, its instance name (position in the 1280x720 layout).
constexpr std::array<Widget, 14> kMainHudWidgets{{
    {1, kEdgeBottom, "mRegion"},          // 659,643: the region name
    {158, kEdgeTop, "mCityHealth"},       // 228,46
    {164, kEdgeTop, "mCrowdMeter"},       // 229,48
    {172, kEdgeTop, "mStaminaMeter"},     // 293,108
    {371, kEdgeTop, "mTimer"},            // 871,121
    {388, kEdgeTop, "mBestTimer"},        // 870,146
    {405, kEdgeTop, "mBossMeter"},        // 956,77
    {606, kEdgeTop, "mCounter"},          // 1042,74
    {611, kEdgeTop, "mHeroPoints"},       // 795,177
    {616, kEdgeBottom, "mJorEl"},         // 0,736: the Jor-El crystal message; it rises from below the screen and its
                                          // crystal tips show in the bottom corners while it waits there
    {622, kEdgeBottom, "mButtonHint"},    // 624,633
    {624, kEdgeBottom, "mDpadPowers"},    // 272,597
    {632, kEdgeTop, "mComboName"},        // 402,130
    {634, kEdgeTop, "mButtonMash"},       // 639,123
}};
// Centred: mSlots (depth 4, the save slots), mHUDMessage (depth 636: titles, descriptions, XP and combo messages
// around the middle of the screen) and whatever the game attaches at run time (power and event markers that
// follow the world).
constexpr std::array<Widget, 2> kLetterBoxBars{{{1, kEdgeTop, "mTop"}, {3, kEdgeBottom, "mBottom"}}};
// The pause menu's decorative bands (LetterBox_FE, placed by ScrForeground_IG): its sprite (export "LetterBox_FE")
// holds the bottom band (depth 1, mirrored at 0,720) and the top band (depth 5, at 0,0). The title screen shows the
// same bands; they move only during play (while the game also draws its HUD movie), so the title stays as it was.
constexpr std::array<Widget, 2> kPauseBands{{{1, kEdgeBottom, "bottom band"}, {5, kEdgeTop, "top band"}}};

struct Source { uint32_t root = 0; uint8_t movie = kNone; };
struct Entry { uint32_t node, source; uint8_t movie; bool widget; uint32_t tag; };

thread_local std::unordered_map<uint32_t, Source> sources;
thread_local std::vector<Entry> stack;
thread_local int radar = 0;
thread_local std::chrono::steady_clock::time_point hud_drawn{};  // the HUD movie's screen was last drawn
// The UI renderer collects the vertices of its shapes in a batch (count at +12 of the batcher) and draws them later,
// when the next shape needs other state or a text is drawn (sub_826DC650). A batch is drawn with the edge of the
// widgets whose shapes it holds: the edge in force when its first vertices appeared. A batch is drawn early when
// the edge changes, so it never holds two edges.
thread_local uint32_t batcher = 0, batch_tag = 0, last_tag = 0, flush_tag = 0;
thread_local bool batch_valid = false;
thread_local int flushing = 0;
// Development: SR_HUD_EDGES_TRACE=<file>; when the file appears, the next 1500 UI events are logged.
thread_local int trace_left = 0;
thread_local uint32_t trace_check = 0;
void TraceCheck() {
  static const char* path = std::getenv("SR_HUD_EDGES_TRACE");
  if (!path || trace_left || (++trace_check & 1023)) return;
  if (std::remove(path) == 0) trace_left = 1500;
}
#define HUD_TRACE(...) do { if (trace_left > 0) { --trace_left; REXLOG_INFO(__VA_ARGS__); } } while (0)

uint32_t Swap(uint32_t v) { return __builtin_bswap32(v); }
uint32_t Direct32(const uint8_t* base, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, base + address, 4);
  return Swap(v);
}
bool Plausible(uint32_t address) { return address >= 0x10000 && address < 0xF0000000u && !(address & 3); }
// Reads that may meet an unmapped page (identifying a new character): never fault.
bool SafeRead(const uint8_t* base, uint32_t address, void* out, size_t size) {
  if (!address || uint64_t(address) + size > 0x100000000ull) return false;
#ifdef _WIN32
  SIZE_T copied = 0;
  return ReadProcessMemory(GetCurrentProcess(), base + address, out, size, &copied) && copied == size;
#else
  iovec local{out, size}, remote{const_cast<uint8_t*>(base) + address, size};
  return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == ssize_t(size);
#endif
}
bool SafeWord(const uint8_t* base, uint32_t address, uint32_t& value) {
  uint32_t raw;
  if (!SafeRead(base, address, &raw, 4)) return false;
  value = Swap(raw);
  return true;
}
std::string SafeString(const uint8_t* base, uint32_t address) {
  std::array<char, 40> text{};
  if (!Plausible(address & ~3u) || !SafeRead(base, address, text.data(), text.size() - 1)) return {};
  return std::string(text.data(), strnlen(text.data(), text.size() - 1));
}

// Which screen sprite (if any) the character `source` is: the character a known movie exports under the screen's
// name. Cached per character; checked against its movie at every use.
uint8_t Identify(const uint8_t* base, uint32_t source) {
  const uint32_t root = Direct32(base, source + 4);
  auto found = sources.find(source);
  if (found != sources.end() && found->second.root == root) return found->second.movie;
  Source info{root, kNone};
  uint32_t magic = 0, count = 0, table = 0, exports = 0, names = 0;
  if (Plausible(root) && SafeWord(base, root, magic) && magic == 9 && SafeWord(base, root + 28, count) &&
      SafeWord(base, root + 32, table) && SafeWord(base, root + 56, exports) && SafeWord(base, root + 60, names) &&
      count && count <= 4096 && exports <= 128 && Plausible(table) && Plausible(names)) {
    for (uint32_t i = 0; i < exports; ++i) {
      uint32_t name = 0, index = 0, character = 0;
      if (!SafeWord(base, names + i * 8, name) || !SafeWord(base, names + i * 8 + 4, index) || index >= count ||
          !SafeWord(base, table + index * 4, character) || character != source)
        continue;
      const auto text = SafeString(base, name);
      if (text == "Main_Hud") info.movie = kMainHud;
      if (text == "LetterBox") info.movie = kLetterBox;
      if (text == "LetterBox_FE") info.movie = kLetterBoxFe;
      if (info.movie != kNone) break;
    }
  }
  if (sources.size() > 4096) sources.clear();
  sources[source] = info;
  return info.movie;
}

const Widget* Find(uint8_t movie, uint16_t depth) {
  auto in = [&](auto& list) -> const Widget* {
    for (auto& w : list)
      if (w.depth == depth) return &w;
    return nullptr;
  };
  if (movie == kMainHud) return in(kMainHudWidgets);
  if (movie == kLetterBox) return in(kLetterBoxBars);
  if (movie == kLetterBoxFe) return in(kPauseBands);
  return nullptr;
}
const char* MovieName(uint8_t movie) {
  return movie == kMainHud ? "Main_Hud" : movie == kLetterBox ? "LetterBox" : "LetterBox_FE";
}

// One log line per widget seen, and again (a few times) when the game moves it: the run-time evidence of which
// widgets keep their layout place.
void Note(const uint8_t* base, uint8_t movie, uint16_t depth, uint32_t node, const Widget* widget) {
  struct Seen { float x = NAN, y = NAN; int lines = 0; };
  static thread_local std::unordered_map<uint32_t, Seen> seen;
  auto& s = seen[(uint32_t(movie) << 16) | depth];
  if (s.lines >= 12) return;
  std::array<uint8_t, 24> affine{};
  const uint32_t pointer = Direct32(base, node + 8);
  float x = 0, y = 0;
  if (pointer && Plausible(pointer) && SafeRead(base, pointer, affine.data(), affine.size())) {
    uint32_t raw;
    std::memcpy(&raw, affine.data() + 16, 4);
    x = std::bit_cast<float>(Swap(raw));
    std::memcpy(&raw, affine.data() + 20, 4);
    y = std::bit_cast<float>(Swap(raw));
  }
  if (!std::isnan(s.x) && std::fabs(s.x - x) < 2 && std::fabs(s.y - y) < 2) return;
  REXLOG_INFO("hud edges: widget movie={} depth={} name={} edge={} at {:.0f},{:.0f}{}", MovieName(movie), depth,
              widget ? widget->name : "-", !widget ? "centre" : widget->edge == kEdgeTop ? "top" : "bottom", x, y,
              std::isnan(s.x) ? "" : " (moved by the game)");
  s.x = x;
  s.y = y;
  ++s.lines;
}

bool Active() { return aspect::Wide() && EdgesEnabled(); }
uint32_t StackTag() { return stack.empty() ? 0 : stack.back().tag; }
// Vertices that appeared in the batch since the last UI event belong to the edge that was in force then.
void Observe(const uint8_t* base) {
  if (!batcher) return;
  if (!Direct32(base, batcher + 12)) batch_valid = false;
  else if (!batch_valid) {
    batch_tag = last_tag;
    batch_valid = true;
  }
}
// The edge changes now: a batch of the old edge is drawn first (the game's own sub_826DC650).
void Settle(PPCContext& ctx, uint8_t* base) {
  const uint32_t tag = StackTag();
  if (batcher && batch_valid && ((batch_tag ^ tag) & kEdgeMask) && Direct32(base, batcher + 12)) {
    HUD_TRACE("hud trace: early batch draw tag={:x} -> {:x}", batch_tag, tag);
    const PPCContext saved = ctx;
    ctx.r3.u64 = batcher;
    sub_826DC650(ctx, base);
    ctx = saved;
  }
  last_tag = tag;
}

}  // namespace

bool EdgesEnabled() { return REXCVAR_GET(sr_hud_edges); }

uint32_t CurrentTag() {
  if (!Active()) {
    // "16:9 AREA" in 16:10: everything stays centred, but the radar keeps its mark (edge bits 0 = centred) so that
    // its player arrow, drawn with a viewport of the whole 800-row render size, is laid out in 720 rows like the
    // rest of the radar (game_renderer.cpp, MapCentredUi). Nothing in 16:9.
    return aspect::Wide() && radar ? uint32_t(kRadar & 0x3F) << 2 : 0;
  }
  const uint32_t tag = radar ? kEdgeBottom | (uint32_t(kRadar & 0x3F) << 2) : flushing ? flush_tag : StackTag();
  HUD_TRACE("hud trace: capture tag={:x} batch={}", tag, flushing);
  return tag;
}

void OnAptNodeBegin(PPCContext& ctx, uint8_t* base, uint32_t node) {
  if (!Active() || !Plausible(node)) return;
  Observe(base);
  if (stack.size() >= 256) {  // never expected: drawing is nested and balanced
    static thread_local int logged = 0;
    if (logged++ < 3) REXLOG_WARN("hud edges: 256 UI nodes open at once (unbalanced drawing?): restarting the count");
    stack.clear();
  }
  const uint32_t source = Direct32(base, node + 4);
  const uint16_t depth = uint16_t(Direct32(base, node + 20) >> 16);
  uint32_t tag = StackTag();
  bool is_widget = false;
  if (!stack.empty() && stack.back().movie != kNone) {
    const uint8_t movie = stack.back().movie;
    const Widget* widget = Find(movie, depth);
    if (widget) tag = widget->edge | (uint32_t(movie & 0x3F) << 2) | (uint32_t(depth & 0xFFF) << 8);
    else if (movie == kMainHud) tag = 0;  // a widget of the HUD screen that is not an edge widget: centred
    if (widget && movie == kLetterBoxFe && std::chrono::steady_clock::now() - hud_drawn > std::chrono::milliseconds(250))
      tag = 0;  // the title screen (no HUD): its bands stay
    is_widget = true;
    Note(base, movie, depth, node, widget);
  } else if (!stack.empty() && stack.back().widget && tag) {
    tag |= uint32_t(depth & 0xFFF) << 20;  // the part of the widget (frame dumps only)
  }
  const uint8_t own = Plausible(source) ? Identify(base, source) : uint8_t(kNone);
  if (own == kMainHud) hud_drawn = std::chrono::steady_clock::now();
  stack.push_back({node, source, own, is_widget, tag});
  TraceCheck();
  HUD_TRACE("hud trace: begin node={:08X} depth={} level={} tag={:x}", node, depth, stack.size(), tag);
  Settle(ctx, base);
}

void OnAptNodeEnd(PPCContext& ctx, uint8_t* base, uint32_t node) {
  if (!Active() || stack.empty()) return;
  Observe(base);
  HUD_TRACE("hud trace: end node={:08X}", node);
  for (size_t i = stack.size(); i-- > 0;)
    if (stack[i].node == node) {
      if (i + 1 != stack.size()) {
        static thread_local int logged = 0;
        if (logged++ < 3) REXLOG_WARN("hud edges: UI node {:08X} ended with {} nodes still open above it", node, stack.size() - i - 1);
      }
      stack.resize(i);
      break;
    }
  Settle(ctx, base);
}

void OnShapeBegin(PPCContext& ctx, uint8_t* base) {
  if (!Active()) return;
  Observe(base);
  HUD_TRACE("hud trace: shape enter level={}", stack.size());
  Settle(ctx, base);
}
void OnShapeEnd(uint8_t* base) {
  if (!Active()) return;
  Observe(base);
  HUD_TRACE("hud trace: shape exit");
}

RadarScope::RadarScope() { ++radar; }
RadarScope::~RadarScope() { --radar; }

}  // namespace superman_returns::hud

// The UI renderer draws its collected batch (r3 = the batcher; +12 = vertices waiting). Its draws get the edge of
// the batch's shapes, not of the node the game is at when it draws it.
REX_HOOK_RAW(sub_826DC650) {
  using namespace superman_returns::hud;
  if (!Active()) {__imp__sub_826DC650(ctx, base); return;}
  batcher = ctx.r3.u32;
  Observe(base);
  const bool waiting = Direct32(base, batcher + 12) != 0;
  HUD_TRACE("hud trace: batch draw count={} tag={:x}", Direct32(base, batcher + 12), batch_valid ? batch_tag : last_tag);
  if (!waiting) {__imp__sub_826DC650(ctx, base); return;}
  const uint32_t previous = flush_tag;
  flush_tag = batch_valid ? batch_tag : last_tag;
  ++flushing;
  __imp__sub_826DC650(ctx, base);
  --flushing;
  flush_tag = previous;
  batch_valid = false;
}
