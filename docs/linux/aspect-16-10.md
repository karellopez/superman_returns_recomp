# 16:10 on the Steam Deck

The game was made for 16:9 (1280x720). The Deck screen is 16:10 (1280x800). With `--sr_aspect=16:10` the game uses
the whole screen: the 3D world is drawn at 1280x800, the camera sees exactly as wide as before and 11 % more above
and below. Nothing is cut and nothing is stretched. The menus, the title screen and the videos keep their 16:9 shape
in the middle of the screen (rows 40 to 760), at the same size and place as in 16:9. The gameplay HUD sits at the
real top and bottom of the screen: each edge widget is moved whole, at its size, by 40 rows (the setting HUD:
SCREEN EDGES, the default; HUD: 16:9 AREA keeps it in the middle with the menus).

## Switches

| Switch | Values | Notes |
| --- | --- | --- |
| `--sr_aspect` | `16:9` (default of the program without settings), `16:10` | read at start. On Linux the in-game settings choose it (pause menu -> GRAPHICS OPTIONS -> ASPECT RATIO, after a restart; default 16:10, [settings-menu.md](settings-menu.md)); `SR_ASPECT` or `play-superman-16x9.sh` override it for one start. |
| `--sr_hud_edges` | `true` (default), `false` | 16:10 only: the HUD at the real screen edges, or in the centred 16:9 area. In-game: GRAPHICS OPTIONS -> HUD (applies at once, saved as `hud=edges` / `hud=16:9area`). No effect in 16:9. |
| `SR_HUD_EDGES_TRACE=<file>` | test only | when the file appears, the next 1500 UI drawing events go to the log (development) |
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
- With the HUD at the screen edges, a 2D draw that belongs to a top-edge HUD widget is moved 0 rows (the real top)
  and one of a bottom-edge widget 80 rows (the real bottom) instead of 40; see below.
- The presenter uses 1280:800, and the output sizes keep the 16:10 shape (1280x800, 1600x1000, 1920x1200 ...).
- FXAA and anisotropic filtering work in 16:10.

## The HUD at the screen edges

The game draws its HUD and menus with EA's "APT" UI system (a Flash-like player; the movies are in `ui.AST`). The
HUD movie `Main_Hud` places one sprite, its screen, and on it each widget at a fixed depth in a 1280x720 layout.
The port follows the UI node the game is drawing (the hooks that the original project's co-op work found:
`sub_8268C568`/`sub_8268C670` start a node, `sub_82685290` ends it) and gives each draw the edge of the widget it
belongs to. Nothing is decided from where a draw lands on the screen.

| Widget (depth on the HUD screen) | What it is | Edge |
| --- | --- | --- |
| mCityHealth (158), mCrowdMeter (164), mStaminaMeter (172) | the health and power meters, top left | top |
| mCounter (606), mTimer (371), mBestTimer (388), mBossMeter (405) | counters, timers and the boss meter, top right | top |
| mHeroPoints (611), mComboName (632), mButtonMash (634) | points, combo name, button-mash prompt (upper part) | top |
| mRegion (1) | the region name ("MIDTOWN"), bottom right | bottom |
| mButtonHint (622), mDpadPowers (624) | button hint, D-pad powers, bottom | bottom |
| mJorEl (616) | the Jor-El crystal messages of the tutorial (they rise from below the screen; the crystal tips show in the bottom corners while they wait there) | bottom |
| the radar (drawn by the game's code `sub_823149B8`, with its frame) | minimap, bottom right | bottom |
| mHUDMessage (636), mSlots (4) | mission titles, XP and combo messages around the middle; the save slots | centred |
| anything the game attaches to the HUD at run time | markers that follow people and objects (power and event markers) | centred |
| every other 2D draw, e.g. the crosshair and the target marker over Superman (seen in the tests) | placed over the 3D picture | centred |
| LetterBox mTop / mBottom | the cinema bars of in-engine scenes | top / bottom |
| LetterBox_FE top and bottom band | the pause menu's two decorative bands (moved only during play: the title screen shows the same bands and keeps them where they were) | top / bottom |
| all other movies (menus, pause and settings panels, title, loading screens) and videos | | centred |

Two details matter for a clean move:

- The UI renderer collects the shapes of several nodes in one batch and draws it later (`sub_826DC650`), often
  while the game is already at the next widget. Each batch is therefore drawn with the edge in force when its first
  shapes were added, and when the edge changes the waiting batch is drawn first (by the game's own batch function),
  so one batch never holds two edges. Masks (stencil) drawn inside a widget move with it.
- The radar draws its player arrow with a viewport of the engine's whole render size (800 rows) and a position
  scaled to it. In the screen-edge mode it is drawn into the radar's 720-row layout like the rest of the radar, so
  the arrow sits in the middle of the radar as in 16:9. In the 16:9 area mode the radar's draws keep their mark too
  (centred, edge bits 0) so that the arrow is laid out the same way; before that it sat on the radar's lower edge in
  that mode. 16:9 is not affected (no draw is tagged there).

The game itself moves several widgets sideways at the start of play (the meters and the D-pad powers 160 pixels to
the left, the counters, timers and boss meter 160 pixels to the right, the region name 74 to the left; seen in the
log lines below), most likely its own wide-screen layout (`Main_Hud` has `IsWideScreen` and `positionHUD`). The
port keeps that and only adds the vertical move. The log line `hud edges: widget movie=... depth=... name=...
edge=... at x,y` lists each widget the first time it is drawn and again when the game moves it.

## How it was checked

- The benchmark's opening shot (the camera stands still, so two runs show the same moment): rows 40-760 of the 16:10
  picture are the 16:9 picture (mean difference 1.7 of 255; squeezing the 16:10 picture to 720 rows instead gives
  12.2).
- Circles stay circles: the title's S shield measures 175 x 245 px in both shapes; the EA circle of the boot video
  485 x 485 (16:9) and 484 x 483 (16:10; the frames are not the same instant).
- Gameplay (tutorial street): with the HUD in the 16:9 area the health bar is on the same screen rows in 16:9 and
  16:10. The pause menu's dark layer, the tutorial's darkening effect and the take-off speed blur reach the top and
  bottom edges (no step in brightness at rows 40 and 760).
- The HUD at the screen edges (same second of the same scripted route, 16:10 before vs after; the measured shift is
  the vertical move that makes the bright HUD art of the two pictures match best): the meters moved -40 rows, the
  radar +40, the region name +40 (mean difference after the move 0.13 of 255), the crystal tips in the bottom corners
  +40 (0.16); the crosshair and the target marker over Superman did not move (0 rows; the crosshair's pixels differ by
  0.04). The power bar measures 328 x 16 pixels in 16:9, before and after. The pause menu's band lines moved from rows
  88-91 and 708-711 to rows 48-51 and 748-751; the menu panel and the title screen did not move. The radar's player
  arrow is back in the middle of the radar, as in 16:9.
- 16:9 is unchanged: in 16:9 no draw carries a HUD tag (a frame dump: 2163 draws, none tagged) and the HUD regions of
  16:9 pictures of the program before and after this change differ by 0.05-0.57 of 255 at the same second (people and
  cars moving). The HUD setting at 16:9 AREA drew the same picture as before it existed (HUD and radar regions at
  the same second: difference 0.00 while the scene stands still, 0.8-2.3 once Superman moves); since then only the
  radar's player arrow differs there (centred instead of on the radar's lower edge).
- Cost: no FPS difference that stands out from run-to-run noise at the 30 limit. The GPU needs about 0.65 ms more per
  picture at the 30 limit (about +5 %); the GPU is not what limits this game on the Deck.

## Limits and open points

- Direct3D 12 does not do 16:10 (Windows only, not part of this fork's work).
- In-engine cutscenes with cinema bars were not reached in a test (the bars are classified, see above). Of the HUD
  widgets, the meters, the region name, the Jor-El messages and the radar were seen on screen; the timers, counters,
  boss meter, points, combo name, button-mash prompt, button hint and D-pad powers were not (they follow the same
  rule).
- In the last second or two of a loading screen the game already draws the city behind it: in 16:10 the city shows
  in the 40-row strips above and below the 16:9 loading panel, and with the HUD at the screen edges the Jor-El
  crystal tips show in the bottom strip.
- A full-screen **textured** 2D overlay drawn over the 3D scene (if the game has one, for example a vignette) is
  stretched by 11 % in height. None has been seen yet.
- Not seen in a test yet: the kryptonite fight, damage flashes, in-engine cutscenes (they use the world camera, so
  they should be 16:10 like the flyover), cinema bars, lock-on markers on enemies.
- Co-op split screen sets its own 16:9 viewports (`coop_split_render.cpp`, `coop_camera_preview.cpp`): use 16:9 for
  co-op.

Frame dumps (`SR_VULKAN_DUMP_TRIGGER`) list the position bounds of inline 2D draws (`pos=`), which helps when a draw
lands in the wrong place.
