#pragma once
#include "context.h"
#include "../guest/texture_layout.h"
#include "../guest/render_packet.h"
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>
namespace superman_returns::graphics::vulkan {
class ImageState;
// Device-local buffers carved out of large shared VkDeviceMemory blocks: each
// buffer keeps its own VkBuffer, bound at an offset in a block. ~17k guest
// buffers as separate allocations made every new allocation and submission
// slow on the Steam Deck (RADV). SR_VULKAN_BUFFER_BLOCKS=0 restores one
// allocation per buffer.
class DeviceBufferBlocks {
public:
  static constexpr VkDeviceSize kBlockSize=64ull*1024*1024,kMaxPlaced=16ull*1024*1024;
  struct Range {uint32_t block=UINT32_MAX;VkDeviceSize offset=0,size=0;};
  DeviceBufferBlocks(Context& c,uint32_t memory_type):c_(c),type_(memory_type) {}
  ~DeviceBufferBlocks();
  // First fit with coalescing free ranges; a new block when nothing fits.
  bool Allocate(VkDeviceSize size,VkDeviceSize alignment,Range& out,VkDeviceMemory& memory,Error& e);
  void Free(const Range& range);
  size_t Blocks() const {std::lock_guard lock(mutex_);return blocks_.size();}
private:
  struct Block {VkDeviceMemory memory=VK_NULL_HANDLE;std::map<VkDeviceSize,VkDeviceSize> free;};
  Context& c_;uint32_t type_;std::vector<Block> blocks_;mutable std::mutex mutex_;
};
bool DeviceBufferBlocksEnabled();
class SubmissionResources {
public:
  void Keep(uint64_t serial,std::shared_ptr<void> resource);
  // Keeps a resource for the submission once: `held_serial` says it is already in that submission's list.
  // Invariant: everything a recorded command refers to is held before the command is recorded.
  template<class T> void Hold(uint64_t serial,const std::shared_ptr<T>& resource) {
    if(!resource || resource->held_serial==serial) return;
    resource->held_serial=serial;Keep(serial,resource);
  }
  void Retire(uint64_t completed_serial);
private:
  std::map<uint64_t,std::vector<std::shared_ptr<void>>> pending_;
  std::vector<std::vector<std::shared_ptr<void>>> spare_;  // emptied lists keep their capacity for the next submission
};
struct TextureUploadPlan {
  VkFormat format=VK_FORMAT_UNDEFINED;
  VkImageType image_type=VK_IMAGE_TYPE_2D;
  VkImageViewType view_type=VK_IMAGE_VIEW_TYPE_2D;
  VkImageCreateFlags flags=0;
  VkExtent3D extent{};
  uint32_t layers=1,mips=1;
  VkComponentMapping swizzle{};
  std::vector<VkBufferImageCopy> regions;
  std::vector<uint8_t> bytes;
};
bool PlanTextureUpload(const guest::LinearTexture&,VkDeviceSize alignment,TextureUploadPlan&,Error&);
// Live VkDeviceMemory owned by buffers/textures of this module (diagnostics).
struct MemoryCounters {std::atomic<int64_t> buffers{0},buffer_bytes{0},images{0},image_bytes{0};};
MemoryCounters& LiveMemory();
struct BufferResource {
  Context* context=nullptr;
  // A suballocation shares owner's handle; bind it at offset, never destroy it.
  std::shared_ptr<BufferResource> owner;
  VkBuffer handle=VK_NULL_HANDLE;
  VkDeviceMemory memory=VK_NULL_HANDLE;
  VkDeviceSize size=0,allocation=0,offset=0;
  uint64_t version=0;
  uint64_t held_serial=0;  // submission whose list already holds this resource (SubmissionResources::Hold)
  bool coherent=false;
  VkMemoryPropertyFlags memory_properties=0;
  void* mapped=nullptr;  // persistent mapping of host-visible allocations
  // Placed in a shared device-local block (DeviceBufferBlocks): free the range, not the memory.
  std::shared_ptr<DeviceBufferBlocks> blocks;DeviceBufferBlocks::Range placed;
  ~BufferResource();
};
// A host-visible slice of the transient arena that the caller fills in place (no copy). The arena chunk is
// kept by the submission (Place keeps it once per serial), so the slice needs no ownership of its own.
struct TransientSlice {
  std::shared_ptr<BufferResource> chunk;  // handle, memory and coherency come from the chunk
  VkDeviceSize offset=0,size=0;
  std::byte* data=nullptr;
};
struct TextureUploadSnapshot;
struct TextureResource {
  // Exact CPU baseline for experimental retired-image updates; never owns a GPU image.
  std::shared_ptr<TextureUploadSnapshot> upload_snapshot;
  Context* context=nullptr;
  ImageState* state=nullptr;
  // Optional lifetime for state attached to standalone presentation snapshots.
  std::shared_ptr<ImageState> state_owner;
  std::shared_ptr<TextureResource> image_owner;
  VkImage handle=VK_NULL_HANDLE;
  VkDeviceMemory memory=VK_NULL_HANDLE;
  VkImageView view=VK_NULL_HANDLE;
  VkFormat format=VK_FORMAT_UNDEFINED;
  VkExtent3D extent{};
  uint32_t layers=1,mips=1;
  VkImageViewType view_type=VK_IMAGE_VIEW_TYPE_2D;
  uint64_t version=0;VkDeviceSize allocation=0;
    uint32_t costume_generation=0;
    bool costume_texture=false;
  VkImageUsageFlags usage=0;
  uint64_t held_serial=0;  // see BufferResource::held_serial
  ~TextureResource();
};
// Context must outlive the store and any resources retained by descriptor sets.
// All methods run on the render worker. BeginSubmission requires a recording
// command buffer; replacement is immutable and never destroys pending versions.
class ResourceStore {
public:
  explicit ResourceStore(Context& c):c_(c) {buffers_.reserve(4096);textures_.reserve(4096);}
  ~ResourceStore();
  // Successful new versions; bytes exclude staging padding. Mip counts are mip/layer
  // regions (volume slices count separately); same-version hits do not increment.
  struct TextureUpdateStats {uint64_t uploads=0,upload_bytes=0,mips_uploaded=0,mips_skipped=0,resource_reuses=0;};
  TextureUpdateStats TakeTextureUpdateStats() {auto out=texture_update_stats_;texture_update_stats_={};return out;}
  // With a separate upload command buffer (submitted before the main one),
  // buffer/texture uploads record there and share one barrier written by
  // FinishUploads. Updates only reuse exclusively owned, retired images, so hoisting is safe.
  bool BeginSubmission(VkCommandBuffer,uint64_t serial,Error&,VkCommandBuffer upload=VK_NULL_HANDLE);
  void FinishUploads();
  void Retire(uint64_t completed_serial);
  // Host-visible per-submission suballocation; the returned view binds at
  // its offset and stays valid until this submission retires.
  std::shared_ptr<BufferResource> UploadTransient(guest::ResourceId,std::span<const std::byte>,VkDeviceSize reserve,Error&);
  // UploadTransient without the copy: write `size` bytes at slice.data, then FlushTransient. Valid until
  // this submission retires.
  bool MapTransient(VkDeviceSize size,TransientSlice&,Error&);
  bool FlushTransient(const TransientSlice&,Error&);
  bool UploadBuffer(guest::ResourceId,std::span<const std::byte>,uint64_t version,Error&);
  // Reuse device allocations only after submissions and descriptor leases release them.
  bool UploadDynamicBuffer(guest::ResourceId,std::span<const std::byte>,uint64_t version,Error&);
  bool UploadTexture(guest::ResourceId,const guest::LinearTexture&,uint64_t version,Error&);
  // Bind the same immutable CPU-uploaded image/view under another fetch ID.
  // Ownership is retained by both the binding and the recording submission.
  bool AliasUploadedTexture(guest::ResourceId,const std::shared_ptr<TextureResource>&,Error&);
  // Tracked resolve images remain GPU-authoritative and preserve partial writes.
  // The supplied ImageState must outlive this store and descriptor leases.
  std::shared_ptr<TextureResource> ResolveTexture(guest::ResourceId,VkFormat,VkExtent3D,uint32_t mips,uint32_t layers,bool cube,ImageState&,Error&,VkImageUsageFlags additional_usage=0);
  std::shared_ptr<BufferResource> ResolveScratch(VkDeviceSize,Error&);
  std::shared_ptr<BufferResource> ReadbackBuffer(VkDeviceSize,Error&);
  bool Readback(const std::shared_ptr<BufferResource>&,std::vector<uint8_t>&,Error&);
  bool BindTextureView(guest::ResourceId,std::shared_ptr<TextureResource>,VkComponentMapping,Error&);
  std::shared_ptr<BufferResource> Buffer(guest::ResourceId,Error&);
  // Lookups without registering the resource with the current submission;
  // the caller must keep what it binds alive (descriptor cache entries do).
  // Buffer(id) without returning a copy of the pointer: holds the uploaded buffer for the recording submission.
  bool HoldBuffer(guest::ResourceId,Error&);
  const std::shared_ptr<BufferResource>* FindBuffer(guest::ResourceId id) const {auto f=buffers_.find(id);return f==buffers_.end()?nullptr:&f->second;}
  const std::shared_ptr<TextureResource>* FindTexture(guest::ResourceId id) const {auto f=textures_.find(id);return f==textures_.end()?nullptr:&f->second;}
  std::shared_ptr<TextureResource> Texture(guest::ResourceId,Error&);
  bool CreateDummies(Error&);
  bool UploadHostBuffer(guest::ResourceId,std::span<const std::byte>,uint64_t version,Error&);
  uint64_t CurrentSerial() const {return serial_;}
  // Keeps a buffer or texture alive until the current submission retires (once per submission).
  template<class T> void Hold(const std::shared_ptr<T>& resource) {submissions_.Hold(serial_,resource);}
  // Bytes staged for buffer/texture uploads in the current submission.
  VkDeviceSize SubmissionBytes() const {return submission_bytes_;}
  void ForgetBuffer(guest::ResourceId id) {if(buffers_.erase(id)) ++generation_;}
  void ForgetTexture(guest::ResourceId id) {if(textures_.erase(id)) ++generation_;}
  // Counts every replacement and removal in the id -> buffer/texture maps (adding a new id does not count): while
  // it stays the same, FindBuffer/FindTexture return the same resources for every id that was present.
  uint64_t Generation() const {return generation_;}
private:
  bool UploadBufferImpl(guest::ResourceId,std::span<const std::byte>,uint64_t version,bool dynamic,Error&);
  std::shared_ptr<BufferResource> NewBuffer(VkDeviceSize,VkBufferUsageFlags,VkMemoryPropertyFlags,Error&);
  bool Write(const std::shared_ptr<BufferResource>&,std::span<const std::byte>,Error&,VkDeviceSize offset=0);
  bool Ready(Error&);
  struct ArenaChunk {std::shared_ptr<BufferResource> buffer;VkDeviceSize used=0;uint64_t serial=0;};
  // `overflow` is the current chunk once the pooled budget is spent; it is
  // filled like a pooled chunk and released when its submission retires.
  struct Arena {VkBufferUsageFlags usage=0;std::vector<ArenaChunk> chunks;size_t current=SIZE_MAX;VkDeviceSize bytes=0;ArenaChunk overflow;};
  struct Placement {std::shared_ptr<BufferResource> chunk;VkDeviceSize offset=0;};
  bool Place(Arena&,VkDeviceSize size,VkDeviceSize alignment,Placement&,Error&);
  std::shared_ptr<BufferResource> Suballocate(Arena&,VkDeviceSize size,VkDeviceSize alignment,Error&);
  VkDeviceSize TransientAlignment() const;
  TextureUpdateStats texture_update_stats_;
  Context& c_;
  VkCommandBuffer command_=VK_NULL_HANDLE,upload_=VK_NULL_HANDLE;
  bool upload_barrier_=false;std::vector<VkImageMemoryBarrier> texture_barriers_;VkDeviceSize submission_bytes_=0;
  Arena staging_{VK_BUFFER_USAGE_TRANSFER_SRC_BIT},transient_{VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_VERTEX_BUFFER_BIT|VK_BUFFER_USAGE_INDEX_BUFFER_BIT};
  uint64_t serial_=0,completed_=0;
  SubmissionResources submissions_;
  // Hashed: ~17k live buffer versions make an ordered map cost ~15 dependent cache misses per lookup. Nothing
  // iterates these in order, and node storage keeps the pointers FindBuffer/FindTexture return stable.
  std::unordered_map<guest::ResourceId,std::shared_ptr<BufferResource>> buffers_;
  uint64_t generation_=0;
  // map[id]=value, counting a replacement of an existing id.
  template<class Map,class Value> void Assign(Map& map,guest::ResourceId id,Value&& value) {
    if(!map.insert_or_assign(id,std::forward<Value>(value)).second) ++generation_;
  }
  std::map<uint32_t,std::shared_ptr<DeviceBufferBlocks>> device_blocks_;  // by memory type
  struct HostPool {std::vector<std::shared_ptr<BufferResource>> buffers;size_t cursor=0;};
  std::map<VkDeviceSize,HostPool> host_pool_;
  VkDeviceSize host_pool_bytes_=0;
  std::map<VkDeviceSize,std::vector<std::shared_ptr<BufferResource>>> dynamic_pool_;
  VkDeviceSize dynamic_pool_bytes_=0;
  std::unordered_map<guest::ResourceId,std::shared_ptr<TextureResource>> textures_;
};
} // namespace superman_returns::graphics::vulkan
