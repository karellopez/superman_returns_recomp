# Title screen benchmark — design (2026-10-28)

*English translation of [2026-10-28-title-benchmark-design.md](2026-10-28-title-benchmark-design.md), a note by the original author of the project (Portuguese). The original is the reference if they differ.*

## Intent

A built-in benchmark in the style of GTA V: it opens straight into a game scene, with no menu and no interaction at all, renders on its own, measures and shows the result at the end. The scene is Superman's flyover of the city that the game already runs behind the logo on the title screen.

Why: today the benchmark (`tools/bench/*.ps1`) opens the normal game, goes through the menus by pressing keys through Windows (SendInput/HID), enters gameplay and makes Superman walk. This is slow, fragile (window focus, dialogs, opening cutscene) and ties up the PC during the run. The user wants to open it and see the game rendering on its own.

## Goals

- One entry point that opens straight into the benchmark: a `--sr_benchmark=true` option in the game and a "Benchmark" button in the launcher that starts the game with the current settings plus this option.
- Skip the intro videos (`sr_skip_intro` already exists) and stay on the title screen with no player input at all.
- Hide the whole title interface (logo, "PRESS START", copyright, frame lines), showing only the 3D scene.
- Measure a fixed window of the scene and, at the end, show the results on the game screen and save them to a file.
- Work on both native APIs (D3D12 and Vulkan).

## Out of scope

- Driven gameplay benchmark, replay of recorded frames, a camera of its own.
- Comparison between runs inside the game (the file serves that purpose outside it).
- Any automation through HID/SendInput.

## Must not happen (a failure even if it "works")

- Logo, text or menu frame showing during the measurement.
- Measuring the demo video: with the title screen left idle, after ~78 s the game replaces the scene with a gameplay video (FPS locked at 30.0). Measured once on 2026-10-28, Intel UHD, D3D12. The measurement window has to end before it and detect whether it has started.
- The menu advancing during the measurement (someone presses a key or the controller).
- Changing the simulation, the limiter or the game's quality just because it is in benchmark mode: the measurement uses the settings the user chose.

## Facts gathered (2026-10-28)

- `--sr_skip_intro=true` goes straight to the title screen (`port/src/skip_intro.cpp`).
- The title frame is the full city scene (~938 draws on the main 1280×720 target, 66% of the GPU) followed by the interface. Trace of one frame (`sr_native_trace_swap`): the last draw of the scene is the final filter VS `815DF1B3CCBFAA4E` / PS `B397B05F4CE5D5BB`; everything after it is interface: logo sprites (VS `69523DC2B02555D3` / PS `40746066C58DA8D5`), font (VS `73208454D8616B19` / PS `F047F7F01CA481C6`) and a pair VS `FCB6D23E7B941855` / PS `9841B42F263B95DE` (probably the frame). Skipping only the logo PS (`sr_native_skip_ps`) removed the logo and left "PRESS START" and the top line, which confirms that there are several interface shaders.
- The same cut point (right after the final filter) was already studied for gameplay in `docs/pre-hud-boundary-evidence-2026-10-25.md`.
- In the 110 s run, the title appeared ~2 s after the first FPS log and the video started ~78 s later. FPS in the scene ranged from 37 to 122 depending on the flight.
- Not confirmed: whether the flight repeats exactly the same path at each launch, and whether the time until the video is measured in seconds or in frames (on a fast GPU it could arrive earlier, if it is by frames). The Apt functions `SetToggleAttractMode`/`GetToggleAttractMode` (strings at `0x8201B840`/`0x8201B858`) are likely to control the video; the registration point was not found.
- The game already has ImGui dialogs on the host (`GraphicsOptionsDialog`, `superman_returns_app.h` `OnCreateDialogs`), usable for the results screen.

## How it works (decided)

1. **Entry.** `--sr_benchmark=true` turns the mode on and implies `sr_skip_intro`. The launcher button passes the current settings plus this option.
2. **Waiting for the scene.** The mode considers that the scene has started on the first frame in which the scene's final filter (PS `B397B05F4CE5D5BB`) is drawn after boot. 5 s warm-up, then measurement.
3. **No interface.** In each frame, after the final filter draw, all following draws of the frame are discarded until present. This only applies in benchmark mode.
4. **Measurement window.** 60 s after the warm-up (it ends ~67 s after the scene starts, before the video's ~78 s). If during the window there is a frame without the final filter (video, loading), the run is marked invalid and ended there.
5. **No player input.** Throughout the mode, the controller and keyboard input that reaches the game is neutral.
6. **Result.** At the end: results screen (ImGui) over the scene and a saved file. Metrics from the intervals between presents: average FPS, minimum, 1% low and 0.1% low, frame time p50/p95/p99 and maximum, number of frames, duration, and "valid/invalid" with the reason. Along with: API, GPU, resolution, scale, shadow quality, MSAA, VSync, FPS limit and build version.

## My decisions (can be revisited)

- **Duration:** 5 s of warm-up and 60 s measured.
- **File:** `benchmarks/benchmark-AAAAMMDD-HHMMSS.json` next to the executable, with the times of each frame in a `.csv` with the same name.
- **Results screen:** stays open until the user closes it (button or Esc/Enter), and then the game exits. `--sr_benchmark_exit=true` closes on its own right after saving, for scripts, with exit code 0 if valid and other than 0 if invalid.
- **Settings:** the launcher button uses the chosen settings, without forcing VSync off or a limit; they appear in the result.
- **Audio:** stays as it is (the title music plays).

## Left to whoever builds it

- Where to cut the interface draws in each API: D3D12 in the worker (`PrepareDraw`/`Renderer` draws); in Vulkan, in the capture front-end or in the replay, wherever is simpler, as long as the presented frame ends up the same as the D3D12 cut.
- How to neutralize the input (reuse the game's internal input path, like the `SR_BENCH_INPUT` used by `tools/bench/bench_replay.ps1`, or filter when the controller is read).
- How to measure the present intervals (the `SR_FRAME_TIMELINE` timeline and the `guest fps` log already exist as a reference).
- Layout of the results screen.

## Expected verification

- Three launches in a row on the same machine: no interface visible in the measured frames (frame dump at the start, middle and end), no invalid run and average FPS within ±3% between them. If the flight does not repeat and the variation goes beyond that, report it with numbers before accepting.
- One run with the title left idle until the video, to prove that the detection marks it invalid if the window is extended beyond the ~78 s.
- If there is access to a dedicated GPU (RTX 2060), check that the video does not arrive before the end of the window.

## Verification (2026-10-28, i5-13420H + Intel UHD laptop, build from the `feat/title-benchmark` branch)

Same arguments as the launcher button (1280×720, scale 1, shadow 1, MSAA 1, VSync off, no limit), with `--sr_benchmark_exit=true`:

| Run | Exit | Valid | Average FPS | Minimum | 1% low | Frames |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| D3D12 #1 | 0 | yes | 55.1 | 8.4 | 14.0 | 3,305 |
| D3D12 #2 | 0 | yes | 57.9 | 8.7 | 16.4 | 3,472 |
| D3D12 #3 | 0 | yes | 53.0 | 7.6 | 15.0 | 3,178 |
| Vulkan | 0 | yes | 41.6 | 8.9 | 16.4 | 2,499 |
| D3D12, Enter/Space pressed at ~30 s | 0 | yes | 61.1 | 12.0 | 20.3 | 3,667 |
| D3D12, measurement extended to 120 s | 1 | no ("the 3D scene was interrupted…") | — | — | — | — |

Each run takes ~78 s from start to finish. Trace of one frame in D3D12: the scene's final filter is the last draw issued. Screenshots in D3D12 and Vulkan: no logo, no "PRESS START", no frame. Esc on the results screen exits the game.

- **Repeatability below target:** average FPS varied ±4.5% between the three D3D12 runs (target ±3%). The title flight is not identical at each launch, or the traffic and the camera vary. To compare builds, use the average of three runs.
- **Design correction, demo video:** it does not remove the scene. The video is drawn on top of the 3D scene, which keeps being rendered, so the "frame without final filter" criterion did not detect it (the 120 s run came out valid, with FPS locked at ~31 from ~77 s on). Now a call to the FMV player `sub_8235F2D0` during the warm-up or the measurement invalidates the run (`port/src/title_benchmark_hooks.cpp`). The video started ~77 s after the scene in the runs at 41 and at 55 FPS: the trigger is time-based, and the default window (5 + 60 s) ends ~12 s before it.
- **Not verified:** clicking the "Close" button (it falls outside the screen of this laptop with display scaling); RTX 2060.
