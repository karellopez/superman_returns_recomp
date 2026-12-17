# 16:10 on the Steam Deck

The game was made for 16:9 (1280x720). The Deck screen is 16:10 (1280x800). With `--sr_aspect=16:10` the game uses
the whole screen: the 3D world is drawn at 1280x800, the camera sees exactly as wide as before and 11 % more above
and below. Nothing is cut and nothing is stretched. The menus, the HUD and the videos keep their 16:9 shape in the
middle of the screen (rows 40 to 760), at the same size and place as in 16:9.

## Switches

| Switch | Values | Notes |
| --- | --- | --- |
| `--sr_aspect` | `16:9` (default of the program without settings), `16:10` | read at start. On Linux the in-game settings choose it (pause menu -> GRAPHICS OPTIONS -> ASPECT RATIO, after a restart; default 16:10, [settings-menu.md](settings-menu.md)); `SR_ASPECT` or `play-superman-16x9.sh` override it for one start. |
| `SR_ASPECT_FULL_SCREEN_FILL=0` | test only | full-screen effects drawn after the 3D scene go back to the 16:9 box (the earlier behaviour, for comparisons) |

16:10 needs the native renderer with the Vulkan back end. With any other renderer the log says
`sr_aspect=16:10 needs the native renderer with sr_native_api=vulkan; using 16:9` and nothing changes. With
`16:9` none of the code below runs, so the default picture is unchanged.

## How it works

In the game (`port/src/aspect_mode.cpp`):

- The game's device setup (`sub_822EB148`) writes the render size 1280x720 as constants. In 16:10 the existing
  device-setup hook changes it to 1280x800 (log: `sr_aspect 16:10: device +60 1280x720 -> 1280x800`).
- The cameras are not fixed to 16:9: the view aspect is render width / render height, and the aspect setter keeps
  the horizontal extent and derives the vertical one. So a 1280x800 render size gives aspect 1.6 and the same
  horizontal field of view by itself. Measured: the vertical extent grows by exactly 11.1 %.
- Two callers that draw 3D objects inside the menu layer (the title's S shield and the HUD map) get the 16:9 aspect
  back, so they keep their shape.

In the Vulkan renderer:

- The game's fixed 1280x720 surfaces (the 8-bit composite surface where the finished 3D picture goes and the menus,
  HUD and videos are drawn on top, and the textures the full-screen copies go into) are kept 1280x800 ("grown"). A
  copy from an 800-row surface into a 1280x720 texture keeps all 800 rows.
- Each frame the renderer finds the game's scene filter draw (the pass that puts the finished 3D picture on the
  composite surface). Up to and including it, full-screen passes cover all 800 rows. After it, 2D draws laid out for
  720 rows (menus, HUD, text, videos) are moved down 40 rows at their 1280x720 size and clipped to rows 40-760.
- Two kinds of draws after the scene filter still cover the whole screen: a pass that reads a copy of the whole
  800-row picture (the game's post effects: colour grading, darkening, glow, the radial speed blur), and, while the
  3D scene is behind, a 2D quad that spans the whole 1280x720 screen (fades, flashes, the pause menu's dark layer).
- Frames without the 3D scene (loading screens, videos) get black rows above and below.
- The presenter uses 1280:800, and the output sizes keep the 16:10 shape (1280x800, 1600x1000, 1920x1200 ...).
- FXAA and anisotropic filtering work in 16:10.

## How it was checked

- The benchmark's opening shot (the camera stands still, so two runs show the same moment): rows 40-760 of the 16:10
  picture are the 16:9 picture (mean difference 1.7 of 255; squeezing the 16:10 picture to 720 rows instead gives
  12.2).
- Circles stay circles: the title's S shield measures 175 x 245 px in both shapes; the EA circle of the boot video
  485 x 485 (16:9) and 484 x 483 (16:10; the frames are not the same instant).
- Gameplay (tutorial street): the HUD's health bar is on the same screen rows in 16:9 and 16:10. The pause menu's
  dark layer, the tutorial's darkening effect and the take-off speed blur reach the top and bottom edges (no step in
  brightness at rows 40 and 760).
- Cost: no FPS difference that stands out from run-to-run noise at the 30 limit. The GPU needs about 0.65 ms more per
  picture at the 30 limit (about +5 %); the GPU is not what limits this game on the Deck.

## Limits and open points

- Direct3D 12 does not do 16:10 (Windows only, not part of this fork's work).
- The HUD and menus stay in the 16:9 box; a HUD anchored to the 16:10 corners would need work in the game's UI
  system.
- A full-screen **textured** 2D overlay drawn over the 3D scene (if the game has one, for example a vignette) is
  stretched by 11 % in height. None has been seen yet.
- Not seen in a test yet: the kryptonite fight, damage flashes, in-engine cutscenes (they use the world camera, so
  they should be 16:10 like the flyover), cinema bars, the port's in-game graphics menu.
- Co-op split screen sets its own 16:9 viewports (`coop_split_render.cpp`, `coop_camera_preview.cpp`): use 16:9 for
  co-op.

Frame dumps (`SR_VULKAN_DUMP_TRIGGER`) list the position bounds of inline 2D draws (`pos=`), which helps when a draw
lands in the wrong place.
