// sr_aspect: 16:9 (the original 1280x720) or 16:10 (1280x800).
//
// 16:10 changes one thing in the engine: device setup (sub_822EB148) stores
// the render size 1280x720 at +60/+64 (and the video mode at +68/+72, which the
// runtime already reports as the window size). The present parameters, the
// back/front buffers, the 3D render targets and the cameras follow it: the
// camera packets then carry aspect 1.6 and viewport 0,0,1280,800, and the
// aspect setter sub_82785960(camera, aspect) keeps the horizontal field of view
// (+92 = tan(fov/2)) and derives the vertical extent from it
// (+96 = tan(fov/2) / aspect): more picture above and below, nothing cut.
// The engine's fixed 1280x720 surfaces (the composite that carries the
// menus/HUD) are kept 1280x800 by the Vulkan renderer, which draws the 2D
// layer 16:9-shaped in the centre (render_packet.cpp, game_renderer.cpp).

#include "aspect_mode.h"

#include <rex/cvar.h>
#include <rex/logging.h>

REXCVAR_DEFINE_STRING(sr_aspect, "16:9", "Superman Returns",
                      "Screen shape: 16:9 (original 1280x720) or 16:10 (1280x800: the camera sees "
                      "more above and below, menus and videos stay 16:9); 16:10 needs "
                      "sr_native_api=vulkan")
    .allowed({"16:9", "16:10"})
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

namespace superman_returns::aspect {
namespace {

uint32_t Load32(const uint8_t* base, uint32_t addr) {
  return __builtin_bswap32(*reinterpret_cast<const uint32_t*>(base + addr));
}

void Store32(uint8_t* base, uint32_t addr, uint32_t value) {
  *reinterpret_cast<uint32_t*>(base + addr) = __builtin_bswap32(value);
}

}  // namespace

void ApplyDeviceSize(uint8_t* base, uint32_t device) {
  if (!Wide()) return;
  // +60/+64: render size; +68/+72: video mode. Only the 1280x720 setup is changed.
  for (uint32_t offset : {60u, 68u}) {
    const uint32_t width = Load32(base, device + offset), height = Load32(base, device + offset + 4);
    if (width == kGuestWidth && height == kGuestHeight169) Store32(base, device + offset + 4, kGuestHeight1610);
    REXLOG_INFO("sr_aspect 16:10: device +{} {}x{} -> {}x{}", offset, width, height,
                Load32(base, device + offset), Load32(base, device + offset + 4));
  }
}

}  // namespace superman_returns::aspect

