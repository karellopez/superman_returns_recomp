#include "upscale.h"
#include "composition_vs.h"
#include "upscale_resample_ps.h"
#include "upscale_easu_ps.h"
#include "upscale_rcas_ps.h"
#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstring>
#include <string>
namespace superman_returns::graphics::vulkan {
namespace {
std::atomic<uint32_t> render_percent{100},upscaler{0},fsr_sharpness{80};
constexpr guest::ResourceId kScaledCopy=UINT64_MAX-10;
constexpr guest::ResourceId kSharpenCopy=UINT64_MAX-11;
uint32_t Word(float f) {return std::bit_cast<uint32_t>(f);}
void Shader(shaders::CompiledShader& s,const uint32_t* begin,const uint32_t* end) {
  s.stage=shaders::ShaderStage::kPixel;s.words.assign(begin,end);s.inputs={{0,"float2"}};
  s.requirements.sampled_images=32;s.requirements.samplers=32;s.requirements.storage_buffers=1;s.requirements.descriptor_sets=3;
  s.requirements.fragment_input_components=2;
}
}
void SetRenderScalePercent(uint32_t percent) {render_percent.store(std::clamp(percent,50u,200u),std::memory_order_relaxed);}
uint32_t RenderScalePercent() {return render_percent.load(std::memory_order_relaxed);}
void SetUpscaler(Upscaler mode) {upscaler.store(uint32_t(mode),std::memory_order_relaxed);}
Upscaler CurrentUpscaler() {return Upscaler(upscaler.load(std::memory_order_relaxed));}
void SetFsrSharpness(uint32_t percent) {fsr_sharpness.store(std::min(percent,100u),std::memory_order_relaxed);}
uint32_t FsrSharpness() {return fsr_sharpness.load(std::memory_order_relaxed);}
bool UpscalePass::Initialize(Error& e) {
  // The full-screen triangle of the frontbuffer composition (uv 0..1 over the target), as the FXAA pass.
  vertex_.words.assign(std::begin(composition_vs),std::end(composition_vs));vertex_.outputs={{0,"float2"}};vertex_.requirements.vertex_output_components=2;
  Shader(resample_,std::begin(upscale_resample_ps),std::end(upscale_resample_ps));
  Shader(easu_,std::begin(upscale_easu_ps),std::end(upscale_easu_ps));
  Shader(rcas_,std::begin(upscale_rcas_ps),std::end(upscale_rcas_ps));
  return descriptors_.Initialize(e) && pipelines_.Initialize(descriptors_.Layouts(),{},e);
}
bool UpscalePass::Copy(VkCommandBuffer command,const TargetResource& target,guest::ResourceId id,ResourceStore& resources,ImageState& state,Error& e) {
  const auto& g=target.description.geometry;const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
  auto copy=resources.ResolveTexture(id,target.format,{g.width,g.height,1},1,1,false,state,e);if(!copy) return false;
  if(!state.Transition(command,target.image,range,ImageUsage::TransferSource(),e) ||
     !state.Transition(command,copy->handle,range,ImageUsage::TransferDestination(),e)) return false;
  VkImageCopy region{};region.srcSubresource=region.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};region.extent={g.width,g.height,1};
  c_.f.vkCmdCopyImage(command,target.image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,copy->handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&region);
  return state.Transition(command,copy->handle,range,ImageUsage::Sampled(),e) &&
         state.Transition(command,target.image,range,ImageUsage::ColorAttachment(),e);
}
bool UpscalePass::Draw(VkCommandBuffer command,const TargetPass& pass,guest::ResourceId texture,VkExtent2D source,const shaders::CompiledShader& pixel,
                       const uint32_t* words,size_t count,ResourceStore& resources,Error& e) {
  guest::DrawPacket draw;draw.command_serial=++draw_serial_;draw.registers[0x104]=15;draw.registers[0x201]=1|(1<<16);
  TransientSlice constants;if(!resources.MapTransient(sizeof(guest::ConstantSnapshot),constants,e)) return false;
  DrawBindings bindings;if(!BuildBindings(draw,constants.data,bindings,e)) return false;
  bindings.textures[0][0]=texture;bindings.texture_indices[0]=0;
  uint32_t shared[25]{};
  shared[0]=Word(float(source.width));shared[1]=Word(float(source.height));
  shared[2]=Word(float(pass.extent.width));shared[3]=Word(float(pass.extent.height));
  std::copy(words,words+std::min<size_t>(count,21),shared+4);
  std::memcpy(constants.data+kSharedConstantsOffset+256,shared,sizeof(shared));
  // Linear, clamp to edge (the FXAA pass's sampler).
  draw.texture_fetch[0][0]=(2u<<10)|(2u<<13)|(2u<<16);draw.texture_fetch[0][3]=(1u<<19)|(1u<<21)|(1u<<23);
  DescriptorDraw descriptors;
  if(!descriptors_.Prepare(bindings,draw.texture_fetch,resources,resources.CurrentSerial(),constants,descriptors,e)) return false;
  auto pipeline=pipelines_.Acquire(draw,pass,vertex_,&pixel,resources.CurrentSerial(),e);if(!pipeline) return false;
  VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};begin.renderPass=pass.render_pass;begin.framebuffer=pass.framebuffer;begin.renderArea={{0,0},pass.extent};
  c_.f.vkCmdBeginRenderPass(command,&begin,VK_SUBPASS_CONTENTS_INLINE);
  c_.f.vkCmdBindPipeline(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline->handle);
  c_.f.vkCmdBindDescriptorSets(command,VK_PIPELINE_BIND_POINT_GRAPHICS,pipelines_.Layout(),0,4,descriptors.sets.data(),uint32_t(descriptors.dynamic_offsets.size()),descriptors.dynamic_offsets.data());
  VkViewport viewport{0,0,float(pass.extent.width),float(pass.extent.height),0,1};VkRect2D scissor{{0,0},pass.extent};float blend[4]{};
  c_.f.vkCmdSetViewport(command,0,1,&viewport);c_.f.vkCmdSetScissor(command,0,1,&scissor);c_.f.vkCmdSetBlendConstants(command,blend);
  c_.f.vkCmdSetStencilReference(command,VK_STENCIL_FACE_FRONT_AND_BACK,0);
  c_.f.vkCmdDraw(command,3,1,0,0);
  c_.f.vkCmdEndRenderPass(command);
  e={};return true;
}
bool UpscalePass::Apply(VkCommandBuffer command,const TargetResource& source,const TargetPass& pass,ResourceStore& resources,ImageState& state,Error& e) {
  if(!command || !pass.render_pass || !pass.framebuffer || !resources.CurrentSerial() || !pass.color_count || pass.targets.empty() || !pass.targets[0]) {
    e={"Render scale",VK_ERROR_INITIALIZATION_FAILED,"Invalid pass or submission"};return false;
  }
  const auto& g=source.description.geometry;const VkExtent2D in{g.width,g.height},out=pass.extent;
  if(!Copy(command,source,kScaledCopy,resources,state,e)) return false;
  const auto mode=CurrentUpscaler();const bool upscale=in.width<out.width;
  const bool fsr=upscale && mode==Upscaler::kFsr1;
  if(fsr) {
    // FsrEasuCon (ffx_fsr1.h) for a source of exactly the input size, computed here once per frame.
    const float iw=float(in.width),ih=float(in.height),ow=float(out.width),oh=float(out.height);
    const uint32_t con[16]{Word(iw/ow),Word(ih/oh),Word(0.5f*iw/ow-0.5f),Word(0.5f*ih/oh-0.5f),
                           Word(1/iw),Word(1/ih),Word(1/iw),Word(-1/ih),
                           Word(-1/iw),Word(2/ih),Word(1/iw),Word(2/ih),
                           Word(0/iw),Word(4/ih),0,0};
    // Words from Shared[68]: [0] taps (unused here), [4..19] = Shared[72..87] the EASU constants, [20] = Shared[88].
    uint32_t all[21]{};std::copy(std::begin(con),std::end(con),all+4);
    if(!Draw(command,pass,kScaledCopy,in,easu_,all,21,resources,e)) return false;
    if(const uint32_t sharpness=FsrSharpness()) {
      // FsrRcasCon: sharpness in stops below AMD's maximum (100 % = 0 stops, 1 % = about 2 stops).
      const float stops=2.0f*float(100-sharpness)/100.0f;
      uint32_t rcas[21]{};rcas[20]=Word(std::exp2(-stops));
      if(!Copy(command,*pass.targets[0],kSharpenCopy,resources,state,e) || !Draw(command,pass,kSharpenCopy,out,rcas_,rcas,21,resources,e)) return false;
    }
  } else {
    // Bilinear upscale (1 tap), or the supersampling downscale: enough taps per axis to cover each output pixel's
    // footprint (2 x the size ratio, at least 2).
    const float ratio=std::max(float(in.width)/float(out.width),float(in.height)/float(out.height));
    uint32_t all[21]{};all[0]=upscale?1u:std::clamp(uint32_t(std::ceil(2.0f*ratio-0.01f)),2u,8u);
    if(!Draw(command,pass,kScaledCopy,in,resample_,all,21,resources,e)) return false;
  }
  const uint32_t percent=source.description.render_percent;
  if(!logged_ || logged_percent_!=percent || logged_mode_!=mode) {
    logged_=true;logged_percent_=percent;logged_mode_=mode;
    c_.Log("render scale: "+std::to_string(percent)+" % ("+std::to_string(in.width)+"x"+std::to_string(in.height)+" -> "+
           std::to_string(out.width)+"x"+std::to_string(out.height)+"), "+
           (fsr?"AMD FSR 1 (EASU"+std::string(FsrSharpness()?" + RCAS sharpness "+std::to_string(FsrSharpness())+" %":"")+")":
            upscale?std::string("bilinear upscale"):std::string("supersampling downscale")));
  }
  e={};return true;
}
}
