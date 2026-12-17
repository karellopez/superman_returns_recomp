#include "descriptors.h"
#include <cstring>
#include <array>
#include <algorithm>
#include <atomic>
namespace superman_returns::graphics::vulkan {
guest::ResourceId TextureResourceId(std::span<const uint32_t,6> words) {
  // IDs identify immutable fetch views, not an API's global descriptor index.
  uint64_t hash=14695981039346656037ull;
  for(auto word:words) for(uint32_t b=0;b<4;++b) {hash^=(word>>(b*8))&255;hash*=1099511628211ull;}
  return hash&~InlineBufferBase;
}
bool RemapTextureBindings(std::span<const TextureBindingRequest> requests,DrawBindings& out,Error& error) {
  if(requests.size()>32) {error={"Descriptor remap",VK_ERROR_FEATURE_NOT_PRESENT,"More than 32 texture slots"};return false;}
  std::array<bool,32> used{};
  for(const auto& r:requests) {  // validate everything before touching `out`
    auto dim=uint32_t(r.dimension);
    if(r.slot>=32 || dim>=3 || used[r.slot] || !r.resource || r.resource>=DummyBuffer) {
      error={"Descriptor remap",VK_ERROR_INITIALIZATION_FAILED,"Invalid or duplicate texture slot/resource/dimension"};return false;
    }
    used[r.slot]=true;
  }
  for(uint32_t dim=0;dim<3;++dim) out.textures[dim].fill(DummyTexture(TextureDimension(dim)));
  out.texture_indices.fill(31);
  std::array<uint32_t,3> count{};
  for(const auto& r:requests) {
    auto dim=uint32_t(r.dimension);
    uint32_t index=count[dim]++;
    out.textures[dim][index]=r.resource;
    out.texture_indices[r.slot]=(r.flags&~0x7fffu)|index;
  }
  error={};return true;
}
namespace {
void WriteShaderTextureTable(std::span<const TextureBindingRequest> requests,const DrawBindings& bindings,std::byte* shared) {
  // The translated game shaders (XenosRecomp) read 16 fetch slots per dimension: the 2D index of slot r at
  // shared[r*4], its 3D index at shared[64+r*4], its cube index at shared[128+r*4] and its sampler at
  // shared[192+r*4] - the table the D3D12 renderer writes. A dimension the slot does not use reads that
  // dimension's dummy texture (an index no request took).
  std::array<int,32> slot_dimension;slot_dimension.fill(-1);std::array<uint32_t,3> used{};
  for(const auto& r:requests) {slot_dimension[r.slot]=int(r.dimension);++used[uint32_t(r.dimension)];}
  std::array<uint32_t,64> table{};
  for(uint32_t r=0;r<16;++r) {
    for(uint32_t d=0;d<3;++d) table[d*16+r]=slot_dimension[r]==int(d)?bindings.texture_indices[r]:std::min(used[d],31u);
    table[48+r]=bindings.sampler_indices[r];
  }
  std::memcpy(shared,table.data(),sizeof(table));
}
}
bool BuildBindings(const guest::DrawPacket& draw,std::byte* block,DrawBindings& out,Error& error,uint32_t copy_banks,uint32_t volume_slots,
                   const uint16_t* slot_scale) {
  out=DrawBindings{};
  out.vertex_buffers.fill(DummyBuffer);
  std::array<TextureBindingRequest,32> requests;size_t request_count=0;
  for(uint32_t slot=0;slot<32;++slot) {
    const auto& fetch=draw.texture_fetch[slot];
    if((fetch[0]&3)!=2) continue;
    uint32_t dim=(fetch[5]>>9)&3;
    if(dim==0) dim=1; // SDK prepares 1D as a one-row 2D image.
    if(dim==1 && (volume_slots>>slot&1u)) dim=2;
    uint32_t gamma=0;
    if(((fetch[0]>>2)&3)==3 && ((fetch[0]>>4)&3)==3 && ((fetch[0]>>6)&3)==3) gamma=0x80000000u;
    // slot_scale: bits 0-11 the host/guest size (TEX_SCALE), bit 15 the smooth reconstruction of a 3D read (bit 28).
    const uint32_t scale=slot_scale?(uint32_t(slot_scale[slot]&0xfffu)<<16)|((slot_scale[slot]&0x8000u)?0x10000000u:0u):0u;
    requests[request_count++]={slot,TextureResourceId(fetch),TextureDimension(dim-1),gamma|scale};
  }
  if(!RemapTextureBindings(std::span<const TextureBindingRequest>(requests.data(),request_count),out,error)) return false;
  std::array<uint8_t,32> stream_index;stream_index.fill(0xff);uint32_t streams=0;
  if(draw.inline_vertices) {
    out.vertex_buffers[0]=InlineBufferBase|draw.command_serial;
  } else {
    for(const auto& stream:draw.streams) {
      if(stream.stream>=32 || !stream.update.plan.key || stream_index[stream.stream]!=0xff || streams>=32) {
        error={"Vertex remap",VK_ERROR_INITIALIZATION_FAILED,"Invalid or duplicate vertex stream"};return false;
      }
      stream_index[stream.stream]=uint8_t(streams);out.vertex_buffers[streams++]=stream.update.plan.key;
    }
  }
  // The block is write-combined memory that is neither zeroed nor initialized, and reading the cold packet is the
  // expensive half of the copy. Take only what survives: vs, ps and shared[256,512). shared[0,256) (texture and
  // sampler indices) and shared[512,4096) (vertex fetch) are rewritten in full below.
  static_assert(offsetof(guest::ConstantSnapshot,vs)==0 && offsetof(guest::ConstantSnapshot,ps)==sizeof(guest::ConstantSnapshot::vs) && kSharedConstantsOffset==sizeof(guest::ConstantSnapshot::vs)+sizeof(guest::ConstantSnapshot::ps),"vs, ps and shared are contiguous");
  static_assert(sizeof(guest::ConstantSnapshot::shared)==512+224*16 && sizeof(draw.vertex_fetch)==224*sizeof(guest::VertexFetchMeta) && sizeof(guest::VertexFetchMeta)==16,"vertex fetch fills shared[512,4096)");
  std::byte* shared=block+kSharedConstantsOffset;
  if(copy_banks&1) std::memcpy(block,draw.constants.vs.data(),sizeof(guest::ConstantSnapshot::vs));
  if(copy_banks&2) std::memcpy(block+sizeof(guest::ConstantSnapshot::vs),draw.constants.ps.data(),sizeof(guest::ConstantSnapshot::ps));
  std::memcpy(shared+256,draw.constants.shared.data()+256,256);
  for(uint32_t i=0;i<draw.vertex_fetch.size();++i) {
    auto meta=draw.vertex_fetch[i];
    if(meta.type) {
      if(draw.inline_vertices) meta.buffer=0;
      else {
        if(meta.buffer>=32 || stream_index[meta.buffer]==0xff) {error={"Vertex remap",VK_ERROR_INITIALIZATION_FAILED,"Vertex metadata references missing stream"};return false;}
        meta.buffer=stream_index[meta.buffer];
      }
    } else {meta={31,0,0,0};}
    std::memcpy(shared+512+i*16,&meta,16);
  }
  for(uint32_t slot=0;slot<32;++slot) out.sampler_indices[slot]=slot;
  WriteShaderTextureTable(std::span<const TextureBindingRequest>(requests.data(),request_count),out,shared);
  error={};return true;
}
namespace {std::atomic<int> anisotropy_override{-1};}
void SetAnisotropyOverride(int value) {anisotropy_override.store(value<1?-1:std::min(value,16));}
bool PlanSampler(std::span<const uint32_t,6> fetch,const VkPhysicalDeviceFeatures& features,
                 const VkPhysicalDeviceLimits& limits,bool mirror_clamp,VkSamplerCreateInfo& out,Error& e) {
  VkSamplerCreateInfo next{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
  auto address=[&](uint32_t mode,VkSamplerAddressMode& result) {
    switch(mode) {
    case 0:result=VK_SAMPLER_ADDRESS_MODE_REPEAT;break;
    case 1:result=VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;break;
    case 3:case 5:case 7:
      if(!mirror_clamp) {e={"Sampler",VK_ERROR_FEATURE_NOT_PRESENT,"Mirror-clamp sampler extension was not enabled"};return false;}
      result=VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE;break;
    case 6:result=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;break;
    default:result=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;break;
    }
    return true;
  };
  if(!address((fetch[0]>>10)&7,next.addressModeU) || !address((fetch[0]>>13)&7,next.addressModeV) || !address((fetch[0]>>16)&7,next.addressModeW)) return false;
  const bool mag_linear=((fetch[3]>>19)&3)==1,min_linear=((fetch[3]>>21)&3)==1;
  next.magFilter=mag_linear?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
  next.minFilter=min_linear?VK_FILTER_LINEAR:VK_FILTER_NEAREST;
  next.mipmapMode=((fetch[3]>>23)&3)==1?VK_SAMPLER_MIPMAP_MODE_LINEAR:VK_SAMPLER_MIPMAP_MODE_NEAREST;
  uint32_t aniso=(fetch[3]>>25)&7;
  uint32_t max_aniso=aniso>1?std::min(16u,1u<<(aniso-1)):1u;
  // The anisotropic filtering option overrides filtered textures; point-sampled lookups stay point-sampled.
  const int setting=anisotropy_override.load(std::memory_order_relaxed);
  if(setting>=1 && (min_linear || mag_linear || aniso>1)) max_aniso=uint32_t(setting);
  if(max_aniso>1) {
    if(!features.samplerAnisotropy || limits.maxSamplerAnisotropy<1) {
      e={"Sampler",VK_ERROR_FEATURE_NOT_PRESENT,"Guest sampler needs enabled anisotropy"};return false;
    }
    next.anisotropyEnable=VK_TRUE;next.maxAnisotropy=std::min(float(max_aniso),limits.maxSamplerAnisotropy);
    next.magFilter=next.minFilter=VK_FILTER_LINEAR;next.mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR;
  } else if(aniso>1) {
    // The game asked for anisotropy and the option turned it off: trilinear.
    next.magFilter=next.minFilter=VK_FILTER_LINEAR;next.mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR;
  }
  // Match the reference's original-scale sampler. Fetch LOD bias is emitted
  // by the guest shader; adding it here would apply the bias twice.
  next.minLod=0;next.maxLod=VK_LOD_CLAMP_NONE;
  next.compareOp=VK_COMPARE_OP_NEVER;next.borderColor=VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
  out=next;e={};return true;
}
} // namespace superman_returns::graphics::vulkan
