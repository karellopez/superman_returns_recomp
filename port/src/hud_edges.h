#pragma once

// The gameplay HUD at the real screen edges in 16:10 (sr_hud_edges).
//
// In 16:10 the renderer draws the game's 2D layer (laid out for 1280x720) in the
// centre of the 1280x800 picture, 40 rows from the top and the bottom. The HUD
// widgets that belong to a screen edge (health and power meters, counters and
// timers at the top; the region name, button hints, D-pad powers, the radar and
// the Jor-El crystal messages at the bottom), the cinema bars and the pause
// menu's two decorative bands can instead be moved, whole and at their size, to
// the real top or bottom of the screen.
//
// The widgets are told apart by the game's own UI layout, not by where they
// happen to be drawn: while the game draws its APT movies (EA's Flash-like UI),
// the port follows the node being drawn. A widget that is placed directly on the
// screen sprite of a known movie (Main_Hud, LetterBox, LetterBox_FE) at a known
// depth gets the edge its layout puts it at; everything it draws inherits that
// edge. The radar is drawn by the game's own code (sub_823149B8) and goes to the
// bottom with its frame. Anything else -- menus, the pause screen, markers that
// the game places over people and objects at run time (attached at run time, so
// not at one of the known depths), the crosshair, videos -- keeps the centred
// 16:9 placement, so it still lines up with the 3D picture.
//
// The capture of each draw stores CurrentTag(); the Vulkan renderer moves a 2D
// draw by 0 rows (top) or 80 rows (bottom) instead of the centred 40.

#include <cstdint>

struct PPCContext;  // the guest CPU state of a recompiled function (rex/ppc/context.h)

namespace superman_returns::hud {

// Tag bits: 0-1 the edge (0 = centred, 1 = top, 2 = bottom); for frame dumps:
// 2-7 the movie (1 Main_Hud, 2 LetterBox, 3 LetterBox_FE, 62 the radar), 8-19 the widget's
// depth, 20-31 the depth of the widget's part being drawn.
inline constexpr uint32_t kEdgeMask = 3, kEdgeTop = 1, kEdgeBottom = 2;

// The tag of the draw the game is making now on this thread (0 = centred).
// Always 0 in 16:9 or with sr_hud_edges off.
uint32_t CurrentTag();

// sr_hud_edges: true = screen edges (the default), false = the 16:9 area. Read at every draw, so a change made
// while the game runs (the settings screen) applies at once.
bool EdgesEnabled();

// APT node drawing (hooks in coop_apt_probe.cpp): the node about to be drawn,
// and the end of its drawing; the UI shape renderer (sub_826E08F8) around one
// shape. They may draw the UI renderer's waiting batch early (see hud_edges.cpp).
void OnAptNodeBegin(PPCContext& ctx, uint8_t* base, uint32_t node);
void OnAptNodeEnd(PPCContext& ctx, uint8_t* base, uint32_t node);
void OnShapeBegin(PPCContext& ctx, uint8_t* base);
void OnShapeEnd(uint8_t* base);

// The radar's draw (hook in coop_hud.cpp).
struct RadarScope {
  RadarScope();
  ~RadarScope();
  RadarScope(const RadarScope&) = delete;
  RadarScope& operator=(const RadarScope&) = delete;
};

}  // namespace superman_returns::hud
