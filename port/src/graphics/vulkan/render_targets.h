#pragma once
#include "../guest/render_packet.h"
#include "../guest/edram_alias.h"
#include "resources.h"
#include "image_state.h"
namespace superman_returns::graphics::vulkan {
using guest::AliasSurface;using guest::AliasAction;using guest::AliasPlan;using guest::EdramOverlaps;using guest::PlanEdramAlias;
using TargetId=uint64_t;
struct PassPlan {
  std::array<guest::SurfaceDesc,4> colors{};guest::SurfaceDesc depth{};
  uint32_t color_count=0;VkExtent2D extent{};VkSampleCountFlagBits samples=VK_SAMPLE_COUNT_1_BIT;
  // Scene MSAA: the sample count TargetStore::PreparePass gives a depth-only pass (0 = decide from the targets).
  uint32_t depth_samples=0;
};
PassPlan PlanAttachments(const guest::DrawPacket&,Error&,VkExtent2D tiling={});
// Render scale: a surface at `percent` percent of its size (marked with SurfaceDesc::render_percent; 0 or 100 =
// unchanged), and a guest pixel coordinate at that scale (rounded to the nearest pixel, like the sizes).
guest::SurfaceDesc ScaledSurface(const guest::SurfaceDesc&,uint32_t percent);
int32_t ScaledCoordinate(int32_t,uint32_t percent);
bool ValidatePassPlan(const PassPlan&,Error&);
// Scene MSAA (sr_native_scene_msaa, Vulkan): the engine's 3D colour surface (1280 wide, 720 or 800 rows, the
// float formats; also at a render scale) is multisampled, and so is the depth drawn with it. Every other surface
// (the composite the HUD is drawn on, the shadow maps, the glow chain) keeps one sample.
bool IsMsaaSceneColor(const guest::SurfaceDesc&);
struct TargetResource {
  Context* context=nullptr;ImageState* state=nullptr;
  TargetId id=0;guest::SurfaceDesc description{};
  VkImage image=VK_NULL_HANDLE;VkDeviceMemory memory=VK_NULL_HANDLE;
  VkImageView attachment=VK_NULL_HANDLE,sampled=VK_NULL_HANDLE;
  VkFormat format=VK_FORMAT_UNDEFINED;VkImageAspectFlags aspects=0;
  VkSampleCountFlagBits samples=VK_SAMPLE_COUNT_1_BIT;
  uint64_t last_write=0;bool initialized=false;
  ~TargetResource();
};
struct TargetPass {
  bool owns_handles=true;
  Context* context=nullptr;VkRenderPass render_pass=VK_NULL_HANDLE;VkFramebuffer framebuffer=VK_NULL_HANDLE;
  VkExtent2D extent{};std::array<VkFormat,4> formats{};VkFormat depth_format=VK_FORMAT_UNDEFINED;
  uint32_t color_count=0;VkSampleCountFlagBits samples=VK_SAMPLE_COUNT_1_BIT;std::vector<std::shared_ptr<TargetResource>> targets;
  uint64_t held_serial=0;  // submission whose list already holds this pass (SubmissionResources::Hold)
  ~TargetPass();
};
class TargetStore {
public:
  TargetStore(Context& c,ImageState& state):c_(c),state_(state) {}
  ~TargetStore();
  bool BeginSubmission(VkCommandBuffer,uint64_t serial,Error&);
  TargetId Acquire(const guest::SurfaceDesc&,Error&,VkSampleCountFlagBits samples=VK_SAMPLE_COUNT_1_BIT);
  // Scene MSAA: 1 (off), 2 or 4 samples for the 3D scene's colour and depth. Set once before the first frame.
  void SetSceneMsaa(uint32_t samples) {msaa_=samples==4?VK_SAMPLE_COUNT_4_BIT:samples==2?VK_SAMPLE_COUNT_2_BIT:VK_SAMPLE_COUNT_1_BIT;}
  VkSampleCountFlagBits SceneMsaa() const {return msaa_;}
  // Diagnostics: alias copies into a multisampled target that had to clear it instead (none expected).
  uint64_t msaa_alias_clears=0;
  std::shared_ptr<TargetResource> Get(TargetId,Error&);
  std::shared_ptr<const TargetResource> Find(const guest::SurfaceDesc&) const;
  // The target of exactly this description (base, format, size, render scale), without the guest surface's latest one.
  std::shared_ptr<const TargetResource> FindKey(const guest::SurfaceDesc&) const;
  // When `open` is the pass this plan maps to, its attachments are already
  // initialized and in attachment layout: no transition is recorded.
  std::shared_ptr<TargetPass> PreparePass(const PassPlan&,Error&,const TargetPass* open=nullptr);
  // percent: the render scale of the cleared surfaces (0 or 100 = their guest size).
  bool Clear(const guest::ClearPacket&,Error&,uint32_t percent=0);
  void MarkWritten(const TargetPass&);
  void MarkWritten(TargetId id) {targets_.at(id)->last_write=++write_serial_;}
  std::vector<std::pair<TargetId,AliasPlan>> Aliases(const TargetPass&) const;
  void Retire(uint64_t serial) {completed_=std::max(completed_,serial);pending_.Retire(serial);}
  // Diagnostics: every live target, in creation order.
  std::vector<std::shared_ptr<TargetResource>> All() const {std::vector<std::shared_ptr<TargetResource>> out;for(auto& [id,t]:targets_) out.push_back(t);return out;}
private:
  bool Initialize(const std::shared_ptr<TargetResource>&,Error&);
  VkSampleCountFlagBits PassSamples(const PassPlan&) const;
  std::shared_ptr<const TargetResource> FindSamples(const guest::SurfaceDesc&,VkSampleCountFlagBits) const;
  VkSampleCountFlagBits msaa_=VK_SAMPLE_COUNT_1_BIT;
  VkFormat depth_format_=VK_FORMAT_UNDEFINED;  // guest D24S8 on this device (GuestDepthFormat)
  Context& c_;ImageState& state_;VkCommandBuffer command_=VK_NULL_HANDLE;uint64_t serial_=0,completed_=0,write_serial_=0,next_id_=0;
  using Key=std::array<uint32_t,5>;
  std::map<Key,TargetId> keys_;std::map<TargetId,std::shared_ptr<TargetResource>> targets_;
  std::map<guest::ResourceId,TargetId> guest_targets_;
  std::map<std::array<TargetId,5>,std::shared_ptr<TargetPass>> passes_;
  SubmissionResources pending_;
};
} // namespace superman_returns::graphics::vulkan
