# Shader tools on Linux

The game's shaders are Xbox 360 GPU programs stored in the game's `DATA/*.AST` files. The Vulkan renderer cannot use
them directly: each one is translated to HLSL by an emitter (XenosRecomp) and compiled to SPIR-V by DXC. No translated
shader is shipped with this repository: they are made on your machine from your game files.

There are three places where shaders come from at run time:

1. **The shader library** `superman_returns_vulkan.srvk` next to the program: made once from your game files.
2. **The runtime cache** `shader_cache/vulkan/`: shaders the game builds while running (they are not in the data
   files) are translated the first time they appear and kept here.
3. **The helper shaders** of the Vulkan back end itself (composition, UI, depth resolve, EDRAM alias, FXAA): compiled
   at build time by `SR_VULKAN_DXC` (see [building.md](building.md)).

## The emitter (XenosRecomp)

```bash
scripts/linux/build_shader_tools.sh
```

- Fetches the pinned [zolaware/reblue-XenosRecomp](https://github.com/zolaware/reblue-XenosRecomp) source (commit
  `339af41`, MIT) and its dependencies fmt 12.1.0 (MIT) and xxHash v0.8.3 (BSD-2) with git into
  `.tools/xenosrecomp/` (ignored by Git), through `tools/shaders/fetch_xenosrecomp.py`. Needs network once.
- Applies the project's patches from `tools/shaders/xenosrecomp/patches/` (36 patches; the Vulkan buffer layout check
  of `tools/shaders/prepare_vulkan_emitter.py` must pass). When the patch set changes (for example after an update
  that adds a patch), the script fetches and patches the source again; then rebuild the play folder's shader tools
  and its shader library (`make_play_folder.sh`, `build_shader_library.sh`): results made by an older emitter or
  header are not reused (the cache key includes both).
- Builds `.tools/xenosrecomp/build-linux/XenosRecompCorpus` with cmake, ninja and clang++ (about 12 s on the Deck).
  The header the translated shaders include is `.tools/xenosrecomp/src/XenosRecomp/shader_common.h`.

## DXC

You need a Linux DXC with SPIR-V support: the program and `libdxcompiler.so` (plus `libdxil.so` if your copy has
it), laid out like this:

```
<DXC dir>/bin/dxc-linux      (or bin/dxc)
<DXC dir>/lib/libdxcompiler.so
<DXC dir>/lib/libdxil.so
```

- **Tested:** `dxc-linux`, `libdxcompiler.so` and `libdxil.so` from
  [renderbag/dxc-bin](https://github.com/renderbag/dxc-bin) (the DXC that XenosRecomp uses as a submodule; in that
  repository they are in `bin/x64/` and `lib/x64/`, copy them into `bin/` and `lib/`). It reports itself as
  `libdxcompiler.so: 1.8(dev;4662-416fab6b)` and runs on SteamOS directly (it finds its library through RPATH
  `$ORIGIN/../lib`).
- **Not tested:** Microsoft's official Linux release of
  [DirectXShaderCompiler](https://github.com/microsoft/DirectXShaderCompiler/releases) (it has `bin/dxc` and
  `lib/libdxcompiler.so`). The scripts accept `bin/dxc`, but no build or run has used it yet.

`scripts/linux/make_play_folder.sh` copies DXC into the play folder as `shader_tools/dxc-linux/` and links
`shader_tools/dxc` to it (the name the program looks for).

## The shader library

```bash
scripts/linux/build_shader_library.sh <play folder> <game folder>
```

1. `tools/shaders/extract_shaders.py` finds the shader containers in the game's `DATA/*.AST` (only read). It needs
   the Python module `xxhash` (Ubuntu package `python3-xxhash`, or `pip install --user xxhash`); it uses it only to
   name the extracted files.
2. Shaders that the play folder had to translate at run time (`shader_cache/vulkan/runtime_requests/*/shader.*.bin`)
   are added, so they are ready next time.
3. `tools/shaders/make_vulkan_preshaders.py` translates and compiles every container with the play folder's own
   emitter and DXC into `superman_returns_vulkan.srvk`.

Measured on the Deck: the data files hold 160 unique shader containers (60 vertex, 100 pixel); all 160 compiled, none
failed, in 13 s (4 at a time). A first run of the title screen met 37 more shaders that the game builds while
running, and the attract video 2 more; after adding them the library had 199 shaders, and later runs of the title,
the attract video and the benchmark (16:9 and 16:10) made no shader at run time.

The library and the cache are made from the game's data: never commit or share them.

## Shaders made while playing

A shader that is in neither the library nor the cache is made the first time it is drawn:
`shader_tools/vulkan/runtime_vulkan_shader.py` (Python 3, standard library only, `/usr/bin/python3` of SteamOS) runs
the emitter and DXC. Measured: about 0.17 s per shader (0.13-0.39 s), two at a time. The frame that needs it waits,
so it shows as a short hitch the first time; the very first title frame of a cold run waited 2.8 s for its batch.

- Results are kept in `shader_cache/vulkan/` next to the program. Each finished result is stamped with the tools it was
  made with (interpreter, scripts, emitter, `shader_common.h`, DXC: path, size, time). While the stamp matches, the
  next start uses the result directly without starting Python. `SR_VULKAN_SHADER_RESULT_REUSE=0` turns this off
  (each cached shader then goes through the script again, which reads the same cache).
- Running `build_shader_library.sh` again moves such shaders into the library.
- `SR_VULKAN_SKIP_FAILED_SHADERS=1` (diagnostic, off by default): a draw whose shader failed to compile is dropped
  instead of stopping the renderer.
- The GPU driver's own pipeline cache is also kept under `shader_cache/vulkan/`.

## What is in the play folder

```
shader_tools/vulkan/runtime_vulkan_shader.py   and its modules (compile_vulkan.py, spirv_metadata.py,
                                               validate_vulkan_corpus.py, vulkan_contract.py, vulkan_global_contract.py)
shader_tools/vulkan/sr_xenosrecomp             the emitter (XenosRecompCorpus)
shader_tools/vulkan/shader_common.h
shader_tools/dxc-linux/bin/, lib/              DXC
shader_tools/dxc -> dxc-linux/bin/...
superman_returns_vulkan.srvk                   the library
shader_cache/vulkan/                           the runtime cache
```

## Background

The original project translates shaders the same way on Windows (Python + DXC through the launcher, or in the browser
with WebAssembly on its installer page). Its note on the Vulkan shader library:
[vulkan-preshaders.en.md](../upstream-notes/vulkan-preshaders.en.md) (English translation).
