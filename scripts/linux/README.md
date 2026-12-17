# Linux (Steam Deck / SteamOS): build, play folder and start scripts

The native renderer runs on Linux through its Vulkan back end. These scripts turn a Linux build into a folder that
can be started from Steam (Game Mode) as a non-Steam game, without Proton or Wine.

## 1. Build the game

Needs the ReXGlue SDK 0.10.0 `linux-amd64`, the generated code (`port/generated/default`, rexglue codegen),
Vulkan headers, Microsoft's DirectX-Headers (headers only; the shared capture code names D3D12 types), clang, cmake,
ninja and a Linux DXC with SPIR-V support (it compiles the Vulkan back end's own helper shaders at build time):

```bash
cmake -S port -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH=<sdk>/linux-amd64 -DPython3_EXECUTABLE=/usr/bin/python3 \
  -DSR_NATIVE=RENDERER -DSR_VULKAN_FOUNDATION=ON -DSR_VULKAN_GAME=ON -DSR_VULKAN_HEADERS=/usr/include \
  -DSR_DIRECTX_HEADERS=<DirectX-Headers> -DSR_VULKAN_DXC=<dxc dir>/bin/dxc
cmake --build build-linux
```

The program finds `librexruntime.so` next to itself (RUNPATH `$ORIGIN`).

## 2. Shader tools

The game's shaders are translated on the player's machine, never shipped: the XenosRecomp emitter turns each Xbox 360
shader into HLSL, DXC compiles it to SPIR-V.

```bash
scripts/linux/build_shader_tools.sh     # fetches the pinned emitter source + patches, builds .tools/xenosrecomp/build-linux
```

## 3. Play folder

```bash
scripts/linux/make_play_folder.sh --build build-linux --sdk <sdk>/linux-amd64 \
  --emitter .tools/xenosrecomp/build-linux/XenosRecompCorpus --common .tools/xenosrecomp/src/XenosRecomp/shader_common.h \
  --dxc <dxc dir> --game-data <game folder with default.xex and DATA/> --out <play folder>
scripts/linux/build_shader_library.sh <play folder> <game folder>   # needs the Python module xxhash
```

`build_shader_library.sh` extracts the shader containers from the game's own `DATA/*.AST` and compiles them into
`superman_returns_vulkan.srvk` with the play folder's tools. Shaders the game creates while running are translated
the first time they are seen (`shader_cache/vulkan`, two at a time in the background); running the script again adds
them to the library.

The folder holds: `superman_returns`, `librexruntime.so`, `superman_returns_vulkan.srvk`, `shader_tools/`
(`vulkan/runtime_vulkan_shader.py` and its modules, `vulkan/sr_xenosrecomp`, `vulkan/shader_common.h`,
`dxc` -> `dxc-linux/bin/...` with its `lib/`), `shader_cache/`, `userdata/` (saves), `logs/` and the start scripts.
At run time it needs `/usr/bin/python3` (standard library only) and the system's Vulkan driver; nothing from Steam,
the Windows launcher or a Proton prefix.

## 4. Start scripts

- `play-superman.sh`: 1280x800 fullscreen, 16:10 (`--sr_aspect=16:10`), VSync on, FPS limit 30, FXAA, anisotropic
  filtering 16x, shadow quality 1, MSAA 1, intro skipped, controller input; logs in `logs/` (newest 10 kept).
- `play-superman-16x9.sh`: the same in 16:9.
- Variables: `SR_GAME_DATA`, `SR_ASPECT`, `SR_FPS_LIMIT`, `SR_WIDTH`/`SR_HEIGHT`, `SR_USER_DATA`. Extra arguments
  go to the game; one that names an option of the script replaces the script's own (the runtime refuses a command
  line that names an option twice).
- Saves and settings: `--user_data_root=<play folder>/userdata` (saves in `B13EBABEBABEBABE/454107ED/`, achievements
  in `achievements/454107ED.toml`, the same layout as `Documents/superman_returns` of the Windows build, so saves can be
  copied across). The runtime's own config is `superman_returns.toml` next to the program.
- `SR_PLAY_TEST=1 SR_PLAY_TEST_DIR=<folder>`: test mode for automated checks. No sound by construction (the null
  audio output `SR_AUDIO_NULL=1`, no PipeWire/PulseAudio/ALSA reachable), the game inside a headless gamescope,
  logs and a copy of `userdata/` in the given folder.
- The script removes leftover guest-memory files (`/dev/shm/xenia_memory_*`) of killed runs that no process uses.

## Sound

On Linux the game's audio frames (256 samples, 5.33 ms) are asked for on a steady clock and wait in a short queue
for the SDL device (`src/audio_out/paced_output.h`). The SDK's own SDL output asks for them only when the device takes
a block (1024 samples with SDL's default), so the game mixed four frames back to back; its XMA streams could not keep
up with that burst and now and then a whole frame came out silent (5.33 ms holes, heard as crackling).
`SR_AUDIO_PACED=0` selects the SDK's SDL output again. The log reports the device's block size and, every ~10 s,
the frames played and any device underruns (`paced audio: ...`).

Test only, with `SR_AUDIO_NULL=1`: `SR_AUDIO_SIM_BLOCK=<samples>` replaces the silent output by a simulated device
that takes that many samples per block at the real rate, fed like the real output (`SR_AUDIO_PACED=0`: like the SDK's
SDL output); it logs underruns and the queue every 10 s, and `SR_AUDIO_SIM_WAV=<file>` writes what it would have
played (never played).

## 16:10 switches

`SR_ASPECT_FULL_SCREEN_FILL=0` (test only): full-screen passes drawn after the scene filter (the game's post effects
over a copy of the 16:10 picture: grading, glow, speed blur, tints; and 2D quads over the whole screen while the 3D
scene is behind: fades, flashes, the pause menu's darkening) are centred in the 16:9 box like the rest of the 2D
layer, as before; by default they cover the whole 1280x800 picture. Frame dumps (`SR_VULKAN_DUMP_TRIGGER`) list the
position bounds of inline 2D draws (`pos=`).

## Steam (Game Mode)

Desktop Mode -> Steam -> Games -> "Add a Non-Steam Game" -> Browse -> `play-superman.sh` (file type: all files) ->
Add. In its Properties keep "Start in" = the play folder and do not set a compatibility tool. Game Mode shows it under
Non-Steam. Steam Input hands the game its virtual Xbox-style pad, which the SDK's SDL3 gamepad driver reads.

## Not covered on Linux

Direct3D 12, DLSS, ray-traced shadows/reflections and the Windows frame generation are Windows-only. Co-op split
screen is untested with the Vulkan renderer (the Windows launcher runs co-op on Direct3D 12 only).
