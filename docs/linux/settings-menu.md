# The in-game settings (GRAPHICS OPTIONS)

On Linux the graphics settings are chosen inside the game, with the controller, and saved for the next start. There
is no launcher.

## Open it

1. During play press **START** (the game's pause menu).
2. Go down to **GRAPHICS OPTIONS** (between AUDIO OPTIONS and QUIT GAME) and press **A**.
3. **Up / down** (D-pad or left stick) chooses a line, **left / right** changes its value. The last line, **PAGE**,
   turns to the next page: there are three pages (14 lines: 5, 5 and 4).
4. **B** goes back to the pause menu, **START** back to the game.

This is the game's own menu screen (the original project adds it to the game's pause menu), so the game handles the
buttons as in its other option screens: nothing else in the pause menu or in the game reacts to them. It is only in
the pause menu during play, not on the title screen.

The screen needs the game's `ui.AST` from your game folder: at the first start the program makes a changed copy of
it (about 90 MB) in `shader_cache/native_apt/` next to the program (or in `~/.cache/superman_returns/` when that
folder cannot be written). Your game folder is only read. The log line `native APT menu: installed original
Pause/Toggle assets ...` says that it worked; `native APT menu: unknown UI archive` means a different version of the
game files, and the entry is then missing.

## What it can change

| Line | Values | When it applies |
| --- | --- | --- |
| RESOLUTION * | 1280x800, 1280x720, 1920x1080, 1920x1200, 2560x1440, 3840x2160 and the screen's own size when it is not in the list | after a restart |
| DISPLAY MODE * | fullscreen, windowed | after a restart |
| ASPECT RATIO * | 16:10 (the whole Deck screen), 16:9 (the original shape, black bars on the Deck) | after a restart |
| HUD | screen edges (in 16:10 the gameplay HUD sits at the real top and bottom of the screen), 16:9 area (the HUD stays in the centred 16:9 area with the menus) | at once; no effect in 16:9 |
| FPS LIMIT | 30, 45, 60, 90, 120, unlimited | at once |
| VSYNC | on, off | at once |
| FXAA | on, off | at once |
| TEXTURE FILTER * | trilinear, 2x, 4x, 8x, 16x anisotropic | after a restart |
| SHADOW QUALITY * | low (the game's own 640x640 shadow maps), medium (1280x1280), high (2560x2560) | after a restart |
| FPS COUNTER | off, on (a small counter at the top left) | at once |
| RENDER SCALE | 50 %, 67 %, 75 %, 85 %, 100 %, 125 %, 150 %, 200 % of the output size for the 3D picture (below 100 % faster and upscaled, above 100 % supersampling); the HUD stays sharp | at once |
| UPSCALER | AMD FSR 1, bilinear: how a render scale below 100 % is brought to the screen | at once |
| FSR 1 SHARPNESS | off, 20 % to 100 % (AMD FSR 1's sharpening after the upscale) | at once |
| MSAA * | off, 2x, 4x: multisample antialiasing of the 3D picture (smoother polygon edges; costs GPU time) | after a restart |

Lines marked with `*` apply at the next start; the note under the list says so. Changes are saved at once.

Notes:

- **Resolution** sets the size of the window (in windowed mode) and of the picture handed to the screen. In
  fullscreen the window always covers the whole screen. The game itself draws its picture 1280 pixels wide (its HUD
  and menus are laid out for that size), so on the Deck's own screen 1280x800 is the natural choice; a larger size is
  for a TV or monitor and costs a little GPU time for the extra scaling.
- **Render scale** changes the size of the 3D picture only: 75 % draws it at 960x600 on the Deck and enlarges it
  with AMD FSR 1 (or bilinear), 150 % draws it at 1920x1200 and scales it down (supersampling). The HUD, menus and
  text are drawn at the full size after that, so they stay sharp. Details, pictures and the measured cost:
  [render-scale.md](render-scale.md).
- **FPS limit**: above 30 only the drawing gets faster; the game world keeps its own 30 updates a second. In
  gameplay the game itself stays at about 28-30 FPS on the Deck whatever the limit (the title-screen flyover does go
  faster), so 30 is the steady choice for now ([performance.md](performance.md)). 120 is for a 120 Hz TV or monitor,
  or with VSync off. "Unlimited" with VSync on follows a 60 Hz rhythm (the original project's rule); with VSync off it
  is really unlimited.
- **VSync off** presents each picture at once (it can tear); **on** waits for the screen's refresh.
- **Texture filter**: trilinear is the plain filtering without anisotropy; 16x is the sharpest at a slant.
- **MSAA**: draws the 3D picture with 2 or 4 samples per pixel, so the outlines of buildings, Superman, cars and
  traffic-light arms get smooth in-between colours. It does not smooth the inside of textures (FXAA does) or the
  edges of shadows, and does not touch the HUD. It can be combined with FXAA and with a render scale. On the Deck it
  costs little at the default settings (4x: about 0.6 FPS in the tutorial street) and about 5 % where the GPU is the
  limit. How it works, pictures and the measured cost: [antialiasing.md](antialiasing.md).
- **Shadow quality**: the size of the sun's shadow maps (the game draws three of them, near to far). Low is the
  game's own size, as on the console; medium and high draw them two and four times as wide and high, which makes
  the outline of every shadow follow its building, car or character more closely and calmer while the camera moves.
  The softness of the shadow edges stays the game's own at every level. Measured cost and pictures:
  [shadows.md](shadows.md).
- **HUD**: only matters in 16:10. "Screen edges" moves the gameplay HUD's edge widgets (health and power meters,
  counters, the radar, the region name, button hints, the Jor-El messages), the cinema bars and the pause menu's
  two decorative bands to the real top and bottom of the screen, at their size; menus and markers over the world stay
  where they are ([aspect-16-10.md](aspect-16-10.md#the-hud-at-the-screen-edges)). "16:9 area" keeps everything in
  the centred 16:9 area, as before this setting existed.

## Where it is saved

`<user data folder>/settings.ini`: with the start scripts that is `userdata/settings.ini` in the play folder, next to
the saves. The file is written when something is changed in the menu and read at every start. It uses the Windows
launcher's format (`key=value` lines; lines the menu does not own, and comments, are kept):

```ini
# Superman Returns settings (written by the in-game GRAPHICS OPTIONS screen)
resolution=1280x800
display_mode=Fullscreen
aspect=16:10
hud=edges
fps_limit=30
vsync=true
antialiasing=FXAA
texture_filter=Anisotropic16x
shadow_quality=2
fps_counter=false
render_scale=100
upscaler=fsr1
fsr_sharpness=80
msaa=1
```

`aspect`, `hud` (`edges` or `16:9area`), `shadow_quality` (`1`, `2` or `4`), `fps_counter`, `upscaler` (`fsr1` or
`bilinear`), `fsr_sharpness` (`0`, `20`, `40`, `60`, `80` or `100`), `msaa` (`1` = off, `2` or `4`; the Windows launcher uses the
same key for its own MSAA, with `1`, `4` or `8`) and the values `45`, `90` and `Trilinear` are
new to that format (`render_scale` is in percent: `50`, `67`, `75`, `85`, `100`, `125`, `150` or `200`); the Windows launcher ignores what it does not know. A value the menu
does not offer is ignored (the log says so) and the default is used: for `fps_limit` that is 30. Delete the file to go back to the defaults.

Without the file the game starts with the Steam Deck settings: 1280x800 fullscreen, 16:10 with the HUD at the
screen edges, FPS limit 30, VSync on, FXAA on, 16x anisotropic filtering, medium shadows, no FPS counter, render scale
100 % (AMD FSR 1 with 80 % sharpness as the upscaler when the scale is lowered). The log's first `settings:` line shows what was read.

## Overrides

An option given on the command line (or as a `REX_*` environment variable of the runtime) wins over the file for
that start (the log says `... from the command line (overrides the settings file for this start)`). The runtime's own
`superman_returns.toml` does not: the file wins over it. The start script gives none of them unless you ask for it with
`SR_ASPECT`, `SR_FPS_LIMIT` or `SR_WIDTH`/`SR_HEIGHT` ([packaging.md](packaging.md#start-scripts)), and
`play-superman-16x9.sh` always starts in 16:9. A change made in the menu is still saved, but the override wins again
at the next start while it is set.

## How it works (for developers)

- The screen is the original project's addition to the game's own pause menu: `tools/graphics/native_graphics_apt.py`
  derives it at build time from the game's `ui.AST` as a copy/insert recipe (no game data in the repository), and
  `port/src/graphics/native_apt_menu.cpp` builds the changed file at start and shows it to the game in place of the
  original. The screen asks the program for each line through the game's `PauseGame` callback with three tagged
  arguments (label, values, chosen value, and the change). The generator's `--rows` sets how many lines the screen
  shows; the Linux build passes `--rows 14`, while without it the generator makes the original 11-line screen
  byte for byte (the Windows build).
- On Linux those answers come from `port/src/graphics/linux_settings.cpp` (the lines above, the file, the start
  values, the changes made at once, and the small overlay with the FPS counter and the note under the list). Windows
  keeps the original project's lines (ray tracing, DLSS, API, ...) and its launcher.
- Changes made at once: the frame limit (`sr_native_fps_limit`, the game's render timer, the vblank pacing and the
  presentation pacing), VSync (the Vulkan swapchain is made again with the new present mode), FXAA (the pass always
  exists on Linux and is switched on or off), the FPS counter, the HUD placement (`sr_hud_edges`, read at every
  draw), the render scale, the upscaler and the FSR 1 sharpness (the renderer reads them at every frame;
  [render-scale.md](render-scale.md)). The window, the screen shape, the texture samplers and the shadow map size are made at start, so those
  wait for a restart.
- The runtime defines the `vsync` option in its GPU module, which the Linux build does not link: before this menu the
  option did not exist on Linux and the game always presented without VSync, whatever the start script asked for.
  The Linux build now defines it.
