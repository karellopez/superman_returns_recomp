# Native Vulkan pre-shaders

*English translation of [vulkan-preshaders.md](vulkan-preshaders.md), a note by the original author of the project (Portuguese). The original is the reference if they differ.*

The renderer loads `superman_returns_vulkan.srvk` from next to `superman_returns.exe`.
The library contains the original containers and the SPIR-V with the requirements
and interfaces used by Vulkan. A recognized shader is ready immediately;
a missing shader keeps using the runtime compiler. Invalid files
are rejected as a whole, with a diagnostic in the log and runtime compilation.
D3D12 keeps using its own `.srsl` library and its own tools.

## In the browser installer

Select your ISO or folder and keep **Generate and include Vulkan pre-shaders in
the package** checked. The page reads the `.AST` files in chunks, translates them
with this project's fixed XenosRecomp and compiles them with DXC in WebAssembly,
in a worker. Progress and cancellation are visible. The game files are not sent
to the server. The package includes the library and a report; you can also save
only the `.srvk` and put it next to the executable. To update the build with new
pre-shaders, select the game again; without generation, the update can still be
done without the game files.

Generation in the browser finds uncompressed containers in `DATA/*.AST`:
on the local game, it found and compiled **160 shaders, with no failures**. It
does not yet decompress the XEX executable or reproduce shaders created
dynamically by the game. Those sources stay with the runtime. Driver pipelines
are GPU-specific and are still compiled/cached by the game: pre-shaders do not
remove all stutter, nor do they change the sustained FPS by themselves.

The library is only used by builds with this support; earlier builds ignore
the `.srvk`. The page and an updated build need to be published together.

## Local generation

To extract the corpus, build the emitters and generate the D3D12 and Vulkan
libraries, installing them next to each executable in `port/out/build`:

```powershell
powershell -File tools/shaders/build_corpus.ps1
```

Use `-DumpDir <pasta>` to include specific dumps. `-NoSpirv` skips the Vulkan
generation. To regenerate only the Vulkan library from an existing corpus:

```powershell
powershell -File tools/build_vulkan_m2.ps1 -EmitterOnly
python tools/shaders/make_vulkan_preshaders.py --install port/out/build/win-amd64-release
python tools/shaders/verify_vulkan_preshaders.py artifacts/shaders/superman_returns_vulkan.srvk
```

The local corpus with runtime dumps has 462 containers: **372 accepted and 90 with
failures in the already existing translator/compiler**. Generation writes the valid
part and a failure report, and returns 1 when coverage is partial. It does not turn
failures into substitute shaders. The generated data stays in `artifacts/` and in
the executable's local folder; it does not go into Git or into the public build ZIP.

## WebAssembly tools

`docs/wasm/` contains only compilers and the support header, with no game
shaders. Reproducing the emitter requires Emscripten 4.0.23 installed in `.tools/emsdk`:

```powershell
powershell -File tools/shaders/build_wasm.ps1
node tools/shaders/generate_wasm_preshaders.mjs game
python tools/shaders/verify_vulkan_preshaders.py artifacts/shaders/wasm/superman_returns_vulkan.srvk
node --test tests/web/vulkan-preshaders.test.mjs
```

The emitter uses the isolated tree from `prepare_vulkan_emitter.py`, with the same
ABI fixes as the runtime. The generic WebAssembly DXC comes from
[ShadowDusk](https://github.com/kaltinril/ShadowDusk/tree/c3768aa53f54257ba5a14a7dea185227150e0499/.wasm-build),
with the revision and SHA-256 pinned by the script. It is DXC 1.7.2212; the local
runtime uses DXC 1.9. Both receive the same arguments from `vulkan_contract.py` and
produce SPIR-V for Vulkan 1.1. No binary identity between these versions is claimed.
The Python verification rebuilds each result from the SPIR-V to check the
reflection produced in JavaScript independently. The licenses and provenance
are in [wasm/README.md](wasm/README.md).

The local in-browser generation flow was inspired by the
[NFSMW-NX installer](https://stevensnd.github.io/nfsmw-nx-installer/) and its
[shader documentation](https://github.com/StevensND/nfsmw-nx/blob/main/docs/shaders.md).
This project's emitter, compile options and library format are its own:
the NFSMW-specific shader modules are not used.

## SRVKLIB v1 format

Little-endian integers. Header: magic `SRVKLIB\0` (8 bytes), version u32 = 1,
count u32 and FNV-1a 64 of the body. Each entry: stage u32 (0 VS, 1 PS), container
size u32, result size u32, reserved u32 = 0, the container and the SVR3 v1 result.
SVR3 carries requirements, interfaces and SPIR-V. The lookup compares
stage and **all the original bytes**; hash collisions do not mix up shaders.
Limits: library 256 MiB, 16,384 entries, container 1 MiB, result 17 MiB.
Incompatible ABI changes require a new format version and regeneration.
