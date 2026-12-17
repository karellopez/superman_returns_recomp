#pragma once
#include "render_targets.h"
namespace superman_returns::graphics::vulkan {
enum class ResolveOperation {kCopy,kMsaaResolve,kDepthConversion,kReinterpretation};
struct ResolvePlan {
  ResolveOperation operation=ResolveOperation::kCopy;
  TargetId source=0;guest::ResourceId destination=0;
  VkFormat destination_format=VK_FORMAT_UNDEFINED;
  VkExtent3D destination_size{},extent{};
  VkOffset3D source_offset{},destination_offset{};
  uint32_t dimension=1,destination_mips=1,destination_layers=1,destination_mip=0,destination_layer=0;
  bool clear_color=false,clear_depth=false,empty=false;
  // Stacked 2D destination (a 2D array read by tfetch3D) kept as a 3D image: destination_size.depth is the
  // layer count and destination_offset.z the slice written.
  bool volume=false;
  uint32_t physical_base=0;
};
// SR_VULKAN_STACKED_VOLUMES=0 keeps stacked destinations as 2D arrays (the earlier behaviour).
bool StackedVolumesEnabled();
// A fetch of a stacked 2D texture (a 2D array; fetch word 1 bit 10). The game reads its shadow cascades this way.
inline bool IsStacked2DFetch(std::span<const uint32_t,6> fetch) {
  return (fetch[0]&3u)==2u && ((fetch[5]>>9)&3u)==1u && (fetch[1]&(1u<<10));
}
ResolvePlan PlanResolveRegion(const guest::ResolvePacket&,const guest::SurfaceDesc&,VkFormat source_format,VkSampleCountFlagBits,Error&);
// percent: the render scale the source surface is drawn at (0 or 100 = its guest size); the destination texture and
// the copied area are scaled with it.
ResolvePlan PlanResolve(const guest::ResolvePacket&,const TargetStore&,Error&,uint32_t percent=0);
VkComponentMapping PlanResolvedSwizzle(std::span<const uint32_t,6>,VkFormat,bool swap_red_blue);
uint32_t ResolvedPhysicalBase(std::span<const uint32_t,6>);
bool RecordColorResolve(Context&,VkCommandBuffer,const ResolvePlan&,TargetStore&,ResourceStore&,ImageState&,Error&);
}
