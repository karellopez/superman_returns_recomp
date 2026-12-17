#pragma once

// Screen shape (sr_aspect). 16:9 is the original game: 1280x720.
// 16:10 (e.g. the Steam Deck's 1280x800 screen): the engine renders 1280x800,
// the cameras keep their horizontal field of view and see more above and
// below. The 2D layer (menus, HUD, videos) keeps its 16:9 shape in the centre.

#include <cstdint>
#include <string>
#include <string_view>

#include <rex/cvar.h>
#include <rex/logging.h>

namespace superman_returns::aspect {

inline constexpr uint32_t kGuestWidth = 1280;
inline constexpr uint32_t kGuestHeight169 = 720;
inline constexpr uint32_t kGuestHeight1610 = 800;

inline bool WideRequested(std::string_view value) { return value == "16:10"; }
inline uint32_t GuestHeight(bool wide) { return wide ? kGuestHeight1610 : kGuestHeight169; }
// Output sizes keep the guest's shape: the 16:9 list's widths with a 16:10 height.
inline uint32_t OutputHeight(uint32_t width, uint32_t height_169, bool wide) {
  return wide ? width * 5 / 8 : height_169;
}
// True when the game runs in 16:10 (sr_aspect=16:10 with the native Vulkan
// renderer; read once). The Direct3D 12 renderer still assumes 1280x720.
inline bool Wide() {
  static const bool wide = [] {
    if (!WideRequested(rex::cvar::Query<std::string>("sr_aspect"))) return false;
    if (rex::cvar::Query<std::string>("sr_renderer") != "native" ||
        rex::cvar::Query<std::string>("sr_native_api") != "vulkan") {
      REXLOG_WARN("sr_aspect=16:10 needs the native renderer with sr_native_api=vulkan; using 16:9");
      return false;
    }
    REXLOG_INFO("sr_aspect=16:10: engine render size 1280x800, camera aspect 1.6 (same horizontal field of view)");
    return true;
  }();
  return wide;
}
// The view aspect getter sub_827759C0 (render width / height = 1.6 in 16:10)
// also serves views drawn inside the 2D layer, which stays 16:9: the 3D items
// of menus (sub_8214E2C8, e.g. the title shield) and the HUD map
// (sub_8230EC00). Those callers get the 16:9 aspect back.
inline double LayerAspect(double aspect, uint32_t caller) {
  if (!Wide() || (caller != 0x8214E33C && caller != 0x8230EC70)) return aspect;
  return aspect * double(kGuestHeight1610) / double(kGuestHeight169);
}
// Device setup hook (render_scale.cpp): 16:10 sets the engine's 1280x720 render size and video mode to 1280x800.
void ApplyDeviceSize(uint8_t* base, uint32_t device);

}  // namespace superman_returns::aspect
