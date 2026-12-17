#pragma once
#include "game_pipeline.h"
namespace superman_returns::graphics::vulkan {
// sr_native_fxaa for the Vulkan renderer, as the D3D12 renderer does it: right after the game's scene filter draw
// (its final 3D image, before the HUD), the pass's first colour target is copied and drawn again through FXAA.
// Process-wide on/off for an existing FxaaPass (default on), so the setting can change while the game runs.
void SetFxaaActive(bool active);
bool FxaaActive();
class FxaaPass {
public:
  explicit FxaaPass(Context& c):c_(c),descriptors_(c),pipelines_(c) {}
  bool Initialize(Error&);
  // `pass` must not be open. Records its own render pass on it and leaves it closed.
  bool Apply(VkCommandBuffer,const TargetPass& pass,ResourceStore&,ImageState&,Error&);
  void Retire(uint64_t serial) {descriptors_.Retire(serial);pipelines_.Retire(serial);}
private:
  Context& c_;DescriptorStore descriptors_;GamePipelineStore pipelines_;shaders::CompiledShader vertex_,pixel_;
  uint64_t draw_serial_=0;bool logged_=false;
};
}
