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
- only for the optional settings of section 5: `lld-21` (the linker for ThinLTO) and `llvm-profdata-21` (package
  `llvm-21`, for profile-guided optimisation)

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

### The count register as a local variable (`ctr_as_local`, optional)

The manifest's `ctr_as_local` (default `false`) makes the code generator keep the PowerPC count register (loop
counters, indirect calls) in a C++ local variable of each function that uses it instead of the shared context
structure. The generated code is otherwise the same: compared function by function, all 33,229 game functions are
identical once only the local `ctr` is written back as `ctx.ctr`, no function can read it before writing it, and no
code reads `ctx.ctr` any more. To try it, set `ctr_as_local = true` in `port/superman_returns_manifest.toml` and
build: the build regenerates the code (about 2.5 minutes) and recompiles all of it. Keep a copy of the old
`generated/default` folder if you want to switch back without waiting. What it changed on the Deck:
[performance.md](performance.md#the-count-register-option-ctr_as_local).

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
- On the Deck (4 cores, 6 jobs, `nice -n 10`) a full build takes about 6 minutes (most of it the generated game
  code). Later builds only rebuild what changed.
- The default build uses the SDK's baseline flags (`-O3`, plain x86-64 with SSE4.1 for the game code). Section 5
  lists optional compiler settings; they gave no measurable frame-rate gain on the Deck.

The result is `<build dir>/superman_returns` (about 80 MB). It finds `librexruntime.so` next to itself (RUNPATH
`$ORIGIN`); [packaging.md](packaging.md) puts both into the play folder.

## 5. Optional compiler settings: CPU target, ThinLTO, PGO

All three are **off by default**. They were measured on the Steam Deck (December 2026, see
[performance.md](performance.md#compiler-settings-cpu-target-thinlto-and-pgo-december-2026)): the frame rate did not
change beyond the run-to-run spread, alone or together. They are kept as options for other CPUs and for later.

### CPU target (`SR_CPU_TARGET`, `SR_CPU_TUNE`)

```bash
cmake ... -DSR_CPU_TARGET=x86-64-v3 -DSR_CPU_TUNE=znver2
```

Builds the program's own code (the generated game code, the port, the native renderer, the Vulkan back end) with
`-march=<target> -mno-fma -mtune=<tune>`; `x86-64-v3` + `znver2` is the Steam Deck's AMD Zen 2 (AVX2, BMI2, ...). The
program then needs a CPU with AVX2 (Intel from 2013, AMD from 2015 on). Linux only, Clang or GCC. Empty values (the
default) = the SDK's baseline. `-mno-fma` is always added: the baseline target has no fused multiply-add
instruction, so the compiler never fused a multiply and an add, and it must not start (that changes the rounding of
the game's floating-point results, or the sign of a NaN result when it folds a negation into the fused
instruction). The generated code's explicit fused multiply-adds (`std::fma`) stay calls into the C library, which
uses the CPU's fused instruction itself, as before. The runtime library `librexruntime.so` is the SDK's prebuilt
file and is not affected.

### ThinLTO (`SR_THIN_LTO=ON`)

Link-time optimisation across all files of the program, with `ld.lld` (in the container: the `lld-21` package):

```bash
cmake ... -DSR_THIN_LTO=ON -DSR_THIN_LTO_JOBS=4
```

`SR_THIN_LTO_JOBS` is the number of parallel optimisation jobs at link time (default 4). The link keeps an
incremental cache in `<build dir>/thin-lto-cache`.

### Profile-guided optimisation (`SR_PGO_MODE`)

Three steps: an instrumented build, training runs of the game, the optimised build.

1. The instrumented build, in its own build folder (the program is larger and a little slower; it is only for
   training). Use the same CPU target as the final build:

   ```bash
   cmake -S port -B <training build dir> ... -DSR_PGO_MODE=GENERATE
   cmake --build <training build dir> --parallel 6
   ```

2. Training: put the instrumented `superman_returns` into a copy of the play folder and play the parts that should
   be fast, with `LLVM_PROFILE_FILE` set. The name must contain `%c` (the counters are kept in the file while the
   game runs, so a run that is stopped or killed still leaves a complete profile) and should contain `%p` (one file
   per start):

   ```bash
   LLVM_PROFILE_FILE=<profile dir>/train-%p%c.profraw ./play-superman.sh
   ```

   The tested profile came from four starts: the tutorial street at the 30 limit (new game, the street, the take-off
   and flying), flying over Midtown without a limit (a loaded save), the title flyover benchmark without a limit, and
   a visit of the pause menu's graphics pages. Then merge the files (in the container):

   ```bash
   llvm-profdata-21 merge -o <profile dir>/superman_returns.profdata <profile dir>/*.profraw
   ```

3. The optimised build:

   ```bash
   cmake ... -DSR_PGO_MODE=USE -DSR_PGO_PROFILE=<profile dir>/superman_returns.profdata
   cmake --build <build dir> --parallel 6
   ```

The profile is made by running the game: keep it next to your build, never in the repository. **Retrain after every
program change**: the compiler matches the profile to each function by a hash of its code; a function whose code
changed loses its profile (clang warns that the profile data may be out of date) and is optimised as without PGO.
A new training is steps 1-3 again.

### Build time and size on the Deck (6 jobs, `nice -n 10`, full builds)

| Build | Time | Program |
| --- | --- | --- |
| default (SDK baseline) | 6 min 6 s | 82.3 MB |
| CPU target | 6 min 18 s | 84.0 MB |
| CPU target + ThinLTO | 6 min 33 s (link 2 min 11 s) | 84.3 MB |
| PGO instrumented (CPU target) | 7 min 0 s | 103.3 MB |
| training (four starts) | about 8 min | profile 7.4 MB |
| CPU target + ThinLTO + PGO | 7 min 29 s (link 2 min 28 s) | 84.4 MB |

## 6. Other build modes

- `-DSR_NATIVE=OFF` builds only the old "Xenos" path (the Xbox GPU emulator of the runtime, without the native
  renderer). It builds on Linux and reaches the title screen, but it is much slower; it is kept as a check that the
  code still builds without the native renderer.
- A build with the native renderer can still run the Xenos path with `--sr_renderer=xenos`.
- Direct3D 12, DLSS, ray tracing and the Windows frame generation are not built on Linux.

## 7. Tests

`tests/` has tests that do not need the game (renderer parts, Vulkan, shaders, tools). They come from the original
project, which runs them on Windows. Running the whole set on Linux has not been checked in this fork yet.

## Notes

- Build inside the container; run the game outside it, through the play folder and its start script.
- Builds were made with `nice -n 10` so the Deck stays usable.
- The original author's note on the first SteamOS/Vulkan steps (Portuguese, with an English translation):
  [steamos-vulkan.en.md](../upstream-notes/steamos-vulkan.en.md).
