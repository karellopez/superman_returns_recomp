# Building on Linux

These are the steps used for the tested Steam Deck builds. They build the game program with the native renderer and
its Vulkan back end. Paths in `<angle brackets>` are placeholders for your own folders.

The shader tools (the translator and DXC) have their own page: [shader-tools.md](shader-tools.md). Packaging the
result into a folder you can start from Steam: [packaging.md](packaging.md).

## 1. Toolchain

The tested builds ran in an Ubuntu 26.04 container made with distrobox on SteamOS (nothing was installed on SteamOS
itself). The container had at least these packages:

- `clang-21` (clang 21.1.8), `cmake` (4.2.3), `ninja-build` (1.13.2), `git`
- `python3` (Python 3 standard library; the build uses `/usr/bin/python3`)
- `libvulkan-dev`, `libvulkan1`, `libx11-dev`, `libxcb1-dev`

The game program itself then runs on SteamOS outside the container: it needs only `librexruntime.so` (copied next to
it) and libraries that SteamOS already has (Vulkan, X11/XCB, Wayland client, PipeWire/PulseAudio/ALSA, udev, D-Bus).

Other downloads (none of them are stored in this repository):

- **ReXGlue SDK 0.10.0, `linux-amd64`**: `rexglue-sdk-0.10.0-linux-amd64.zip` from the
  [v0.10.0 release](https://github.com/rexglue/rexglue-sdk/releases/tag/v0.10.0). It brings the `rexglue` tool (code
  generation), `librexruntime.so` and its headers. The project pins this version (`sdk_version = "0.10.0"` in
  `port/superman_returns_manifest.toml`).
- **Microsoft DirectX-Headers** v1.621.0 (MIT, headers only):
  `https://github.com/microsoft/DirectX-Headers/archive/refs/tags/v1.621.0.tar.gz`. The shared capture code names
  Direct3D 12 types; on Linux nothing of Direct3D 12 runs.
- **A Linux DXC with SPIR-V support**: see [shader-tools.md](shader-tools.md#dxc). The build compiles the Vulkan back
  end's own helper shaders with it.

## 2. The game files

Extract `default.xex` and `DATA/` from your disc image into `game/` at the root of the repository (or make `game` a
link to the folder that has them). `game/` is ignored by Git. The game files are only read.

## 3. Code generation

The recompiler turns `default.xex` into C++ (about 150 MB in about 300 files; 93 s on the Deck):

```bash
cd port
<SDK>/linux-amd64/bin/rexglue codegen superman_returns_manifest.toml
```

The output goes to `port/generated/default/` (ignored by Git; do not edit it by hand: game fixes belong in the
manifest or in `port/src/`). The CMake build also runs this step by itself when one of its inputs (listed in
`port/generated/default/codegen.d`, for example the manifest) has changed since the last code generation
(`port/generated/rexglue.cmake`).

## 4. Configure and build

```bash
cmake -S port -B <build dir> -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_PREFIX_PATH=<SDK>/linux-amd64 -DPython3_EXECUTABLE=/usr/bin/python3 \
  -DSR_NATIVE=RENDERER -DSR_VULKAN_FOUNDATION=ON -DSR_VULKAN_GAME=ON -DSR_VULKAN_HEADERS=/usr/include \
  -DSR_DIRECTX_HEADERS=<DirectX-Headers-1.621.0> -DSR_VULKAN_DXC=<DXC dir>/bin/dxc-linux
cmake --build <build dir> --parallel 6
```

- `SR_NATIVE=RENDERER` builds the native renderer; `SR_VULKAN_FOUNDATION=ON` and `SR_VULKAN_GAME=ON` build its
  Vulkan back end, the only one that runs on Linux.
- `SR_DIRECTX_HEADERS` must point at a folder that has `include/directx/d3d12.h`.
- `SR_VULKAN_DXC` is the DXC program used for the helper shaders.
- On the Deck (4 cores, 6 jobs, `nice -n 10`) the generated game code takes about 4.5 minutes the first time; the
  port's own code about one more minute. Later builds only rebuild what changed.

The result is `<build dir>/superman_returns` (about 80 MB). It finds `librexruntime.so` next to itself (RUNPATH
`$ORIGIN`); [packaging.md](packaging.md) puts both into the play folder.

## 5. Other build modes

- `-DSR_NATIVE=OFF` builds only the old "Xenos" path (the Xbox GPU emulator of the runtime, without the native
  renderer). It builds on Linux and reaches the title screen, but it is much slower; it is kept as a check that the
  code still builds without the native renderer.
- A build with the native renderer can still run the Xenos path with `--sr_renderer=xenos`.
- Direct3D 12, DLSS, ray tracing and the Windows frame generation are not built on Linux.

## 6. Tests

`tests/` has tests that do not need the game (renderer parts, Vulkan, shaders, tools). They come from the original
project, which runs them on Windows. Running the whole set on Linux has not been checked in this fork yet.

## Notes

- Build inside the container; run the game outside it, through the play folder and its start script.
- Builds were made with `nice -n 10` so the Deck stays usable.
- The original author's note on the first SteamOS/Vulkan steps (Portuguese, with an English translation):
  [steamos-vulkan.en.md](../upstream-notes/steamos-vulkan.en.md).
