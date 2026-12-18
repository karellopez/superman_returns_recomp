#include "game_renderer.h"
#include "resolve.h"
#include "vulkan_cache_audit.h"
#include "../guest/primitive_expansion.h"
#include "../guest/shader_constant_policy.h"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <sstream>
namespace superman_returns::graphics::vulkan {
namespace {
uint32_t DumpTexel(VkFormat f) {
  switch(f) {
  case VK_FORMAT_R8_UNORM:return 1;case VK_FORMAT_R8G8_UNORM:case VK_FORMAT_R5G6B5_UNORM_PACK16:case VK_FORMAT_A1R5G5B5_UNORM_PACK16:case VK_FORMAT_R16_UNORM:case VK_FORMAT_R16_SFLOAT:return 2;
  case VK_FORMAT_R8G8B8A8_UNORM:case VK_FORMAT_B8G8R8A8_UNORM:case VK_FORMAT_A2B10G10R10_UNORM_PACK32:case VK_FORMAT_R16G16_SNORM:case VK_FORMAT_R16G16_UNORM:case VK_FORMAT_R16G16_SFLOAT:case VK_FORMAT_R32_SFLOAT:case VK_FORMAT_D24_UNORM_S8_UINT:case VK_FORMAT_D32_SFLOAT_S8_UINT:return 4;
  case VK_FORMAT_R16G16B16A16_SFLOAT:case VK_FORMAT_R16G16B16A16_UNORM:case VK_FORMAT_R32G32_SFLOAT:return 8;
  case VK_FORMAT_R32G32B32A32_SFLOAT:return 16;
  default:return 0;
  }
}
std::string Hex(uint64_t v) {std::ostringstream s;s<<std::hex<<v;return s.str();}
std::string Surface(const guest::SurfaceDesc& d) {
  if(!d.id) return "-";
  std::ostringstream s;s<<"e"<<d.geometry.edram_base<<"/f"<<d.geometry.format<<"/"<<d.geometry.width<<"x"<<d.geometry.height<<(d.depth?"D":"");
  // The multisample mode the game set for the surface (RB_SURFACE_INFO bits 16-17: 1 = 2x, 2 = 4x).
  if(d.geometry.guest_msaa) s<<"/msaa"<<(d.geometry.guest_msaa==2?4:d.geometry.guest_msaa==1?2:0)<<"x";
  return s.str();
}
constexpr guest::ResourceId MissingVertex=UINT64_MAX-4;
bool Fail(Error& e,const char* message) {e={"Game renderer",VK_ERROR_INITIALIZATION_FAILED,message};return false;}
}
bool GameRenderer::EnableFxaa(Error& e) {
  auto pass=std::make_unique<FxaaPass>(c_);if(!pass->Initialize(e)) return false;
  fxaa_=std::move(pass);e={};return true;
}
bool GameRenderer::EnableUpscale(Error& e) {
  auto pass=std::make_unique<UpscalePass>(c_);if(!pass->Initialize(e)) return false;
  upscale_=std::move(pass);e={};return true;
}
bool GameRenderer::Initialize(const std::filesystem::path& path,Error& e,bool global_resources) {
  if(!global_resources)return descriptors_.Initialize(e) && pipelines_.Initialize(descriptors_.Layouts(),path,e);
  auto global=std::make_unique<GlobalDrawBindings>(c_);if(!global->Initialize(e))return false;
  const VkDescriptorSetLayout layout=global->Layout();auto cache=path;if(!cache.empty())cache+=".global";
  if(!pipelines_.Initialize(std::span(&layout,1),cache,e,shaders::ShaderAbi::kGlobal))return false;
  global->EnableProfile(profiling_);global_=std::move(global);return true;
}
// SR_VULKAN_NO_STATE_FILTER=1 turns the redundant-command filter off (A/B diagnostics).
bool GameRenderer::StateFilterEnabled() {
  const char* value=std::getenv("SR_VULKAN_NO_STATE_FILTER");
  return !(value && value[0] && value[0]!='0');
}
// SR_VULKAN_SHADOW_SMOOTH=0 turns the smooth reads of the shadow cascades off (for comparisons).
bool GameRenderer::ShadowSmoothing() {
  static const bool on=[] {const char* v=std::getenv("SR_VULKAN_SHADOW_SMOOTH");return !v || !*v || *v!='0';}();
  return on;
}
bool GameRenderer::AliasCheckEnabled() {
  const char* value=std::getenv("SR_VULKAN_CHECK_ALIASES");
  return value && value[0] && value[0]!='0';
}
int GameRenderer::ConstantSnapshotReuseMode() {
  // Linux: on by default; elsewhere the earlier path unless asked for.
#if defined(__linux__)
  constexpr int kDefaultOn=1;
#else
  constexpr int kDefaultOn=0;
#endif
  const char* value=std::getenv("SR_VULKAN_CONSTANT_SNAPSHOT_REUSE");
  if(!value || !*value) return kDefaultOn;
  const int parsed=std::atoi(value);
  return parsed>=0 && parsed<=2?parsed:1;
}
bool GameRenderer::ConstantBankCacheEnabled() {
  const char* value=std::getenv("SR_VULKAN_CONSTANT_BANK_CACHE");
  return value && value[0] && value[0]!='0';
}
std::shared_ptr<TextureResource> GameRenderer::SelectFrontbuffer(const guest::SwapPacket& swap,Error& e) const {
  if(!swap.frontbuffer || swap.frontbuffer>UINT32_MAX-0x23u) {Fail(e,"Invalid captured frontbuffer object");return {};}
  try {
    auto bytes=swap.memory.Read(uint32_t(swap.frontbuffer)+0x20,4);uint32_t fetch1=0;
    for(auto b:bytes) fetch1=(fetch1<<8)|b;
    std::array<uint32_t,6> fetch{};fetch[1]=fetch1;auto base=ResolvedPhysicalBase(fetch);
    auto found=resolved_latest_.find(base);
    if(found==resolved_latest_.end() || !found->second.image) {Fail(e,"Frontbuffer has no completed native resolve");return {};}
    e={};return found->second.image;
  } catch(const std::exception& ex) {e={"Captured frontbuffer",VK_ERROR_INITIALIZATION_FAILED,ex.what()};return {};}
}
bool GameRenderer::BeginSubmission(VkCommandBuffer command,uint64_t serial,Error& e,VkCommandBuffer upload) {
  constant_bank_cache_.Reset();constant_snapshots_.Reset();ui_cut_.BeginFrame();
  if(texture_storage_.size()>2048) for(auto it=texture_storage_.begin();it!=texture_storage_.end();) {
    if(it->second.image.expired() || it->second.capture.expired()) it=texture_storage_.erase(it);else ++it;
  }
  open_pass_.reset();bound_pipeline_=VK_NULL_HANDLE;bound_global_set_=VK_NULL_HANDLE;shadow_.Invalidate();
  if(!resources_.BeginSubmission(command,serial,e,upload) || !targets_.BeginSubmission(command,serial,e)) return false;
  command_=command;serial_=serial;merge_passes_=upload!=VK_NULL_HANDLE;recording_.store(command,std::memory_order_relaxed);
  if(!dummies_) {float missing[]{0,0,0,1};if(!resources_.CreateDummies(e) || !resources_.UploadBuffer(MissingVertex,std::as_bytes(std::span(missing)),1,e)) return false;dummies_=true;}
  if(global_ && !global_->BeginSubmission(resources_,serial,e))return false;
  e={};return true;
}
void GameRenderer::ClosePass() {
  if(!open_pass_) return;
  c_.f.vkCmdEndRenderPass(command_);open_pass_.reset();bound_pipeline_=VK_NULL_HANDLE;bound_global_set_=VK_NULL_HANDLE;shadow_.Invalidate();
}
void GameRenderer::FinishSubmission() {
  ClosePass();resources_.FinishUploads();recording_.store(VK_NULL_HANDLE,std::memory_order_relaxed);
  if(ui_cut_report_) ui_cut_report_(ui_cut_.scene_drawn());
}
void GameRenderer::Retire(uint64_t serial) {
  for(auto it=transient_buffers_.begin();it!=transient_buffers_.end() && it->first<=serial;) {for(auto id:it->second) resources_.ForgetBuffer(id);it=transient_buffers_.erase(it);}
  depth_resolver_.Retire(serial);if(global_)global_->Retire(serial);if(fxaa_)fxaa_->Retire(serial);if(upscale_)upscale_->Retire(serial);descriptors_.Retire(serial);pipelines_.Retire(serial);targets_.Retire(serial);resources_.Retire(serial);if(serial>=serial_) command_=VK_NULL_HANDLE;
}
bool GameRenderer::Upload(const guest::BufferUpdate& update,bool indices,uint64_t version,Error& e) {
  auto& p=update.plan;if(!p.key || !p.size || p.action>2 || p.begin>p.end || p.end>p.size) return Fail(e,"Invalid guest buffer update");
  // SR_VULKAN_HOLD_BUFFER (Linux default on; 0 = before): an unchanged buffer is only held for the submission;
  // Buffer() returned a pointer copy (two atomic count changes) that was dropped at once.
  static const bool hold_only=[] {
#if defined(__linux__)
    const char* value=std::getenv("SR_VULKAN_HOLD_BUFFER");return !(value && value[0]=='0');
#else
    const char* value=std::getenv("SR_VULKAN_HOLD_BUFFER");return value && value[0] && value[0]!='0';
#endif
  }();
  if(!p.action) return hold_only?resources_.HoldBuffer(p.key,e):bool(resources_.Buffer(p.key,e));
  uint32_t width=indices?((p.format&3)==2?4:2):1;
  if(indices && (p.size%width || p.begin%width || p.end%width)) return Fail(e,"Invalid index update alignment");
  uint64_t size=indices?uint64_t(p.size)/width*4:p.size;
  if(size>512*1024*1024) return Fail(e,"Buffer update exceeds capture limit");
  auto found=cpu_buffers_.find(p.key);
  if(p.action==1 && (found==cpu_buffers_.end() || found->second.size()!=size)) return Fail(e,"Partial buffer update has no captured base version");
  auto& bytes=cpu_buffers_[p.key];if(p.action==2) bytes.assign(size,0);
  auto source=indices?std::as_bytes(std::span(update.normalized)):std::as_bytes(std::span(update.bytes));
  size_t begin=indices?size_t(p.begin)/width*4:p.begin,end=indices?size_t(p.end)/width*4:p.end;
  if(source.size()!=end-begin) return Fail(e,"Buffer update payload length differs from range");
  std::memcpy(bytes.data()+begin,source.data(),source.size());
  if(profiling_) {++profile_.buffer_uploads;profile_.buffer_bytes+=bytes.size();}
  return p.action==1?resources_.UploadDynamicBuffer(p.key,std::as_bytes(std::span(bytes)),version,e)
                    :resources_.UploadBuffer(p.key,std::as_bytes(std::span(bytes)),version,e);
}
// The game's video player draw (three YUV planes), in the 2D layer after the scene filter of a video frame.
constexpr uint64_t kMoviePs=0x84AB4982B9F6D441ull;
void GameRenderer::PlanFrame(const std::vector<guest::RenderPacket>& packets) {
  packet_index_=0;scene_filter_packet_=SIZE_MAX;bars_cleared_.clear();black_bars_=false;
  // The render scale is taken once per frame, so a change from the settings screen starts with a whole frame.
  frame_percent_=upscale_ && !global_?RenderScalePercent():100;
  if(!centred_guest_rows_ && frame_percent_==100) return;
  bool movie=false;
  for(size_t i=0;i<packets.size();++i) if(auto* d=guest::GetDraw(packets[i]);d && d->pixel_shader) {
    if(d->pixel_shader->hash==benchmark::kSceneFilterPs) scene_filter_packet_=i;
    movie|=d->pixel_shader->hash==kMoviePs;
  }
  if(centred_guest_rows_) black_bars_=movie || scene_filter_packet_==SIZE_MAX;
}
uint32_t GameRenderer::SurfacePercent(const guest::SurfaceDesc& d,size_t packet) const {
  if(frame_percent_==100 || !d.id || d.scale!=1) return 0;
  const auto& g=d.geometry;
  if(g.width!=1280 || (g.height!=720 && g.height!=800)) return 0;
  // The composite (k_8_8_8_8, with or without gamma) after the scene filter, or in a frame without one: guest size.
  if(!d.depth && (g.format==0 || g.format==1) && (scene_filter_packet_==SIZE_MAX || packet>scene_filter_packet_)) return 0;
  return frame_percent_;
}
constexpr uint32_t kRadarTag=62;  // hud_edges.h: the movie bits of the radar's draws
void GameRenderer::MapCentredUi(const guest::DrawPacket& draw,VkViewport& viewport,int32_t& top,int32_t& bottom) const {
  const auto& target=draw.colors[0].id?draw.colors[0]:draw.depth;
  const bool screen=draw.has_device_state && !(draw.registers[0x206]&1u);
  const size_t index=packet_index_-1;
  const bool scene_phase=scene_filter_packet_!=SIZE_MAX && index<=scene_filter_packet_;
  auto fill=[&] {
    const float s=centred_target_rows_/centred_guest_rows_;
    viewport.y*=s;viewport.height*=s;
    top=int32_t(std::lround(double(top)*s));bottom=int32_t(std::min(16384.0,std::round(double(bottom)*s)));
  };
  if(!target.grown) {
    // The engine's 1280x800 3D targets also get a few full-screen passes with a fixed 1280x720 viewport.
    if(scene_phase && !screen && float(target.geometry.height)==centred_target_rows_ && viewport.x==0 && viewport.y==0 &&
       viewport.height==centred_guest_rows_ && float(target.geometry.width)==viewport.width) fill();
    return;
  }
  // The radar (a HUD widget, tagged, hud_edges.h) draws its player arrow with a viewport of the engine's whole
  // render size (800 rows) and a position scaled to it; drawn into 720 rows it lands where it does in 16:9 (the
  // middle of the radar), and is then placed like the rest of the radar.
  if((draw.ui_tag>>2&0x3Fu)==kRadarTag && viewport.y==0 && viewport.height==centred_target_rows_) viewport.height=centred_guest_rows_;
  // A viewport below the guest rows is already laid out for the full target (the engine's 16:10 cameras).
  if(!screen && viewport.y+viewport.height>centred_guest_rows_+0.5f) return;
  if(scene_phase) {fill();return;}
  // A pass after the scene filter that reads a copy of the full 16:10 picture (post effects: colour grading, glow,
  // speed blur, tints) is a full-screen pass over that picture: it covers all rows, like the scene filter. So does
  // a 2D quad over the whole 16:9 screen drawn over the 3D scene (fades, flashes, the pause menu's darkening).
  if(full_screen_fill_ && (SamplesScreenCopy(draw) || (scene_filter_packet_!=SIZE_MAX && CoversGuestScreen(draw,float(target.geometry.width))))) {fill();return;}
  // The 2D layer sits in the centre. A HUD widget that belongs to the top or bottom edge (tagged when the game drew
  // it, hud_edges.h) moves whole to the real top (0 rows) or bottom (all extra rows) instead: same size, same shape.
  const float extra=centred_target_rows_-centred_guest_rows_;
  const uint32_t edge=draw.ui_tag&3u;
  const float offset=edge==1u?0.0f:edge==2u?extra:extra*0.5f;
  viewport.y+=offset;
  top=std::max(top,0)+int32_t(offset);bottom=std::min(bottom+int32_t(offset),int32_t(offset+centred_guest_rows_));
}
// The 2D layer draws in guest pixels: a quad whose positions span the whole width x 720 rows covers the screen.
bool GameRenderer::CoversGuestScreen(const guest::DrawPacket& draw,float width) const {
  if(!draw.inline_vertices || draw.inline_stride<8 || !draw.count) return false;
  uint32_t offset=UINT32_MAX;
  for(auto& a:draw.attributes) if((a.usage==0 || a.usage==9) && a.index==0) {offset=a.offset;break;}
  if(offset==UINT32_MAX) return false;
  float x0=1e30f,y0=1e30f,x1=-1e30f,y1=-1e30f;
  for(uint32_t v=0;v<draw.count;++v) {
    const size_t at=size_t(v)*draw.inline_stride+offset;
    if(at+8>draw.inline_data.size()) return false;
    float xy[2];std::memcpy(xy,draw.inline_data.data()+at,8);
    x0=std::min(x0,xy[0]);y0=std::min(y0,xy[1]);x1=std::max(x1,xy[0]);y1=std::max(y1,xy[1]);
  }
  return x0<=1.0f && y0<=1.0f && x1>=width-1.0f && y1>=centred_guest_rows_-1.0f;
}
bool GameRenderer::SamplesScreenCopy(const guest::DrawPacket& draw) const {
  for(uint32_t slot=0;slot<32;++slot) if((draw.texture_fetch[slot][0]&3)==2) {
    auto found=resolved_latest_.find(ResolvedPhysicalBase(draw.texture_fetch[slot]));
    if(found!=resolved_latest_.end() && found->second.screen) return true;
  }
  return false;
}
// A frame without the 3D scene (loading screens, menus) or with a video draws only its 16:9 2D layer that counts:
// the rows above and below it are black, whatever the guest cleared them to or the scene filter left there.
void GameRenderer::ClearCentredBars(VkCommandBuffer command,const TargetPass& pass) {
  if(std::find(bars_cleared_.begin(),bars_cleared_.end(),pass.framebuffer)!=bars_cleared_.end()) return;
  bars_cleared_.push_back(pass.framebuffer);
  const uint32_t bar=uint32_t((centred_target_rows_-centred_guest_rows_)*0.5f);
  if(!bar || !pass.color_count || pass.extent.height<=2*bar) return;
  VkClearAttachment clear{VK_IMAGE_ASPECT_COLOR_BIT,0,{}};clear.clearValue.color={{0,0,0,1}};
  const VkClearRect rects[2]{{{{0,0},{pass.extent.width,bar}},0,1},{{{0,int32_t(pass.extent.height-bar)},{pass.extent.width,bar}},0,1}};
  c_.f.vkCmdClearAttachments(command,1,&clear,2,rects);
}
bool GameRenderer::Record(const guest::RenderPacket& packet,VkCommandBuffer command,Error& e) {
  if(command!=command_ || !serial_) return Fail(e,"Packet command buffer differs from active submission");
  ++packet_index_;
  if(dumping_) {
    std::ostringstream s;s<<dump_packet_++<<" ";
    if(auto* d=guest::GetDraw(packet)) {
      s<<"draw vs="<<Hex(d->vertex_shader?d->vertex_shader->hash:0)<<" ps="<<Hex(d->pixel_shader?d->pixel_shader->hash:0)<<" prim="<<int(d->primitive)<<" n="<<d->count<<(d->indexed?" idx":"")<<(d->inline_vertices?" inline":"")
       <<" c0="<<Surface(d->colors[0])<<" c1="<<Surface(d->colors[1])<<" ds="<<Surface(d->depth)<<" mask="<<Hex(d->registers[0x104])<<" depthctl="<<Hex(d->registers[0x200])<<" blend0="<<Hex(d->registers[0x201])
       <<(d->ui_tag?" ui="+Hex(d->ui_tag):std::string())<<" vp="<<d->viewport.x<<","<<d->viewport.y<<","<<d->viewport.width<<"x"<<d->viewport.height<<" z="<<d->viewport.min_depth<<".."<<d->viewport.max_depth<<" sc="<<d->scissor.left<<","<<d->scissor.top<<","<<d->scissor.right<<","<<d->scissor.bottom<<" tex=";
      // slot:address[u = uploaded]/fetch word 3 (filters: mag bits 19-20, min 21-22, mip 23-24, anisotropy 25-27)
      for(uint32_t slot=0;slot<32;++slot) if((d->texture_fetch[slot][0]&3)==2) s<<slot<<":"<<Hex(d->texture_fetch[slot][1])<<(d->textures[slot]?"u":"")<<"/"<<Hex(d->texture_fetch[slot][3])<<",";
      if(d->inline_vertices && d->inline_stride>=8) {
        uint32_t offset=UINT32_MAX;for(auto& a:d->attributes) if((a.usage==0 || a.usage==9) && a.index==0) {offset=a.offset;break;}
        float x0=1e30f,y0=1e30f,x1=-1e30f,y1=-1e30f;
        for(uint32_t v=0;offset!=UINT32_MAX && v<d->count && size_t(v)*d->inline_stride+offset+8<=d->inline_data.size();++v) {
          float xy[2];std::memcpy(xy,d->inline_data.data()+size_t(v)*d->inline_stride+offset,8);
          x0=std::min(x0,xy[0]);y0=std::min(y0,xy[1]);x1=std::max(x1,xy[0]);y1=std::max(y1,xy[1]);
        }
        if(x0<=x1) s<<" pos="<<x0<<","<<y0<<".."<<x1<<","<<y1;
      }
    } else if(auto* c=std::get_if<guest::ClearPacket>(&packet)) {
      s<<"clear flags="<<Hex(c->flags)<<" c0="<<Surface(c->colors[0])<<" ds="<<Surface(c->depth_surface)<<" color="<<c->color[0]<<","<<c->color[1]<<","<<c->color[2]<<","<<c->color[3]<<" depth="<<c->depth<<" rects="<<c->rects.size();
    } else if(auto* r=std::get_if<guest::ResolvePacket>(&packet)) {
      s<<"resolve src="<<Surface(r->source_surface)<<" dst="<<Hex(r->destination)<<" fetch1="<<Hex(r->destination_fetch[1])<<" fetch2="<<Hex(r->destination_fetch[2])<<" rect="<<r->source.left<<","<<r->source.top<<","<<r->source.right<<","<<r->source.bottom<<" level="<<r->level<<" slice="<<r->slice<<" clear="<<Hex(r->flags);
    } else if(auto* p=std::get_if<guest::PassPacket>(&packet)) {
      s<<"pass op="<<int(p->operation)<<" pass="<<p->pass<<" color="<<Surface(p->color_surface)<<" ds="<<Surface(p->depth_surface)<<" clear_color="<<p->clear_color;
    } else s<<"other";
    dump_log_.push_back(s.str());
  }
  Lap lap(profiling_,profile_);
  try {
    if(auto* draw=guest::GetDraw(packet)) {bool ok=Draw(*draw,command,e);if(!ok && e.result!=VK_NOT_READY) ++stats_.failed;return ok;}
    if(std::holds_alternative<guest::DrawPacketOwner>(packet)) return Fail(e,"Packet has empty draw payload");
    struct PacketLap {Lap& lap;RecordProfile::Phase phase;~PacketLap(){lap(phase);}} packet_lap{lap,std::holds_alternative<guest::ResolvePacket>(packet)?RecordProfile::kResolves:RecordProfile::kClears};
    ClosePass();
    // Render scale: a clear of the composite or the screen-shaped surfaces follows the draws on them.
    auto clear_percent=[&](const guest::ClearPacket& c) {
      for(uint32_t slot=0;slot<4;++slot) if((c.flags&(1u<<slot)) && c.colors[slot].id) return SurfacePercent(c.colors[slot],packet_index_-1);
      return (c.flags&0x30) && c.depth_surface.id?SurfacePercent(c.depth_surface,packet_index_-1):0u;
    };
    if(auto* clear=std::get_if<guest::ClearPacket>(&packet)) {if(!targets_.Clear(*clear,e,clear_percent(*clear))) return false;++stats_.clears;return true;}
    if(auto* resolve=std::get_if<guest::ResolvePacket>(&packet)) {
      // Render scale: a copy of a scaled surface lands in a texture scaled with it, kept apart from the guest-size
      // texture of the same address (the composite is copied at both sizes in a frame).
      const uint32_t resolve_percent=SurfacePercent(resolve->source_surface,packet_index_-1);
      auto scaled_id=[&](guest::ResourceId id) {return resolve_percent?(id^(0x5C00000000000000ull|uint64_t(resolve_percent)<<40))&~InlineBufferBase:id;};
      auto plan=PlanResolve(*resolve,targets_,e,resolve_percent);if(!e.message.empty()) return false;
      if(resolve->destination) plan.destination=scaled_id(TextureResourceId(resolve->destination_fetch));
      guest::ResourceId raw_id=0;
      if(!plan.empty && plan.operation==ResolveOperation::kDepthConversion) {
        if(!depth_ready_) {if(!depth_resolver_.Initialize(e)) return false;depth_ready_=true;}
        auto depth_fetch=resolve->destination_fetch;depth_fetch[1]=(depth_fetch[1]&~63u)|23u;plan.destination=scaled_id(TextureResourceId(depth_fetch));
        auto raw_fetch=resolve->destination_fetch;raw_fetch[1]=(raw_fetch[1]&~63u)|6u;
        raw_id=scaled_id(TextureResourceId(raw_fetch));
        if(!depth_resolver_.Record(command,plan,raw_id,targets_,resources_,state_,e)) return false;
      } else if(!RecordColorResolve(c_,command,plan,targets_,resources_,state_,e)) return false;
      if(!plan.empty) {
        auto& latest=resolved_latest_[plan.physical_base];latest.image=resources_.Texture(plan.destination,e);if(!latest.image) return false;
        // sr_aspect=16:10: a copy of a whole 800-row surface into a 1280x720 texture (render_packet.cpp).
        latest.screen=resolve->grow_destination && latest.image->extent.height==uint32_t(ScaledCoordinate(int32_t(centred_target_rows_),resolve_percent));
        if(dumping_ && !DumpImageNow(command,"p"+std::to_string(dump_packet_-1)+"_resolve_"+Hex(plan.physical_base),latest.image->handle,latest.image->format,{latest.image->extent.width,latest.image->extent.height,1},VK_IMAGE_ASPECT_COLOR_BIT,false,e)) return false;
        latest.raw=raw_id?resources_.Texture(raw_id,e):nullptr;if(raw_id && !latest.raw) return false;
        if(resolve->has_copy_draw) latest.swap=resolve->copy_dest_swap;
        latest.generation=++resolve_generation_;
      }
      if(plan.clear_color || plan.clear_depth) {
        guest::ClearPacket clear{};clear.colors[0]=resolve->clear_color_surface;clear.depth_surface=resolve->clear_depth_surface;
        clear.flags=(plan.clear_color?1u:0u)|(plan.clear_depth?0x30u:0u);clear.color=resolve->clear_color;clear.depth=resolve->clear_depth;clear.stencil=resolve->clear_stencil;
        if(resolve->has_source_rect) clear.rects={resolve->source};
        if(!targets_.Clear(clear,e,clear_percent(clear))) return false;++stats_.clears;
      }
      e={};return true;
    }
    if(auto* pass=std::get_if<guest::PassPacket>(&packet)) {
      if(pass->operation==guest::Op::kEndTiling) tiling_={};
      if(pass->operation==guest::Op::kBeginTiling) {
        tiling_={};for(auto& rect:pass->rects) {tiling_.width=std::max(tiling_.width,uint32_t(std::max(0,rect.right)));tiling_.height=std::max(tiling_.height,uint32_t(std::max(0,rect.bottom)));}
        guest::ClearPacket clear{};clear.colors[0]=pass->color_surface;clear.depth_surface=pass->depth_surface;
        clear.flags=(pass->clear_color?1u:0u)|(pass->depth_surface.id?0x30u:0u);
        clear.color=pass->color;clear.depth=std::clamp(pass->depth,0.0f,1.0f);clear.stencil=pass->stencil;
        if(tiling_.width && tiling_.height) {
          for(auto* surface:{&clear.colors[0],&clear.depth_surface}) if(surface->id) {surface->geometry.width=std::max(surface->geometry.width,tiling_.width);surface->geometry.height=std::max(surface->geometry.height,tiling_.height);}
        }
        if(clear.flags && !targets_.Clear(clear,e,clear_percent(clear))) return false;
      }
      e={};return true;
    }
    return Fail(e,"Resolve/presentation consumer is not integrated yet");
  } catch(const std::exception& ex) {e={"Game render packet",VK_ERROR_INITIALIZATION_FAILED,ex.what()};++stats_.failed;return false;}
}
bool GameRenderer::Draw(const guest::DrawPacket& draw,VkCommandBuffer command,Error& e) {
  if(draw.primitive==guest::Primitive::kRectangles && draw.inline_vertices) {
    guest::DrawPacket expanded=draw;std::string error;
    if(!guest::ExpandRectangles(std::as_bytes(std::span(draw.inline_data)),draw.count,draw.inline_stride,draw.attributes,expanded.inline_data,error)) {e={"Rectangle expansion",VK_ERROR_INITIALIZATION_FAILED,error};return false;}
    expanded.primitive=guest::Primitive::kTriangles;expanded.count=uint32_t(expanded.inline_data.size()/draw.inline_stride);expanded.first=0;return Draw(expanded,command,e);
  }
  if(draw.primitive==guest::Primitive::kQuads && !draw.indexed) {
    guest::DrawPacket expanded=draw;uint64_t end=uint64_t(draw.first)+draw.count;
    if(end>UINT32_MAX || draw.count>16*1024*1024) return Fail(e,"Quad expansion range invalid");
    for(uint32_t q=0;q<draw.count/4;++q) {uint32_t b=draw.first+q*4;expanded.expanded_indices.insert(expanded.expanded_indices.end(),{b,b+1,b+2,b,b+2,b+3});}
    expanded.primitive=guest::Primitive::kTriangles;expanded.indexed=true;expanded.first=0;expanded.count=uint32_t(expanded.expanded_indices.size());return Draw(expanded,command,e);
  }
  Lap lap(profiling_,profile_);if(profiling_) ++profile_.draws;
  // Consume cache updates even while shaders compile. Later action0/partial
  // packets depend on the first owned version and cannot read guest memory.
  // Single-use geometry is written into mapped transient memory: no copy.
  if(draw.inline_vertices) {auto id=InlineBufferBase|draw.command_serial;if(!resources_.UploadTransient(id,std::as_bytes(std::span(draw.inline_data)),0,e)) return false;transient_buffers_[serial_].push_back(id);}
  else for(auto& stream:draw.streams) if(!Upload(stream.update,false,draw.command_serial,e)) return false;
  if(draw.indexed && draw.indices.plan.key && !Upload(draw.indices,true,draw.command_serial,e)) return false;
  if(draw.indexed && !draw.indices.plan.key && draw.expanded_indices.empty() && draw.count) return Fail(e,"Indexed draw has no captured indices");
  auto index_id=draw.indices.plan.key;
  if(!draw.expanded_indices.empty()) {index_id=ExpandedIndexBufferBase|draw.command_serial;if(!resources_.UploadTransient(index_id,std::as_bytes(std::span(draw.expanded_indices)),0,e)) return false;transient_buffers_[serial_].push_back(index_id);}
  if(!draw.count) {e={};return true;}
  // Uploads above are consumed even for a cut draw: later packets reference them.
  if(ui_cut_report_ && ui_cut_.ShouldSkip(draw.pixel_shader?draw.pixel_shader->hash:0)) {e={};return true;}
  if(!draw.vertex_shader || !shaders_) return Fail(e,"Captured vertex shader/lookup absent");
  if(hide_costume_cape && hide_costume_cape(draw.vertex_shader->hash)) {e={};return true;}
  auto vs=shaders_(*draw.vertex_shader);shaders::ShaderResult ps{shaders::ShaderPoll::ready,{},{}};
  if(draw.pixel_shader) ps=shaders_(*draw.pixel_shader);
  if(vs.status==shaders::ShaderPoll::failed || ps.status==shaders::ShaderPoll::failed) {
    // Diagnostic: drop only this draw (its uploads above are consumed, as for a cut draw).
    if(SkipFailedShaderDraws()) {++stats_.skipped_failed_shader;e={};return true;}
    e={"Game shader",VK_ERROR_INITIALIZATION_FAILED,vs.status==shaders::ShaderPoll::failed?vs.diagnostic:ps.diagnostic};return false;
  }
  if(vs.status==shaders::ShaderPoll::pending || ps.status==shaders::ShaderPoll::pending) {++stats_.pending;e={"Game shader",VK_NOT_READY,"Captured shader compilation pending"};return false;}
  if(!vs.artifact || (draw.pixel_shader && !ps.artifact)) return Fail(e,"Ready shader has no owned artifact");
  lap(RecordProfile::kUploads);
  auto plan=PlanAttachments(draw,e,draw.tiling_active?tiling_:VkExtent2D{});if(!e.message.empty()) return false;
  // Render scale: the pass of a draw into a screen-shaped surface (decided by its first target) at the scale.
  const uint32_t percent=SurfacePercent(draw.colors[0].id?draw.colors[0]:draw.depth,packet_index_-1);
  if(percent) {
    plan.extent={UINT32_MAX,UINT32_MAX};
    for(auto* d:{&plan.colors[0],&plan.colors[1],&plan.colors[2],&plan.colors[3],&plan.depth}) if(d->id) {
      *d=ScaledSurface(*d,percent);plan.extent.width=std::min(plan.extent.width,d->geometry.width);plan.extent.height=std::min(plan.extent.height,d->geometry.height);
    }
  }
  auto pass=targets_.PreparePass(plan,e,open_pass_.get());if(!pass) return false;
  // While `pass` is still the open pass, every one of its targets holds the newest write serial, so no alias can
  // apply: whatever else writes a target (clears, resolves, depth aliases, another pass) closes the pass first.
  // SR_VULKAN_CHECK_ALIASES=1 plans anyway and fails the draw if that assumption is ever wrong.
  const bool open=open_pass_==pass;
  std::vector<std::pair<TargetId,AliasPlan>> aliases;
  if(!open || check_aliases_) aliases=targets_.Aliases(*pass);
  if(open && !aliases.empty()) {
    ++stats_.alias_violations;
    c_.Log("GameRenderer alias violation: "+std::to_string(aliases.size())+" alias plan(s) on the open pass (draw serial "+std::to_string(draw.command_serial)+"); the alias skip assumption is wrong");
    return Fail(e,"Alias plan on an open render pass (SR_VULKAN_CHECK_ALIASES)");
  }
  if(!aliases.empty()) ClosePass();
  for(auto& [destination,alias]:aliases) {
    if(!depth_ready_) {if(!depth_resolver_.Initialize(e)) return false;depth_ready_=true;}
    if(!depth_resolver_.RecordAlias(command,destination,alias,targets_,resources_,state_,e,alias_options_)) return false;
  }
  lap(RecordProfile::kTargets);
  const auto current_costume = costume_generation ? costume_generation() : 0;
  uint32_t volume_slots=0;  // stacked 2D fetches bound to a 3D resolve volume (read through the 3D descriptors)
  std::array<uint16_t,32> slot_scale{};  // host/guest size of a volume larger than its fetch (the scaled shadow map), 8.8
  for(uint32_t slot=0;slot<32;++slot) if((draw.texture_fetch[slot][0]&3)==2) {
    auto id=TextureResourceId(draw.texture_fetch[slot]);
    // Only the value is read: look it up in place and Hold it, with no shared_ptr copy per slot.
    auto find_held=[&]() -> TextureResource* {
      const auto* found=resources_.FindTexture(id);if(!found) return nullptr;
      resources_.Hold(*found);return found->get();
    };
    TextureResource* current=find_held();bool resolved_image=false;
    if(auto resolved=resolved_latest_.find(ResolvedPhysicalBase(draw.texture_fetch[slot]));resolved!=resolved_latest_.end()) {
      resolved_image=true;
      auto& latest=resolved->second;const auto& selected=((draw.texture_fetch[slot][1]&63)==6 && latest.raw)?latest.raw:latest.image;
      auto mapping=PlanResolvedSwizzle(draw.texture_fetch[slot],selected->format,selected==latest.raw?false:latest.swap);
      const TextureResource* owner=selected.get();while(owner->image_owner) owner=owner->image_owner.get();
      auto view=resolve_views_.find(id);
      const bool same=current && view!=resolve_views_.end() && view->second.owner==owner && current->image_owner.get()==owner &&
        view->second.mapping.r==mapping.r && view->second.mapping.g==mapping.g && view->second.mapping.b==mapping.b && view->second.mapping.a==mapping.a;
      if(!same) {
        if(!resources_.BindTextureView(id,selected,mapping,e)) return false;resolve_views_[id]={owner,mapping};current=find_held();
      }
    }
    // Render scale: a copy of a scaled surface is larger or smaller than its fetch; texel offsets and filter weights
    // stay in guest texels (TEX_SCALE).
    if(frame_percent_!=100 && resolved_image && current && current->view_type==VK_IMAGE_VIEW_TYPE_2D) {
      const uint32_t guest_width=(draw.texture_fetch[slot][2]&8191)+1;
      if(current->extent.width!=guest_width)
        slot_scale[slot]=uint16_t(std::clamp<uint32_t>((current->extent.width*256+guest_width/2)/guest_width,1,4095));
    }
    if(current && current->view_type==VK_IMAGE_VIEW_TYPE_3D && IsStacked2DFetch(draw.texture_fetch[slot])) {
      volume_slots|=1u<<slot;
      const uint32_t guest_width=(draw.texture_fetch[slot][2]&8191)+1;
      if(current->extent.width>guest_width)
        slot_scale[slot]=uint16_t(std::min<uint32_t>(4095,(current->extent.width*256+guest_width/2)/guest_width));
      // Shadow quality 2 and above: the filtered reads of the cascades (the shadow receivers; the game's blur pass
      // reads them unfiltered) use the smooth reconstruction of the translated shaders (index bit 28).
      if(ShadowSmoothing() && guest::ShadowMapScale()>=2 && ((draw.texture_fetch[slot][3]>>19)&3)==1) slot_scale[slot]|=0x8000u;
    }
    if(current && current->state==&state_) {
      if(!state_.Transition(command,current->handle,{VK_IMAGE_ASPECT_COLOR_BIT,0,current->mips,0,current->layers},ImageUsage::Sampled(),e)) return false;
      continue;
    }
    const auto& capture=draw.textures[slot];if(!capture) return Fail(e,"Bound texture needs a captured upload or resolved image");
    if(current && current->version==capture->version &&
       (!current->costume_texture || current->costume_generation==current_costume)) continue;
    const bool share_storage=guest::TextureStorageReuseEnabled(guest::TextureStorageBackend::kVulkan);
    const auto storage_fetch=guest::TextureStorageFetch(draw.texture_fetch[slot]);
    if(share_storage) {
      auto found=texture_storage_.find(storage_fetch);
      auto shared=found==texture_storage_.end()?std::shared_ptr<TextureResource>{}:found->second.image.lock();
      // Serial numbers alone are not proof that two independently captured
      // snapshots contain the same bytes. The frontend shares the snapshot too.
      if(shared && shared->version==capture->version &&
         (!shared->costume_texture || shared->costume_generation==current_costume) && found->second.capture.lock()==capture) {
        if(!resources_.AliasUploadedTexture(id,shared,e)) return false;
        ++stats_.texture_storage_reuses;if(profiling_) ++profile_.texture_storage_reuses;
        continue;
      }
    }
    guest::LinearTexture texture;std::string reason;if(!decoder_ || !decoder_(*capture,texture,reason)) {e={"Game texture",VK_ERROR_FORMAT_NOT_SUPPORTED,reason.empty()?"Captured texture decoder unavailable":reason};return false;}
    if(current && current->costume_texture && current->costume_generation!=current_costume) resources_.ForgetTexture(id);
    if(!resources_.UploadTexture(id,texture,capture->version,e)) return false;
    const auto& uploaded = *resources_.FindTexture(id);
    uploaded->costume_generation=current_costume;
    uploaded->costume_texture=texture.costume_texture;
    if(share_storage) {
      texture_storage_[storage_fetch]={*resources_.FindTexture(id),capture};
    }
    if(profiling_) {++profile_.texture_uploads;profile_.texture_bytes+=texture.data.size();}
  }
  lap(RecordProfile::kTextures);
  DescriptorDraw descriptors;GlobalDrawBinding global_draw;
  if(global_) {
    if(!global_->Prepare(draw,resources_,serial_,global_draw,e))return false;
    lap(RecordProfile::kBindings);lap(RecordProfile::kDescriptors);
  } else {
    TransientSlice constants;if(!resources_.MapTransient(sizeof(guest::ConstantSnapshot),constants,e)) return false;
    ConstantBankCache::Reuse reused;
    if(constant_bank_cache_enabled_ && constants.offset<=UINT32_MAX) {
      const bool filter_constants=guest::ShaderConstantMaskEnabled();
      const auto vs_usage=guest::ConstantUsageForShaders(draw.vertex_shader.get(),draw.pixel_shader.get(),true,true,filter_constants);
      const auto ps_usage=guest::ConstantUsageForShaders(draw.vertex_shader.get(),draw.pixel_shader.get(),false,true,filter_constants);
      reused=constant_bank_cache_.Find(serial_,constants.chunk.get(),draw.constants,vs_usage,ps_usage);
    } else if(constant_snapshot_mode_ && constants.offset<=UINT32_MAX) {
      reused=constant_snapshots_.Find(serial_,constants.chunk.get(),draw.constants);
      if(constant_snapshot_mode_==2) {
        // Verification: the earlier copy (same chunk, same mapping) against the bank, before it is bound.
        auto differs=[&](uint32_t offset,size_t bank,const uint32_t* value) {
          ++profile_.constant_reuse_checks;
          const std::byte* earlier=constants.data+(int64_t(offset)-int64_t(constants.offset))+bank*4096;
          const bool differ=std::memcmp(earlier,value,4096)!=0;if(differ) ++profile_.constant_reuse_disagree;
          return differ;
        };
        if(reused.vs && differs(reused.vs_offset,0,draw.constants.vs.data())) reused.vs=false;
        if(reused.ps && differs(reused.ps_offset,1,draw.constants.ps.data())) reused.ps=false;
      }
    }
    if(profiling_) {profile_.vs_constant_reuses+=reused.vs;profile_.ps_constant_reuses+=reused.ps;}
    DrawBindings bindings;if(!BuildBindings(draw,constants.data,bindings,e,(reused.vs?0u:1u)|(reused.ps?0u:2u),volume_slots,slot_scale.data())) return false;
    lap(RecordProfile::kBindings);
    // Render scale: pixel positions in the shaders stay in guest pixels (g_PixelPosScale, render_packet.cpp).
    if(percent) {const float pixel_scale=100.0f/float(percent);std::memcpy(constants.data+kSharedConstantsOffset+113*4,&pixel_scale,4);}
    if(!descriptors_.Prepare(bindings,draw.texture_fetch,resources_,serial_,constants,descriptors,e)) return false;
    if(reused.vs) descriptors.dynamic_offsets[0]=reused.vs_offset;
    if(reused.ps) descriptors.dynamic_offsets[1]=reused.ps_offset;
    // Prepare flushed this slice; the chunk is held until completion and slices
    // are never overwritten inside a submission. Offset bases remain unchanged.
    if(constant_bank_cache_enabled_) constant_bank_cache_.Commit(serial_,constants.chunk.get(),uint32_t(constants.offset),draw.constants,reused);
    else if(constant_snapshot_mode_) constant_snapshots_.Commit(serial_,constants.chunk.get(),uint32_t(constants.offset),draw.constants,reused);
    lap(RecordProfile::kDescriptors);
  }
  auto pipeline=pipelines_.Acquire(draw,*pass,vs.artifact,ps.artifact,serial_,e);if(!pipeline) {e.message+="; VS="+std::to_string(draw.vertex_shader->hash)+", PS="+std::to_string(draw.pixel_shader?draw.pixel_shader->hash:0)+", RT0="+std::to_string(pass->formats[0])+", DS="+std::to_string(pass->depth_format);return false;}
  struct Binding {uint32_t slot;VkBuffer handle;VkDeviceSize offset;};
  std::array<Binding,33> vertices;uint32_t vertex_count=0;  // at most 32 streams (BuildBindings) plus the missing-vertex stub
  // Same as ResourceStore::Buffer without the shared_ptr copy: the draw only reads handle, offset and size.
  auto held_buffer=[&](guest::ResourceId id) -> const BufferResource* {
    const auto* found=resources_.FindBuffer(id);
    if(!found) {e={"Buffer binding",VK_ERROR_INITIALIZATION_FAILED,"Buffer has no captured upload"};return nullptr;}
    resources_.Hold(*found);return found->get();
  };
  if(!global_ || !pipeline->bindings.empty()) {
    if(draw.inline_vertices) {auto* b=held_buffer(InlineBufferBase|draw.command_serial);if(!b) return false;vertices[vertex_count++]={0,b->handle,b->offset};}
    else for(auto& stream:draw.streams) {auto* b=held_buffer(stream.update.plan.key);if(!b || stream.offset>b->size) return Fail(e,"Vertex stream offset exceeds buffer");vertices[vertex_count++]={stream.stream,b->handle,b->offset+stream.offset};}
    auto* missing=held_buffer(MissingVertex);if(!missing) return false;vertices[vertex_count++]={31,missing->handle,missing->offset};
  }
  const BufferResource* indices=nullptr;if(draw.indexed) {indices=held_buffer(index_id);if(!indices || uint64_t(draw.first+uint64_t(draw.count))*4>indices->size) {e={"Index draw",VK_ERROR_INITIALIZATION_FAILED,"Draw exceeds captured buffer: first="+std::to_string(draw.first)+", count="+std::to_string(draw.count)+", bytes="+std::to_string(indices?indices->size:0)+", plan="+std::to_string(draw.indices.plan.size)+", format="+std::to_string(draw.indices.plan.format)+", action="+std::to_string(draw.indices.plan.action)+", serial="+std::to_string(draw.command_serial)};return false;}}
  VkViewport viewport{draw.viewport.x,draw.viewport.y,draw.viewport.width,draw.viewport.height,draw.viewport.min_depth,draw.viewport.max_depth};
  const bool whole_pass=viewport.width<=0 || viewport.height<=0;
  if(whole_pass) viewport={0,0,float(pass->extent.width),float(pass->extent.height),0,1};
  int32_t scissor_left=draw.scissor.left,scissor_right=draw.scissor.right,scissor_top=draw.scissor.top,scissor_bottom=draw.scissor.bottom;
  if(centred_guest_rows_) MapCentredUi(draw,viewport,scissor_top,scissor_bottom);
  if(percent) {
    // Laid out in guest pixels (also the 16:10 placement above); the pass is at the render scale.
    const float s=float(percent)/100.0f;
    if(!whole_pass) {viewport.x*=s;viewport.y*=s;viewport.width*=s;viewport.height*=s;}
    scissor_left=ScaledCoordinate(scissor_left,percent);scissor_right=ScaledCoordinate(scissor_right,percent);
    scissor_top=ScaledCoordinate(scissor_top,percent);scissor_bottom=ScaledCoordinate(scissor_bottom,percent);
  }
  auto x0=std::clamp(scissor_left,0,int32_t(pass->extent.width)),y0=std::clamp(scissor_top,0,int32_t(pass->extent.height));
  auto x1=std::clamp(scissor_right,x0,int32_t(pass->extent.width)),y1=std::clamp(scissor_bottom,y0,int32_t(pass->extent.height));
  if(x0==x1 || y0==y1) {e={};return true;}
  VkRect2D scissor{{x0,y0},{uint32_t(x1-x0),uint32_t(y1-y0)}};float blend[4];for(uint32_t i=0;i<4;++i) blend[i]=std::bit_cast<float>(draw.registers[0x105+i]);
  lap(RecordProfile::kPipeline);
  if(open_pass_!=pass) {
    ClosePass();
    VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};begin.renderPass=pass->render_pass;begin.framebuffer=pass->framebuffer;begin.renderArea={{0,0},pass->extent};
    c_.f.vkCmdBeginRenderPass(command,&begin,VK_SUBPASS_CONTENTS_INLINE);open_pass_=pass;
  }
  if(black_bars_ && draw.colors[0].grown && (scene_filter_packet_==SIZE_MAX || packet_index_-1>scene_filter_packet_)) ClearCentredBars(command,*pass);
  if(bound_pipeline_!=pipeline->handle) {c_.f.vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline->handle);bound_pipeline_=pipeline->handle;}
  // Set 0 (the constants) moves with every draw. Sets 1-3 only when their resources change: every game pipeline
  // shares one layout, so binding set 0 alone leaves sets 1-3 in place. The four dynamic states persist on the
  // command buffer across pipeline binds because every game pipeline declares the same four.
  if(global_) {
    if(bound_global_set_!=global_->Set()) {
      auto set=global_->Set();c_.f.vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelines_.Layout(),0,1,&set,0,nullptr);bound_global_set_=set;
    }
    c_.f.vkCmdPushConstants(command,pipelines_.Layout(),VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,8,&global_draw);
  } else if(shadow_.enabled()) {
    // One call covers set 0 and, when they changed, sets 1-3 (the dynamic offsets belong to set 0 either way).
    const bool shared_changed=shadow_.SetSharedSets(descriptors.sets.data()+1);
    c_.f.vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelines_.Layout(),0,shared_changed?4:1,descriptors.sets.data(),uint32_t(descriptors.dynamic_offsets.size()),descriptors.dynamic_offsets.data());
  } else {
    c_.f.vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelines_.Layout(),0,4,descriptors.sets.data(),uint32_t(descriptors.dynamic_offsets.size()),descriptors.dynamic_offsets.data());
  }
  for(uint32_t i=0;i<vertex_count;++i) {
    const auto& b=vertices[i];
    if(std::any_of(pipeline->bindings.begin(),pipeline->bindings.end(),[&](const auto& binding){return binding.binding==b.slot;}) && shadow_.SetVertexBuffer(b.slot,b.handle,b.offset))
      c_.f.vkCmdBindVertexBuffers(command,b.slot,1,&b.handle,&b.offset);
  }
  if(shadow_.SetViewport(viewport)) c_.f.vkCmdSetViewport(command,0,1,&viewport);
  if(shadow_.SetScissor(scissor)) c_.f.vkCmdSetScissor(command,0,1,&scissor);
  if(shadow_.SetBlend(blend)) c_.f.vkCmdSetBlendConstants(command,blend);
  const uint32_t stencil=draw.registers[0x10d]&255;
  if(shadow_.SetStencil(stencil)) c_.f.vkCmdSetStencilReference(command,VK_STENCIL_FACE_FRONT_AND_BACK,stencil);
  if(draw.indexed) {
    if(shadow_.SetIndexBuffer(indices->handle,indices->offset,VK_INDEX_TYPE_UINT32)) c_.f.vkCmdBindIndexBuffer(command,indices->handle,indices->offset,VK_INDEX_TYPE_UINT32);
    c_.f.vkCmdDrawIndexed(command,draw.count,1,draw.first,draw.base_vertex,0);
  } else c_.f.vkCmdDraw(command,draw.count,1,draw.first,0);
  if(!merge_passes_) ClosePass();
  // As the D3D12 renderer: FXAA on the scene filter's output, before the HUD is drawn over it.
  if(fxaa_ && FxaaActive() && draw.pixel_shader && draw.pixel_shader->hash==benchmark::kSceneFilterPs) {
    ClosePass();
    if(!fxaa_->Apply(command,*pass,resources_,state_,e)) return false;
    // The pass used its own pipeline and descriptor sets: the next draw binds everything again.
    bound_pipeline_=VK_NULL_HANDLE;bound_global_set_=VK_NULL_HANDLE;shadow_.Invalidate();
  }
  targets_.MarkWritten(*pass);
  // Render scale: the scene filter's output (after FXAA) brought to the output size; the HUD is drawn over that.
  if(upscale_ && percent && draw.pixel_shader && draw.pixel_shader->hash==benchmark::kSceneFilterPs && pass->color_count &&
     !pass->targets.empty() && pass->targets[0] && pass->targets[0]->description.render_percent && !pass->targets[0]->description.depth) {
    ClosePass();
    PassPlan output;output.colors[0]=draw.colors[0];output.color_count=1;output.extent={draw.colors[0].geometry.width,draw.colors[0].geometry.height};
    auto full=targets_.PreparePass(output,e);if(!full) return false;
    if(!upscale_->Apply(command,*pass->targets[0],*full,resources_,state_,e)) return false;
    targets_.MarkWritten(*full);
    bound_pipeline_=VK_NULL_HANDLE;bound_global_set_=VK_NULL_HANDLE;shadow_.Invalidate();
  }
  ++stats_.draws;++VulkanCacheAudit::draws;lap(RecordProfile::kCommands);e={};return true;
}
}

namespace superman_returns::graphics::vulkan {
bool GameRenderer::DumpImageNow(VkCommandBuffer command,const std::string& name,VkImage image,VkFormat format,VkExtent3D extent,VkImageAspectFlags aspects,bool target,Error& e) {
  uint32_t texel=DumpTexel(format);
  if(!texel) {dump_log_.push_back("# skipped "+name+" format="+std::to_string(format));e={};return true;}
  auto buffer=resources_.ReadbackBuffer(VkDeviceSize(extent.width)*extent.height*texel,e);if(!buffer) return false;
  VkImageSubresourceRange range{aspects,0,1,0,1};
  auto previous=state_.Usage(image,VkImageAspectFlagBits(aspects&VK_IMAGE_ASPECT_DEPTH_BIT?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT),0,0);
  if(!state_.Transition(command,image,range,ImageUsage::TransferSource(),e)) return false;
  VkBufferImageCopy copy{};copy.imageSubresource={VkImageAspectFlags(aspects&VK_IMAGE_ASPECT_DEPTH_BIT?VK_IMAGE_ASPECT_DEPTH_BIT:VK_IMAGE_ASPECT_COLOR_BIT),0,0,1};copy.imageExtent=extent;
  c_.f.vkCmdCopyImageToBuffer(command,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buffer->handle,1,&copy);
  // Restore the tracked usage so recording continues exactly as without a dump.
  if(previous.layout!=VK_IMAGE_LAYOUT_UNDEFINED && !state_.Transition(command,image,range,previous,e)) return false;
  (void)target;dump_images_.push_back({name,buffer,format,extent,texel});e={};return true;
}
bool GameRenderer::DumpTargets(VkCommandBuffer command,Error& e) {
  ClosePass();
  for(auto& t:targets_.All()) {
    if(!t->initialized) continue;
    auto& g=t->description.geometry;
    // A multisampled target (scene MSAA) cannot be copied to a buffer; its resolves are in the dump.
    if(t->samples!=VK_SAMPLE_COUNT_1_BIT) {dump_log_.push_back("# skipped multisampled target e"+std::to_string(g.edram_base)+"_f"+std::to_string(g.format)+"_"+std::to_string(g.width)+"x"+std::to_string(g.height)+" samples="+std::to_string(uint32_t(t->samples)));continue;}
    if(!DumpImageNow(command,"end_target_e"+std::to_string(g.edram_base)+"_f"+std::to_string(g.format)+"_"+std::to_string(g.width)+"x"+std::to_string(g.height)+(t->description.depth?"_depth":""),t->image,t->format,{g.width,g.height,1},t->aspects,true,e)) return false;
  }
  e={};return true;
}
bool GameRenderer::WriteDump(const std::filesystem::path& dir,Error& e) {
  std::error_code ec;std::filesystem::create_directories(dir,ec);
  {std::ofstream log(dir/"packets.txt");for(auto& line:dump_log_) log<<line<<'\n';}
  for(auto& image:dump_images_) {
    std::vector<uint8_t> bytes;if(!resources_.Readback(image.buffer,bytes,e)) return false;
    std::ofstream out(dir/(image.name+".raw"),std::ios::binary);
    uint32_t header[4]{image.extent.width,image.extent.height,uint32_t(image.format),image.texel};
    out.write(reinterpret_cast<const char*>(header),sizeof(header));out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(std::min<size_t>(bytes.size(),size_t(image.extent.width)*image.extent.height*image.texel)));
  }
  dumping_=false;dump_images_.clear();e={};return true;
}
}
