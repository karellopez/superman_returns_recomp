# tools/

Helper scripts of the project. Run them from the repository root (for example
`powershell -File tools\bench\bench_api.ps1 ...`).

> Most of these tools come from the original project and were written for Windows (PowerShell, Visual Studio, the
> Windows build). This fork does not use or test the PowerShell tools. The Linux scripts are in
> [`scripts/linux/`](../scripts/linux/README.md); of the tools below, the Linux build uses the Python shader tools in
> `shaders/` (through `scripts/linux/`) and `analysis/frame_timeline_report.py`.

## Root of `tools/`: build, prepare and publish

They are here because `build.cmd`, the CMake files and the code call them by path.

| Script | What it is for |
| --- | --- |
| `dev_env.ps1` | Loads the Visual Studio environment and the project's clang/cmake/ninja into the PowerShell session (`. .\tools\dev_env.ps1`), to build the tests. |
| `setup_gpu_source.ps1` | Downloads the graphics code of ReXGlue v0.10.0 into `.tools/`; the native renderer needs it. |
| `setup_vulkan.ps1`, `setup_lsfg.ps1` | Download the Vulkan headers v1.3.290 into `.tools/vulkan-headers`. They are almost the same; each is referenced by one CMake file (Vulkan and LSFG). |
| `build_launcher.ps1` | Builds the WPF (.NET) launcher into the game folder and mirrors it in `artifacts/launcher`. |
| `build_vulkan.ps1`, `build_vulkan_m2.ps1` | Build the standalone Vulkan base and prepare the M2 shader emitter (XenosRecomp). |
| `verify_vulkan_m3.ps1` | Runs the native, Vulkan and texture suites, the shader scripts and the launcher tests. |
| `native_validate.ps1` | Validation script for the native renderer on your machine ([`docs/upstream-notes/native-port-plan.md`](../docs/upstream-notes/native-port-plan.md)). |
| `package_release.ps1`, `publish_release.ps1` | Build the distribution ZIP and publish it (the `builds` branch and a GitHub release). Publishing is deliberate. |
| `clean.ps1` | Deletes what is generated and can be made again (see below). |
| `shaders/` | Shader corpus: extraction, translation, packaging and validation (`build_corpus.ps1` is the entry point on Windows). |
| `release/` | Files that go into the Windows distribution package (LEIAME, notices, start scripts). |

## `bench/`: measure performance

| Script | What it is for |
| --- | --- |
| `bench_api.ps1` | Runs `bench.ps1` with the arguments the launcher passes for an API (`-Api vulkan` or `d3d12`); `-Profile` turns on the Vulkan profile and `-Timeline` records the per-frame timeline and prints the limiting stage; `-Timeline -TimelineDetail` also turns on the fine counters of the game thread's front end (`SR_FRAME_TIMELINE_DETAIL=1`). It is the starting point. |
| `bench.ps1` | Starts the game, begins a new game and measures FPS standing still and moving. It only measures with the gameplay HUD visible. Lines in `logs/bench_results.csv`. |
| `bench_hud.ps1` | HUD detection (two thin bars, blue and red) used by `bench.ps1`; test in `tests/tools/test_bench_hud.ps1`. |
| `image_gate.ps1`, `image_gate_lib.ps1` | Image gate: compares the screenshot taken when the HUD is detected (`logs/bench_<Name>_start.png`) with the local reference `artifacts/golden/start.png` in two layers: global PSNR + histogram distance, loose (>= 17 dB, <= 0.40; they only catch a black or scrambled frame), and fixed regions as fractions of the image (HUD logo, blue and red HUD bars, Superman's cape) by mean colour difference, chromaticity (R/G/B ratios; catches swapped channels and hue changes even in the dark scene) and, for the logo, PSNR. The camera angle at the start of the level varies between runs, so the background is not compared closely. Limits calibrated with 8 good screenshots and checked with negatives (permuted channels, black, HUD/character removed, rotated hue). `bench_api.ps1 -Gate record` writes the reference on a good build; `-Gate check` compares and writes the per-region values to `logs/bench_gate.csv` (with a header). It does not catch differences of a few pixels in the scenery. Test in `tests/tools/test_image_gate.ps1`. |
| `vulkan_profile_summary.ps1` | Summarises a log written with `SR_VULKAN_PROFILE=1`: cost per stage of recording and of the texture capture. |
| `post_effects_check.ps1`, `post_effects_trace.py` | A/B test of `sr_post_effects` (bloom and light rays). |
| `render_scale_check.ps1` | Compares 100, 75 and 50% internal resolution. |
| `bisect_codegen_flags.ps1` | Tests the codegen's register options one at a time. |
| `bench_defaults_tmp.ps1` | Old version of the bench, from the measurements of [`checkpoint3`](../docs/upstream-notes/checkpoints/checkpoint3.md). |

## `analysis/`: capture and analyse

| Script | What it is for |
| --- | --- |
| `capture_frame.ps1` | Captures a frame with RenderDoc. |
| `capture_gpu_trace.ps1`, `gpu_trace_report.py` | Capture and summarise the GPU trace of the project's command processor. |
| `gpu_pass_probe_report.py`, `gpu_shader_inventory.py` | Summarise the pass probe and list the Xenos shader dumps. |
| `rdc_dump_target.py`, `rdc_gpu_profile.py`, `rdc_inspect_pass.py`, `rdc_mesh_probe.py` | Scripts to run inside `qrenderdoc` (`--python`). |
| `find_missing_funcs.py`, `find_spin_loops.py` | Look for functions the static analysis did not find, and for busy-wait loops in the generated code. |
| `xex_libraries.py`, `inspect_lsfg_dll.py` | Read metadata of `default.xex` and of `Lossless.dll`, without copying data into the repository. |
| `native_ab_compare.py` | Compares A/B dumps of the native renderer with Xenos (PSNR). |
| `trace_functions.py` | Makes instrumented copies (calls and writes) of functions of the generated code, for the *lockstep shadow* of the native rewrites, in `port/generated/traced/` (ignored by git, because it is derived from the game). Run it before using `SR_NATIVE_LAYER_WALK=2`. Details in [native-demo-ports-2026-11-16.md](../docs/upstream-notes/native-demo-ports-2026-11-16.md). |
| `ghidra/ExportDecomp.java` | Ghidra 12.1.3 script (headless mode, with XEXLoaderWV) that exports the decompilation of chosen functions. First it unmarks the helpers `__savegprlr`/`__restgprlr` as "does not return". The language `PowerPC:BE:64:A2ALT` does not decode VMX128, so vector functions come out truncated; for those, the generated C++ stays the reference. Usage in [native-guest-rewrites-2026-11-16.md](../docs/upstream-notes/native-guest-rewrites-2026-11-16.md). |
| `frame_timeline_report.py` | Reads the CSV of `SR_FRAME_TIMELINE` and prints FPS, 1% low, busy/blocked time per stage and the share of frames in which each stage was the limit. Test in `tests/tools/test_frame_timeline_report.py`. |

## Vulkan pre-shaders and WebAssembly

`shaders/make_vulkan_preshaders.py` compiles the local corpus with the runtime's contract, writes
`superman_returns_vulkan.srvk` and a report, and accepts `--install <folder>`.
`shaders/verify_vulkan_preshaders.py <file>` checks the format and independently rebuilds the metadata of each
SPIR-V. Game data stays local.

`shaders/build_wasm.ps1` reproduces the Vulkan emitter with Emscripten 4.0.23 and fetches the generic WebAssembly DXC
at a fixed revision and SHA-256. The modules in `docs/upstream-notes/wasm` are tools without game data.
`shaders/generate_wasm_preshaders.mjs <game>` runs the same flow as the installer page in Node. Tests:
`node --test tests/web/vulkan-preshaders.test.mjs`.
See [coverage and instructions](../docs/upstream-notes/vulkan-preshaders.md).

## Experimental replay: CPU matrix

Without `SR_NATIVE_REPLAY_THREADS` the direct serial path is kept. `1` now selects the prepared path with one
participant; `2`–`8` include the caller and persistent workers. `SR_NATIVE_REPLAY_SCHEDULING=contiguous|interleaved`
keeps the publication order. Invalid values print a warning and use a safe fallback. D3D12 stays direct. None of
these options changes the default.

```powershell
powershell -NoProfile -File tools/bench/cpu_matrix.ps1 -Phase Isolated -Name rb_preview -Runs 10 -BatchCommands 32 -PlanOnly
powershell -NoProfile -File tools/bench/cpu_matrix.ps1 -Phase Isolated -Name rb_iso32 -BenchExe build/tests-native/sr_replay_storage_bench.exe -Runs 10 -BatchCommands 32
build/tests-native/sr_replay_storage_bench.exe --device --vary-banks --batch-draws=32 --threads=8 --schedule=interleaved --json=run8.json
python tools/analysis/replay_balance_report.py --matrix artifacts/native-renderer-performance/rb_iso32/manifest.json --seed 20261021 --json=rb_iso32.json
```

The benchmark keeps ten internal rounds, drops two and checks a checksum. The independent unit is the process: ten or
twenty blocks per variant, alternating direct/reverse order. Batches of 32/256 and limits of 30/60 are separate
strata. The manifest keeps the revision, patch, hashes, order, files and failures. Existing names are refused;
`-PlanOnly` creates no files or processes. Use `-Action Library` to load the test functions without starting rounds.

`cpu_matrix.ps1 -Phase Game -Name rb_game -Exe <exe> -Variants direct,contiguous-4,interleaved-4` needs an explicit
list. In Windows PowerShell, pass arrays when calling the script with `&`/dot-source or use `powershell -Command`,
because `-File` does not expand lists. The game uses `SR_BENCH_INPUT`, a minimum warm-up of 25 s and windows of 20 s
idle and forward. The runner does not control the Windows UI. Follow `request.json` in each run folder: an operator
must activate the window and start New Game; at `await-gameplay`, save `gameplay.png` with the HUD and run
`bench_replay.ps1 -Action Gameplay -Directory <run>`. After the 25 s of warm-up in gameplay, at `await-ready`, save a
new capture `start.png` and run `bench_replay.ps1 -Action Ready -Directory <run>`; at `await-end`, save `end.png` and
run `-Action End`. `-Action Input -Buttons 16|4096 -Milliseconds 700` sends Start/A through the game's API.
The captures need the HUD and timestamps close to the windows. The existing gate compares `start.png` with the good
reference, without overwriting it or relaxing limits. Timeout, gate, an ended process and an invalid trace are
recorded as failures. Ending reaches only the PID, path and start time of the instance that was created.

Clean rounds turn profile and timeline off; `-StageTiming` uses the three flags needed for `<timeline>.replay.csv`.
Never mix both in acceptance. Per-frame latency adds up sequential batches; the sum of shard times overlaps and does
not measure the system's CPU. The report includes p50/p95/p99 per frame only with an instrumented timeline. Periodic
FPS readings are descriptive and do not give a 1% low. The paired bootstrap uses processes per block, with a fixed
seed, and keeps failures/unpaired runs visible. Without a convincing gain, keep the direct serial path. The
instrumentation and the flow through the input API have their own cost. Missing swaps, empty/duplicated timelines and
instrumented scenarios without usable frames invalidate the analysis. Mode, participants, scheduling and batch must
match the effective values in the JSON/log/CSV, not only the label.

## Cleaning up

`tools\clean.ps1` shows, without deleting, what takes space and can be made again: logs and screenshots, caches and
loose test builds. To delete, pass `-Apply`; the groups are `-Logs`, `-Caches` and `-TestBuilds`.

It never touches `.tools/`, `game/`, `artifacts/`, the game executable (`port/out/build`), `logs/bench_results.csv`,
`port/logs`, the shader dump folders in `logs/` (`native_shaders`, `rt_corpus*`, `rt_shaders*`, `runtime_shaders`),
or `build/vulkan-m2` and `build/vulkan-m3-runtime` (the shader translator and the Vulkan cache under development).
All of these are input of `build_corpus.ps1` or of the game.
