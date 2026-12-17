#include "fxaa.h"
#include "composition_vs.h"
#include "fxaa_ps.h"
#include <atomic>
#include <cstring>
#include <string>
namespace superman_returns::graphics::vulkan {
namespace {
std::atomic<bool> fxaa_active{true};
constexpr guest::ResourceId kSourceCopy=UINT64_MAX-9;
}
bool FxaaPass::Initialize(Error& e) {
  // The full-screen triangle of the frontbuffer composition (uv 0..1 over the target).
  vertex_.words.assign(std::begin(composition_vs),std::end(composition_vs));vertex_.outputs={{0,"float2"}};
  pixel_.stage=shaders::ShaderStage::kPixel;pixel_.words.assign(std::begin(fxaa_ps),std::end(fxaa_ps));pixel_.inputs={{0,"float2"}};
  pixel_.requirements.sampled_images=32;pixel_.requirements.samplers=32;pixel_.requirements.storage_buffers=1;pixel_.requirements.descriptor_sets=3;pixel_.requirements.fragment_input_components=2;vertex_.requirements.vertex_output_components=2;
  return descriptors_.Initialize(e) && pipelines_.Initialize(descriptors_.Layouts(),{},e);
}
bool FxaaPass::Apply(VkCommandBuffer command,const TargetPass& pass,ResourceStore& resources,ImageState& state,Error& e) {
  if(!command || !pass.render_pass || !pass.framebuffer || !resources.CurrentSerial()) {e={"FXAA",VK_ERROR_INITIALIZATION_FAILED,"Invalid pass or submission"};return false;}
  // Only a plain colour target the size of the pass (the scene filter's output); anything else is left as drawn.
  if(!pass.color_count || pass.targets.empty() || !pass.targets[0]) {e={};return true;}
  const auto& target=pass.targets[0];const auto& g=target->description.geometry;
  if(target->description.depth || target->aspects!=VK_IMAGE_ASPECT_COLOR_BIT || target->format!=pass.formats[0] ||
     g.width!=pass.extent.width || g.height!=pass.extent.height) {e={};return true;}
  // Source copy: the pass reads its own target.
  const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
  auto source=resources.ResolveTexture(kSourceCopy,target->format,{g.width,g.height,1},1,1,false,state,e);if(!source) return false;
  if(!state.Transition(command,target->image,range,ImageUsage::TransferSource(),e) ||
     !state.Transition(command,source->handle,range,ImageUsage::TransferDestination(),e)) return false;
  VkImageCopy region{};region.srcSubresource=region.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};region.extent={g.width,g.height,1};
  c_.f.vkCmdCopyImage(command,target->image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,source->handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
  if(!state.Transition(command,source->handle,range,ImageUsage::Sampled(),e) ||
     !state.Transition(command,target->image,range,ImageUsage::ColorAttachment(),e)) return false;
  guest::DrawPacket draw;draw.command_serial=++draw_serial_;draw.registers[0x104]=15;draw.registers[0x201]=1|(1<<16);
  TransientSlice constants;if(!resources.MapTransient(sizeof(guest::ConstantSnapshot),constants,e)) return false;
  DrawBindings bindings;if(!BuildBindings(draw,constants.data,bindings,e)) return false;
  bindings.textures[0][0]=kSourceCopy;bindings.texture_indices[0]=0;
  const float rcp_frame[2]{1.0f/float(g.width),1.0f/float(g.height)};
  std::memcpy(constants.data+kSharedConstantsOffset+256,rcp_frame,sizeof(rcp_frame));
  // Linear, clamp to edge (the D3D12 pass's static sampler).
  draw.texture_fetch[0][0]=(2u<<10)|(2u<<13)|(2u<<16);draw.texture_fetch[0][3]=(1u<<19)|(1u<<21)|(1u<<23);
  DescriptorDraw descriptors;
  if(!descriptors_.Prepare(bindings,draw.texture_fetch,resources,resources.CurrentSerial(),constants,descriptors,e)) return false;
  auto pipeline=pipelines_.Acquire(draw,pass,vertex_,&pixel_,resources.CurrentSerial(),e);if(!pipeline) return false;
  VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};begin.renderPass=pass.render_pass;begin.framebuffer=pass.framebuffer;begin.renderArea={{0,0},pass.extent};
  c_.f.vkCmdBeginRenderPass(command,&begin,VK_SUBPASS_CONTENTS_INLINE);
  c_.f.vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline->handle);
  c_.f.vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelines_.Layout(),0,4,descriptors.sets.data(),uint32_t(descriptors.dynamic_offsets.size()),descriptors.dynamic_offsets.data());
  VkViewport viewport{0,0,float(pass.extent.width),float(pass.extent.height),0,1};VkRect2D scissor{{0,0},pass.extent};float blend[4]{};
  c_.f.vkCmdSetViewport(command,0,1,&viewport);c_.f.vkCmdSetScissor(command,0,1,&scissor);c_.f.vkCmdSetBlendConstants(command,blend);
  c_.f.vkCmdSetStencilReference(command,VK_STENCIL_FACE_FRONT_AND_BACK,0);
  c_.f.vkCmdDraw(command,3,1,0,0);
  c_.f.vkCmdEndRenderPass(command);
  if(!logged_) {logged_=true;c_.Log("FXAA: applied to the scene filter output ("+std::to_string(g.width)+"x"+std::to_string(g.height)+", format "+std::to_string(target->format)+")");}
  e={};return true;
}
void SetFxaaActive(bool active) {fxaa_active.store(active,std::memory_order_relaxed);}
bool FxaaActive() {return fxaa_active.load(std::memory_order_relaxed);}
}
