# The original author's notes

This folder holds the research, design and validation notes of the original project,
[MrPowerUp82/superman_returns_recomp](https://github.com/MrPowerUp82/superman_returns_recomp), written by its author
between September and December 2026. Most are in Portuguese, some in English. They are kept here unchanged as the
project's history (moved from `docs/` with their inner structure, so the links between them still work). They
describe the Windows work (Direct3D 12, the launcher, DLSS, ray tracing, co-op) as much as the Vulkan back end;
numbers in them were measured on the author's PCs, not on a Steam Deck.

The Linux and Steam Deck documentation of this fork is in [`docs/linux/`](../linux/).

This folder also holds the original **browser installer page** (`index.html`, `style.css`, `js/`, `wasm/`,
`.nojekyll`; a Windows-build installer that the original project serves with GitHub Pages), the data files `data/`
and `d3d12-texture-tracking-evidence.json` that some code comments and tests refer to. The page uses only relative
paths inside this folder, so it still works from here; this fork does not publish it.

## Start here: notes the Linux port relies on (with English translations)

| Note | English | Why it matters on Linux |
| --- | --- | --- |
| [steamos-vulkan.md](steamos-vulkan.md) | [steamos-vulkan.en.md](steamos-vulkan.en.md) | the author's first SteamOS/Vulkan steps (XCB surface, headless tests, the 1280x800 at 30 FPS target) |
| [xenia-canary-fps-unlock-2026-10-27.md](xenia-canary-fps-unlock-2026-10-27.md) | [.en.md](xenia-canary-fps-unlock-2026-10-27.en.md) | how drawing above 30 FPS works while the game world keeps its 30 updates a second; frame limit and VSync meaning |
| [xma-audio-takeoff-fix-2026-10-27.md](xma-audio-takeoff-fix-2026-10-27.md) | [.en.md](xma-audio-takeoff-fix-2026-10-27.en.md) | the audio hang fixes (mixer deadlock) that the Linux build uses unchanged |
| [xma-pending-drain-2026-10-30.md](xma-pending-drain-2026-10-30.md) | [.en.md](xma-pending-drain-2026-10-30.en.md) | the XMA drain fix in the runtime |
| [vulkan-preshaders.md](vulkan-preshaders.md) | [.en.md](vulkan-preshaders.en.md) | the `.srvk` shader library format that the Linux play folder uses |
| [superpowers/specs/2026-10-28-title-benchmark-design.md](superpowers/specs/2026-10-28-title-benchmark-design.md) | [.en.md](superpowers/specs/2026-10-28-title-benchmark-design.en.md) | the built-in benchmark used for every Linux measurement |
| [kingdom-come-texture-map-2026-10-28.md](kingdom-come-texture-map-2026-10-28.md) | [.en.md](kingdom-come-texture-map-2026-10-28.en.md) | the texture keys for costume and texture mods |
| [texture-modding.md](texture-modding.md) | (already English) | the texture modding guide |
| [vulkan-m3.md](vulkan-m3.md) | (already English) | the Vulkan game renderer as the author built it |

The other notes were not translated: they cover Windows-only features, experiments that were dropped, or details
that the Linux documentation already explains in English. The one-line summaries below say what each is about.

## Index

Each line: date, note, language, one-line summary. Dates come from the file name, else from the note, else from Git.
`pt` = Portuguese, `en` = English, `mixed` = both.

### 1. Linux, SteamOS and the Vulkan back end

- 2026-10-03 [vulkan-m1.md](vulkan-m1.md) (pt): Vulkan M1: standalone Vulkan library and Windows triangle smoke test; the game still uses D3D12; 30 Vulkan tests passed.
- 2026-10-03 [vulkan-m2.md](vulkan-m2.md) (pt): Vulkan M2: shared guest front end, SPIR-V shader compilation with its own cache, GPU contract test; HUD/War World check left open.
- 2026-10-05 [vulkan-m3.md](vulkan-m3.md) (en): Vulkan M3: opt-in Vulkan game renderer; videos and title seen, gameplay checks open; Vulkan became the launcher default on 2026-10-05 (experimental).
- 2026-10-06 [vulkan-preshaders.md](vulkan-preshaders.md) (pt, [English](vulkan-preshaders.en.md)): Vulkan pre-shader library (.srvk, SPIR-V) format and loading; the browser installer can generate it; missing shaders compile at run time.
- 2026-10-09 [native-vulkan-cpu-2026-10-09.md](native-vulkan-cpu-2026-10-09.md) (pt): Vulkan capture CPU work: several measured fixes and experiments at about 12-15 FPS; 30 FPS goal not reached.
- 2026-10-14 [native-vulkan-descriptor-cpu-2026-10-14.md](native-vulkan-descriptor-cpu-2026-10-14.md) (pt): kept the descriptor-cache ID collision fix; dropped last-binding reuse; no stable FPS gain (14.9/14.8 FPS).
- 2026-10-14 [native-vulkan-polygon-offset-cpu-2026-10-14.md](native-vulkan-polygon-offset-cpu-2026-10-14.md) (pt): draw packets keep 4 polygon-offset registers, not 1,024 (25,952 to 21,872 bytes); kept for memory, no FPS gain.
- 2026-10-14 [native-vulkan-replay-shared-cpu-2026-10-14.md](native-vulkan-replay-shared-cpu-2026-10-14.md) (pt): the replay snapshot zeroes only the first 512 shared bytes (saves 3.5 KiB per draw); kept, no stable FPS gain.
- 2026-10-14 [native-vulkan-versioned-banks-cpu-2026-10-14.md](native-vulkan-versioned-banks-cpu-2026-10-14.md) (pt): per-version VS/PS constant bank cache implemented and measured; dropped: no FPS gain.
- 2026-10-16 [native-vulkan-60fps-2026-10-16.md](native-vulkan-60fps-2026-10-16.md) (pt): 60 FPS goal on Vulkan (i7-10750H / RTX 2060): baseline 13.2/12.4 FPS, profile, packet pool, strategy review; not reached.
- 2026-10-17 [native-vulkan-batch-feasibility-2026-10-17.md](native-vulkan-batch-feasibility-2026-10-17.md) (pt): XDK calls 7.96 % vs native capture 41.97 % of the time; batched indirect-draw proof passed on RTX 2060; no game gain.
- 2026-10-17 [native-vulkan-global-contract-2026-10-17.md](native-vulkan-global-contract-2026-10-17.md) (pt): experimental "global" shader ABI profile added to the offline compiler; not used by the game yet.
- 2026-10-17 [native-vulkan-global-runtime-2026-10-17.md](native-vulkan-global-runtime-2026-10-17.md) (pt): global contract wired in under SR_VULKAN_GLOBAL_RESOURCES=1; portable stays the default; the synthetic gain was not seen in the game.
- 2026-10-19 [native-vulkan-binding-batches-results-2026-10-19.md](native-vulkan-binding-batches-results-2026-10-19.md) (pt): binding preparation in blocks of 128 draws, fewer allocations; no conclusive FPS gain.
- 2026-10-19 [native-vulkan-compact-replay-results-2026-10-19.md](native-vulkan-compact-replay-results-2026-10-19.md) (pt): compact replay constants (DrawPacket constants 12,288 to 560 bytes, shared immutable banks); 60 FPS not reached.
- 2026-10-19 [native-vulkan-internet-research-2026-10-19.md](native-vulkan-internet-research-2026-10-19.md) (pt): web research for 60 FPS on Vulkan: batch-prepared data, parallel recording, indirect draws; hypotheses only.
- 2026-10-19 [native-vulkan-parallel-replay-results-2026-10-19.md](native-vulkan-parallel-replay-results-2026-10-19.md) (pt): parallel replay decode (SR_NATIVE_REPLAY_THREADS=2/4, opt-in); serial stays the default; no game gain.
- 2026-10-19 [native-vulkan-research-followup-2026-10-19.md](native-vulkan-research-followup-2026-10-19.md) (pt): follow-up after parallel replay gave no gain (11.33 vs 11.25 FPS): target redundant binding work; DXVK/Xenia references.
- 2026-10-19 [native-vulkan-runtime-results-2026-10-19.md](native-vulkan-runtime-results-2026-10-19.md) (pt): first gameplay test of the global contract: no visible gain; stays optional.
- 2026-10-20 [native-vulkan-integration-2026-10-20.md](native-vulkan-integration-2026-10-20.md) (pt): merge of the Vulkan global-contract branch into main, keeping the proven CPU/GPU cost cuts.
- 2026-10-20 [native-vulkan-texture-reuse-results-2026-10-20.md](native-vulkan-texture-reuse-results-2026-10-20.md) (en): texture binding preparation reuse (about 89 % reused); no clear FPS gain; 60 FPS not reached.
- 2026-10-21 [native-vulkan-replay-balance-results-2026-10-21.md](native-vulkan-replay-balance-results-2026-10-21.md) (pt): replay balancing matrix (prepared/interleaved/contiguous, 1-8 threads): none beat serial; negative result.
- 2026-11-05 [graphics-milestone-4-vulkan-cache-design-2026-11-05.md](graphics-milestone-4-vulkan-cache-design-2026-11-05.md) (pt): M4 Vulkan: record observed pipeline descriptions, prewarm them, audit misses per route.
- 2026-11-05 [graphics-milestone-4-vulkan-embedded-seed-design-2026-11-05.md](graphics-milestone-4-vulkan-embedded-seed-design-2026-11-05.md) (pt): M4: embed a portable seed of observed Vulkan pipelines in the executable; final seed 303 records.
- 2026-11-06 [graphics-milestone-4-observed-seed-union-design-2026-11-06.md](graphics-milestone-4-observed-seed-union-design-2026-11-06.md) (pt): M4: a cold Vulkan run had 2 description misses; merge observed descriptions into the seed.
- 2026-12-08 [steamos-vulkan.md](steamos-vulkan.md) (pt, [English](steamos-vulkan.en.md)): build and test the Vulkan foundation on Linux (XCB, headless smoke test); Deck target 1280x800 at 30 FPS; the game executable could not be linked yet at the time.

### 2. Native renderer (Direct3D 12): design, porting and validation

- 2026-09-28 [native-renderer.md](native-renderer.md) (pt): plan to replace the Xenos GPU emulation with a game-specific renderer; first trace-capture milestone; vegetation pass study.
- 2026-09-29 [native-port-plan.md](native-port-plan.md) (pt): port plan of rexglue-native-kit (written for Conan) to this game: XDK hook addresses, device offsets; written before it compiled.
- 2026-10-02 [native-gameplay-validation.md](native-gameplay-validation.md) (pt): first native gameplay check on Intel UHD: viewport/clear hook fixes; HUD and city render, geometry and lighting still wrong.
- 2026-10-07 [native-renderer-reference-research.md](native-renderer-reference-research.md) (pt): external renderers reviewed (Unleashed Recompiled, nfsmw-nx, the Conan kit); recommends write-based texture invalidation.
- 2026-10-22 [handoff-rtx-2060-2026-10-22.md](handoff-rtx-2060-2026-10-22.md) (pt): hand-off notes for a test session on an RTX 2060: stacked textures, XMA, the 30 FPS limiter (same text as checkpoint1).
- 2026-10-23 [validation-stacked-xma-limiter-2026-10-23.md](validation-stacked-xma-limiter-2026-10-23.md) (pt): hand-off results: no stacked-texture rejections; XMA flush not triggered; no 33.3 ms cap (worker about 89-90 ms).
- 2026-10-23 [parity-reference-audit-2026-10-23.md](parity-reference-audit-2026-10-23.md) (pt): audit of the features shown in a private fork's screenshots (60 FPS, RT, DLSS, menu); D3D12-first chosen.
- 2026-10-23 [parity-d3d12-foundation-2026-10-23.md](parity-d3d12-foundation-2026-10-23.md) (pt): D3D12 capability queries and diagnostics; first evidence that the shadow maps use a stacked texture.
- 2026-10-26 [pm4-xenia-canary-2026-10-26.md](pm4-xenia-canary-2026-10-26.md) (pt): PM4 mirror fixes from the Xenia Canary source (REG_RMW, predication, indirect buffers); no FPS or visual certification.
- 2026-11-05 [graphics-milestone-4-cache-design-2026-11-05.md](graphics-milestone-4-cache-design-2026-11-05.md) (pt): M4 design: auditable D3D12 shader/PSO cache; seeds carry no game data or driver bytecode.
- 2026-11-05 [graphics-milestone-4-cache-integration-2026-11-05.md](graphics-milestone-4-cache-integration-2026-11-05.md) (pt): M4 integration: final D3D12 resource with 1,024 CNPS v2 descriptions, cold runs without misses.
- 2026-11-06 [IMPLEMENTATION_AUDIT.md](IMPLEMENTATION_AUDIT.md) (pt): read-only audit of M1-M5 at 2b07a68: issues AUD-01..12, new benchmarks; RT/DLSS/frame generation must stay off by default.

### 3. CPU performance, FPS unlock, frame pacing and benchmarks

- 2026-09-28 [performance-design.md](performance-design.md) (pt): earlier Xenos-path performance plan (presets, post effects, render scale); superseded by the native renderer plan.
- 2026-10-06 [native-cpu-investigation.md](native-cpu-investigation.md) (pt): CPU study (D3D12 worker 62-71 ms, GPU about 7 ms); candidate list and design; no measured gain.
- 2026-10-06 [native-renderer-performance.md](native-renderer-performance.md) (en): long log of CPU passes (XXH3/AVX2, texture watch reuse, mip coverage and more); most without a proven FPS gain.
- 2026-10-08 [native-renderer-timeline.md](native-renderer-timeline.md) (pt): the per-frame timeline tool (SR_FRAME_TIMELINE) and Intel UHD results: limiting stage per API, front-end breakdown.
- 2026-10-20 [native-d3d12-60fps-2026-10-20.md](native-d3d12-60fps-2026-10-20.md) (pt): D3D12 60 FPS investigation: descriptor recycling; small inconclusive gain; goal not reached.
- 2026-10-20 [d3d12-memory-write-coverage.md](d3d12-memory-write-coverage.md) (pt): contract v1 for tracking all guest physical-memory writes in the patched ReXGlue runtime; experimental, off by default.
- 2026-10-20 [d3d12-texture-tracking-results.md](d3d12-texture-tracking-results.md) (mixed): texture write tracking runs: skips hashes of proven-unchanged textures; 60 FPS not reached; stays off.
- 2026-10-23 [constant-capture-vectorization-2026-10-23.md](constant-capture-vectorization-2026-10-23.md) (pt): constant capture loop vectorised (VS+PS 5.616 to 2.086 ms per frame); kept.
- 2026-10-23 [d3d12-buffer-srv-cache-2026-10-23.md](d3d12-buffer-srv-cache-2026-10-23.md) (pt): bounded LRU buffer SRV cache; less view churn; stays off (0) by default.
- 2026-10-23 [d3d12-stream-binding-profile-2026-10-23.md](d3d12-stream-binding-profile-2026-10-23.md) (pt): BindVertexStreams profile (11.51 ms per frame): SRVs recreated on each submission; proposes a bounded cache.
- 2026-10-23 [d3d12-worker-profile-2026-10-23.md](d3d12-worker-profile-2026-10-23.md) (pt): the worker uses 0.955 of a core; the tracker cut texture hashing from 35.58 to 0.36 ms per frame; tracking still off by default.
- 2026-10-24 [d3d12-cpu-bundle-2026-10-24.md](d3d12-cpu-bundle-2026-10-24.md) (pt): bundle of four CPU tips (shared staging, resolve identity, bounded PM4 reads, tracking); on by default since 10-27.
- 2026-10-24 [d3d12-pm4-read-profile-2026-10-24.md](d3d12-pm4-read-profile-2026-10-24.md) (pt): a bounded copy instead of VirtualQuery for constant loads cut the per-load cost by about 85 %; worker still about 32 ms.
- 2026-10-27 [cpu-optimization-unlock-fps-2026-10-27.md](cpu-optimization-unlock-fps-2026-10-27.md) (pt): the normal build ships the tracking runtime; default FPS limit 0 (unlocked); about 26-29 FPS measured, no hard 33 ms cap.
- 2026-10-27 [guest-scheduler-peer-evidence-2026-10-27.md](guest-scheduler-peer-evidence-2026-10-27.md) (en): audit of the four guest scheduler objects; the native hook changes only the render peer; tests added.
- 2026-10-27 [xenia-canary-fps-unlock-2026-10-27.md](xenia-canary-fps-unlock-2026-10-27.md) (pt, [English](xenia-canary-fps-unlock-2026-10-27.en.md)): port of Canary's unlocked vblank pacing and the render-scheduler period patch; 30 Hz render gate removed; 25.8/23.6 FPS.
- 2026-10-28 [benchmark-cpu-stutter-2026-10-28.md](benchmark-cpu-stutter-2026-10-28.md) (pt): D3D12 placed-heap buffer pool kept (p99 -54.2 %, worker CPU -11.6 %); a Vulkan cache experiment dropped.
- 2026-10-28 [perf-hunt-game-xenia-2026-10-28.md](perf-hunt-game-xenia-2026-10-28.md) (pt): Intel UHD hunt: occlusion queries and XDK bypass dropped; lock-free page-epoch view kept (front end -0.4 to -0.6 ms).
- 2026-10-28 [renderer-gangg111-hotspots-2026-10-28.md](renderer-gangg111-hotspots-2026-10-28.md) (pt): status of four CPU hints from another fork; adds an SEH-protected guest copy; texture lookup about 1.2 ms.
- 2026-10-29 [reference-optimizations-2026-10-29.md](reference-optimizations-2026-10-29.md) (pt): fast texture reuse proof (on by default) and two XMA flush bug fixes.
- 2026-10-29 [texture-storage-reuse-2026-10-29.md](texture-storage-reuse-2026-10-29.md) (pt): share texture storage across sampler-only variants; on in D3D12, off in Vulkan after FPS drops.
- 2026-10-29 [used-constant-mask-2026-10-29.md](used-constant-mask-2026-10-29.md) (pt): upload only the constants the shader uses; fewer uploads but D3D12 lost FPS; off by default.
- 2026-10-29 [used-texture-mask-2026-10-29.md](used-texture-mask-2026-10-29.md) (pt): skip texture slots shaders cannot read; on by default in D3D12 and Vulkan; FPS gain unproven.
- 2026-10-29 [xenia-canary-opportunities-2026-10-29.md](xenia-canary-opportunities-2026-10-29.md) (pt): study of Canary features; five candidates chosen, all later implemented with different defaults.
- 2026-10-30 [cpu-web-bench-2026-10-30.md](cpu-web-bench-2026-10-30.md) (pt): primary-source CPU research and a bench runner; grouped write-watch Arm on by default (SR_TRACKING_BATCH_ARM=0 reverts).
- 2026-10-30 [texture-updates-2026-10-30.md](texture-updates-2026-10-30.md) (pt): selective texture updates (reuse compatible resources, partial uploads); stays off in both APIs.
- 2026-11-04 [d3d12-command-batches-2026-11-04.md](d3d12-command-batches-2026-11-04.md) (pt): D3D12 worker batch 32 to 128 commands: +9.7 % median FPS, -19.3 % p99; 256 rejected.
- 2026-11-04 [d3d12-cpu-60fps-2026-11-04.md](d3d12-cpu-60fps-2026-11-04.md) (pt): CPU sampling toward 60 FPS; compact commands, ThinLTO, PGO and others dropped: no consistent gain.
- 2026-11-05 [graphics-milestone-3-pacing-design-2026-11-05.md](graphics-milestone-3-pacing-design-2026-11-05.md) (en): M3 design: separate presenter with a mailbox, rational 30/60/120 Hz deadlines, no blocking Present in the worker.
- 2026-11-05 [graphics-milestone-3-pacing-validation-2026-11-05.md](graphics-milestone-3-pacing-validation-2026-11-05.md) (pt): M3, 18 runs: the dedicated presenter beat the legacy one (cap 60: 44.5 vs 36.6 FPS); 60 Hz scanout untested.
- 2026-11-10 [guest-scheduler-peer-evidence-2026-11-10.md](guest-scheduler-peer-evidence-2026-11-10.md) (en): SIM scheduler unlock experiment: FPS fell by 1-4; render-path CPU is the limit; the option stays off.

### 4. Audio and XMA

- 2026-10-22 [xma-final-block-flush-2026-10-22.md](xma-final-block-flush-2026-10-22.md) (pt): the SDK's XMA decoder held back the last 512-sample block; flush fix; 7 tests pass, not triggered in the game.
- 2026-10-27 [xma-audio-takeoff-fix-2026-10-27.md](xma-audio-takeoff-fix-2026-10-27.md) (pt, [English](xma-audio-takeoff-fix-2026-10-27.en.md)): root causes of the audio cut at take-off (mixer deadlock, output_buffer_valid) and fixes; 518/518 tests.
- 2026-10-30 [mongul-xma-crash-2026-10-30.md](mongul-xma-crash-2026-10-30.md) (pt): Mongul fight crash: pending XMA PCM read with the wrong channel layout; fixed and confirmed by a player.
- 2026-10-30 [xma-pending-drain-2026-10-30.md](xma-pending-drain-2026-10-30.md) (pt, [English](xma-pending-drain-2026-10-30.en.md)): runtime patch drains decoded XMA PCM before ending a kick; in the default build; audio continuity not proven.

### 5. Graphics features: ray tracing, DLSS, frame generation, shadows, post effects, textures, costumes

- 2026-10-14 [lsfg-integration.md](lsfg-integration.md) (pt): Lossless Scaling frame generation: optional native Vulkan 2x using the user's Lossless.dll (Windows), off by default.
- 2026-10-23 [d3d12-stacked-shadow-resolves-2026-10-23.md](d3d12-stacked-shadow-resolves-2026-10-23.md) (pt): experiment: store stacked shadow resolves as Texture3D (4 slices) in D3D12; off by default at the time.
- 2026-10-24 [dlss-sdk.md](dlss-sdk.md) (pt): standalone D3D12 DLSS SR adapter (NGX direct, Quality); synthetic test passed on RTX 2060.
- 2026-10-24 [geometry-position-evidence-2026-10-24.md](geometry-position-evidence-2026-10-24.md) (pt): first gameplay check of the POSITION0 vertex layout for RT geometry; diagnostic only.
- 2026-10-24 [graphics-pause-integration-2026-10-24.md](graphics-pause-integration-2026-10-24.md) (pt): GRAPHICS OPTIONS through the game's pause functions; RT shadow variant for one shader family; the rest pending.
- 2026-10-24 [post-vertex-world-contracts-2026-10-24.md](post-vertex-world-contracts-2026-10-24.md) (pt): audit of the vertex shaders whose outputs give world positions for DXR.
- 2026-10-24 [shadow-projection-contract-2026-10-24.md](shadow-projection-contract-2026-10-24.md) (pt): the original shadow projection math for the RT shadow direction; character shadows still unavailable.
- 2026-10-25 [ground-blended-motion-dependencies-2026-10-25.md](ground-blended-motion-dependencies-2026-10-25.md) (en): motion-vector dependency audit of the blended depth-writer shaders C209/9A62; no classifier claimed.
- 2026-10-25 [pre-hud-boundary-evidence-2026-10-25.md](pre-hud-boundary-evidence-2026-10-25.md) (en): locates the point before the HUD sprite draws (city path) for the DLSS input.
- 2026-10-25 [rt-reflection-input-contract-2026-10-25.md](rt-reflection-input-contract-2026-10-25.md) (en): static audit of the original reflection shaders; contract for the next D3D12 RT reflection stage.
- 2026-10-25 [scene-only-dlss-resolution-audit-2026-10-25.md](scene-only-dlss-resolution-audit-2026-10-25.md) (en): DLSS needs a separate scene-resolution domain; do not lower render_scale; HUD at output size.
- 2026-10-25 [static-world-family-dependencies-2026-10-25.md](static-world-family-dependencies-2026-10-25.md) (en): adds two rigid shader families to the static-world motion helper; no GPU validation.
- 2026-10-25 [temporal-motion-contract-2026-10-25.md](temporal-motion-contract-2026-10-25.md) (pt): partial temporal capture: re-run the original VS for post-VS positions; not DLSS-ready.
- 2026-10-26 [rt-dlss-continuation-2026-10-26.md](rt-dlss-continuation-2026-10-26.md) (pt): partial RT/DLSS progress (cape motion contract); reflections, character shadows and DLSS not done.
- 2026-10-27 [d3d12-stacked-readback-audit-2026-10-27.md](d3d12-stacked-readback-audit-2026-10-27.md) (pt): the dump fix exports all 4 slices of 3D shadow resolves; Texture3D binding confirmed.
- 2026-10-28 [kingdom-come-texture-map-2026-10-28.md](kingdom-come-texture-map-2026-10-28.md) (pt, [English](kingdom-come-texture-map-2026-10-28.en.md)): map of Superman's suit textures and how forcing a costume with --sr_costume works.
- 2026-10-30 [dlss-gpu-validation-2026-10-30.md](dlss-gpu-validation-2026-10-30.md) (pt): native DLSS fixed (build flag, capture timing, depth) and validated on RTX 2060.
- 2026-10-30 [rt-dlss-untested-2026-10-30.md](rt-dlss-untested-2026-10-30.md) (pt): RT character shadows and reflections written on an Intel-only laptop, never run on DXR; test checklist.
- 2026-10-30 [shadow-fixed16-normalization-2026-10-30.md](shadow-fixed16-normalization-2026-10-30.md) (pt): shadow depth fix: scale the k_16_16 output by 1/32 so depth is not clipped; D3D12 and Vulkan.
- 2026-11-05 [graphics-milestone-1-baseline-2026-11-05.md](graphics-milestone-1-baseline-2026-11-05.md) (pt): baseline before milestone 1 on RTX 2060; no changes.
- 2026-11-05 [graphics-milestone-1-common-object-space-design-2026-11-05.md](graphics-milestone-1-common-object-space-design-2026-11-05.md) (pt): M1: common rigid domain by clip equality for two observed dispatches.
- 2026-11-05 [graphics-milestone-1-consumption-design-2026-11-05.md](graphics-milestone-1-consumption-design-2026-11-05.md) (pt): M1: GPU composition of object motion plus a reset mask for DLSS.
- 2026-11-05 [graphics-milestone-1-implementation-2026-11-05.md](graphics-milestone-1-implementation-2026-11-05.md) (pt): M1 state: per-object motion feeds NGX D3D12, on by default; vehicles pending.
- 2026-11-05 [graphics-milestone-1-index-envelope-design-2026-11-05.md](graphics-milestone-1-index-envelope-design-2026-11-05.md) (pt): M1: capture the index range of indexed draws when motion or RT is on.
- 2026-11-05 [graphics-milestone-1-live-capture-frame-design-2026-11-05.md](graphics-milestone-1-live-capture-frame-design-2026-11-05.md) (en): M1 diagnostic: match the live motion readback to the same frame.
- 2026-11-05 [graphics-milestone-1-object-motion-design-2026-11-05.md](graphics-milestone-1-object-motion-design-2026-11-05.md) (pt): M1 main design: RG16F motion vectors (camera, Superman and cape, NPCs, vehicles) for DLSS and the RT denoiser.
- 2026-11-05 [graphics-milestone-1-opaque-alpha-design-2026-11-05.md](graphics-milestone-1-opaque-alpha-design-2026-11-05.md) (pt): M1: certify opaque alpha with the original PS so blended body draws keep motion.
- 2026-11-05 [graphics-milestone-1-rigid-object-design-2026-11-05.md](graphics-milestone-1-rigid-object-design-2026-11-05.md) (pt): M1: restricted identity of rigid parts through two existing render wrappers.
- 2026-11-05 [graphics-milestone-1-static-ia-fetch-design-2026-11-05.md](graphics-milestone-1-static-ia-fetch-design-2026-11-05.md) (pt): M1: separate input-assembler metadata from shader fetch so the history finds objects.
- 2026-11-06 [graphics-milestone-1-queued-vehicle-motion-design-2026-11-06.md](graphics-milestone-1-queued-vehicle-motion-design-2026-11-06.md) (en): M1: motion for queued vehicle batches; 888 body and 100 wheel pixels qualified.
- 2026-11-06 [graphics-milestone-1-rigid-pixel-attribution-design-2026-11-06.md](graphics-milestone-1-rigid-pixel-attribution-design-2026-11-06.md) (en): M1 diagnostic replay: do moving rigid objects get valid visible pixels.
- 2026-11-06 [graphics-milestone-1-single-instance-vehicle-design-2026-11-06.md](graphics-milestone-1-single-instance-vehicle-design-2026-11-06.md) (en): M1: single-instance vehicle motion through paired mid-function hooks around 8231027C.
- 2026-11-06 [graphics-milestone-1-vehicle-coverage-design-2026-11-06.md](graphics-milestone-1-vehicle-coverage-design-2026-11-06.md) (en): M1: a visible red car had invalid motion pixels; plan to close the gap.
- 2026-11-06 [graphics-milestone-1-visible-draw-attribution-design-2026-11-06.md](graphics-milestone-1-visible-draw-attribution-design-2026-11-06.md) (en): M1 diagnostic: tag pixels with the draw ordinal to find the real vehicle draws.
- 2026-11-05 [graphics-milestone-2-dxr-design-2026-11-05.md](graphics-milestone-2-dxr-design-2026-11-05.md) (pt): M2 design: DXR shadows and reflections from visible post-VS geometry (BLAS/TLAS), D3D12 only.
- 2026-11-05 [graphics-milestone-2-visible-ray-validation-2026-11-05.md](graphics-milestone-2-visible-ray-validation-2026-11-05.md) (en): M2 visible-ray helper and GPU fixture validation (synthetic only).
- 2026-11-06 [graphics-milestone-2-literal-alpha-geometry-design-2026-11-06.md](graphics-milestone-2-literal-alpha-geometry-design-2026-11-06.md) (en): M2: admit Superman body parts with literal alpha 1.0 into the BLAS as opaque.
- 2026-11-06 [graphics-milestone-2-live-settings-history-design-2026-11-06.md](graphics-milestone-2-live-settings-history-design-2026-11-06.md) (pt): M2: reset the DXR temporal history when options change live.
- 2026-11-05 [graphics-milestone-5-keyboard-edge-design-2026-11-05.md](graphics-milestone-5-keyboard-edge-design-2026-11-05.md) (pt): M5: the SDK keyboard driver keeps very short key taps between game polls.
- 2026-11-05 [graphics-milestone-5-menu-design-2026-11-05.md](graphics-milestone-5-menu-design-2026-11-05.md) (en): M5 first design: pause-menu graphics overlay sharing the launcher INI (later replaced).
- 2026-11-05 [graphics-milestone-5-menu-plan-2026-11-05.md](graphics-milestone-5-menu-plan-2026-11-05.md) (en): five-step M5 plan: options metadata, shared INI, dialog, launcher.
- 2026-11-05 [graphics-milestone-5-menu-validation-2026-11-05.md](graphics-milestone-5-menu-validation-2026-11-05.md) (en): M5 menu rows, cvars and preference contract; the UI was superseded by the native APT screen.
- 2026-11-05 [graphics-milestone-5-native-apt-design-2026-11-05.md](graphics-milestone-5-native-apt-design-2026-11-05.md) (pt): M5: GRAPHICS OPTIONS built with the game's own EA APT UI, at a player's request.
- 2026-11-05 [graphics-milestone-5-native-apt-validation-2026-11-05.md](graphics-milestone-5-native-apt-validation-2026-11-05.md) (pt): M5 validation of the native APT screen generated from the player's ui.AST; the ImGui dialog removed.
- 2026-11-05 [graphics-milestone-5-native-layout-design-2026-11-05.md](graphics-milestone-5-native-layout-design-2026-11-05.md) (pt): M5 layout fix: N/A in the value column, original arrow width kept.
- 2026-11-06 [graphics-m134-final-validation-design-2026-11-06.md](graphics-m134-final-validation-design-2026-11-06.md) (pt): plan to close M1/M3/M4 (M2 not extended): vehicle attribution, pacing review, cold-cache tests.
- 2026-11-06 [graphics-m134-gemini-review-2026-11-06.md](graphics-m134-gemini-review-2026-11-06.md) (pt): review gate: one pacing counter bug confirmed and fixed; the other claims rejected.
- 2026-11-06 [graphics-m134-final-validation-2026-11-06.md](graphics-m134-final-validation-2026-11-06.md) (pt): M1/M3/M4 implementation and validation report with limits; no FSR3.
- 2026-11-06 [graphics-milestones-integration-2026-11-06.md](graphics-milestones-integration-2026-11-06.md) (pt): consolidated M1-M5 implementation and evidence; limits listed.
- 2026-11-06 [graphics-milestones-current-validation-2026-11-06.md](graphics-milestones-current-validation-2026-11-06.md) (pt): fixed the M2 denoiser invalidation, added M4 descriptions; zero run-time compiles in three cold routes per back end.
- 2026-11-11 [texture-modding.md](texture-modding.md) (en): user guide: export textures and load replacement PNG skins at run time (D3D12 and Vulkan).
- 2026-11-12 [rt-dlss-port.md](rt-dlss-port.md) (pt): RT shadows and reflections and DLSS ported from gangg111's fork through XenosRecomp patches 0014-0034; the old DXR path removed.

### 6. Game code, guest rewrites and function analysis

- 2026-10-26 [instance-owner-lifetime-evidence-2026-10-26.md](instance-owner-lifetime-evidence-2026-10-26.md) (en): guest vtables and constructors that own renderable objects, and their link to draws (for object motion).
- 2026-10-26 [warworld-loading-crash.md](warworld-loading-crash.md) (en): Warworld to Metropolis load crash from guest physical memory fragmentation; large allocations placed low; fixed.
- 2026-10-27 [native-xdk-draw-submission-2026-10-27.md](native-xdk-draw-submission-2026-10-27.md) (pt): experimental native XDK draw submission; refusals mostly vs_list (83.4 %); stays opt-in.
- 2026-11-16 [native-constant-upload-2026-11-16.md](native-constant-upload-2026-11-16.md) (pt): native rewrite of the constant upload sub_821078C0 ported from the demo's decompilation; on by default (=0 original).
- 2026-11-16 [native-demo-ports-2026-11-16.md](native-demo-ports-2026-11-16.md) (pt): six more native rewrites ported from the demo's decompilation; on by default; co-op and gameplay untested.
- 2026-11-16 [native-guest-rewrites-2026-11-16.md](native-guest-rewrites-2026-11-16.md) (pt): native light-influence test and per-instance LOD rewrites from the demo; on by default; =2 compare mode.

### 7. Co-op

- 2026-11-04 [coop/APT_STAMINA.md](coop/APT_STAMINA.md) (en): evidence ledger for the per-player stamina meter: APT decoder, draw boundary, private P2 preview.
- 2026-11-07 [coop/NOTES.md](coop/NOTES.md) (en): main co-op notes: launcher entry, F2 join/leave, implementation, probes, validation of one-instance split screen (work started 2026-11-03).
- 2026-11-07 [coop/PERFORMANCE-2026-11-07.md](coop/PERFORMANCE-2026-11-07.md) (pt): the co-op HUD reads APT symbol names in 32-byte blocks, not per byte; no gameplay FPS test.
- 2026-11-07 [coop/WARWORLD-JOIN-2026-11-07.md](coop/WARWORLD-JOIN-2026-11-07.md) (pt): co-op starts off; F2 spawns or removes P2 near P1; auto-spawn on level load removed.
- 2026-11-09 [coop/GROUND-CAMERA-2026-11-09.md](coop/GROUND-CAMERA-2026-11-09.md) (pt): P2 on-foot camera: switch the P2 camera controller on fly/walk changes.
- 2026-11-11 [coop/AIM-CAMERA-2026-11-11.md](coop/AIM-CAMERA-2026-11-11.md) (pt): P2 aim, powers and own camera fixed by routing 138 camera singleton readers; cape fix on 11-12.

### 8. Build, SDK, installer page and releases

- 2026-10-06 [js/vendor/README.md](js/vendor/README.md) (pt): provenance of the vendored XXH3 bundle (hash-wasm 4.12.0, MIT) for the web installer.
- 2026-10-30 [installer.md](installer.md) (pt): the browser installer builds the Windows package from the user's own game copy; it can generate Vulkan and D3D12 pre-shaders.
- 2026-10-30 [wasm/README.md](wasm/README.md) (pt): provenance, licenses and hashes of the WebAssembly compilers (XenosRecomp emitter, DXC) for the installer.
- 2026-11-07 [build-sdk-selection-2026-11-07.md](build-sdk-selection-2026-11-07.md) (pt): build.cmd SDK checkout fix and the CMake build of the Vulkan pre-shader libraries; 241/241 shaders covered.

### 9. Session checkpoints (`checkpoints/`)

- 2026-10-22 [checkpoints/checkpoint1.md](checkpoints/checkpoint1.md) (pt): RTX 2060 hand-off notes (same text as handoff-rtx-2060-2026-10-22.md).
- 2026-11-03 [checkpoints/checkpoint2.md](checkpoints/checkpoint2.md) (mixed): raw session transcript (1,780 lines) of the request for one-instance split-screen co-op.
- 2026-11-03 [checkpoints/checkpoint3.md](checkpoints/checkpoint3.md) (en): P2 actor created through Lua and bound to controller port 1; both move separately; no cameras or split yet.
- 2026-11-03 [checkpoints/checkpoint4.md](checkpoints/checkpoint4.md) (en): milestone commit da2c2cf: isolated P2 control and rejoin in the probe; split screen not implemented.
- 2026-11-03 [checkpoints/checkpoint5.md](checkpoints/checkpoint5.md) (en): camera path into the renderer found; still one camera.
- 2026-11-03 [checkpoints/checkpoint6.md](checkpoints/checkpoint6.md) (en): opt-in second native camera controller following P2; only the original view rendered.
- 2026-11-03 [checkpoints/checkpoint7.md](checkpoints/checkpoint7.md) (en): P2 camera carried to the render thread through a guest camera state buffer.
- 2026-11-03 [checkpoints/checkpoint8.md](checkpoints/checkpoint8.md) (en): the P2 camera drives the native world view, one view at a time.
- 2026-11-03 [checkpoints/checkpoint9.md](checkpoints/checkpoint9.md) (en): two native world draws per frame, side-by-side composition (D3D12).
- 2026-11-03 [checkpoints/checkpoint10.md](checkpoints/checkpoint10.md) (en): the right radar uses P2's position and heading; minimap aspect fix; the rest of the HUD shared.
- 2026-11-03 [checkpoints/checkpoint11.md](checkpoints/checkpoint11.md) (en): HUD vanishing after P2 leaves traced to the idle-camera fade; shared idle fix.
- 2026-11-03 [checkpoints/checkpoint12.md](checkpoints/checkpoint12.md) (en): separate native stamina records per split HUD pass.
- 2026-11-04 [checkpoints/checkpoint13.md](checkpoints/checkpoint13.md) (en): read-only APT bytecode inspector for the stamina widgets; no renderer change.
- 2026-11-04 [checkpoints/checkpoint14.md](checkpoints/checkpoint14.md) (en): APT draw bridge observed in both HUD passes; no visual change.
- 2026-11-04 [checkpoints/checkpoint15.md](checkpoints/checkpoint15.md) (en): private P2 stamina fill/notch preview in its pane.
- 2026-11-04 [checkpoints/checkpoint16.md](checkpoints/checkpoint16.md) (en): launcher co-op entry and built-in P2 join.

### 10. Design specs and implementation plans (`superpowers/`), by date

- 2026-10-03 [superpowers/specs/2026-10-03-vulkan-backend-design.md](superpowers/specs/2026-10-03-vulkan-backend-design.md) (pt): spec: Vulkan back end beside D3D12, milestones M1-M3, later Android reuse; approved.
- 2026-10-03 [superpowers/plans/2026-10-03-vulkan-m1.md](superpowers/plans/2026-10-03-vulkan-m1.md) (pt): plan M1: a Vulkan triangle in a Windows window, selectable GPU.
- 2026-10-03 [superpowers/plans/2026-10-03-vulkan-m2.md](superpowers/plans/2026-10-03-vulkan-m2.md) (pt): plan M2: shared guest front end and SPIR-V game shaders.
- 2026-10-03 [superpowers/plans/2026-10-03-vulkan-m3.md](superpowers/plans/2026-10-03-vulkan-m3.md) (pt): plan M3: render the game through Vulkan, keep videos, HUD and War World.
- 2026-10-05 [superpowers/specs/2026-10-05-vulkan-fps-parity-design.md](superpowers/specs/2026-10-05-vulkan-fps-parity-design.md) (pt): spec: Vulkan at 29 FPS or more on Intel UHD; result about 8 to about 15 FPS, parity not reached.
- 2026-10-05 [superpowers/plans/2026-10-05-vulkan-fps-parity.md](superpowers/plans/2026-10-05-vulkan-fps-parity.md) (pt): plan: in-place texture hashing, waits out of gpu_mutex, constant descriptors.
- 2026-10-05 [superpowers/specs/2026-10-05-vulkan-fps-parity-cycle2-design.md](superpowers/specs/2026-10-05-vulkan-fps-parity-cycle2-design.md) (pt): spec cycle 2: Vulkan texture watch, zero-allocation recording.
- 2026-10-05 [superpowers/plans/2026-10-05-vulkan-fps-parity-cycle2.md](superpowers/plans/2026-10-05-vulkan-fps-parity-cycle2.md) (en): plan cycle 2: enable texture_watch_, fixed arrays in draw recording.
- 2026-10-06 [superpowers/specs/2026-10-06-vulkan-fps-parity-cycle3-design.md](superpowers/specs/2026-10-06-vulkan-fps-parity-cycle3-design.md) (pt): spec cycle 3: per-draw CPU diet; recording about 28-32 ms, FPS goal not met.
- 2026-10-06 [superpowers/plans/2026-10-06-vulkan-fps-parity-cycle3.md](superpowers/plans/2026-10-06-vulkan-fps-parity-cycle3.md) (pt): plan cycle 3: image gate first, then the per-draw CPU diet.
- 2026-10-08 [superpowers/specs/2026-10-08-native-renderer-cpu-gpu-bottlenecks-design.md](superpowers/specs/2026-10-08-native-renderer-cpu-gpu-bottlenecks-design.md) (pt): spec cycle 4: a stable 30 FPS on both APIs on Intel UHD; timeline first.
- 2026-10-08 [superpowers/plans/2026-10-08-frame-timeline-phase0.md](superpowers/plans/2026-10-08-frame-timeline-phase0.md) (pt): plan phase 0: per-frame stage timeline CSV for both APIs.
- 2026-10-08 [superpowers/plans/2026-10-08-frame-timeline-frontend-breakdown.md](superpowers/plans/2026-10-08-frame-timeline-frontend-breakdown.md) (pt): plan phase 0.5: split the Vulkan game-thread front-end time.
- 2026-10-08 [superpowers/plans/2026-10-08-frontend-diet-measurement.md](superpowers/plans/2026-10-08-frontend-diet-measurement.md) (pt): plan phase 1.1a: fine timing of the largest front-end blocks.
- 2026-10-08 [superpowers/plans/2026-10-08-frontend-diet-measurement-2.md](superpowers/plans/2026-10-08-frontend-diet-measurement-2.md) (pt): plan phase 1.1b: the PlanStreams slow branch and the EndCmd residue.
- 2026-10-08 [superpowers/plans/2026-10-08-lazy-vertex-range.md](superpowers/plans/2026-10-08-lazy-vertex-range.md) (pt): plan phase 1.1c: compute the indexed vertex range only for dirty buffers.
- 2026-10-09 [superpowers/plans/2026-10-09-gpu-real-time.md](superpowers/plans/2026-10-09-gpu-real-time.md) (pt): plan phase 2.0: real GPU time without overlap, both APIs.
- 2026-10-09 [superpowers/plans/2026-10-09-texture-fetch-and-pm4-probe.md](superpowers/plans/2026-10-09-texture-fetch-and-pm4-probe.md) (pt): plan phase 1.2: lazy fetch-constant reads and PM4 capture probes.
- 2026-10-09 [superpowers/plans/2026-10-09-vulkan-cpu-30fps.md](superpowers/plans/2026-10-09-vulkan-cpu-30fps.md) (en): plan: reach the 30 FPS cap on Vulkan by moving draw payload ownership.
- 2026-10-13 [superpowers/specs/2026-10-13-vulkan-frame-generation-design.md](superpowers/specs/2026-10-13-vulkan-frame-generation-design.md) (pt): spec: optional 2x frame generation in native Vulkan, launcher toggle.
- 2026-10-13 [superpowers/plans/2026-10-13-vulkan-frame-generation.md](superpowers/plans/2026-10-13-vulkan-frame-generation.md) (pt): plan: integrated Vulkan frame generation 2x and the launcher option.
- 2026-10-17 [superpowers/plans/2026-10-17-vulkan-global-shader-contract.md](superpowers/plans/2026-10-17-vulkan-global-shader-contract.md) (en): plan: offline compiler profile for the global resource ABI.
- 2026-10-19 [superpowers/plans/2026-10-19-compact-replay-constants.md](superpowers/plans/2026-10-19-compact-replay-constants.md) (pt): plan: compact replay constants to cut arena setup and decode.
- 2026-10-19 [superpowers/plans/2026-10-19-parallel-replay.md](superpowers/plans/2026-10-19-parallel-replay.md) (en): plan: multithreaded draw decode with ordered submission.
- 2026-10-19 [superpowers/plans/2026-10-19-vulkan-binding-batches.md](superpowers/plans/2026-10-19-vulkan-binding-batches.md) (pt): plan: global bindings prepared in blocks of 128 draws.
- 2026-10-19 [superpowers/plans/2026-10-19-vulkan-bindings-hotspot.md](superpowers/plans/2026-10-19-vulkan-bindings-hotspot.md) (en): plan: CPU sampling inside the about 35 ms of binding preparation.
- 2026-10-20 [superpowers/specs/2026-10-20-d3d12-resource-write-tracking-design.md](superpowers/specs/2026-10-20-d3d12-resource-write-tracking-design.md) (pt): spec: write tracking to skip hashes of unchanged D3D12 textures.
- 2026-10-20 [superpowers/plans/2026-10-20-d3d12-resource-write-tracking.md](superpowers/plans/2026-10-20-d3d12-resource-write-tracking.md) (pt): plan: optional runtime write monitor and proofs.
- 2026-10-21 [superpowers/specs/2026-10-21-replay-balance-design.md](superpowers/specs/2026-10-21-replay-balance-design.md) (pt): spec: replay baseline and partitioning/thread-count comparison.
- 2026-10-21 [superpowers/plans/2026-10-21-replay-balance.md](superpowers/plans/2026-10-21-replay-balance.md) (pt): plan: serial vs prepared vs interleaved replay, 1-8 workers.
- 2026-10-23 [superpowers/specs/2026-10-23-native-renderer-parity-design.md](superpowers/specs/2026-10-23-native-renderer-parity-design.md) (pt): spec: another fork's features (60 FPS, RT, DLSS, menu) on the existing renderer, D3D12 first; approved.
- 2026-10-23 [superpowers/plans/2026-10-23-parity-d3d12-foundation.md](superpowers/plans/2026-10-23-parity-d3d12-foundation.md) (pt): plan: D3D12 capabilities, constant cost split, annotated frame.
- 2026-10-23 [superpowers/plans/2026-10-23-stacked-shadow-resolves.md](superpowers/plans/2026-10-23-stacked-shadow-resolves.md) (pt): plan: keep the shadow map layers, bind them as Texture3D, off by default.
- 2026-10-23 [superpowers/plans/2026-10-23-bounded-buffer-srvs.md](superpowers/plans/2026-10-23-bounded-buffer-srvs.md) (pt): plan: bounded LRU reuse of buffer SRVs.
- 2026-10-23 [superpowers/plans/2026-10-23-constant-capture-vectorization.md](superpowers/plans/2026-10-23-constant-capture-vectorization.md) (pt): plan: vectorise the constant capture without changing bits.
- 2026-10-23 [superpowers/plans/2026-10-23-stream-binding-profile.md](superpowers/plans/2026-10-23-stream-binding-profile.md) (pt): plan: optional BindVertexStreams instrumentation.
- 2026-10-24 [superpowers/plans/2026-10-24-cpu-tips-bundle.md](superpowers/plans/2026-10-24-cpu-tips-bundle.md) (en): plan: four CPU tips combined into one D3D12 candidate.
- 2026-10-24 [superpowers/plans/2026-10-24-pm4-read-profile.md](superpowers/plans/2026-10-24-pm4-read-profile.md) (en): plan: measure the LOAD_ALU_CONSTANT readability checks first.
- 2026-10-24 [superpowers/plans/2026-10-24-rt-dlss-menu-d3d12.md](superpowers/plans/2026-10-24-rt-dlss-menu-d3d12.md) (pt): incremental D3D12 plan for RT, DLSS SR and a graphics menu.
- 2026-10-26 [superpowers/specs/2026-10-26-cpu-graphics-command-optimization-design.md](superpowers/specs/2026-10-26-cpu-graphics-command-optimization-design.md) (pt): spec: cut CPU in the PM4 mirror, front-end capture and worker replay.
- 2026-10-26 [superpowers/plans/2026-10-26-cpu-graphics-command-optimization.md](superpowers/plans/2026-10-26-cpu-graphics-command-optimization.md) (en): plan: dirty-range PM4 constants, coalesced captures, worker changes.
- 2026-10-27 [superpowers/plans/2026-10-27-cpu-optimization-unlock-fps.md](superpowers/plans/2026-10-27-cpu-optimization-unlock-fps.md) (en): plan: apply the CPU tips, remove the default 30 FPS limit.
- 2026-10-27 [superpowers/plans/2026-10-27-native-xdk-schedulers-shadows.md](superpowers/plans/2026-10-27-native-xdk-schedulers-shadows.md) (pt): checklist: native XDK submit, map the four schedulers, export the shadow slices.
- 2026-10-28 [superpowers/specs/2026-10-28-benchmark-cpu-stutter-design.md](superpowers/specs/2026-10-28-benchmark-cpu-stutter-design.md) (pt): spec: diagnose and fix CPU stutter in the built-in benchmark, one change at a time.
- 2026-10-28 [superpowers/plans/2026-10-28-benchmark-cpu-stutter.md](superpowers/plans/2026-10-28-benchmark-cpu-stutter.md) (pt): plan for the stutter work.
- 2026-10-28 [superpowers/specs/2026-10-28-texture-replacement-kingdom-come-design.md](superpowers/specs/2026-10-28-texture-replacement-kingdom-come-design.md) (pt): spec: texture dump and replace, the Kingdom Come costume recipe; result: no measurable cost.
- 2026-10-28 [superpowers/plans/2026-10-28-texture-replacement-kingdom-come.md](superpowers/plans/2026-10-28-texture-replacement-kingdom-come.md) (pt): plan: texture_mods module, PNG replacement, costume option.
- 2026-10-28 [superpowers/specs/2026-10-28-title-benchmark-design.md](superpowers/specs/2026-10-28-title-benchmark-design.md) (pt, [English](superpowers/specs/2026-10-28-title-benchmark-design.en.md)): spec: built-in title-flyover benchmark, no input, results on screen and in a file; about 4.5 % repeatability.
- 2026-10-28 [superpowers/plans/2026-10-28-title-benchmark.md](superpowers/plans/2026-10-28-title-benchmark.md) (pt): plan: Benchmark button, 60 s measurement, results file.
- 2026-10-29 [superpowers/specs/2026-10-29-reference-optimizations-design.md](superpowers/specs/2026-10-29-reference-optimizations-design.md) (pt): spec: use page epochs to avoid locked texture sampling.
- 2026-10-29 [superpowers/plans/2026-10-29-reference-optimizations.md](superpowers/plans/2026-10-29-reference-optimizations.md) (en): plan for the fast texture proofs.
- 2026-10-29 [superpowers/specs/2026-10-29-texture-storage-reuse-design.md](superpowers/specs/2026-10-29-texture-storage-reuse-design.md) (pt): spec: share storage across sampler-only fetch variants.
- 2026-10-29 [superpowers/plans/2026-10-29-texture-storage-reuse.md](superpowers/plans/2026-10-29-texture-storage-reuse.md) (en): checklist done; on by default in D3D12, off in Vulkan.
- 2026-10-29 [superpowers/specs/2026-10-29-used-constant-mask-design.md](superpowers/specs/2026-10-29-used-constant-mask-design.md) (pt): spec: conservative used-constant mask from the shader microcode.
- 2026-10-29 [superpowers/plans/2026-10-29-used-constant-mask.md](superpowers/plans/2026-10-29-used-constant-mask.md) (pt): checklist for the constant mask, all items done.
- 2026-10-29 [superpowers/specs/2026-10-29-used-texture-mask-design.md](superpowers/specs/2026-10-29-used-texture-mask-design.md) (pt): spec: skip textures the shader pair cannot read.
- 2026-10-29 [superpowers/plans/2026-10-29-used-texture-mask.md](superpowers/plans/2026-10-29-used-texture-mask.md) (en): plan for the texture mask.
- 2026-10-30 [superpowers/plans/2026-10-30-cpu-web-bench.md](superpowers/plans/2026-10-30-cpu-web-bench.md) (pt): checklist: research, bench runner, grouped Arm made the default.
- 2026-10-30 [superpowers/specs/2026-10-30-texture-updates-design.md](superpowers/specs/2026-10-30-texture-updates-design.md) (pt): spec: selective texture updates behind an experimental flag.
- 2026-10-30 [superpowers/plans/2026-10-30-texture-updates.md](superpowers/plans/2026-10-30-texture-updates.md) (pt): checklist done; 618 native cases passed.
- 2026-10-30 [superpowers/specs/2026-10-30-xma-drain-design.md](superpowers/specs/2026-10-30-xma-drain-design.md) (pt): spec: drain decoded XMA subframes in the Work loop.
- 2026-10-30 [superpowers/plans/2026-10-30-xma-drain.md](superpowers/plans/2026-10-30-xma-drain.md) (en): plan: a minimal pinned SDK patch for the XMA drain.
- 2026-11-03 [superpowers/plans/2026-11-03-coop-idle.md](superpowers/plans/2026-11-03-coop-idle.md) (en): plan: co-op idle camera and HUD ownership.
- 2026-11-03 [superpowers/plans/2026-11-03-coop-status.md](superpowers/plans/2026-11-03-coop-status.md) (en): plan: per-player stamina data hand-off.
- 2026-11-04 [superpowers/plans/2026-11-04-coop-apt-stamina.md](superpowers/plans/2026-11-04-coop-apt-stamina.md) (en): plan: decode the APT stamina assets, find the fill and notch objects.
- 2026-11-04 [superpowers/plans/2026-11-04-coop-apt-render-probe.md](superpowers/plans/2026-11-04-coop-apt-render-probe.md) (en): plan: observe the APT draw bridge before replacing anything.
- 2026-11-04 [superpowers/plans/2026-11-04-coop-apt-stamina-instance.md](superpowers/plans/2026-11-04-coop-apt-stamina-instance.md) (en): plan: stamina instance selection, private P2 preview.
- 2026-11-04 [superpowers/specs/2026-11-04-d3d12-native-60fps-design.md](superpowers/specs/2026-11-04-d3d12-native-60fps-design.md) (en): spec: roadmap to more than 60 FPS on D3D12; baseline 41.5 FPS, GPU about 2.56 ms (CPU-bound).
- 2026-11-04 [superpowers/plans/2026-11-04-d3d12-native-60fps-plan.md](superpowers/plans/2026-11-04-d3d12-native-60fps-plan.md) (en): plan: four steps (tracking fix, SRV cache, vs_list admission, native SIMD hot functions).
- 2026-11-05 [superpowers/plans/2026-11-05-object-motion.md](superpowers/plans/2026-11-05-object-motion.md) (en): plan: per-object RG16F motion to DLSS with a raster fallback.

## Not notes

- `index.html`, `style.css`, `js/`, `wasm/`, `.nojekyll`: the original browser installer page (Windows build).
  `js/vendor/README.md` and `wasm/README.md` list the provenance and licenses of the bundled code.
- `data/gpu_groups_gameplay_intel_uhd.csv`, `data/gpu_passes_gameplay_intel_uhd.csv`: a GPU trace of 120 gameplay
  frames on Intel UHD (the source of the post-effects list in `port/src/native_renderer/post_effects.h`).
- `data/xdk_match.tsv`: XDK function signature matches for the native renderer's hook addresses (read by
  `tests/tools/test_game_profile.py` and `tools/native_validate.ps1`).
- `d3d12-texture-tracking-evidence.json`: evidence data of the texture tracking work.
