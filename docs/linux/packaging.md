# The play folder, the start scripts and Steam

A Linux build is turned into one folder that has everything the game needs at run time. That folder is started
from Steam (Game Mode) as a non-Steam game, without Proton or Wine. A single-file AppImage is **planned** and does
not exist yet.

## Make the play folder

Needs a build ([building.md](building.md)), the emitter and DXC ([shader-tools.md](shader-tools.md)) and your game
folder (the one with `default.xex` and `DATA/`):

```bash
scripts/linux/make_play_folder.sh --build <build dir> --sdk <SDK>/linux-amd64 \
  --emitter .tools/xenosrecomp/build-linux/XenosRecompCorpus \
  --common .tools/xenosrecomp/src/XenosRecomp/shader_common.h \
  --dxc <DXC dir> --game-data <game folder> --out <play folder>
scripts/linux/build_shader_library.sh <play folder> <game folder>
```

`make_play_folder.sh` copies the program, `librexruntime.so`, the shader tools and the start scripts, and writes your
game folder into `play-superman.sh` as its default. Nothing of the game is copied: the game files are read from your
game folder each time. `build_shader_library.sh` then makes the shader library from your game files.

The folder then holds:

| Path | What it is |
| --- | --- |
| `superman_returns` | the Linux program (finds the library next to it through RUNPATH `$ORIGIN`) |
| `librexruntime.so` | the ReXGlue 0.10.0 runtime, the only library that is not part of SteamOS |
| `superman_returns_vulkan.srvk` | the shader library |
| `shader_tools/` | emitter, DXC and the Python scripts for shaders made at run time ([shader-tools.md](shader-tools.md)) |
| `shader_cache/vulkan/` | shaders made at run time and the GPU driver's pipeline cache |
| `shader_cache/native_apt/` | the game's menu file with the GRAPHICS OPTIONS screen added, made from your game files at the first start (about 90 MB) |
| `userdata/` | saves (`B13EBABEBABEBABE/454107ED/`), achievements (`achievements/454107ED.toml`) and `settings.ini` (the in-game settings, once something was changed) |
| `logs/` | `game-<date>.log` and `stdout-<date>.txt` of each start; the newest 10 are kept |
| `benchmarks/` | results of the game's own benchmark, when it is run |
| `play-superman.sh`, `play-superman-16x9.sh` | the start scripts |
| `superman_returns.toml` | the runtime's own settings file, if the runtime writes one |

At run time it also uses `/usr/bin/python3` (standard library only, and only for a shader that has to be made), the
system's Vulkan driver, X11 or XWayland, and PipeWire for sound. Nothing from Steam, the Windows launcher or a Proton
prefix is used. A 142 MB play folder was measured for the tested build.

## Start scripts

- `play-superman.sh`: the normal way to start. The graphics settings come from the in-game settings screen (pause
  menu -> GRAPHICS OPTIONS, saved in `userdata/settings.ini`; [settings-menu.md](settings-menu.md)). Without that
  file the game starts with the Steam Deck settings: 1280x800 fullscreen, 16:10, FPS limit 30, VSync on, FXAA, 16x
  anisotropic filtering, medium shadows, render scale 100 %, MSAA off. The script itself fixes only what the menu
  does not offer: the Vulkan renderer, the Direct3D 12 renderer's MSAA option at 1 (the Vulkan MSAA comes from the
  menu), intro videos skipped, controller input (keyboard and mouse off).
- `play-superman-16x9.sh`: the same, but always in 16:9 (black bars above and below on the Deck screen), whatever the
  settings file says. A fallback; to switch for good, use the menu's ASPECT RATIO line.

Environment variables (in Steam: Properties -> Launch Options, for example `SR_FPS_LIMIT=45 %command%`):

| Variable | Default | Meaning |
| --- | --- | --- |
| `SR_GAME_DATA` | the game folder given to `make_play_folder.sh` | folder with `default.xex` and `DATA/` (only read) |
| `SR_USER_DATA` | `userdata/` next to the script | saves, achievements and `settings.ini` |
| `SR_ASPECT` | not set | override for this start: `16:10` or `16:9` ([aspect-16-10.md](aspect-16-10.md)) |
| `SR_FPS_LIMIT` | not set | override for this start: frame limit (`--sr_native_fps_limit`; `0` = no limit) |
| `SR_WIDTH`, `SR_HEIGHT` | not set | override for this start: window size (both together) |
| `SR_AUDIO_PACED` | on | `0` = the SDK's original SDL sound output ([audio.md](audio.md)) |

An override wins over the in-game settings for as long as it is set (the log says so); leave it unset to use the
menu. Extra arguments are passed to the game and win over the settings file in the same way. An argument that names
one of the script's own options replaces the script's value (the runtime refuses a command line that names an option
twice: it would then ignore all options). For example `play-superman.sh --sr_skip_intro=false`.

What the script passes to the game:

```
--sr_renderer=native --sr_preset=custom --sr_native_api=vulkan --sr_skip_intro=true --sr_render_scale=100
--sr_native_msaa_samples=1
--sr_rt_shadows=false --sr_character_shadows=false --sr_rt_reflections=false --sr_dlss=off --sr_lsfg=false
--mnk_mode=false --mnk_mouse=false
--game_data_root=<SR_GAME_DATA> --user_data_root=<SR_USER_DATA> --log_file=<play folder>/logs/game-<date>.log
and only when set: --sr_aspect=<SR_ASPECT> --sr_native_fps_limit=<SR_FPS_LIMIT>
--window_width=<SR_WIDTH> --window_height=<SR_HEIGHT>
```

Before the in-game settings existed the script also passed the window size, `--fullscreen`, `--vsync`, the frame
limit, FXAA, anisotropic filtering, `--sr_aspect` and `--sr_native_shadow_quality=1`; those now come from
`settings.ini`.

Other things the script does:

- sets `SDL_VIDEO_DRIVER=x11` (the Vulkan window surface is XCB; in a Wayland session this is XWayland);
- unsets `LD_LIBRARY_PATH` (Steam may pass its own runtime libraries; they are not needed);
- removes leftover guest memory files `/dev/shm/xenia_memory_*` of killed runs that belong to you and that no running
  process uses (each one holds several GB of RAM), before and after the game.

### Test mode (for automated checks)

`SR_PLAY_TEST=1 SR_PLAY_TEST_DIR=<folder>` starts the game inside a headless gamescope (nothing on the screen) and
**without sound by construction**: the silent audio output (`SR_AUDIO_NULL=1`) and no sound server reachable
(PipeWire remote and PulseAudio server pointed at nothing, an empty ALSA configuration, a private runtime folder that
holds only gamescope's socket). Logs and a copy of `userdata/` go to the given folder; the saves in `userdata/` are
never written in this mode. `SR_PLAY_TEST_ENV` may add `VAR=value` pairs for the game.

## Saves

The play folder keeps saves in `userdata/`, with the same layout as `Documents/superman_returns/` of the Windows
version: the profile folder `B13EBABEBABEBABE/` (the runtime's built-in profile) with the game's folder `454107ED/`,
and `achievements/454107ED.toml`. To continue a Windows game, **copy** (never move) those folders into
`<play folder>/userdata/` after making a backup. Under Proton they are in
`compatdata/<app id>/pfx/drive_c/users/steamuser/Documents/superman_returns/`. A save copied this way was loaded in
the tests. Progress made on Linux stays in the play folder.

## Steam (Game Mode)

1. Desktop Mode -> Steam -> Games -> "Add a Non-Steam Game to My Library..." -> Browse.
2. Go to the play folder, set the file type to "All Files", pick `play-superman.sh`, then "Add Selected Programs".
3. In Steam, its Properties: rename it if you like; keep "Start in" = the play folder; under Compatibility do **not**
   force a compatibility tool (no Proton).
4. Back in Game Mode, start it. Expect about 12 s of black screen, then the title screen. Leave Steam's own frame
   limiter off; the game limits itself (pause menu -> GRAPHICS OPTIONS -> FPS LIMIT). Quit with the Steam button ->
   Exit game.
5. To always start in 16:9 whatever the settings say, add `play-superman-16x9.sh` the same way.

Steam Input hands the game its virtual Xbox-style controller, which the runtime reads through SDL3's gamepad
support. Not checked yet: which pad becomes player 1 when several are connected, rumble, and sleep/resume.

## Not covered on Linux

Direct3D 12, DLSS, ray-traced shadows and reflections and the Windows frame generation are Windows only. Co-op split
screen is untested with the Vulkan renderer (the Windows launcher runs co-op on Direct3D 12 only).
