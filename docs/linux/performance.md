# Performance on the Steam Deck

What has been measured so far, and the plan toward higher frame rates. Numbers are from runs on one Steam Deck with
a 90 Hz screen; only runs made the same way are compared.

## How it was measured

- The game's own benchmark (`--sr_benchmark=true`): the title-screen city flyover, 5 s warm-up and 60 s measured,
  no input; it reports average FPS, 1 % low and frame-time percentiles ([game-options.md](game-options.md#benchmark)).
- Headless gamescope at 1280x800, 90 Hz, so nothing is on the screen; sound silent (test mode).
- Render scale 1, MSAA 1, shadow quality 1 (the game's own shadow maps) unless a section says otherwise; CPU and GPU
  clocks on automatic (never changed).
- The flyover is not exactly the same every run (Superman's flight differs), so runs of the same setting differ by
  a few FPS, more without a frame limit. Every run is listed; none was removed.

## The play folder build (start-script settings: FXAA on, anisotropic filtering 16x)

Limit 30, VSync asked for by the start script (`--vsync=true`) but **not in effect**: the Linux build did not know
the option before the in-game settings and always presented without VSync (see the VSync section below):

| Run | Shape | FPS | 1 % low | p50 ms | p99 ms | frames > 50 ms |
| --- | --- | --- | --- | --- | --- | --- |
| n1 | 16:10 | 29.9 | 18.8 | 33.2 | 46.1 | 7 |
| n2 | 16:10 | 29.9 | 18.2 | 33.2 | 44.5 | 7 |
| n1 | 16:9 | 29.9 | 19.2 | 33.4 | 44.2 | 4 |
| z3 (the finished play folder) | 16:10 | 29.9 | 19.1 | 33.3 | 43.8 | 5 |

Limit 45: 40.7 and 40.5 FPS (1 % low 22.5 and 22.9) in 16:10. 45 does not hold yet, so the start script uses 30,
which also lands evenly on the 90 Hz screen (every picture stays exactly 3 refreshes).

### The QueryProtect fix

The same build with the fix switched off (`SR_QUERY_PROTECT_PROCMAP=0`), interleaved with the runs above: 29.5 and
29.7 FPS (16:10), 29.3 (16:9), with 10-19 frames over 50 ms instead of 4-7; at limit 45: 35.8 FPS instead of
40.5-40.7.

What it fixes: the renderer write-protects memory pages to notice when the game changes a texture or buffer. Each
first write is a page fault, and the runtime's Linux handler asked "what protection does this page have?" by reading
and parsing all of `/proc/self/maps` (thousands of lines) on every fault. Windows answers the same question with one
cheap call. The fix (`port/src/platform/linux_query_protect.cpp`) answers it with one `PROCMAP_QUERY` ioctl (Linux
6.11 or newer; older kernels and `SR_QUERY_PROTECT_PROCMAP=0` use the runtime's own way). The biggest effect was on
videos: the attract video played at 1.4 pictures a second before the fix and at 30 after it, so the story's video
cutscenes, which use the same video player, are affected too.

### The first city load

When the city is loaded for the first time, thousands of buffers and about 480 textures are created within about
1.5 s. At the 30 limit, the frames lost in the first 4 s after the load starts were 20.4-29.4 with the fix and
33.6-35.2 without it. The Windows build under Proton (Direct3D 12) lost 20-21 frames in the same place.

## VSync and the frame limit in the in-game settings

Before the in-game settings the Linux build did not know the `vsync` option (the runtime defines it in its GPU
module, which the Linux build does not link), so the game always presented without VSync, whatever the start script
asked for. The Linux build now defines it and the default is on. The game's own benchmark (title flyover, 16:10,
limit 30, FXAA, 16x, one run each, December 2026):

| Program | VSync | FPS | 1 % low |
| --- | --- | --- | --- |
| before the in-game settings | (not in effect) | 29.9 | 18.4 |
| with the in-game settings | on (default) | 30.0 | 18.9 |
| with the in-game settings | off | 29.9 | 19.4 |

No difference beyond the run-to-run spread. In the tutorial street (limit 30, three interleaved pairs, mean of the
game's FPS over 22 s): VSync on 29.8 / 29.4 / 29.7, off 29.7 / 29.6 / 29.8; the lowest 2-second value 28.3-28.6
with VSync on and 29.1-29.3 with it off. One earlier VSync-on run had a dip to 18-19 FPS for about 8 s that no other
run had.

A higher limit makes the title flyover faster (58-60 FPS at a limit of 60 in a test run) but not gameplay: in the
tutorial street the game stays at about 28-30 FPS whatever the limit.

## Shadow quality

The in-game SHADOW QUALITY ([shadows.md](shadows.md)), December 2026, the final program, 16:10 with the Deck
defaults (limit 30, VSync, FXAA, 16x), two interleaved runs per level. Street = the tutorial street, the game's FPS
between 36 and 58 s; flyover = the game's own benchmark. GPU = busy time per frame (median) at the automatic clock:

| Level | Street FPS | Flyover FPS | Flyover 1 % low | GPU ms street / flyover |
| --- | --- | --- | --- | --- |
| LOW (640x640) | 28.6 / 29.4 | 29.9 / 29.9 | 18.8 / 18.3 | 23.7-26.0 / 14.7-15.1 |
| MEDIUM (1280x1280, default) | 29.0 / 28.8 | 29.9 / 29.9 | 17.0 / 19.1 | 29.7-29.9 / 20.1-21.7 |
| HIGH (2560x2560) | 23.8 / 23.6 | 28.1 / 28.1 | 15.7 / 16.4 | 40.4-40.9 / 33.8-34.0 |

MEDIUM costs about 5 ms of GPU time per frame and keeps the limit of 30 like LOW; HIGH makes the GPU the limit
(about 24 FPS in the street). These runs had the frame timeline on, which costs a little in every run alike.

## Render scale and AMD FSR 1

The in-game RENDER SCALE ([render-scale.md](render-scale.md)), December 2026, the same program for every setting,
16:10 with the Deck defaults (FXAA, 16x, MEDIUM shadows unless noted), two interleaved series of runs (the second in the
reverse order), the frame timeline on in every run. Street = the tutorial street at the default limit of 30, the
game's FPS between 36 and 58 s; flyover = the game's own benchmark with **no frame limit and VSync off**, to show the
headroom. GPU = the GPU's busy time per frame (median). The GPU clock is on automatic and moves with the load, so
the busy time alone hides the savings: the mean clock during the measured part (read every 2 s) and busy time x
clock (millions of GPU cycles per frame, "work") are listed too.

MEDIUM shadows (the default):

| Render scale | Street FPS (limit 30) | Flyover FPS, no limit | Flyover 1 % low | Flyover GPU busy ms / clock MHz | Flyover GPU work (Mcycles/frame) |
| --- | --- | --- | --- | --- | --- |
| 100 % (default) | 27.9 / 29.1 | 50.0 / 50.6 | 11.2 / 10.8 | 21.8 / 872, 21.5 / 867 | 19.0 / 18.6 |
| 75 % AMD FSR 1 | 29.1 / 29.1 | 50.2 / 49.7 | 10.6 / 11.1 | 21.3 / 719, 20.8 / 691 | 15.3 / 14.3 |
| 75 % bilinear | 28.9 / 29.0 | 46.8 / 45.8 | 11.0 / 10.5 | 21.0 / 708, 21.8 / 639 | 14.9 / 13.9 |
| 67 % AMD FSR 1 (1 run) | - | 50.2 | 10.7 | 20.7 / 726 | 15.0 |
| 50 % AMD FSR 1 | 29.4 / 28.2 | 50.7 / 50.4 | 11.6 / 10.5 | 19.9 / 663, 20.0 / 699 | 13.2 / 14.0 |
| 150 % (supersampling) | 26.3 / 26.1 | 45.0 / 45.0 | 9.7 / 9.3 | 25.8 / 1197, 24.6 / 1195 | 30.9 / 29.4 |
| 200 % (1 run) | - | 36.5 | 7.5 | 26.7 / 1413 | 37.7 |

LOW shadows, flyover without a limit (100 % and 50 % twice, the others once):

| Render scale | Flyover FPS | GPU busy ms / clock MHz | GPU work (Mcycles/frame) |
| --- | --- | --- | --- |
| 100 % | 50.3 / 49.2 | 20.5 / 608, 17.8 / 603 | 12.5 / 10.7 |
| 75 % AMD FSR 1 | 48.6 | 15.8 / 526 | 8.3 |
| 75 % bilinear | 45.1 | 17.4 / 459 | 8.0 |
| 50 % AMD FSR 1 | 43.9 / 43.9 | 15.9 / 407, 16.2 / 417 | 6.5 / 6.8 |
| 150 % | 44.1 | 25.1 / 955 | 24.0 |

What this means on the Deck today:

- **A lower render scale does not raise the frame rate yet.** In the street the game stays near its limit of 30 at
  every scale up to 100 %, and without a limit the flyover stays at about 50 FPS at 100 %, 75 % and 50 % with FSR 1:
  the limit is the CPU side of the game (the render thread), not the GPU.
- **It does lower the GPU's work per picture**: with MEDIUM shadows by about a fifth at 75 % and about a quarter at
  50 % (the shadow maps and the glow passes are not scaled, so the saving is smaller than the pixel count); with LOW
  shadows by about 30 % and 40 %. The automatic GPU clock then drops (about 700 instead of 870 MHz). This is the
  headroom the 60/90 FPS work will need.
- **The automatic clock can overshoot**: with LOW shadows 50 % lost about 6 FPS in the uncapped flyover (twice),
  and 75 % bilinear ran about 4 FPS below 75 % FSR 1 in both series, both with a lower clock and about the same
  work. The clock was never changed for these tests.
- **Supersampling costs frame rate**: 150 % holds about 26 FPS in the street (the GPU becomes the limit) and 45 in
  the uncapped flyover; 200 % gives 36.5 there.
- AMD FSR 1 itself (EASU and RCAS on a 1280x800 picture) is small next to that: it is within the run-to-run spread of
  the bilinear runs' work.
- Default: 100 %. 75 % with FSR 1 looks close to it (pictures in [render-scale.md](render-scale.md)) at less GPU work.

## MSAA

The MSAA line of the in-game settings ([antialiasing.md](antialiasing.md)). Final program, 16:10, MEDIUM shadows,
interleaved runs (the second series in reverse order), frame timeline on, GPU clock on automatic (only read). Flyover
= the game's benchmark with no FPS limit and VSync off; street = the tutorial street at the 30 limit (FPS 36-58 s).
GPU = median busy ms per frame and the mean clock; work = busy x clock (million GPU cycles per frame). MSAA rows with
FXAA off.

| Setting | Flyover FPS (1 % low) | Flyover work | Street FPS | Street work |
| --- | --- | --- | --- | --- |
| FXAA (default) | 45.5 (10.1) / 49.3 (10.5) | 18.0 / 17.4 | 28.6 / 28.4 | 15.2 / 20.8 |
| off | 49.5 (11.2) / 52.9 (11.4) | 18.0 / 15.1 | - | - |
| MSAA 2x | 50.3 (10.3) / 47.0 (10.5) | 17.5 / 18.7 | 28.4 / 28.2 | 19.2 / 19.3 |
| MSAA 4x | 47.4 (9.5) / 50.2 (10.6) | 20.2 / 16.0 | 27.8 / 27.9 | 19.5 / 20.6 |
| 75 % FSR 1 + FXAA | 49.5 (11.5) / 50.4 (11.2) | 14.3 / 17.2 | - | - |
| 75 % FSR 1 + MSAA 2x | 49.0 (11.1) / 49.5 (10.9) | 16.1 / 15.4 | - | - |
| 75 % FSR 1 + MSAA 4x | 51.2 (10.9) / 51.3 (11.0) | 16.7 / 14.5 | 28.5 / 28.2 | 12.3 / 15.6 |
| 150 % (FXAA off) | 44.6 (9.1) / 43.7 (9.3) | 30.5 / 29.2 | - | - |

At 100 % the game is held by its CPU side: the flyover spread between two runs of one setting (up to 3.8 FPS) is
larger than the differences between settings, and MSAA 4x costs about 0.6 FPS in the street. Where the GPU is the
limit, pairs in the order without / with / with / without MSAA 4x:

| Scene | Without MSAA | With MSAA 4x | GPU busy ms (MHz) without -> with |
| --- | --- | --- | --- |
| flyover, 150 %, FXAA off | 43.9 / 47.6 FPS | 41.8 / 45.1 FPS | 26.9 (1147), 21.4 (1200) -> 28.1 (1180), 22.4 (1242) |
| street, HIGH shadows, FXAA on | 23.9 / 23.5 FPS | 23.1 / 23.0 FPS | 40.2 (1192), 40.4 (1078) -> 42.8 (1259), 42.9 (1264) |

So MSAA 4x adds roughly 5-10 % of a frame's GPU work on the Deck (the shadow maps, post effects and HUD are not
multisampled).

## Without a frame limit

Measured before the QueryProtect fix (builds of the 16:10 work, FXAA off, anisotropic filtering at the game's own):
41.9-49.3 FPS between runs of the same build. Two warnings for these numbers:

- On Linux the first city load falls inside the measured minute (on the Windows build it falls into the warm-up),
  so the no-limit runs include it and its long frames.
- Without a limit the pictures land unevenly on the 90 Hz screen (a mix of 1 and 2 refreshes), which looks less
  smooth than a steady 30, even at a higher average.

Measured again in December 2026 (Deck defaults, MEDIUM shadows, FXAA): the title flyover 47.2 and 49.5 FPS (the
game's benchmark, two runs), the tutorial street 28.4-28.8 and Midtown 29.7-29.9, the same as at the limit of 30
(see below). In gameplay a limit of 60 gives more than no limit (Midtown 35.0 FPS), because without a limit
every thread needs more time per frame.

## Where the time goes in gameplay (December 2026)

Measured with the frame timeline (`SR_FRAME_TIMELINE`, now with the render thread's own CPU time per frame and the
recorder's hitch causes), a per-thread CPU sampler (`/proc`) and `perf` (user space, the game's process only), on
three routes: the tutorial street (new game; standing in the street, then flying after the tutorial's take-off),
Midtown from a saved game (flying with the right trigger held) and the title flyover (the game's benchmark). Deck
defaults (1280x800, 16:10, MEDIUM shadows, FXAA, 16x), warm caches, clocks on automatic. Busy time per frame, median:

| Route, limit | FPS | Render thread (CPU) | Replay worker | Vulkan recorder | GPU (clock) |
| --- | --- | --- | --- | --- | --- |
| Tutorial street, limit 30 (standing / flying) | 28.5 / 28.2 | 31.5 / 32.4 ms | 19.7 / 20.1 ms | 28.5 / 29.5 ms | 30.2 ms (667 MHz) / 31.0 ms (509 MHz) |
| Tutorial street, no limit (standing / flying) | 28.8 / 28.4 | 30.5 / 32.5 ms | 17.8 / 19.3 ms | 27.6 / 30.3 ms | 27.3 ms (818 MHz) / 30.3 ms (668 MHz) |
| Midtown flight, limit 30 | 29.9 | 25.0 ms (+8 ms waiting for the limit) | 13.6 ms | 20.0 ms | 20.5 ms (658 MHz) |
| Midtown flight, no limit (2 runs) | 29.7 / 29.9 | 30.6 / 30.8 ms | 18.7 / 18.3 ms | 27.9 / 27.6 ms | 28.9 ms (726 MHz) / 28.6 ms (722 MHz) |
| Title flyover, limit 30 (2 runs) | 29.7 / 29.9 | 21.9 / 23.4 ms | 12.4 / 13.0 ms | 15.9 / 18.8 ms | 19.1 ms (649 MHz) / 20.0 ms (850 MHz) |
| Title flyover, no limit (2 runs) | 47.5 / 49.6 | 20.7 / 17.4 ms | 11.4 / 9.8 ms | 18.0 / 15.3 ms | 19.3 ms (852 MHz) / 17.1 ms (849 MHz) |

CPU per thread (% of one core, street): the render thread ~95 %, the Vulkan recorder ~97 %, the replay worker
~55 %, the game's simulation ~20-25 %, and, before the fix below, the runtime's audio worker ~79 % doing nothing
useful. The Deck has 4 cores (8 hardware threads), so the busy threads share cores and the APU's power budget.

What the threads do (perf):

- **Render thread** (the game's render code plus the port's capture of its draws): about half is the port's capture
  and front end (copying the device state and constants per draw, texture and buffer checks, hashing, the PM4
  mirror) and libc copies; the other half is the game's own render code (recompiled functions and the native
  rewrites of the layer walk, object LOD, draw segments and light tests). In the street that is roughly 15-16 ms each.
- **Vulkan recorder**: about 3,000 draws a frame in the street at ~10 us each: bindings ~6.6 ms, descriptors ~6.7,
  uploads ~4.5, commands ~3.4, textures ~2.9, render targets ~1.9, pipeline lookups ~2 ms.
- **Replay worker**: decoding the captured packets, almost half of it memory copies.

## Why gameplay stays near 30 FPS

The game itself has a 30 FPS gate: its render scheduler releases a picture only every 33.3 ms. The port's hook
(`sr_native_guest_render_scheduler`, on by default) replaces that period by the frame limit: with the hook off, the
title flyover stays at 29.8 FPS at a limit of 60; with it, 41.5. The game's world keeps its own 30 steps a second.

In gameplay the gate is open, but the render thread is busy for the whole frame: about 31-33 ms of CPU per frame in
the street and in Midtown (its own CPU time per frame, measured), so it cannot make more than about 30 frames a
second. The recorder (~28 ms) and the GPU (24-30 ms at the automatic clock) are right behind it. The title flyover is
lighter (~20 ms on the render thread), so it reaches 45-50 FPS without a limit.

| Run (warm) | FPS | Render thread CPU per frame |
| --- | --- | --- |
| Street, limit 30 / limit 60 / no limit (flying) | 28.2 / 30.1 / 28.4 | 32.4 / 30.4 / 32.5 ms |
| Midtown, limit 30 / limit 60 / no limit | 29.9 / 35.0 / 29.7-29.9 | 25.0 (+8 ms waiting) / 26.5 / 30.6-30.8 ms |
| Street, limit 60 with the world also at 60 steps (`--sr_native_guest_sim_scheduler`) | 28.1 / 28.2 | 32.2-32.6 ms |

Without a limit (and VSync off) every thread needs more time per frame than at a limit of 60, so for the most
pictures in gameplay a limit of 60 is better than "unlimited" today. Running the world at 60 steps doubles the
simulation's CPU and gives no more pictures (it would also change the game's timing; not tested).

So 60 FPS in gameplay needs the render thread, the recorder and the replay worker each under 16.7 ms, and the GPU
too. The game's own render code alone is about 15-16 ms per frame in the street, so a real 60 is just possible after
the port's own costs are cut, and a real 90 (11.1 ms) is not; 90 on screen needs in-between pictures made by the
renderer from the game's 30 world steps.

## Stutters and hitches

Every frame longer than 50 ms (or longer than twice the target) was listed with its cause, from the timeline rows of
that frame:

| Run (limit 30) | Frames > 50 ms | Main causes |
| --- | --- | --- |
| Street, warm, before the switches (2 runs, gameplay from 30 s) | 253 | 189 every-16th-frame texture re-check bursts (worst 87 ms), 59 heavy frames of the render thread (worst 64 ms), 5 when the street first appears |
| Street, warm, with the switches (2 runs, from 30 s) | 22 | 18 heavy frames of the render thread (worst 64 ms), 4 when the street first appears (75 ms) |
| Street, first start with empty caches (whole run) | 95 | 20 frames waiting for pipelines (5.3 s of pipeline creation for 216 pipelines, worst frame 1.16 s at the title), re-check bursts, the title's first city load |
| Street, second start (whole run) | 75 | the title's first city load (page faults, worst 485 ms), re-check bursts; no pipeline made during play (all 216 prepared before the title in 4 ms) |
| Midtown, first start / second start (whole run) | 41 / 22 | pipelines (225, 5.0 s, worst 886 ms at the title) / the title's first city load (540 ms) |

Not a cause on these routes: shaders translated during play (none, warm or cold: the shader library covers them),
the pipeline cache written to disk (5-8 ms when new pipelines were made), file reads (the archives come from the
page cache after the first load), the sound thread. The first city load at the title (0.5 s) and the pipelines of a
first start are the largest single hitches left; making the pipeline set complete before the title (prepared from a
shipped description file) is planned.

## Switches for steadier frames (December 2026)

Three changes, each with its own switch (on by default on Linux, `=0` = the behaviour before):

| Switch | What it does |
| --- | --- |
| `SR_AUDIO_WORKER_WAIT_SLEEP` | The runtime's audio worker waited for its sound clients by checking them in a loop without sleeping (about 80 % of a CPU core all the time). It now sleeps 0.5 ms between the checks; only that thread is affected. |
| `SR_NATIVE_TEXTURE_RECHECK_SPREAD` | Unchanged small textures are re-checked with a backoff of up to 16 frames; textures loaded together were re-checked in the same frame, hundreds at once, twice a second (a 15-20 ms longer frame). Each texture now has its own frame of the 16. |
| `SR_VULKAN_REPEAT_HZ` | Without a frame limit, the same picture is shown again at most 120 times a second (it was 170-280 a second in the flyover). A new picture is still shown at once. |

All three together against all three off (same program, runs in the order on, off, off, on):

| Scene (window) | Switches | FPS | 1 % low | Frames > 50 ms | Frame-time spread (sd) | GPU busy / clock |
| --- | --- | --- | --- | --- | --- | --- |
| Street, limit 30, standing (36-58 s) | on | 28.2 / 29.2 | 21.5 / 23.3 | 5 / 2 | 4.3 / 3.2 ms | 24.5 ms (815 MHz) / 24.1 ms (878 MHz) |
| | off | 28.9 / 29.0 | 17.6 / 19.2 | 38 / 17 | 6.5 / 5.7 ms | 30.0 ms (608 MHz) / 30.3 ms (640 MHz) |
| Street, limit 30, flying (100-128 s) | on | 29.0 / 29.6 | 23.0 / 24.3 | 2 / 1 | 3.1 / 2.7 ms | 23.8 ms (896 MHz) / 23.2 ms (1026 MHz) |
| | off | 28.4 / 29.6 | 17.6 / 19.3 | 40 / 10 | 6.4 / 5.4 ms | 30.0 ms (610 MHz) / 28.7 ms (698 MHz) |
| Street, no limit, flying (100-128 s) | on | 30.8 / 29.3 | 24.0 / 22.6 | 1 / 1 | 3.4 / 4.4 ms | 23.8 ms (975 MHz) / 23.2 ms (862 MHz) |
| | off | 27.9 / 29.4 | 19.7 / 19.3 | 14 / 15 | 5.8 / 5.8 ms | 30.6 ms (630 MHz) / 29.2 ms (772 MHz) |
| Midtown, no limit (44-120 s) | on | 30.3 | 23.6 | 0 | 3.2 ms | 24.0 ms (796 MHz) |
| | off | 29.8 | 19.2 | 45 | 6.0 ms | 28.7 ms (687 MHz) |
| Title flyover, no limit (benchmark minute) | on | 49.6 / 49.2 | 26.5 / 25.2 | 16 / 15 | p99 37.8 / 39.7 ms | 16.6 ms (1000 MHz) / 16.5 ms (892 MHz) |
| | off | 47.9 / 51.0 | 22.1 / 23.1 | 15 / 14 | p99 45.3 / 43.3 ms | 18.6 ms (765 MHz) / 16.2 ms (812 MHz) |

1 % low here = 1000 / the 99th percentile frame time of the window. The average frame rate does not change: the
render thread is still the limit. The flyover's frames over 50 ms are the first city load, which falls inside the
benchmark's measured minute without a limit.

## Where the time goes (no limit, an earlier measurement before the QueryProtect fix)

Busy time per frame, median, from the renderer's frame timeline (`SR_FRAME_TIMELINE`):

| Part | ms per frame |
| --- | --- |
| the game's render thread (the recompiled game code plus the renderer's capture of its draws) | 25.2 |
| of which the timed part of the capture | 3.5 |
| the replay worker | 12.4 |
| the Vulkan recorder thread | 20.6 |
| GPU (clock on automatic) | 17.5 |

For 90 FPS every one of these must stay under 11.1 ms. The game's world (game logic, physics, enemy behaviour) updates 30 times a
second at every frame limit; only the drawing runs faster. For comparison, the Windows build (Direct3D 12) run
under Proton on the same Deck needed about 17.5 ms per frame on its render thread.

## The plan toward 90 FPS (a plan, not done)

In order, each change with its own switch and measured on and off:

1. Steadier first: the other threads that wait by spinning (the runtime's timer thread, the vblank pacer), and a
   complete set of pipelines prepared before the title from a shipped description file (no pipeline made during
   play, also on a first start), then the loads (page faults when a city part is loaded).
2. Cut the port's own CPU costs for a steady 45 and then 60: on the render thread the per-draw copies and checks of
   the capture (about half of its time), in the Vulkan recorder the bindings and descriptors (most of its ~28 ms),
   in the replay worker the copies. The GPU then needs a higher clock or render scale 75 % with AMD FSR 1 for 60.
3. The game's own render code is about 15-16 ms a picture in the street: a real 60 is just possible, a real 90 is
   not. For 90 on screen: in-between pictures made by the renderer (the last recorded frame drawn again with an
   interpolated camera), with the game's world kept at its own 30 steps, and even frame pacing on the 90 Hz screen.

## Other plans (not done)

- SMAA as a post antialiasing choice next to FXAA ([antialiasing.md](antialiasing.md#not-available)).
- Game options found in the game code: field of view, draw distance, cheats.
- A single-file AppImage with its own data folder.

## Background

The original project's notes on CPU and frame pacing: the FPS unlock
([English translation](../upstream-notes/xenia-canary-fps-unlock-2026-10-27.en.md)) and the
[index of all notes](../upstream-notes/README.md) (most notes are in Portuguese).
