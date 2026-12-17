#pragma once
#include "game_pipeline.h"
namespace superman_returns::graphics::vulkan {
// Render scale on the Vulkan renderer. The 3D scene, its depth, the game's copies of them, its post effects and the
// scene filter (the game's final 3D picture) are drawn at `percent` percent of the guest size (50 to 200); right after
// the scene filter (and FXAA) that picture is brought to the output size, and the HUD, menus and videos are drawn
// over it at the output size, so they stay sharp. Below 100 % the upscaler is AMD FidelityFX FSR 1 (EASU + RCAS) or
// bilinear; above 100 % (supersampling) a box filter over each output pixel's footprint. 100 % changes nothing.
// Process-wide values, read by the renderer once per frame (the settings screen can change them while the game runs).
enum class Upscaler : uint32_t {kFsr1=0,kBilinear=1};
void SetRenderScalePercent(uint32_t percent);  // clamped to 50..200; 100 = off
uint32_t RenderScalePercent();
void SetUpscaler(Upscaler);
Upscaler CurrentUpscaler();
// RCAS sharpness of FSR 1: 0..100 % (100 = AMD's maximum, 0 = no sharpening pass).
void SetFsrSharpness(uint32_t percent);
uint32_t FsrSharpness();
class UpscalePass {
public:
  explicit UpscalePass(Context& c):c_(c),descriptors_(c),pipelines_(c) {}
  bool Initialize(Error&);
  // Draws `source` (the scene filter's output at the render scale; a colour target, not in an open pass) over the
  // whole of `pass` (the output-size colour target, not open). Records its own render passes and leaves them closed.
  bool Apply(VkCommandBuffer,const TargetResource& source,const TargetPass& pass,ResourceStore&,ImageState&,Error&);
  void Retire(uint64_t serial) {descriptors_.Retire(serial);pipelines_.Retire(serial);}
private:
  bool Copy(VkCommandBuffer,const TargetResource&,guest::ResourceId,ResourceStore&,ImageState&,Error&);
  bool Draw(VkCommandBuffer,const TargetPass&,guest::ResourceId texture,VkExtent2D source,const shaders::CompiledShader&,
            const uint32_t* words,size_t count,ResourceStore&,Error&);
  Context& c_;DescriptorStore descriptors_;GamePipelineStore pipelines_;
  shaders::CompiledShader vertex_,resample_,easu_,rcas_;
  uint64_t draw_serial_=0;uint32_t logged_percent_=0;Upscaler logged_mode_=Upscaler::kBilinear;bool logged_=false;
};
}
