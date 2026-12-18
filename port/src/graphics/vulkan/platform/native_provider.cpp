#include "native_provider.h"
#include "shader_process.h"
#include "../game_frame.h"
#include "../composition.h"
#include "../immediate.h"
#include "../frame_loop.h"
#include "../frame_generation_policy.h"
#include "../vulkan_cache_audit.h"
#include "../../presentation_pacing.h"
#include "../../graphics_options_runtime.h"
#ifndef _WIN32
#include "../../linux_settings.h"
#endif
#include "../../../native_renderer/hang_watchdog.h"
#include "../../../title_benchmark.h"
#include "../../../aspect_mode.h"
#include "../../texture_mods/texture_mods_runtime.h"
#include <rex/ui/presenter.h>
#ifdef _WIN32
#include <rex/ui/surface_win.h>
#include <windows.h>
#else
#include "xcb_surface_factory.h"
#include <rex/ui/surface_gnulinux.h>
#endif
#include <rex/logging.h>
#include <rex/cvar.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>
#include <map>
#include <mutex>
#include <optional>
#include <chrono>
#include <cstdlib>
#include <thread>
namespace superman_returns::graphics::vulkan {
namespace {
// sr_aspect=16:10: the guest frontbuffer is 1280x800; output sizes and the presenter keep that shape.
bool WideAspect() {return aspect::Wide();}
// No FPS limit: a new picture is presented at once, but the same picture is shown
// again at most SR_VULKAN_REPEAT_HZ times a second (default 120 on Linux, 0 on Windows;
// 0 = no limit, the previous behaviour). A repeat changes nothing on screen; without
// this limit the Deck logged 170-9,400 repeats a second with VSync off: CPU, GPU and
// compositor work for pictures that show nothing new.
uint32_t RepeatLimitHz() {
#if defined(_WIN32)
  constexpr uint32_t kDefault=0;
#else
  constexpr uint32_t kDefault=120;
#endif
  static const uint32_t hz=[] {
    const char* value=std::getenv("SR_VULKAN_REPEAT_HZ");
    if(!value || !*value) return kDefault;
    char* end=nullptr;const unsigned long parsed=std::strtoul(value,&end,10);
    if(end==value || *end) {REXLOG_WARN("native Vulkan: invalid SR_VULKAN_REPEAT_HZ; using the default");return kDefault;}
    return uint32_t(std::min<unsigned long>(parsed,1000));
  }();
  return hz;
}
void Report(const Error& e) {REXLOG_ERROR("native Vulkan: {}: {} (VkResult {})",e.operation,e.message,int(e.result));}
// The backend selected by SDL owns the platform window. The context only owns
// the VkSurfaceKHR created from those handles.
#ifdef _WIN32
using WindowSurface = rex::ui::Win32HwndSurface;
constexpr auto kWindowSurfaceType = rex::ui::Surface::kTypeFlag_Win32Hwnd;
constexpr auto kWindowSurfaceExtension = VK_KHR_WIN32_SURFACE_EXTENSION_NAME;
using WindowIdentity = std::pair<HINSTANCE, HWND>;

WindowIdentity WindowId(const WindowSurface& window) {
  return {window.hinstance(), window.hwnd()};
}

VkSurfaceKHR CreateWindowSurface(Context& context, const WindowSurface& window, Error& error) {
  const auto create = reinterpret_cast<PFN_vkCreateWin32SurfaceKHR>(
      context.Proc()(context.instance, "vkCreateWin32SurfaceKHR"));
  if (!create) {
    error = {"Win32 surface", VK_ERROR_EXTENSION_NOT_PRESENT, "vkCreateWin32SurfaceKHR unavailable"};
    return VK_NULL_HANDLE;
  }
  VkWin32SurfaceCreateInfoKHR info{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
  info.hinstance = window.hinstance();
  info.hwnd = window.hwnd();
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  if (!Check(create(context.instance, &info, nullptr, &surface),
             "Create SDK window surface", error)) return VK_NULL_HANDLE;
  return surface;
}
#else
using WindowSurface = rex::ui::XcbWindowSurface;
constexpr auto kWindowSurfaceType = rex::ui::Surface::kTypeFlag_XcbWindow;
constexpr auto kWindowSurfaceExtension = VK_KHR_XCB_SURFACE_EXTENSION_NAME;
using WindowIdentity = std::pair<xcb_connection_t*, xcb_window_t>;

WindowIdentity WindowId(const WindowSurface& window) {
  return {window.connection(), window.window()};
}

VkSurfaceKHR CreateWindowSurface(Context& context, const WindowSurface& window, Error& error) {
  return CreateXcbSurface(context, window.connection(), window.window(), error);
}
#endif

// RCDATA 4 is portable SRVPSO metadata. Driver cache bytes stay local/device-bound.
std::span<const uint8_t> EmbeddedPipelineSeed() {
#ifdef _WIN32
  const auto module=GetModuleHandleW(nullptr);
  const auto resource=FindResourceW(module,MAKEINTRESOURCEW(4),MAKEINTRESOURCEW(10));
  if(!resource)return {};
  const auto handle=LoadResource(module,resource);
  const auto* data=handle?static_cast<const uint8_t*>(LockResource(handle)):nullptr;
  const auto size=SizeofResource(module,resource);
  return data?std::span<const uint8_t>(data,size):std::span<const uint8_t>{};
#else
  // Linux: an optional description file next to the program, superman_returns_vulkan.pipelines (the same format as
  // shader_cache/vulkan/driver.cache.descriptions; made on the player's machine from a play folder's cache, never
  // shipped in the source). It is merged into the local descriptions at start, so a new program, an emptied cache
  // folder or a driver update still prepares every known pipeline before the title. SR_VULKAN_PIPELINE_SEED_FILE=0
  // ignores the file.
  static const std::vector<uint8_t> bytes=[] {
    std::vector<uint8_t> out;
    const char* use=std::getenv("SR_VULKAN_PIPELINE_SEED_FILE");
    if(use && use[0]=='0') return out;
    std::error_code ec;
    const auto path=std::filesystem::read_symlink("/proc/self/exe",ec).parent_path()/"superman_returns_vulkan.pipelines";
    if(ec) return out;
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file) return out;
    const auto size=file.tellg();
    if(size<=0 || size>64*1024*1024) return out;
    out.resize(size_t(size));file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(out.data()),std::streamsize(out.size()))) out.clear();
    REXLOG_INFO("native Vulkan: pipeline descriptions next to the program: {} ({} bytes)",path.string(),out.size());
    return out;
  }();
  return bytes;
#endif
}
struct HostTexture {
  guest::ResourceId id=0;guest::LinearTexture pixels;
  bool repeated=false,linear=true;
};
struct Host {
  Context context;std::mutex gpu_mutex;
  Error initialization_error;
  // Published once initialization succeeds. Packets read it without gpu_mutex,
  // which presentation holds across paint/present (77+ packets per frame each
  // waited for it, about 95% of the frame on Intel UHD).
  std::atomic<GameFrame*> ready_game{nullptr};
  NativeProviderConfig config;
  uint64_t graphics_epoch=0;
  std::unique_ptr<shaders::VulkanShaderService> shaders;
  std::unique_ptr<GameFrame> game;
  std::unique_ptr<ResourceStore> resources;
  std::unique_ptr<FrontbufferCompositor> compositor;
  std::unique_ptr<ImmediateRenderer> immediate;
  std::mutex texture_mutex;std::map<uint64_t,std::weak_ptr<HostTexture>> textures;
  uint64_t texture_serial=1000000;bool dummies=false;
  Host(NativeProviderConfig cfg):config(std::move(cfg)) {context.logger=[](const std::string& line){REXLOG_INFO("native Vulkan: {}",line);};}
  ~Host() {ready_game.store(nullptr);immediate.reset();compositor.reset();resources.reset();game.reset();shaders.reset();}
  bool Initialize(const WindowSurface& window, Error& e) {
    std::array extensions{VK_KHR_SURFACE_EXTENSION_NAME, kWindowSurfaceExtension};
    if (!context.CreateInstance(extensions, config.validation, e)) return false;
    const auto surface = CreateWindowSurface(context, window, e);
    if (!surface) return false;
    VkPhysicalDeviceFeatures features{};features.shaderSampledImageArrayDynamicIndexing=features.shaderStorageBufferArrayDynamicIndexing=features.independentBlend=features.shaderClipDistance=features.shaderCullDistance=features.robustBufferAccess=VK_TRUE;
    // Guest samplers and sr_native_anisotropic_filtering use anisotropy where the device offers it.
    features.samplerAnisotropy=VK_TRUE;
    if(!context.OpenDevice(surface,config.gpu_uuid,e,&features,true,config.frame_generation.enabled,config.global_resources)) return false;
    if(!(context.selected.queues[context.graphics_family].flags&VK_QUEUE_COMPUTE_BIT)) {e={"Game queue",VK_ERROR_FEATURE_NOT_PRESENT,"Graphics queue must also support compute resolves"};return false;}
    config.shaders.compiler_workers=2;config.shaders.abi=config.global_resources?shaders::ShaderAbi::kGlobal:shaders::ShaderAbi::kPortable;
    config.shaders.audit_log=[](const std::string& line){REXLOG_INFO("{}",line);};
#ifdef _WIN32
    auto shader_process = WindowsShaderProcess();
#else
    auto shader_process = LinuxShaderProcess();
#endif
    shaders = std::make_unique<shaders::VulkanShaderService>(config.shaders, std::move(shader_process));
    REXLOG_INFO("native Vulkan: {} precompiled shaders from {}",shaders->PrecompiledCount(),config.shaders.library.string());
    if(!shaders->LibraryDiagnostic().empty()) REXLOG_WARN("native Vulkan: pre-shader library unavailable: {}; compiling misses at runtime",shaders->LibraryDiagnostic());
    ShaderLookup lookup=[this](const guest::ShaderCapture& capture) {auto key=shaders->Request(capture.container,capture.vertex?shaders::ShaderStage::kVertex:shaders::ShaderStage::kPixel);return shaders->Poll(key);};
    TextureDecoder decode=[](const guest::TextureCapture& capture,guest::LinearTexture& result,std::string& error){
      if(!guest::DecodeTextureLayout(capture.fetch,capture.memory,result,error)) return false;
      texture_mods::ApplyTextureMods(result);  // dump, PNG replacement, costume skins
      return true;};
    game=std::make_unique<GameFrame>(context,gpu_mutex,std::move(lookup),std::move(decode));
    game->Renderer().costume_generation=texture_mods::CostumeGeneration;
    game->Renderer().hide_costume_cape=texture_mods::HideCostumeCape;
    game->output_extent=[] {
#ifndef _WIN32
      // Linux: the width of the resolution chosen in the settings (linux_settings.h); the height follows the
      // screen shape.
      if(const uint32_t width=linux_settings::OutputWidth())
        return VkExtent2D{width,aspect::OutputHeight(width,width*9/16,WideAspect())};
#endif
      const auto request=SharedGraphicsOptions()->Snapshot();
      constexpr uint32_t widths[]{960,1280,1600,1920,2560,3840},heights[]{540,720,900,1080,1440,2160};
      const auto row=size_t(request.requested[6]);return VkExtent2D{widths[row],aspect::OutputHeight(widths[row],heights[row],WideAspect())};
    };
    game->compilation_progress=[] {native::HangWatchdogBeat();};
    benchmark::SetGpuName(context.selected.name);
    if(benchmark::Active()) game->Renderer().EnableUiCut([](bool scene) {benchmark::NoteRendererFrame(scene);});
    if(WideAspect()) game->Renderer().EnableCentredUi(aspect::kGuestHeight169,aspect::kGuestHeight1610);
    resources=std::make_unique<ResourceStore>(context);compositor=std::make_unique<FrontbufferCompositor>(context);immediate=std::make_unique<ImmediateRenderer>(context);
    const bool cache_enabled=rex::cvar::Query<bool>("sr_native_pipeline_cache");
    if(!game->Initialize(cache_enabled?config.driver_cache:std::filesystem::path{},e,config.global_resources) || !compositor->Initialize(e) || !immediate->Initialize(e)) return false;
    // The graphics options the D3D12 renderer reads at start: FXAA and the anisotropic filtering override.
    const bool fxaa=rex::cvar::Query<bool>("sr_native_fxaa");const int anisotropy=rex::cvar::Query<int32_t>("sr_native_anisotropic_filtering");
    SetAnisotropyOverride(anisotropy);
#ifdef _WIN32
    if(fxaa && !game->Renderer().EnableFxaa(e)) return false;
#else
    // Linux: the FXAA pass always exists, so the in-game settings can switch it on and off while the game runs.
    SetFxaaActive(fxaa);
    if(!game->Renderer().EnableFxaa(e)) {
      if(fxaa) return false;
      REXLOG_WARN("native Vulkan: FXAA unavailable: {}",e.message);e={};
    }
#endif
    // Render scale (sr_native_render_scale, 0.5-2), its upscaler (sr_native_upscaler) and the FSR 1 sharpness: the pass
    // always exists, so the in-game settings can change them while the game runs.
    {
      const double scale=rex::cvar::Query<double>("sr_native_render_scale");
      SetRenderScalePercent(uint32_t(std::lround(std::clamp(scale,0.5,2.0)*100.0)));
      SetUpscaler(rex::cvar::Query<std::string>("sr_native_upscaler")=="bilinear"?Upscaler::kBilinear:Upscaler::kFsr1);
      SetFsrSharpness(uint32_t(std::clamp(rex::cvar::Query<int32_t>("sr_native_fsr_sharpness"),0,100)));
      if(config.global_resources) REXLOG_WARN("native Vulkan: render scale needs the portable descriptor ABI; drawing at 100 %");
      else if(!game->Renderer().EnableUpscale(e)) {
        if(RenderScalePercent()!=100) return false;
        REXLOG_WARN("native Vulkan: render scale unavailable: {}",e.message);e={};
      }
      REXLOG_INFO("native Vulkan: render scale {} %, upscaler {}, FSR 1 sharpness {} %",RenderScalePercent(),
                  CurrentUpscaler()==Upscaler::kBilinear?"bilinear":"AMD FSR 1",FsrSharpness());
    }
    // Scene MSAA (sr_native_scene_msaa: 1 = off, 2 or 4 samples; read at start): the 3D scene's colour and depth are
    // multisampled and resolved where the game copies them; the HUD, menus and post effects stay single-sample.
    {
      const int32_t requested=rex::cvar::Query<int32_t>("sr_native_scene_msaa");
      uint32_t samples=requested>=4?4u:requested>=2?2u:1u;
      const auto& limits=context.properties.limits;
      if(samples>1 && !(limits.framebufferColorSampleCounts&limits.framebufferDepthSampleCounts&samples)) {
        REXLOG_WARN("native Vulkan: MSAA {}x is not offered by this GPU; MSAA off",samples);samples=1;
      }
      game->Renderer().SetSceneMsaa(samples);
      REXLOG_INFO("native Vulkan: MSAA {} for the 3D scene",samples>1?std::to_string(samples)+"x":std::string("off"));
    }
    REXLOG_INFO("native Vulkan: FXAA {}, anisotropic filtering {} (device anisotropy {})",fxaa?"on":"off",anisotropy,
                context.enabled_features.samplerAnisotropy?"enabled":"unavailable");
    REXLOG_INFO("native Vulkan: pipeline cache={} descriptions={} prewarm={}",cache_enabled,
        cache_enabled?config.driver_cache.string()+(config.global_resources?".global.descriptions":".descriptions"):std::string("disabled"),cache_enabled);
    if(cache_enabled) {
      Error prewarm;
      if(!config.global_resources) {
        const auto embedded=EmbeddedPipelineSeed();
        if(!embedded.empty() && !game->Renderer().ImportPipelineSeed(embedded,prewarm))Report(prewarm);
      }
      if(!game->Renderer().PrewarmObserved(*shaders,prewarm))Report(prewarm);
      if(!game->Renderer().PrewarmUtilities(prewarm)) {e=prewarm;return false;}
      if(!compositor->Prewarm(prewarm))Report(prewarm);
      if(!immediate->Prewarm(prewarm))Report(prewarm);
    }
    benchmark::SetCacheAuditProvider(+[] {
      if(VulkanCacheAudit::opaque_frame_generation.load())
        REXLOG_WARN("native cache audit: vulkan_uninstrumented_scope feature=frame_generation");
      if(VulkanCacheAudit::shader_active_jobs.load())
        REXLOG_WARN("native cache audit: vulkan_inflight_shader_jobs count={}",VulkanCacheAudit::shader_active_jobs.load());
      REXLOG_INFO("native cache audit: vulkan_totals runtime_attempts={} runtime_failures={} "
          "startup_attempts={} startup_failures={} pipeline_hits={} description_misses={} "
          "library_hits={} memory_hits={} shader_misses={} shader_jobs={} process_failures={} "
          "compiler_invocations={} disk_hits={} unknown_audits={} not_ready={}",
          VulkanCacheAudit::pipeline_attempts.load(),VulkanCacheAudit::pipeline_failures.load(),
          VulkanCacheAudit::startup_attempts.load(),VulkanCacheAudit::startup_failures.load(),
          VulkanCacheAudit::pipeline_hits.load(),VulkanCacheAudit::description_misses.load(),
          VulkanCacheAudit::shader_library_hits.load(),VulkanCacheAudit::shader_memory_hits.load(),
          VulkanCacheAudit::shader_misses.load(),VulkanCacheAudit::shader_jobs.load(),
          VulkanCacheAudit::shader_process_failures.load(),VulkanCacheAudit::shader_compiler_invocations.load(),
          VulkanCacheAudit::shader_disk_hits.load(),VulkanCacheAudit::shader_unknown_audits.load(),VulkanCacheAudit::shader_not_ready.load());
      return benchmark::CacheAuditCounts{VulkanCacheAudit::frames.load(),VulkanCacheAudit::draws.load(),
          VulkanCacheAudit::pipeline_attempts.load(),VulkanCacheAudit::shader_compiler_invocations.load(),
          VulkanCacheAudit::shader_misses.load()+VulkanCacheAudit::shader_not_ready.load()+
              VulkanCacheAudit::shader_unknown_audits.load()+VulkanCacheAudit::shader_jobs.load()+
              VulkanCacheAudit::description_misses.load()};
    });
    VulkanCacheAudit::opaque_frame_generation=config.frame_generation.enabled;
    graphics_epoch=SharedGraphicsOptions()->BeginBackend(NativeApi::kVulkan);
    return true;
  }
  bool Prepare(VkCommandBuffer command,uint64_t serial,Error& e) {
    if(!resources->BeginSubmission(command,serial,e)) return false;
    if(!dummies) {if(!resources->CreateDummies(e)) return false;dummies=true;}
    std::lock_guard lock(texture_mutex);
    for(auto it=textures.begin();it!=textures.end();) {
      auto texture=it->second.lock();if(!texture) {resources->ForgetTexture(it->first);it=textures.erase(it);continue;}
      Error missing;if(!resources->Texture(texture->id,missing) && !resources->UploadTexture(texture->id,texture->pixels,1,e)) return false;
      ++it;
    }
    return true;
  }
  void Retire(uint64_t serial) {immediate->Retire(serial);compositor->Retire(serial);resources->Retire(serial);}
};
struct DrawContext final:rex::ui::UIDrawContext {
  Host& host;VkCommandBuffer command;TargetPass& pass;
  DrawContext(rex::ui::Presenter& presenter,Host& h,VkCommandBuffer cmd,TargetPass& p):UIDrawContext(presenter,p.extent.width,p.extent.height),host(h),command(cmd),pass(p) {}
};
struct Texture final:rex::ui::ImmediateTexture {
  std::shared_ptr<HostTexture> owned;
  Texture(std::shared_ptr<HostTexture> texture):ImmediateTexture(texture->pixels.width,texture->pixels.height),owned(std::move(texture)) {}
};
class Drawer final:public rex::ui::ImmediateDrawer {
public:
  explicit Drawer(std::shared_ptr<Host> host):host_(std::move(host)) {}
  std::unique_ptr<rex::ui::ImmediateTexture> CreateTexture(uint32_t width,uint32_t height,rex::ui::ImmediateTextureFilter filter,bool repeated,const uint8_t* data) override {
    if(!width || !height || width>8192 || height>8192 || !data) return {};
    auto texture=std::make_shared<HostTexture>();texture->linear=filter==rex::ui::ImmediateTextureFilter::kLinear;texture->repeated=repeated;
    auto& pixels=texture->pixels;pixels.width=width;pixels.height=height;pixels.format=guest::LinearFormat::kRGBA8Unorm;pixels.levels={{width,height,width*4,height,0}};pixels.data.assign(data,data+size_t(width)*height*4);
    std::lock_guard lock(host_->texture_mutex);texture->id=++host_->texture_serial;host_->textures[texture->id]=texture;return std::make_unique<Texture>(std::move(texture));
  }
  void BeginDrawBatch(const rex::ui::ImmediateDrawBatch& batch) override {
    batch_ready_=false;if(!ui_draw_context() || batch.vertex_count<=0 || batch.index_count<0 || !batch.vertices || (batch.index_count && !batch.indices)) return;
    static_assert(sizeof(UIVertex)==sizeof(rex::ui::ImmediateVertex));auto& context=static_cast<DrawContext&>(*ui_draw_context());Error e;
    batch_ready_=host_->immediate->SetBatch(*host_->resources,{reinterpret_cast<const UIVertex*>(batch.vertices),size_t(batch.vertex_count)},{batch.indices,size_t(batch.index_count)},e);if(!batch_ready_) Report(e);
  }
  void Draw(const rex::ui::ImmediateDraw& draw) override {
    if(!batch_ready_ || draw.count<=0 || draw.index_offset<0) return;
    auto& context=static_cast<DrawContext&>(*ui_draw_context());UIDraw request;request.count=uint32_t(draw.count);request.first=uint32_t(draw.index_offset);request.base_vertex=draw.base_vertex;request.lines=draw.primitive_type==rex::ui::ImmediatePrimitiveType::kLines;
    uint32_t x,y,w,h;if(!ScissorToRenderTarget(draw,x,y,w,h)) return;request.scissor={{int32_t(x),int32_t(y)},{w,h}};
    if(draw.texture) {auto& texture=static_cast<Texture&>(*draw.texture);request.texture=texture.owned->id;request.linear=texture.owned->linear;request.repeated=texture.owned->repeated;}
    Error e;if(!host_->immediate->Draw(context.command,context.pass,*host_->resources,coordinate_space_width(),coordinate_space_height(),request,e)) Report(e);
  }
  void EndDrawBatch() override {batch_ready_=false;}
private:
  std::shared_ptr<Host> host_;bool batch_ready_=false;
};
struct Mailbox {std::shared_ptr<TextureResource> image;std::array<uint32_t,256> gamma{};bool gamma_enabled=false;uint64_t source_serial=0;};
class RefreshContext final:public rex::ui::Presenter::GuestOutputRefreshContext {
public:
  Mailbox output;
  explicit RefreshContext(bool& is8):GuestOutputRefreshContext(is8) {}
};
class Presenter final:public rex::ui::Presenter {
public:
  Presenter(std::shared_ptr<Host> host,HostGpuLossCallback loss):rex::ui::Presenter(std::move(loss)),host_(std::move(host)) {}
  ~Presenter() override {
    // The recording thread calls back into this presenter: stop it first.
    if(host_->game) host_->game->StopAsync();
    SetWindowSurfaceFromUIThread(nullptr,nullptr);DisconnectPaintingFromSurfaceFromUIThreadImpl();for(auto& mailbox:mailbox_) mailbox={};}
  bool Initialize() {return InitializeCommonSurfaceIndependent();}
  rex::ui::Surface::TypeFlags GetSupportedSurfaceTypes() const override {return kWindowSurfaceType;}
  bool CaptureGuestOutput(rex::ui::RawImage& image) override;
  bool Submit(guest::RenderPacket&& packet,std::string& diagnostic) {
    auto* swap=std::get_if<guest::SwapPacket>(&packet);auto gamma=swap?swap->gamma:nullptr;bool gamma_enabled=swap && swap->gamma_enabled;uint64_t source_serial=swap?swap->guest_swap:0;
    Error e;std::shared_ptr<TextureResource> image;
    GameFrame* game;
    game=host_->ready_game.load(std::memory_order_acquire);
    if(!game) {
      std::lock_guard lock(host_->gpu_mutex);
      if(!host_->initialization_error.message.empty()) {diagnostic=host_->initialization_error.operation+": "+host_->initialization_error.message;return false;}
      game=host_->game.get();
      if(!game) {diagnostic="Vulkan window/device has not been initialized";return false;}
    }
    // Frames record on GameFrame's thread while this worker replays the next.
    std::call_once(async_started_,[&] {game->StartAsync([this](std::shared_ptr<TextureResource> image,const guest::SwapPacket& swap) {
      if(!Publish(image,swap.gamma,swap.gamma_enabled,swap.guest_swap)) REXLOG_WARN("native Vulkan: presenter rejected a submitted frontbuffer");
    });});
    if(!game->Enqueue(std::move(packet),image,e)) {diagnostic=e.operation+": "+e.message;return false;}
    if(!image) return true;
    if(!Publish(image,gamma,gamma_enabled,source_serial)) {diagnostic="Vulkan presenter rejected submitted frontbuffer";return false;}
    return true;
  }
  bool Publish(const std::shared_ptr<TextureResource>& image,const std::shared_ptr<const std::array<uint32_t,256>>& gamma,bool gamma_enabled,uint64_t source_serial) {
    return RefreshGuestOutput(image->extent.width,image->extent.height,aspect::kGuestWidth,aspect::GuestHeight(WideAspect()),[&](GuestOutputRefreshContext& base) {
      auto& context=static_cast<RefreshContext&>(base);context.output.image=image;if(gamma) context.output.gamma=*gamma;context.output.gamma_enabled=gamma_enabled;context.output.source_serial=source_serial;context.SetIs8bpc(image->format==VK_FORMAT_R8G8B8A8_UNORM);return true;
    });
  }
protected:
  SurfacePaintConnectResult ConnectOrReconnectPaintingToSurfaceFromUIThread(rex::ui::Surface& surface,uint32_t width,uint32_t height,bool was_paintable,bool& implicit_vsync) override {
    implicit_vsync=host_->config.vsync;std::lock_guard lock(host_->gpu_mutex);Error e;
    const auto& window = static_cast<const WindowSurface&>(surface);
    const auto window_id = WindowId(window);
    if(!host_->context.device) {
      if(!host_->Initialize(window,e)) {host_->initialization_error=e;Report(e);return SurfacePaintConnectResult::kFailure;}
      host_->initialization_error={};host_->ready_game.store(host_->game.get(),std::memory_order_release);
    }
    else if (window_id_ && *window_id_ != window_id) {
      if(!frames_.Retire(host_->context,e)) {Report(e);return SurfacePaintConnectResult::kFailure;}swapchain_.Destroy();
      const auto replacement = CreateWindowSurface(host_->context, window, e);
      if (!replacement) {Report(e);return SurfacePaintConnectResult::kFailure;}
      VkBool32 supported=VK_FALSE;auto result=host_->context.f.vkGetPhysicalDeviceSurfaceSupportKHR(host_->context.physical,host_->context.present_family,replacement,&supported);
      if(result!=VK_SUCCESS || !supported) {host_->context.f.vkDestroySurfaceKHR(host_->context.instance,replacement,nullptr);e={"Reconnect surface",result==VK_SUCCESS?VK_ERROR_FEATURE_NOT_PRESENT:result,"Existing presentation queue cannot present on the new window"};Report(e);return SurfacePaintConnectResult::kFailure;}
      host_->context.f.vkDestroySurfaceKHR(host_->context.instance,host_->context.surface,nullptr);host_->context.surface=replacement;
    }
    window_id_ = window_id;
    if(was_paintable && swapchain_.handle && requested_extent_.width==width && requested_extent_.height==height) return SurfacePaintConnectResult::kSuccessUnchanged;
    if(!frames_.Retire(host_->context,e) || !swapchain_.Recreate(host_->context,{width,height},host_->config.vsync,e) || !frames_.Initialize(host_->context,swapchain_,e)) {Report(e);swapchain_.Destroy();return SurfacePaintConnectResult::kFailure;}
    generation_policy_.Reset();
#if SR_HAS_LSFG
    if(generation_) generation_->ResetAfterRetire();
    else if(host_->config.frame_generation.enabled) {
      generation_=std::make_unique<FrameGenerationSession>(host_->context,host_->config.frame_generation);
      if(!generation_->Initialize(e)) {REXLOG_WARN("native Vulkan: frame generation disabled: {}",e.message);generation_.reset();host_->config.frame_generation.enabled=false;}
    }
#endif
    requested_extent_={width,height};return SurfacePaintConnectResult::kSuccess;
  }
  void DisconnectPaintingFromSurfaceFromUIThreadImpl() override {
    std::lock_guard lock(host_->gpu_mutex);if(!host_->context.device) return;Error e;frames_.Retire(host_->context,e);
#if SR_HAS_LSFG
    generation_.reset();
#endif
    generation_policy_.Reset();pending_original_={};swapchain_.Destroy();requested_extent_={};
  }
  bool RefreshGuestOutputImpl(uint32_t index,uint32_t,uint32_t,std::function<bool(GuestOutputRefreshContext&)> callback,bool& is8) override {
    // The SDK hands the refresher an exclusive writable slot; consumers only read
    // acquired/ready slots, so gpu_mutex (held by painting) is not needed here.
    RefreshContext context(is8);if(!callback(context) || !context.output.image) return false;mailbox_[index]=std::move(context.output);return true;
  }
  PaintResult PaintAndPresentImpl(bool ui) override {
    const bool requested_vsync=rex::cvar::Query<bool>("vsync");
    if(requested_vsync!=host_->config.vsync) {
      host_->config.vsync=requested_vsync;requested_extent_={};
      return PaintResult::kNotPresentedConnectionOutdated;
    }
    // Wait before acquiring the mailbox, so a producer can replace stale output
    // while this existing presenter thread waits. No GPU lock is held here.
    const uint32_t consumed_fps=ParsePresentationTarget(rex::cvar::GetFlagByName("sr_native_fps_limit"));
    const auto graphics_request=SharedGraphicsOptions()->Snapshot();
    WaitForPresentSlot(consumed_fps);
    if(!consumed_fps && RepeatLimitHz() && last_present_time_.time_since_epoch().count())
      WaitForNewOutputOrRepeatSlot(std::chrono::nanoseconds(1000000000ull/RepeatLimitHz()));
    uint32_t index;GuestOutputProperties properties{};auto consumer=ConsumeGuestOutput(index,&properties,nullptr);Mailbox source;if(index!=UINT32_MAX) source=mailbox_[index];consumer.unlock();
    const bool pending=bool(pending_original_.image);
    if(pending) {source=pending_original_;properties.display_aspect_ratio_x=pending_aspect_x_;properties.display_aspect_ratio_y=pending_aspect_y_;}
    if(!swapchain_.handle) return PaintResult::kNotPresented;
    Error e;TargetPass pass;pass.owns_handles=false;pass.render_pass=swapchain_.render_pass;pass.extent=swapchain_.choice.extent;pass.color_count=1;pass.formats[0]=swapchain_.choice.format.format;
    const auto now=std::chrono::steady_clock::now();
    const auto source_time=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count());
    auto action=generation_policy_.PreviewSource(source.source_serial,source_time);
    const bool new_source=pending || action==GenerationAction::kWarmup || action==GenerationAction::kInterpolate;
    bool generate=false;
#if SR_HAS_LSFG
    FrameGenerationInput input{};input.source_serial=source.source_serial;input.image=source.image;input.gamma=source.gamma;input.gamma_enabled=source.gamma_enabled;
    input.extent=swapchain_.choice.extent;input.aspect_x=properties.display_aspect_ratio_x;input.aspect_y=properties.display_aspect_ratio_y;input.force_warmup=action==GenerationAction::kWarmup;
    if(generation_ && generation_->active() && source.image && new_source && !pending) {
      std::lock_guard lock(host_->gpu_mutex);
      if(generation_->NeedsReset(input.extent,source.image->format)) {
        if(!frames_.Retire(host_->context,e) || !frames_.Initialize(host_->context,swapchain_,e)) {Report(e);return PaintResult::kNotPresented;}
        generation_->ResetAfterRetire();input.force_warmup=true;
      }
      if(generation_->Prepare(input,e)) generate=true;
      else {REXLOG_WARN("native Vulkan: frame generation disabled: {}",e.message);frames_.Retire(host_->context,e);generation_.reset();host_->config.frame_generation.enabled=false;if(!frames_.Initialize(host_->context,swapchain_,e)) {Report(e);return PaintResult::kNotPresented;}}
    }
#endif
    std::shared_ptr<CompositionDraw> composition;
    std::shared_ptr<TextureResource> displayed=source.image;
    bool generated=false;
    FrameWork work;
    work.queue_mutex=&host_->gpu_mutex;  // DrawGame locks it only around recording, submit, present and retire
    work.presentation=[&](uint64_t begin,uint64_t end,VkResult result) {
      const bool accepted=result==VK_SUCCESS || result==VK_SUBOPTIMAL_KHR;
      const char* kind=generated?"generated":(source.source_serial!=last_presented_source_?"real":"repeat");
      timing_.Record("vulkan",source.source_serial,kind,begin,end,result,accepted);
      if(accepted) last_present_time_=std::chrono::steady_clock::now();
      if(accepted && !generated) {
        last_presented_source_=source.source_serial;
        PublishGraphicsReport(graphics_request,source.image,consumed_fps);
      }
    };
    work.prepare=[&](VkCommandBuffer command,uint64_t serial,Error& error) {
      if(!host_->Prepare(command,serial,error)) return false;
#if SR_HAS_LSFG
      if(generate) {
        FrameGenerationOutput output;
        if(!generation_->Record(command,serial,input,*source.image->state,output,error))return false;
        generated=bool(output.generated);displayed=generated?output.generated:output.original;
      }
#endif
      composition.reset();
      if(displayed) {composition=host_->compositor->Prepare(command,pass,displayed,*host_->resources,*displayed->state,source.gamma,generated?false:source.gamma_enabled,generated?pass.extent.width:properties.display_aspect_ratio_x,generated?pass.extent.height:properties.display_aspect_ratio_y,error);if(!composition) return false;}
      return true;
    };
    work.paint=[&](VkCommandBuffer command,uint32_t) {if(composition) host_->compositor->Record(command,*composition);if(ui) {DrawContext context(*this,*host_,command,pass);ExecuteUIDrawersFromUIThread(context);}};
    work.retire=[this,host=host_](uint64_t serial) {host->Retire(serial);
#if SR_HAS_LSFG
      if(generation_)generation_->Retire(serial);
#endif
    };
    auto presented_before=frames_.presented;
    auto outcome=frames_.DrawGame(host_->context,swapchain_,work,e);
    if(outcome!=FrameOutcome::kFailed && frames_.presented>presented_before) {
      // Also seed history after a reconnect while an original was pending.
      // Committing an already known serial is idempotent.
      if(new_source)generation_policy_.OnSource(source.source_serial,source_time);
      generation_policy_.OnPresented(generated?FramePresentationKind::kGenerated:(new_source?FramePresentationKind::kReal:FramePresentationKind::kRepeat));
      if(generated) {
        pending_original_=source;pending_aspect_x_=properties.display_aspect_ratio_x;pending_aspect_y_=properties.display_aspect_ratio_y;
      } else if(pending)pending_original_={};
      if(generated && outcome==FrameOutcome::kPresented) {
        // Pacing never holds gpu_mutex: the guest worker can submit the next real frame.
        std::this_thread::sleep_until(std::chrono::steady_clock::now()+std::chrono::nanoseconds(generation_policy_.HalfIntervalNs()));
        generate=false;generated=false;displayed=source.image;
        presented_before=frames_.presented;
        outcome=frames_.DrawGame(host_->context,swapchain_,work,e);
        if(outcome!=FrameOutcome::kFailed && frames_.presented>presented_before) {generation_policy_.OnPresented(FramePresentationKind::kReal);pending_original_={};}
      }
      ReportPresentationStats();
      if(outcome==FrameOutcome::kPresented)return PaintResult::kPresented;
    }
    if(outcome==FrameOutcome::kRecreate) return PaintResult::kNotPresentedConnectionOutdated;
    if(outcome==FrameOutcome::kSuspended) return PaintResult::kNotPresented;
    Report(e);return e.result==VK_ERROR_DEVICE_LOST?PaintResult::kGpuLostResponsible:PaintResult::kNotPresented;
  }
private:
  // The presenter's own pace: one present per 1/limit s (steady clock). With VSync on (FIFO), a limit that divides the
  // screen's refresh rate keeps every picture on screen for the same number of refreshes: 30 = 3 and 45 = 2 on the
  // Deck's 90 Hz screen. Linux: the screen's rate (SDL's current mode, read every 2 s on this UI thread) goes to the
  // log with the refreshes per picture, and a limit that does not divide it (60 on 90 Hz) is named there. The rate
  // X11 reports under gamescope is the CVT mode Xwayland made for the screen (89.887 for 90 Hz), not the exact rate,
  // so the pace itself stays on the limit's whole number.
  void WaitForPresentSlot(uint32_t fps) {
#if !defined(_WIN32)
    const auto now=std::chrono::steady_clock::now();
    if(fps && now>=next_refresh_query_) {
      next_refresh_query_=now+std::chrono::seconds(2);
      uint32_t numerator=0,denominator=0;
      if(linux_settings::QueryDisplayRefresh(numerator,denominator)) {
        const uint32_t hz=(numerator+denominator/2)/denominator;
        if(hz!=logged_hz_ || fps!=logged_fps_ || host_->config.vsync!=logged_vsync_) {
          logged_hz_=hz;logged_fps_=fps;logged_vsync_=host_->config.vsync;
          const double refresh=double(numerator)/double(denominator);
          if(hz%fps==0)
            REXLOG_INFO("native Vulkan: screen {} Hz (mode {:.3f} Hz), limit {}, VSync {}: {} refresh(es) per picture",
                        hz,refresh,fps,host_->config.vsync?"on":"off",hz/fps);
          else
            REXLOG_INFO("native Vulkan: screen {} Hz (mode {:.3f} Hz), limit {}, VSync {}: not a whole number of refreshes "
                        "per picture, pictures stay on screen for {} or {} refreshes",hz,refresh,fps,
                        host_->config.vsync?"on":"off",hz/fps,hz/fps+1);
        }
      }
    }
#endif
    timing_.Wait(fps);
#if !defined(_WIN32)
    // A picture that comes a little after its slot: wait for it up to one refresh instead of showing the last
    // picture again for a whole slot. With FIFO it then reaches the screen one refresh late (the last picture stays
    // 4 refreshes instead of 6 at the 30 limit, and no picture is skipped when the next one comes on time); the slots
    // themselves stay where they were. Nothing is drawn differently: only when the waiting picture is handed to the
    // screen. SR_PRESENT_LATE_GRACE_US: how long (default one refresh of the screen less 1 ms, at most half a slot;
    // 0 = no wait, as before).
    if(fps && host_->config.vsync) {
      static const int64_t configured=[] {
        const char* v=std::getenv("SR_PRESENT_LATE_GRACE_US");
        return v && *v?int64_t(std::strtoll(v,nullptr,10)):int64_t(-1);
      }();
      int64_t grace_us=configured;
      if(grace_us<0) grace_us=int64_t(1000000/std::max<uint32_t>(logged_hz_?logged_hz_:90,24))-1000;
      grace_us=std::min<int64_t>(grace_us,int64_t(500000/fps));
      if(grace_us>0) WaitForLatePicture(std::chrono::microseconds(grace_us));
    }
#endif
  }
#if !defined(_WIN32)
  std::chrono::steady_clock::time_point next_refresh_query_{};
  uint32_t logged_hz_=0,logged_fps_=0;bool logged_vsync_=false;
  // Returns as soon as a picture newer than the last presented one is in the mailbox (or an original is pending),
  // at the latest after `grace`.
  void WaitForLatePicture(std::chrono::microseconds grace) {
    const auto until=std::chrono::steady_clock::now()+grace;
    for(;;) {
      if(pending_original_.image) return;
      {
        uint32_t index;auto consumer=ConsumeGuestOutput(index,nullptr,nullptr);
        if(index!=UINT32_MAX && mailbox_[index].source_serial!=last_presented_source_) return;
      }
      const auto now=std::chrono::steady_clock::now();
      if(now>=until) return;
      std::this_thread::sleep_for(std::min<std::chrono::steady_clock::duration>(until-now,std::chrono::microseconds(250)));
    }
  }
#endif
  // Returns when a picture newer than the last presented one is in the mailbox, an
  // original is pending (frame generation), or `period` has passed since the last present.
  void WaitForNewOutputOrRepeatSlot(std::chrono::nanoseconds period) {
    const auto until=last_present_time_+period;
    while(std::chrono::steady_clock::now()<until) {
      if(pending_original_.image) return;
      uint32_t index;
      {
        auto consumer=ConsumeGuestOutput(index,nullptr,nullptr);
        if(index!=UINT32_MAX && mailbox_[index].source_serial!=last_presented_source_) return;
      }
      std::this_thread::sleep_for(std::min<std::chrono::nanoseconds>(until-std::chrono::steady_clock::now(),std::chrono::microseconds(500)));
    }
  }
  void PublishGraphicsReport(const GraphicsOptionsSnapshot& request,const std::shared_ptr<TextureResource>& image,uint32_t consumed_fps) {
    if(!image || !host_->graphics_epoch) return;
    GraphicsBackendReport report;report.request_revision=request.request_revision;report.frame=++graphics_report_frame_;
    for(auto& feature:report.features) feature={false,false,"This option has no Vulkan replay consumer"};
    for(size_t row=0;row<4;++row) report.features[row].reason="DXR lighting integration is available only in the Direct3D 12 renderer";
    report.features[4].reason="The DLSS adapter requires Direct3D 12";
    report.features[5]={true,true,"Changing graphics API requires restart"};report.applied[5]=1;
    constexpr uint32_t widths[]{960,1280,1600,1920,2560,3840},heights[]{540,720,900,1080,1440,2160};
    for(int i=0;i<6;++i) if(image->extent.width==widths[i] && image->extent.height==aspect::OutputHeight(widths[i],heights[i],WideAspect())) {
      report.features[6]={true,true,"Output image size; guest replay resolution is preserved"};report.applied[6]=i;break;
    }
    constexpr uint32_t fps[]{0,30,60,120};
    for(int i=0;i<4;++i) if(consumed_fps==fps[i]) {
      report.features[7]={true,true,"Presentation pacing; the guest retains its own simulation timing"};report.applied[7]=i;break;
    }
    report.features[8].reason="Vulkan applies FXAA from the start option (sr_native_fxaa); the menu cannot change it live";
    report.features[9].reason="Vulkan preserves captured guest MSAA; a live override is unavailable";
    report.features[10].reason="Vulkan preserves captured guest target dimensions; internal scaling is unavailable";
    if(!report.features[6].implemented || report.applied[6]!=request.requested[6])
      report.failure="Requested output resolution has not reached a presented Vulkan image";
    SharedGraphicsOptions()->PublishBackend(host_->graphics_epoch,report);
  }
  void ReportPresentationStats() {
    const auto now=std::chrono::steady_clock::now();
    if(!stats_started_) {stats_started_=true;stats_time_=now;stats_real_=generation_policy_.real();stats_generated_=generation_policy_.generated();stats_repeat_=generation_policy_.repeated();return;}
    const double seconds=std::chrono::duration<double>(now-stats_time_).count();if(seconds<2)return;
    const auto real=generation_policy_.real()-stats_real_,generated=generation_policy_.generated()-stats_generated_,repeat=generation_policy_.repeated()-stats_repeat_;
    double gpu_ms=0;
#if SR_HAS_LSFG
    if(generation_) {const auto stats=generation_->GpuStats();if(stats.samples)gpu_ms=double(stats.total_ns)/double(stats.samples)/1000000.0;}
#endif
    REXLOG_INFO("native Vulkan presentation: real_fps={:.2f} generated_fps={:.2f} repeat_fps={:.2f} presented_fps={:.2f} fg_gpu_ms={:.3f}",real/seconds,generated/seconds,repeat/seconds,(real+generated+repeat)/seconds,gpu_ms);
    stats_time_=now;stats_real_=generation_policy_.real();stats_generated_=generation_policy_.generated();stats_repeat_=generation_policy_.repeated();
  }
  std::shared_ptr<Host> host_;std::array<Mailbox,kGuestOutputMailboxSize> mailbox_;std::once_flag async_started_;
  FrameGenerationPolicy generation_policy_;
  PresentationTiming timing_;uint64_t last_presented_source_=0,graphics_report_frame_=0;
  std::chrono::steady_clock::time_point last_present_time_{};
  Mailbox pending_original_;uint32_t pending_aspect_x_=1280,pending_aspect_y_=720;
#if SR_HAS_LSFG
  std::unique_ptr<FrameGenerationSession> generation_;
#endif
  bool stats_started_=false;std::chrono::steady_clock::time_point stats_time_{};uint64_t stats_real_=0,stats_generated_=0,stats_repeat_=0;
  Swapchain swapchain_;FrameLoop frames_;VkExtent2D requested_extent_{};std::optional<WindowIdentity> window_id_;
};
bool Presenter::CaptureGuestOutput(rex::ui::RawImage& output) {
  uint32_t index;GuestOutputProperties properties;auto consumer=ConsumeGuestOutput(index,&properties,nullptr);
  if(index==UINT32_MAX) return false;auto source=mailbox_[index];consumer.unlock();
  std::lock_guard lock(host_->gpu_mutex);auto& c=host_->context;if(!source.image || !c.device) return false;
  Error e;VkCommandPool pool=VK_NULL_HANDLE;VkFence fence=VK_NULL_HANDLE;bool submitted=false;
  struct Cleanup {Context& c;VkCommandPool& pool;VkFence& fence;bool& submitted;~Cleanup(){if(submitted) c.f.vkDeviceWaitIdle(c.device);if(fence)c.f.vkDestroyFence(c.device,fence,nullptr);if(pool)c.f.vkDestroyCommandPool(c.device,pool,nullptr);}} cleanup{c,pool,fence,submitted};
  VkCommandPoolCreateInfo pi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};pi.queueFamilyIndex=c.graphics_family;
  VkCommandBuffer command;VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ai.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ai.commandBufferCount=1;
  if(!Check(c.f.vkCreateCommandPool(c.device,&pi,nullptr,&pool),"Capture command pool",e)) {Report(e);return false;}ai.commandPool=pool;
  VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};if(!Check(c.f.vkAllocateCommandBuffers(c.device,&ai,&command),"Capture command",e) || !Check(c.f.vkCreateFence(c.device,&fi,nullptr,&fence),"Capture fence",e)) {Report(e);return false;}
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};bi.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;if(!Check(c.f.vkBeginCommandBuffer(command,&bi),"Begin capture",e)) {Report(e);return false;}
  ImageState state(c.f);ResourceStore resources(c);TargetStore targets(c,state);FrontbufferCompositor compositor(c);
  if(!resources.BeginSubmission(command,1,e) || !resources.CreateDummies(e) || !targets.BeginSubmission(command,1,e) || !compositor.Initialize(e)) {Report(e);return false;}
  guest::DrawPacket draw;draw.colors[0]={1,false,{source.image->extent.width,source.image->extent.height,0,0,0,1}};
  auto pass=targets.PreparePass(PlanAttachments(draw,e),e);if(!pass) {Report(e);return false;}
  auto composition=compositor.Prepare(command,*pass,source.image,resources,host_->game->Renderer().Images(),source.gamma,source.gamma_enabled,source.image->extent.width,source.image->extent.height,e);if(!composition) {Report(e);return false;}
  VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};begin.renderPass=pass->render_pass;begin.framebuffer=pass->framebuffer;begin.renderArea={{0,0},pass->extent};c.f.vkCmdBeginRenderPass(command,&begin,VK_SUBPASS_CONTENTS_INLINE);compositor.Record(command,*composition);c.f.vkCmdEndRenderPass(command);
  auto image=targets.Get(targets.Acquire(draw.colors[0],e),e);auto buffer=resources.ReadbackBuffer(uint64_t(pass->extent.width)*pass->extent.height*4,e);
  if(!image || !buffer || !state.Transition(command,image->image,{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1},ImageUsage::TransferSource(),e)) {Report(e);return false;}
  VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={pass->extent.width,pass->extent.height,1};c.f.vkCmdCopyImageToBuffer(command,image->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,buffer->handle,1,&copy);
  if(!Check(c.f.vkEndCommandBuffer(command),"End capture",e)) {Report(e);return false;}
  VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};submit.commandBufferCount=1;submit.pCommandBuffers=&command;if(!Check(c.f.vkQueueSubmit(c.graphics_queue,1,&submit,fence),"Submit capture",e)) {Report(e);return false;}submitted=true;
  if(!Check(c.f.vkWaitForFences(c.device,1,&fence,VK_TRUE,UINT64_MAX),"Capture completion",e) || !resources.Readback(buffer,output.data,e)) {Report(e);return false;}
  output.width=pass->extent.width;output.height=pass->extent.height;output.stride=size_t(output.width)*4;compositor.Retire(1);resources.Retire(1);targets.Retire(1);return true;
}
class Provider final:public rex::ui::GraphicsProvider {
public:
  explicit Provider(NativeProviderConfig config):host_(std::make_shared<Host>(std::move(config))) {}
  std::unique_ptr<rex::ui::Presenter> CreatePresenter(rex::ui::Presenter::HostGpuLossCallback loss) override {
    auto presenter=std::make_unique<Presenter>(host_,std::move(loss));if(!presenter->Initialize()) return {};
    auto* pointer=presenter.get();
    if(!host_->config.install_packet_sink([pointer](guest::RenderPacket&& packet,std::string& error){return pointer->Submit(std::move(packet),error);},[host=host_]{if(host->game) host->game->Cancel();})) {REXLOG_ERROR("native Vulkan: renderer worker already started or packet sink unavailable");return {};}
    return presenter;
  }
  std::unique_ptr<rex::ui::ImmediateDrawer> CreateImmediateDrawer() override {return std::make_unique<Drawer>(host_);}
private:
  std::shared_ptr<Host> host_;
};
}
std::unique_ptr<rex::ui::GraphicsProvider> CreateNativeVulkanProvider(NativeProviderConfig config) {
  if (!config.install_packet_sink) {
    REXLOG_ERROR("native Vulkan: missing renderer packet sink installer");
    return {};
  }
  for(auto& path:{config.shaders.python,config.shaders.script,config.shaders.emitter,config.shaders.common,config.shaders.dxc}) if(!std::filesystem::is_regular_file(path)) {REXLOG_ERROR("native Vulkan: required shader tool missing: {}",path.string());return {};}
  return std::make_unique<Provider>(std::move(config));
}
}
