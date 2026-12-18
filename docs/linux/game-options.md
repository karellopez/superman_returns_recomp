# Game options

Options of the game program that come from the original project. They are command-line options: in the play folder,
pass them to the start script (`play-superman.sh --option=value`) or put them in Steam's launch options after
`%command%`. Each section says whether it has been used on Linux.

## Benchmark

Used on Linux for every measurement in [performance.md](performance.md).

`--sr_benchmark=true` opens the game straight into the title-screen city flyover, without logos or menu, with the
chosen settings. After a 5 s warm-up it measures 60 s and shows the average FPS, the minimum, the 1 % and 0.1 % lows,
frame-time percentiles and the settings used. `Esc` or `Enter` close the game. Keyboard and controller are ignored
during the run.

- The result is saved as `benchmarks/benchmark-YYYYMMDD-HHMMSS.json` with every frame time in a `.csv`. On Linux the
  `benchmarks/` folder is made in the current folder (the play folder, when started through the start script).
- `--sr_benchmark_exit=true`: close by itself after saving, exit code 0 if the run is valid and 1 if not.
- `--sr_benchmark_headless=true`: for scripts; the window is moved off-screen, the run closes after saving and prints
  a one-line summary to stdout.
- A run is marked invalid if the 3D scene stops or the title's attract video starts (about 77 s after the scene),
  or if the title scene does not appear within 120 s.
- The flight is not the same every time: on one PC the average varied by about 4.5 % between runs. Compare builds with
  several runs.

Design note: [title benchmark design](../upstream-notes/superpowers/specs/2026-10-28-title-benchmark-design.en.md) (English translation).

## Frame rate and pacing

- `--sr_native_fps_limit=<n>`: frame limit; `0` = no limit. On Linux the in-game settings choose it (30, 45, 60,
  90 or unlimited; default 30, [settings-menu.md](settings-menu.md)); a command-line value wins over them.
- `--vsync=true|false` (on Linux also in the in-game settings; default on). Before the in-game settings the Linux
  build did not know this option and always presented without VSync.
- Above 30 FPS only the drawing is faster; the game world keeps its own 30 updates a second, and game time follows
  the clock ([FPS unlock note, English](../upstream-notes/xenia-canary-fps-unlock-2026-10-27.en.md)). The game
  itself draws the pictures in between by blending the last two world updates (the camera, objects, skeletons).
- `SR_MOTION_SMOOTHING=1` (environment variable, off by default): a steadier clock for that blend, so moving things
  advance evenly from picture to picture and the picture is about 40-50 ms more recent
  ([motion-smoothing.md](motion-smoothing.md)).
- `--sr_native_guest_sim_scheduler=true` (off by default, an experiment of the original project): the world also
  updates faster. Not validated in play: animation, physics, cutscene timing or timers may run wrong.

## Costumes

From the original project; not tried on Linux yet. It changes Superman's suit without unlocking anything and without
writing to the save.

| Option | What it does |
| --- | --- |
| (none) | the suit the game chooses |
| `--sr_costume=2` | Golden Age Superman, even when locked |
| `--sr_costume=1` | Pod Suit (not tested by the original author either) |
| `--sr_costume_skin=kingdom_come` | repaints the film suit as the Kingdom Come Superman (red shield with a black cut-out S, red briefs and boots, black belt with an oval gold buckle) |

- Kingdom Come is a recipe in the code that repaints, while the game runs, the suit textures read from **your** game
  files. No game image comes with the project. It shows when Superman wears the film suit; with another suit chosen
  in the game's menu the log says so.
- The game puts the film suit back when it recreates Superman for cutscenes and level loads; the chosen suit is put on
  again at those moments.

### Custom slots in the Fortress of Solitude

With a local copy of [Superman-Returns-PC](https://github.com/gangg111/Superman-Returns-PC), run at the repository
root:

```bash
python3 tools/graphics/native_costumes.py --data game/DATA --pc-tools ../Superman-Returns-PC/tools/ui
```

It makes `ui_costumes.AST` and `text_costumes.AST` from your local files; the game mounts both at the next start.
Outside an active objective, open the map with **Back**, press **Y** to enter the **Fortress of Solitude** and open
**Costumes** to reach slots 4, 5 and 6. Leave `--sr_costume` unset so the game controls the choice.

- Put PNG files in `textures/Suits/Slot4`, `Slot5` or `Slot6` next to the program. Each slot takes `body.png`,
  `briefs_boots.png`, `body_normal.png`, `briefs_boots_normal.png` and replacements by this project's texture key
  ([texture map](../upstream-notes/kingdom-come-texture-map-2026-10-28.en.md)).
- In `costume.toml`, `name = "My suit"` renames a slot and `cape = false` starts with the cape hidden. **Y** toggles
  the cape in the menu.
- For `thumb.png` or `fullsize.png` previews, install Pillow and add `--suits-dir <path to textures/Suits>` to the
  command; run it again after editing the previews.

## Texture dump and replacement

From the original project, for both of its renderers (Direct3D 12 and Vulkan); not tried on Linux yet. A full guide
in English by the original author: [texture-modding.md](../upstream-notes/texture-modding.md).

- `--sr_texture_dump_dir=<folder>` writes every distinct 2D texture once as `<key>.png`, and one line per texture in
  `index.csv` (`key,width,height,format`). The key is a hash of content and format, the same in every run and in both
  renderers. Textures with alpha also get `<key>.color.png` (the colours, opaque) and `<key>.alpha.png` (alpha as grey).
- `--sr_texture_tag=all` paints each texture in one colour with its key written on it, to find which file to edit.
  It also takes key prefixes: `--sr_texture_tag=7D58,D25F`.
- The folder `textures/` next to the program (or `--sr_texture_replace_dir=<folder>`), with sub-folders, replaces
  textures. A PNG must have the size of the original, or the log warns and the original stays. A PNG wins over the
  skin for the same key.
  - `<key>.png` replaces colour and alpha.
  - `<key>.color.png` or `<key>.rgb.png` replaces only the colour and keeps the original alpha. The game uses alpha as
    a mask (hair, shine), not as transparency, and image editors write black under alpha 0: that is what once made
    the head and hands black.
  - `<key>.alpha.png` replaces only the alpha (grey).
  - In an old `<key>.png`, the game restores the original colour where the editor wrote black under alpha 0, and keeps
    the original alpha if the PNG was saved without alpha.
- `--sr_texture_replace=false` turns replacements and skins off.
- `tools/texture_mods/find_costume_textures.py <dump A> <dump B>` lists the textures that appear only in the second
  dump.

## Keyboard and mouse

The start script turns keyboard and mouse off (`--mnk_mode=false --mnk_mouse=false`); the Deck uses its controller.
To play with keyboard and mouse, pass `--mnk_mode=true --mnk_mouse=true` (not tried on Linux yet). The default keys
come from the ReXGlue SDK; each button takes several keys separated by commas.

| Xbox 360 controller | Keyboard / mouse |
| --- | --- |
| Left stick | `W` `A` `S` `D` |
| Right stick (camera) | mouse, or arrow keys |
| Left stick click (L3) | `F` |
| Right stick click (R3) | `K` |
| A | `Space` or `;` |
| B | `Backspace` or `'` |
| X | `L` |
| Y | `P` |
| LT | `Q` or `I` |
| RT | `E` or `O` |
| LB | `1` |
| RB | `3` |
| D-pad | `Shift` + arrow keys |
| Start | `Enter` or `X` |
| Back | `Tab` or `Z` |

Change a key with the matching option, for example `--keybind_a=Space,LMB --keybind_x=RMB --mnk_sensitivity=1.5`.
Options: `--keybind_a`, `_b`, `_x`, `_y`, `_left_trigger`, `_right_trigger`, `_left_shoulder`, `_right_shoulder`,
`_lstick_up/down/left/right/press`, `_rstick_up/down/left/right/press`, `_dpad_up/down/left/right`, `_back`,
`_start`, `_guide`. Keys: letters and digits, `Space`, `Return`, `Tab`, `Backspace`, `Escape`, `Up`, `Down`, `Left`,
`Right`, combinations with `Shift+` / `Control+` / `Alt+`, and the mouse buttons `LMB`, `RMB`, `MMB`. `Shift`, `Ctrl`
and `Alt` alone also work as a button (for example `--keybind_a=Shift`). `--mnk_sensitivity` sets the mouse speed
(default `1.0`).

## Presets and other options

- `--sr_preset=quality` (the program's default) keeps the current look; `performance` changes nothing today;
  `custom` (used by the start script) changes no option. A preset only fills options that are still at their
  default.
- `--sr_skip_intro=true` skips the boot videos (the start script does this).
- `--sr_renderer=xenos` uses the runtime's Xbox GPU emulator instead of the native renderer: much slower, kept only
  for comparison.
- `--sr_post_effects=false` (Direct3D 12 only): the original author found that it gives no FPS gain and breaks the
  picture; do not use it.
- `--sr_native_vulkan_gpu_uuid=<32 hex digits>` picks the GPU by its Vulkan UUID (shown in the log) when there are
  several.
- Co-op (two players, split screen) exists in the original project for Direct3D 12 on Windows; it has not been tried
  with the Vulkan renderer.

## Game-specific fixes

See the [README](../../README.md#game-specific-fixes-from-the-original-project).
