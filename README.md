# Superman Returns for Linux and the Steam Deck

A native Linux port of the Xbox 360 game **Superman Returns** (2006), made by static recompilation. The game's
Xbox 360 code is translated into C++ and built as a normal Linux program. It draws with Vulkan and runs on the
Steam Deck (SteamOS) without Proton or Wine.

This repository is a fork. Almost all of the work comes from the original project and the tools it is built on:

- **[MrPowerUp82/superman_returns_recomp](https://github.com/MrPowerUp82/superman_returns_recomp)**, the original
  project by MrPowerUp82: the recompilation setup, the game-specific fixes, the native renderer with its Direct3D 12
  and Vulkan back ends, the shader tools, the launcher and all the research notes kept in
  [`docs/upstream-notes/`](docs/upstream-notes/README.md).
- **[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)** (v0.10.0): the recompiler and the runtime that the game
  runs on.
- The native renderer started from
  [crazyriddler/rexglue-native-kit](https://github.com/crazyriddler/rexglue-native-kit); the shader translator is
  [zolaware/reblue-XenosRecomp](https://github.com/zolaware/reblue-XenosRecomp) with this project's patches.
- **[AMD FidelityFX Super Resolution 1](https://github.com/GPUOpen-Effects/FidelityFX-FSR)** (FSR 1, MIT license,
  copyright Advanced Micro Devices, Inc.): the upscaler of the render scale setting, AMD's own code in
  [`port/third_party/amd-fidelityfx-fsr1/`](port/third_party/amd-fidelityfx-fsr1/README.md).

What this fork adds: the build, packaging and start scripts for Linux, fixes in the Vulkan back end, the shader
translator and the Linux runtime glue, a 16:10 mode for the Deck screen, an in-game settings screen, smoother sun
shadows with a shadow quality setting, a render scale with AMD FSR 1 and supersampling, and a sound output that does
not crackle in the tests. The Windows
parts of the original project are still in the code but this fork does not document or package them (see
[Windows](#windows)).

## You need your own copy of the game

No game files are included, and none are downloaded. You need the Xbox 360 disc image of Superman Returns, from which
you take `default.xex` and the `DATA/` folder. The game's shaders are translated on your own machine from your own
files.

This port was made for this version of the game:

- Xbox 360 Title ID `454107ED`, Media ID `64A4002A`, XEX version `0.0.0.1`
- SHA-256 of `default.xex`: `C8F243ACD99DE9A91F5AE4F409721C0E954E3D5EB96861419D3DA07B8106DB2B`
- The disc has `default.xex` and 12 `.AST` files in `DATA/`.

## License

This repository has **no license file**, and neither has the original project. That means the rights of the
original authors apply: GitHub's terms let you view and fork it, but there is no permission to redistribute the code
or builds made from it. This fork does not add a license. Superman Returns itself belongs to its rights holders.
Third-party code inside the repository keeps its own license (for example AMD's FSR 1 headers: MIT, with the license
text next to them).

## Status (December 2026)

Experimental. It starts, reaches the title screen and gameplay, and loads a save from the Windows version, but most
of the game has not been played on Linux yet.

Checked on a Steam Deck (silent automated runs; details in [docs/linux/performance.md](docs/linux/performance.md)):

- the title screen, the title-screen city flyover (the game's own benchmark scene), the attract video;
- a new game up to the tutorial street: the pause menu, the tutorial's screen effect and the scripted take-off with
  the radial speed blur, in 16:9 and 16:10;
- loading a save copied from the Windows version (it starts on a rooftop in Midtown);
- the sound path, through a silent stand-in for the sound device (no sound was played).

One short hands-on test reached gameplay (flying, a fight, the pause menu). It found crackling sound and screen
effects that stopped at the edges of the 16:9 area in 16:10. Both are fixed in the code since then; the fixed sound
has **not** been heard through a speaker yet.

The in-game settings screen (pause menu -> GRAPHICS OPTIONS) was driven with the game's own test pad: every line
changed, saved, and taken again at the next start. The HUD at the real screen edges in 16:10 was checked in the
tutorial street, the Jor-El message, the take-off, flying over Midtown from a loaded save, the pause menu and the
settings screen. The sun shadows (the fixed blur and the three shadow quality levels) were checked over Midtown in
daylight from a loaded save and in the tutorial street at night ([docs/linux/shadows.md](docs/linux/shadows.md)).
The render scale (50 to 200 %, AMD FSR 1, bilinear, supersampling) was checked the same way in Midtown, the tutorial
street, its pause menu and screen effects, the title flyover, in 16:10 and 16:9, with each shadow quality, and changed
from the settings screen while playing ([docs/linux/render-scale.md](docs/linux/render-scale.md)). MSAA 2x and 4x
were checked in Midtown and the tutorial street (with its pause menu and screen effects), in 16:10 and 16:9, with
each shadow quality, at 75 % and 150 % render scale, and set from the settings screen
([docs/linux/antialiasing.md](docs/linux/antialiasing.md)).

Not checked yet: missions beyond the tutorial start, in-engine cutscenes, the kryptonite fight, saving, co-op, sleep
and resume, a docked Deck on an external screen, and starting from Desktop Mode.

## What works on Linux today

| Feature | How it is set today |
| --- | --- |
| Vulkan renderer (the project's native renderer, no Xbox GPU emulation) | always on in the start scripts (`--sr_renderer=native --sr_native_api=vulkan`) |
| In-game settings, with the controller, saved in `userdata/settings.ini` | pause menu -> GRAPHICS OPTIONS ([docs/linux/settings-menu.md](docs/linux/settings-menu.md)) |
| Resolution and display mode (fullscreen or windowed) | in-game settings (after a restart); default 1280x800 fullscreen |
| 16:10 picture on the whole 1280x800 Deck screen (menus, title and videos stay 16:9 in the middle), or the original 16:9 | in-game settings (after a restart); default 16:10. `play-superman-16x9.sh` always starts in 16:9 |
| In 16:10: the gameplay HUD at the real top and bottom of the screen, or in the 16:9 area with the menus | in-game settings, HUD (at once); default screen edges |
| Frame limit 30 / 45 / 60 / 90 / 120 / unlimited | in-game settings (at once); default 30 |
| VSync | in-game settings (at once); default on |
| FXAA | in-game settings (at once); default on |
| MSAA 2x / 4x for the 3D picture (the HUD stays single-sample) | in-game settings (after a restart); default off ([docs/linux/antialiasing.md](docs/linux/antialiasing.md)) |
| Render scale 50-200 % for the 3D picture (HUD and menus always at full size): below 100 % upscaled with AMD FSR 1 or bilinear, above 100 % supersampling | in-game settings, RENDER SCALE, UPSCALER, FSR 1 SHARPNESS (at once); default 100 % ([docs/linux/render-scale.md](docs/linux/render-scale.md)) |
| Texture filtering: trilinear or 2x-16x anisotropic | in-game settings (after a restart); default 16x |
| Shadow quality: low (the game's 640x640 shadow maps), medium (1280x1280), high (2560x2560) | in-game settings (after a restart); default medium ([docs/linux/shadows.md](docs/linux/shadows.md)) |
| FPS counter | in-game settings (at once); default off |
| Paced sound output (steady 5.33 ms clock) | default on Linux; `SR_AUDIO_PACED=0` = the SDK's original SDL output |
| Saves | `userdata/` next to the start script, or `SR_USER_DATA`; same layout as the Windows version |
| Start scripts and a Steam entry | `play-superman.sh` added to Steam as a non-Steam game |
| The game's own benchmark | `--sr_benchmark=true` ([docs/linux/game-options.md](docs/linux/game-options.md)) |

Not available on Linux today:

- **SMAA**: not in the port (FXAA, MSAA and supersampling are). What it would need is in
  [docs/linux/antialiasing.md](docs/linux/antialiasing.md#not-available).
- The Direct3D 12 renderer's MSAA option `--sr_native_msaa_samples` (the game's own multisampled surfaces) and
  `--sr_native_bloom_quality`: the Vulkan renderer accepts only `1` for both; any other value stops the game with a
  message. The Vulkan renderer's MSAA is `--sr_native_scene_msaa` (the MSAA line of the in-game settings).
- Ray-traced shadows and reflections, DLSS and the Windows frame generation: Direct3D 12 / Windows only.

## Play on the Steam Deck

There is **no ready-made download yet**. You build the game yourself (on the Deck, in a container) and put it into a
"play folder" with its start scripts. A single-file AppImage is planned.

1. Build it: [docs/linux/building.md](docs/linux/building.md) (toolchain, SDK, code generation, the program) and
   [docs/linux/shader-tools.md](docs/linux/shader-tools.md) (the shader translator and DXC).
2. Make the play folder and its shader library from your game files:
   [docs/linux/packaging.md](docs/linux/packaging.md).

   ```bash
   scripts/linux/make_play_folder.sh --build <build dir> --sdk <SDK>/linux-amd64 \
     --emitter .tools/xenosrecomp/build-linux/XenosRecompCorpus \
     --common .tools/xenosrecomp/src/XenosRecomp/shader_common.h \
     --dxc <DXC dir> --game-data <game folder> --out <play folder>
   scripts/linux/build_shader_library.sh <play folder> <game folder>
   ```

3. Add it to Steam: Desktop Mode -> Steam -> Games -> "Add a Non-Steam Game to My Library..." -> Browse -> pick
   `<play folder>/play-superman.sh` (set the file type to "All Files") -> "Add Selected Programs". In its
   Properties keep "Start in" = the play folder and do **not** set a compatibility tool (no Proton).
4. Start it from Game Mode. The first picture takes about 12 seconds. Quit with the Steam button -> Exit game.
5. Settings: during play press START, then GRAPHICS OPTIONS (up/down to choose, left/right to change, B back).

To use saves from the Windows version, copy (do not move) the folder `B13EBABEBABEBABE/` and, if you like,
`achievements/` from `Documents/superman_returns/` of the Windows install (inside its Proton prefix:
`pfx/drive_c/users/steamuser/Documents/superman_returns/`) into `<play folder>/userdata/`. Make a backup first.

Settings: [docs/linux/settings-menu.md](docs/linux/settings-menu.md) (the in-game screen) and
[docs/linux/packaging.md](docs/linux/packaging.md#start-scripts) (overrides). Problems:
[docs/linux/troubleshooting.md](docs/linux/troubleshooting.md).

## Build on Linux (short version)

The full steps are in [docs/linux/building.md](docs/linux/building.md). In short, inside an Ubuntu 26.04 container
(distrobox) with clang, cmake, ninja, Python 3 and the Vulkan and X11/XCB development headers:

1. ReXGlue SDK 0.10.0 `linux-amd64` from the SDK's releases.
2. Code generation from your `default.xex`: put the game into `game/` and run
   `<SDK>/linux-amd64/bin/rexglue codegen superman_returns_manifest.toml` in `port/`.
3. Configure and build with `-DSR_NATIVE=RENDERER -DSR_VULKAN_FOUNDATION=ON -DSR_VULKAN_GAME=ON`, Microsoft's
   DirectX-Headers (headers only) and a Linux DXC. A CPU target, ThinLTO and profile-guided optimisation are
   optional and off ([building.md, section 5](docs/linux/building.md#5-optional-compiler-settings-cpu-target-thinlto-pgo)).
4. Build the shader translator: `scripts/linux/build_shader_tools.sh`.
5. Make the play folder and the shader library (above).

## Known issues

- The paced sound output has only been checked with a silent stand-in device. If the sound is worse than before,
  start the game with `SR_AUDIO_PACED=0` (Steam: Properties -> Launch Options `SR_AUDIO_PACED=0 %command%`).
- The first time the game shows something new, a shader may have to be made: about 0.2 s each, two at a time, so a
  short hitch. Running `build_shader_library.sh` again adds those shaders to the library.
- 16:10 works only with the Vulkan renderer (the Direct3D 12 renderer keeps 16:9). Menus, the title screen and
  videos stay in the 16:9 area in the middle; the HUD goes to the screen edges (or stays in the middle with the
  setting HUD: 16:9 AREA). A full-screen textured 2D overlay, if the game draws one, would be stretched by 11 % in
  height. Co-op split screen is laid out for 16:9.
- 45 FPS does not hold yet (40.5-40.7 FPS in the benchmark scene), and in gameplay the game stays at about 28-30 FPS
  whatever the limit; 30 is the steady choice on the Deck's 90 Hz screen. Without a limit the speed varies and the
  first city load shows long frames.
- Shadow quality HIGH is too heavy for the Deck in the street (about 24 FPS in the tutorial street); MEDIUM, the
  default, keeps 30. The runtime's own Xbox GPU emulator (`--sr_renderer=xenos`, `-DSR_NATIVE=OFF`) draws the sun
  shadows wrongly (almost everything in shadow), so it is not a reference for them.
- Before the in-game settings the Linux build ignored `--vsync` (the option did not exist on Linux) and always
  presented without VSync. VSync is now a real setting, on by default.
- A killed game leaves its 4.8 GB guest memory file in `/dev/shm`; the start script removes such files the next time.

## Game-specific fixes from the original project

- **Audio hang and crash after 1-2 minutes in 3D scenes** ([`port/src/xma_fixes.cpp`](port/src/xma_fixes.cpp)): the
  game's audio mixer waits for the XMA decoder without a timeout. Under the runtime's XMA emulation some contexts
  never deliver samples (the context was already released, or its output buffer is marked full), so the audio thread
  hung, the 1 MB command queue (`sub_8264C540`) stopped being drained and overflowed into the heap. A mid-function
  hook at `0x826595B8` re-enables the context, and moves the mixer on to the next stream when the context is
  released, when a kick changes nothing (no input or a full output buffer), or when it delivers nothing within 1 ms
  ([original note in English](docs/upstream-notes/xma-audio-takeoff-fix-2026-10-27.en.md)).
- **Stutter when Jor-El starts speaking** (same hook): the runtime's `XMAEnableContext` decodes at once, so a context
  without input data (Jor-El's voice streams from the disc) delivers nothing while the mixer waits. The hook now
  gives up as soon as a kick makes no progress instead of waiting up to 4 ms per stream.
- **XMA drain**: the runtime drains already-decoded XMA PCM when the input ends, respecting space and padding, and
  returns when there is no progress (original note:
  [xma-pending-drain (English)](docs/upstream-notes/xma-pending-drain-2026-10-30.en.md)).
- **Function boundaries**: hints for functions that ReXGlue's static analysis does not find are in
  [`port/superman_returns_manifest.toml`](port/superman_returns_manifest.toml). Most were found by
  [`tools/analysis/find_missing_funcs.py`](tools/analysis/find_missing_funcs.py), which looks for vtable thunks and
  small functions. The generated code has no `REX_FATAL`.
- **Drawing above 30 FPS**: only the drawing is unlocked; the game world keeps its own 30 updates a second
  ([note](docs/upstream-notes/xenia-canary-fps-unlock-2026-10-27.en.md)).

Linux-specific fixes of this fork are described in the [docs/linux/](docs/linux/) pages.

## Documentation

| Page | What it covers |
| --- | --- |
| [docs/linux/building.md](docs/linux/building.md) | toolchain, SDK, code generation, configure and build, optional compiler settings (CPU target, ThinLTO, PGO) |
| [docs/linux/shader-tools.md](docs/linux/shader-tools.md) | the shader translator, the Linux DXC, the shader library and the runtime cache |
| [docs/linux/settings-menu.md](docs/linux/settings-menu.md) | the in-game settings screen (GRAPHICS OPTIONS), its file and what applies when |
| [docs/linux/packaging.md](docs/linux/packaging.md) | the play folder, the start scripts and their overrides, Steam |
| [docs/linux/aspect-16-10.md](docs/linux/aspect-16-10.md) | how the 16:10 mode works and its switches |
| [docs/linux/shadows.md](docs/linux/shadows.md) | how the game draws its sun shadows, the blur fix and the shadow quality setting |
| [docs/linux/render-scale.md](docs/linux/render-scale.md) | the render scale, AMD FSR 1 and supersampling: settings, how it works, limits |
| [docs/linux/antialiasing.md](docs/linux/antialiasing.md) | FXAA, MSAA and supersampling: what the game asks for, how MSAA works, pictures and cost |
| [docs/linux/audio.md](docs/linux/audio.md) | the paced sound output and the test switches |
| [docs/linux/performance.md](docs/linux/performance.md) | what was measured on the Deck, and the plan toward 90 FPS |
| [docs/linux/motion-smoothing.md](docs/linux/motion-smoothing.md) | the pictures between the world's 30 steps: what the game blends, the motion smoothing switch, limits |
| [docs/linux/troubleshooting.md](docs/linux/troubleshooting.md) | logs, fallbacks, common problems |
| [docs/linux/game-options.md](docs/linux/game-options.md) | benchmark, costumes, texture dump and replace, keyboard, other options |
| [docs/upstream-notes/](docs/upstream-notes/README.md) | the original author's research notes (mostly Portuguese) with an English index |

## Windows

The Windows build (`build.cmd`, the Direct3D 12 back end, DLSS, ray tracing, the .NET launcher in `launcher/`,
`run.cmd` and the release tools) comes from the original project. It stays in the code so that updates from the
original project can still be merged, but this fork does not document, test or package it. For Windows, use the
[original project](https://github.com/MrPowerUp82/superman_returns_recomp).

## Repository layout

- `port/`: the CMake project and the ReXGlue manifest; `port/src/native_renderer/` is the native renderer,
  `port/src/graphics/vulkan/` its Vulkan back end, `port/src/platform/` the Linux glue, `port/src/audio_out/` the
  Linux sound outputs.
- `scripts/linux/`: building the shader tools, the play folder, the shader library, and the start scripts.
- `tools/`: helper scripts of the original project (see [tools/README.md](tools/README.md); most are for Windows).
- `tests/`: tests that do not need the game.
- `docs/linux/`: Linux documentation. `docs/upstream-notes/`: the original notes and the original browser installer
  page.
- `launcher/`: the Windows launcher (from the original project, not used on Linux).
- Not in Git: `game/` (your game files), `.tools/` (downloaded tools), `port/generated/` (the generated C++).
