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
first start were the largest single hitches left; both are fixed in the next section (the city load's longest frame
is now 0.1-0.17 s, and a folder with a description list prepares every known pipeline before the title).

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

## Hitches at loads, on a first start, and frame pacing (December 2026)

Each change has its own switch: on by default on Linux, `=0` (or the value named) gives the behaviour before; the
Windows build is unchanged.

| Switch | What it does |
| --- | --- |
| `SR_ALLOC_FIXED_PROCMAP` | **The half-second frame when the title loads the city.** The runtime takes guest memory into use with `rex::memory::AllocFixed`. For a range that is already mapped (the guest memory views always are) it read `/proc/self/maps` line by line to check that the mappings cover the range, and then changed the protection. The game takes its physical memory 4 KB at a time (both views of each page), so the city load made thousands of these reads in one frame: about 0.3-0.4 s of kernel time on the game's render thread (found with `strace`: `openat("/proc/self/maps")` after every `mmap(..., MAP_FIXED_NOREPLACE) = EEXIST`). The program now makes the same check with one `PROCMAP_QUERY` ioctl per mapping (as the QueryProtect fix); the mmap, the conditions and the protection change are the runtime's. |
| `SR_WATCH_UNWATCH_KB` (default 64) | When the game writes into a page the renderer watches (a texture it keeps), the whole aligned 64 KB block is unwatched and counted as written, instead of that one 4 KB page. A texture written page after page then costs one access violation per 64 KB instead of one per 4 KB. Pages of the block that were not written are only read again (a re-check that finds the same bytes changes nothing); Xenia's shared memory does the same with 256 KB blocks. `4` = the page only. |
| `SR_VBLANK_PRECISE_SLEEP` | The vblank thread (it gives the game its vblank interrupts, 2 per picture) yielded in a loop for the last 2 ms before each vblank: about 9 % of a CPU core at the 30 limit, 13 % at 45. It now sleeps until 0.2 ms before the vblank and waits only that last part: about 1 %. The vblank comes at the same moment (the game's world still steps 30.0 times a second, game time / wall time 1.0000). |
| `SR_VULKAN_PRUNE_DESCRIPTIONS` | Pipeline descriptions whose shaders are not in the shader library can never be prepared (they came from an older build of the shader tools); they are dropped from `driver.cache.descriptions` at start. |
| `SR_VULKAN_PREWARM_THREADS` (default half the CPU threads, at most 4) | The described pipelines are prepared before the title on several threads at once. With the GPU driver's cache current this takes ~16 ms for 658 pipelines; with an empty one (first start, driver update) about 25 ms per pipeline, now shared by 4 threads. `1` = one after the other. |
| `SR_VULKAN_PIPELINE_SEED_FILE` | A description file next to the program, `superman_returns_vulkan.pipelines` (the same format as `shader_cache/vulkan/driver.cache.descriptions`), is merged into the local descriptions at every start. Made on the player's machine (it describes the player's game): `cp shader_cache/vulkan/driver.cache.descriptions superman_returns_vulkan.pipelines` in a play folder that has been played (or run through the test routes) with the current program. It is never part of the source. |
| `SR_PRESENT_LATE_GRACE_US` (default one refresh of the screen less 1 ms) | **Evener pictures at a frame limit.** The presenter shows a new picture on a fixed grid of slots (every 1/limit s). The game finishes its pictures on its own 30-a-second rhythm, and when that rhythm sits right at the slots, a picture that comes a fraction of a millisecond after its slot waited for the next one: the last picture stayed twice as long (6 refreshes at 30) and the next slot then had two new pictures, one of which was never shown. With VSync on and a limit, the presenter now waits up to one refresh after the slot for a late picture and shows it at once (one refresh late); the slots stay where they were. Nothing is drawn differently. `0` = no wait. |

### The city load

Every start loads the city at the title screen (12-15 s after the start). The longest frame there, its kernel time
on the render thread, and the render thread's kernel time over 10-20 s after the start (frame timeline; street and
Midtown runs at 30 and 45, warm caches):

| Program | Runs | Longest frame | Its kernel time | Frames > 100 ms | Kernel time, 10-20 s |
| --- | --- | --- | --- | --- | --- |
| before | 7 | 396-558 ms | 297-417 ms | 3-5 | 1,391-1,613 ms |
| after | 6 | 101-135 ms | 56-83 ms | 1-2 | 892-1,097 ms |
| after, `SR_ALLOC_FIXED_PROCMAP=0` | 2 | 435 / 520 ms | 326 / 397 ms | 5 / 5 | 1,501 / 1,461 ms |

What is left at the load (6-10 frames of 50-170 ms, 1-2 of them over 100 ms): the first touch of guest memory pages (6,000-19,000 page faults in
one frame) and the first capture of about a thousand new textures and buffers.

The write-watch block, in the tutorial's loading scene (28-34 s of the street route, where the game writes watched
textures continuously): access violations 10,500-11,200 a second with 4 KB, 720 with 64 KB, 210 with 256 KB; the
render thread's time per frame 10.2, 7.1 and 7.2 ms, its kernel time 4.3, 1.6 and 1.5 ms.

### Before and after, warm caches

Interleaved runs, the same warm caches, VSync on; "before" = the program before these changes, "after" = with all of
them except the late-picture wait, "final" = all of them (separate interleaved runs). FPS / 1 % low / 0.1 % low /
frames > 50 ms / frame-time sd (time between two of the game's pictures), then the share of pictures that stayed the
target number of refreshes on the 90 Hz screen and the spread (sd) of how long pictures stayed:

| Scene, limit (window) | Program | FPS | 1 % low | 0.1 % low | > 50 ms | sd | On target | Time on screen, sd |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Street, 30, standing (36-58 s) | before | 29.5 / 29.5 | 22.3 / 23.4 | 15.0 / 12.9 | 3 / 2 | 3.3 / 3.2 ms | 97.0 / 97.5 % | 6.0 / 6.4 ms |
| | after | 29.7 / 29.4 | 24.2 / 20.9 | 16.9 / 13.4 | 2 / 3 | 2.7 / 3.5 ms | 97.8 / 97.0 % | 5.4 / 6.8 ms |
| | final | 29.1 / 29.3 | 20.2 / 21.1 | 16.2 / 12.7 | 4 / 3 | 3.5 / 3.5 ms | 96.1 / 96.7 % | 5.6 / 5.2 ms |
| Street, 30, flying (100-128 s) | before | 29.3 / 29.9 | 23.2 / 24.3 | 15.2 / 21.3 | 2 / 0 | 3.2 / 2.8 ms | 97.1 / 97.3 % | 5.6 / 5.4 ms |
| | after | 30.0 / 29.9 | 25.1 / 24.7 | 23.1 / 21.5 | 0 / 0 | 2.5 / 2.6 ms | 96.5 / 97.6 % | 6.1 / 5.1 ms |
| | final | 29.9 / 29.9 | 24.6 / 25.1 | 21.5 / 23.4 | 0 / 0 | 2.5 / 2.5 ms | **99.5 / 99.3 %** | **2.0 / 1.8 ms** |
| | final, wait off | 29.8 / 30.0 | 24.8 / 25.4 | 22.6 / 23.9 | 0 / 0 | 2.6 / 2.5 ms | 91.7 / 97.4 % | 9.2 / 5.3 ms |
| Midtown, 30 (44-120 s) | before | 30.0 | 24.1 | 23.0 | 0 | 3.2 ms | 96.5 % | 6.1 ms |
| | after | 30.0 | 24.5 | 22.5 | 0 | 2.9 ms | 97.8 % | 5.0 ms |
| | final / wait off | 30.0 / 29.9 | 24.3 / 25.4 | 23.1 / 23.5 | 0 / 0 | 3.1 / 2.3 ms | 98.0 / 96.5 % | 2.4 / 6.1 ms |
| Title flyover, 30 (benchmark minute) | before | 29.9 | 25.4 | 14.4 | 3 | 3.1 ms | 97.2 % | 6.3 ms |
| | after | 30.0 | 25.1 | 22.1 | 1 | 2.5 ms | 97.0 % | 5.9 ms |
| Street, 45, flying (100-128 s) | before | 31.8 / 31.2 | 24.3 / 25.2 | 22.8 / 23.4 | 0 / 0 | 2.9 / 2.8 ms | 58.7 / 55.7 % | 10.8 / 11.0 ms |
| | after | 30.1 / 31.8 | 25.3 / 24.8 | 20.0 / 17.9 | 0 / 2 | 2.5 / 3.0 ms | 50.6 / 58.9 % | 11.1 / 10.9 ms |
| | final / wait off | 31.3 / 30.6 | 24.2 / 24.6 | 18.6 / 20.6 | 1 / 0 | 3.1 / 3.6 ms | 34.9 / 52.7 % | 7.1 / 11.1 ms |
| Midtown, 45 (44-120 s) | before | 37.8 | 27.3 | 24.9 | 0 | 3.5 ms | 80.8 % | 8.6 ms |
| | after | 36.7 | 27.5 | 25.6 | 0 | 3.5 ms | 77.3 % | 9.2 ms |
| Title flyover, 45 (benchmark minute) | before | 38.9 | 25.6 | 17.9 | 3 | 4.7 ms | 83.1 % | 8.6 ms |
| | after | 39.2 | 27.0 | 19.9 | 3 | 4.6 ms | 83.3 % | 8.4 ms |

In words: in warm play the frame rate and the slow frames stay where the render thread puts them (the differences are
within the spread of two runs). What changed is how evenly the pictures reach the screen at a limit: at 30 almost
every picture now stays exactly 3 refreshes when flying (before, 1-2 pictures a second stayed 6 refreshes and the
next one was skipped). At 45 the game makes only about 30 pictures a second in the street, so the pictures cannot
stay 2 refreshes each; with the wait they mostly stay 3 (2: 305, 3: 377, 4: 192 in one run, against 2: 451, 4: 404
without it): less even by the 45 target, but closer to an even 30. The vblank thread uses 1.1 % of a core at 30 and
1.6 % at 45 instead of 8.7-8.8 % and 13.0-13.1 %; all threads together 304-313 % of a core in the street at 30 instead
of 309-326 %.

### First start and second start

The street route at 30 from the start (title, city load, new game, tutorial street), whole runs; the first start with
no `shader_cache/vulkan` at all, then the second start of the same folder:

| Program, start | Frames > 50 ms | Longest frame | Pipelines made during the run | Prepared before the title |
| --- | --- | --- | --- | --- |
| before, first start | 24 | 940 ms (pipelines, title) | 179 (4.3 s of creation) | 0 |
| before, second start | 21 | 498 ms (city load) | 23 | 197 |
| after, first start, with the description file next to the program | 15 | 179 ms (city load) | 0 | 661 in 2,978 ms (4 threads; 6,465 ms with 1) |
| after, second start | 12 | 177 ms (city load) | 0 | 661 in 16 ms |
| after, first start, without the description file | 25 | 1,259 ms (pipelines, title) | 194 (4.8 s) | 0 |
| before, the older play folder's own cache (682 descriptions, 152 of them dead) | 23 | 650 ms | 44 (2.4 s) | 530 |

Without a description list nothing can be prepared, so a folder that has never run still makes its pipelines the
first time (the last but one row). A pipeline that is not in the list (a place or a setting never seen with this
program) is also still made during play, once.

### What did not change

- The runtime's timer thread (`TimerQueue::TimerThreadMain`, no name of its own) uses 13-15 % of a CPU core. It waits
  for its next timer (a 1 ms timer runs all the time) with a spin wait compiled into the runtime: thousands of pause
  instructions before each wait gives up and yields. Making those yields sleep instead (a test version: 250 or
  1000 us) did not lower it (14.6 % -> 14.2 % / 13.2 %): the cost is the pause loop inside the runtime, which the
  program cannot reach from outside. It needs a change in the runtime (the SDK).
- Frame pacing on the 90 Hz screen: the presenter already shows a picture every 1/limit s of the steady clock, and
  with VSync on (FIFO, 4 swapchain images, so the queue never fills at 30 or 45) a limit of 30 gives exactly 3
  refreshes and 45 exactly 2 whenever the game delivers its picture in time. The "60 Hz" was only in the log (the Linux
  build never asked for the screen's rate); the log now names the screen's rate and the refreshes per picture. The
  rate X11 reports under gamescope is the mode Xwayland made for the screen (89.887 Hz for 90 Hz), not the exact rate,
  so the pace itself is not taken from it. A limit that does not divide the refresh rate (60 on 90 Hz) cannot keep
  every picture equally long; the log says so.
- At the 45 limit the game makes only about 30 pictures a second in the street, so the pictures alternate between 2
  and 4 refreshes (half of them on target): the 30 limit is the even one until the game gets faster.
- The heavy frames left in warm play (2-3 a run, 50-85 ms) are the street's first appearance after the tutorial's
  load: ~1,700 new buffers and textures captured for the first time within a second (the capture, the replay worker
  and the recorder each 2-3 times their usual time). Making the first capture cheaper is part of the CPU work for 45
  and 60.

## The render thread's capture (December 2026)

The game's render thread does two things for every draw: the game's own render code, and the port's capture of the
draw (the device state, the constants the PM4 packets point to, the bound textures and vertex buffers), which the
replay worker later turns into Vulkan work. In the street that is about 3,400 draws and 8,300 bound texture slots a
frame. With the frame timeline's detail rows (`SR_FRAME_TIMELINE_DETAIL=1`) and `perf` of that thread, the capture
was about 17 ms of the thread's ~34 ms per frame (detail rows on; street, flying, limit 30):

| Part of the capture (per frame) | ms |
| --- | --- |
| Texture slots: look up the captured texture, check the write watch, re-check unchanged textures every 16 frames (4-8 MB hashed a frame) | 4.3 |
| PM4 dependencies: scan the command stream, mirror the constant registers, copy the memory the packets reference | 3.6 |
| of which the checked reads of that memory (~650 a frame, each a system call on Linux) | 1.1 |
| Vertex streams: check and hash the vertex buffers (about 2,000 hashes, 8 MB a frame) | 3.6 |
| Device state (about 3 KB copied per draw) and the shader lookups | 2.1 |
| Moving the command into the batch, the ring copy, the index buffer, starting a command | 2.2 |

The cost is spread over many small steps per draw (a few hundred nanoseconds each); there is no single large one.
Five changes, each with its own switch (on by default on Linux, `=0` = the behaviour before; the Windows build is
unchanged). None changes what is captured: the replay worker gets the same bytes.

| Switch | What it does |
| --- | --- |
| `SR_NATIVE_PHYSICAL_READ_CHECK` | Memory that PM4 packets reference is read with a check that cannot crash on a stale address. Without Windows' structured exceptions that check was a `process_vm_readv` system call per read (~2 us). For guest physical memory the program now asks the runtime's own page table of the physical heap (no system call) and copies directly when every page is readable; otherwise it uses the system call as before. `2` = verification: both ways for every read, disagreements counted in the log (none in 3.6 million reads on the test routes). |
| `SR_NATIVE_PM4_SIMD_WRITE` | The mirror of the GPU's constant registers takes whole banks of 1,024 registers per draw: byte swap, compare, store. Now four registers at a time; the same values, change counts and changed ranges (checked with 200,000 random packets both ways: identical results). |
| `SR_NATIVE_PM4_DIRECT_DEPS` | The referenced bytes are appended to the batch from the checked read's own copy instead of a second staging copy first. |
| `SR_NATIVE_TEXTURE_HASH_MAP` | The captured texture entries are kept in a hash map instead of an ordered map. |
| `SR_NATIVE_SHADER_LOOKUP_ONCE` | A draw's two shader objects are registered (when new) and looked up under one lock of the shader registry instead of three. |

Before and after (the same warm copy, the two programs in turn; median per picture; two runs where two numbers are
given):

| Scene, limit | Render thread CPU before / after | of it in the kernel | FPS before / after | 1 % low before / after |
| --- | --- | --- | --- | --- |
| Street, limit 30, standing | 32.5, 32.4 / 30.6, 31.3 ms | 3.0-3.9 / 2.1-2.9 ms | 29.3, 29.5 / 29.6, 29.1 | 21.5, 22.2 / 23.5, 20.6 |
| Street, limit 30, flying | 31.5, 30.4 / 29.2, 30.3 ms | 3.0 / 2.0-2.9 ms | 29.7, 29.7 / 30.0, 29.4 | 24.4, 23.4 / 25.1, 23.8 |
| Street, no limit, flying | 32.2 / 30.6 ms | 3.0 / 2.0 ms | 29.6 / 29.5 | 23.2 / 23.5 |
| Midtown, limit 30 | 25.2, 26.0 / 24.2, 24.5 ms | 2.9 / 2.0 ms | 29.9, 30.0 / 30.0, 30.0 | 25.8, 25.1 / 24.3, 23.8 |
| Midtown, no limit | 25.6 / 24.8 ms | 3.0 / 2.0 ms | 36.9 / 36.6 | 26.7 / 26.9 |
| Midtown, limit 45 | 25.8 / 24.2 ms | 3.0 / 2.0 ms | 36.6 / 37.7 | 26.9 / 27.8 |
| Title flyover, limit 30 | 25.0 / 23.1 ms | 2.9 / 2.0 ms | 30.0 / 30.0 | 25.5 / 25.2 |
| Title flyover, no limit | 24.0 / 22.4 ms | 2.9 / 2.0 ms | 41.2 / 42.3 | 26.0 / 26.3 |

The render thread needs 1-2 ms less per picture (4-7 %) and about 1 ms less kernel time. The frame rate barely moves:
without a limit the render thread now waits about 2 ms a picture in the street for the Vulkan recorder, which needs
about 28 ms of its own per picture there (bindings and descriptors are the largest parts, about 6 ms each), and in
Midtown both meet at about 27 ms a picture. Faster pictures now need the recorder cut as well as the render thread.

What is left on the render thread: the game's own render code (~15-16 ms in the street), the texture slot checks
(the 16-frame re-checks of unchanged textures exist to catch writes the page watch cannot see), the vertex buffer
hashing (for buffers whose page watch was given up because the game writes them all the time), the per-draw copies
of the device state, and the reference counting of the textures and shaders each draw holds. The Vulkan recorder
(~25-27 ms a frame in the street) is now the slowest thread next to the render thread.

## Texture hashing and the Vulkan recorder (December 2026)

After the capture changes above, the render thread and the Vulkan recorder limited together. Seven more changes,
each with its own switch (on by default on Linux, `=0` = the behaviour before; the Windows build keeps the old path
unless a switch asks for the new one). None changes what reaches the GPU.

| Switch | Thread | What it does |
| --- | --- | --- |
| `SR_NATIVE_TEXTURE_HASH_IN_PLACE` | render thread | Every new texture and every 16-frame re-check of an unchanged one is hashed to learn whether it changed. Without Windows' structured exceptions the program first copied the whole texture with a `process_vm_readv` system call (16-200 KB each, about 900 a second). It now asks the runtime's page table (as `SR_NATIVE_PHYSICAL_READ_CHECK` does) and hashes the bytes where they are when every page is readable: the same value, without the system call and the copy. `2` = verification: both ways for every range, disagreements counted in the log line "native texture hashes". |
| `SR_VULKAN_CONSTANT_SNAPSHOT_REUSE` | recorder | The replay worker shares an unchanged vertex or pixel constant bank between draws as one immutable snapshot object. When a draw's bank is the same object as the one the recorder last copied into the current constant buffer of this frame, the draw binds that copy (its offset) instead of copying the 4 KB again, without reading the bank. About 800 vertex and 1,650 pixel banks of ~2,700 draws a frame in the street. `2` = verification: every reuse compares the earlier copy in the mapped memory with the bank. (The older opt-in `SR_VULKAN_CONSTANT_BANK_CACHE=1`, which compares the contents, takes precedence when set.) |
| `SR_VULKAN_DESCRIPTOR_REPEAT` | recorder | The descriptor sets of a draw are looked up in a cache by a key of about 200 words (each bound buffer and texture resolved through the resource maps, the sampler bits of each slot). When a draw binds the same resource IDs with the same sampler bits as the previous draw, no buffer or texture was replaced or removed since (a counter in the resource store) and the previous draw's entry came from the cache, the lookup is skipped and that entry is used: the lookup would return the same entry. About one draw in five. `2` = verification: the lookup is done anyway and compared. |
| `SR_VULKAN_RELEASE_PACKETS_ON_PRODUCER` | recorder, replay worker | After recording a frame, the recorder destroyed its ~3,000 draw packets (captured textures, constants, buffers, command batches) before it could take the next frame. They are now released by the replay worker, which made them, right after it hands over the next frame. |
| `SR_VULKAN_HOLD_BUFFER` | recorder | An unchanged vertex or index buffer is only marked as used by the frame, without making and dropping a copy of its pointer. |
| `SR_VULKAN_WAIT_SHADERS_SET` | recorder | Before recording, the frame's distinct shaders are collected with a set instead of a linear search of the list for each of the ~5,000 shader references (same shaders, same order). |
| `SR_NATIVE_SINK_POLICY_ONCE` | replay worker | The packet failure policy read two environment variables for every packet (`getenv` scans the whole environment); it is now read once. |

Checked on the street and Midtown routes with the verification modes: 168,000 texture ranges hashed both ways with
the same results, 9.2 million reused constant banks compared byte for byte with the banks they stand for (0
differences), and 2.2 million repeated descriptor lookups that returned the same entry as the full lookup (0
differences). Same-moment pictures look the same.

Before and after (one warm copy, the programs in turn; the street at the 30 limit 5 runs each, the other rows one
or two runs; median per picture; ranges are over the runs):

| Scene, limit | Render thread CPU | of it in the kernel | Replay worker | Vulkan recorder | Render thread waiting at the swap |
| --- | --- | --- | --- | --- | --- |
| Street, limit 30, standing | 30.3-30.6 / 27.4-28.4 ms | 2.0 / 0.0 ms | 17.7-18.6 / 14.2-14.8 ms | 26.6-27.5 / 25.1-25.6 ms | 0 / 0 |
| Street, limit 30, flying | 27.6-30.1 / 25.3-28.2 ms | 2.0 / 0.0 ms | 16.0-18.9 / 13.4-15.1 ms | 24.2-28.3 / 23.8-26.7 ms | 0 / 0 |
| Street, no limit, flying | 29.8 / 26.6 ms | 2.0 / 0.0 ms | 18.5 / 15.0 ms | 27.9 / 26.0 ms | 3.2 / 0 ms |
| Midtown, limit 30 | 22.6-23.2 / 21.1-22.0 ms | 2.0 / 0.0 ms | 11.5-12.2 / 9.9-10.9 ms | 17.9-18.6 / 17.8-18.5 ms | 0 / 0 |
| Midtown, no limit | 24.2 / 22.6 ms | 2.0 / 0.0 ms | 13.4 / 12.2 ms | 21.5 / 21.6 ms | 0 / 0 |

| Scene, limit | FPS before / after | 1 % low before / after | Longest frame before / after |
| --- | --- | --- | --- |
| Street, limit 30, flying | 29.2-29.9 / 30.0 (every run) | 23.4-25.0 / 26.1-26.3 | 43.8-61.0 / 39.4-41.3 ms |
| Street, no limit, standing / flying | 29.5 / 29.9 -> 32.5 / 35.0 | 23.4 / 23.7 -> 23.7 / 27.5 | 81.3 / 65.1 -> 65.5 / 38.8 ms |
| Street, limit 45, standing / flying | 29.4 / 31.4 -> 33.1 / 34.4 | 23.6 / 25.2 -> 24.2 / 27.6 | |
| Midtown, no limit | 37.6 / 41.9 | 28.0 / 31.2 | 42.0 / 44.7 ms |
| Midtown, limit 45 | 37.4 / 40.8 | 28.0 / 31.3 | 42.5 / 36.1 ms |
| Title flyover, no limit | 43.8 / 46.3 | 26.7 / 30.2 | 51.5 / 49.7 ms |

The texture hashing is the render thread's whole gain (with it off, its kernel time and the timed capture are back).
The release of the packets by the replay worker is what removes the render thread's wait at the swap without a
limit: in one pair of runs without a limit in the street, with it off 30.4 / 30.9 FPS and a wait of 2.4 / 3.7 ms a
picture, with it on 32.6 / 33.4 FPS and no wait. In the street at the 30 limit, frames longer than 50 ms after the
street has appeared (40 s to the end of the route, 5 runs each): 9 with the program before the capture changes, 5
before this change, 0 after. The street's first appearance still gives 1-2 frames of 50-70 ms (the first capture of
about 1,700 new textures and buffers).

What limits now: in the street without a limit the render thread (~27 ms, of which the game's own code ~15-16 ms) and
the recorder (~26 ms) meet again, with the GPU close behind (~24 ms at the automatic clock); in Midtown they are at
~22-23, ~21-22 and ~21 ms. A steady 45 in the street needs both CPU threads under ~22 ms.

## Compiler settings: CPU target, ThinLTO and PGO (December 2026)

**Result: no measurable frame-rate gain on the Deck.** The default build keeps the SDK's baseline flags; the three
settings stay available as options ([building.md](building.md#5-optional-compiler-settings-cpu-target-thinlto-pgo)).

The default Linux build compiles the program's own code with `-O3` for plain x86-64 with SSE4.1 (the SDK's
baseline), generic tuning, each file on its own. Three steps were built and measured, each on top of the one before:

1. CPU target: `-march=x86-64-v3 -mno-fma -mtune=znver2` (AVX2, BMI2 and the other x86-64-v3 instructions, tuned for
   the Deck's Zen 2). The program shrinks from 8.04 to 7.51 million instructions.
2. ThinLTO: optimisation across files at link time (lld).
3. PGO: a profile from four training starts (street at 30, Midtown without a limit, title flyover, pause menu).

Same warm copy, Deck defaults, silent test runs, the four programs in turn (rotated order); one run per program and
scene, two in the street without a limit; FPS and the render thread's CPU time per picture (median):

| Scene, limit | baseline | CPU target | + ThinLTO | + PGO |
| --- | --- | --- | --- | --- |
| Street, no limit, standing (2 runs each) | 32.6 FPS, 29.1 ms | 32.7, 28.7 | 33.2, 28.0 | 33.5, 26.7 |
| Street, no limit, flying (2 runs each) | 35.0 FPS, 26.6 ms | 34.7, 26.6 | 34.8, 26.4 | 35.0, 25.1 |
| Street, limit 45, standing / flying | 33.3 / 35.7 FPS | 33.6 / 33.9 | 34.1 / 34.1 | 34.0 / 34.9 |
| Midtown, no limit | 40.5 FPS, 23.2 ms | 40.5, 22.8 | 41.8, 22.0 | 41.6, 21.5 |
| Midtown, limit 45 | 41.6 FPS | 41.4 | 40.8 | 42.0 |
| Title flyover, no limit | 50.9 FPS | 49.9 | 46.4 | 46.2 |
| Street, limit 30, flying | 30.0 FPS, 1 % low 26.2 | 30.0, 26.6 | 30.0, 26.5 | 30.0, 26.7 (2 runs) |

- The frame rate moves by -9 % to +3 % between programs, in both directions, which is the spread of single runs on
  this route set (earlier rounds saw 3 FPS between two runs of the same program in the flyover).
- PGO lowers the render thread's own CPU time in gameplay by about 5-8 % (1-2 ms a picture); the Vulkan recorder
  and the GPU, which take about as long per picture, do not change, so the frame rate stays where they hold it. In
  the flyover pair the ThinLTO/PGO programs were slower in every stage, including the GPU (single runs).
- Exactness: the programs contain no fused multiply-add instruction, as before. A test of 56 patterns written
  exactly as the code generator writes the game's floating-point and vector instructions (65,536 inputs each:
  random bit patterns, ordinary numbers, zeros, infinities, NaNs, denormals; all four rounding modes, flush-to-zero
  on and off), built with the old and the new flags: every result that is a number is bit-identical; only which of
  two NaN inputs an addition returns can differ (the compiler orders the operands differently). Allowing FMA
  changes results (ordinary numbers where a multiply and an add are fused; the sign of NaN results where a negation
  is folded into the fused instruction), so `-mno-fma` is part of the CPU target.

## The render thread, part 3 (December 2026)

Where the render thread's time went before these changes (street at the 30 limit, flying; the capture's detail rows
on, which add clock reads, and a profile of the render thread): about 31 ms of CPU per picture, of which the capture
hooks about 14 ms and the game's own render code (the recompiled code and the native rewrites of its hottest
functions) the rest. Of the capture: the end of each command 6.1 ms (the PM4 packets and the memory they reference
2.0 ms, the texture slots 2.7 ms, moving the command into the batch 0.5 ms), the vertex streams 3.6 ms (the buffer
checks 2.2 ms, of which 1.6 ms hashing: about 2,200 small buffers, 8 MB a frame, re-checked once a frame), the device
state 2.0 ms, the rest about 2.5 ms.

Why the big parts stay on the render thread: the buffer and texture hashes are the safety net for writes the page
watch cannot see, and their answer decides at the draw whether the draw gets new bytes. Done later on another thread
they would read the memory at a later moment, and a write in between would change what is drawn. The copies of the
device state, the command ring and the memory the PM4 packets reference must happen at the draw for the same reason:
the game reuses all of it right after the draw call. (On Windows the runtime's write-tracking proofs replace most of
the buffer hashes; that runtime interface does not exist in the Linux runtime.) What could leave the render thread is
work whose result only the replay worker needs, and bookkeeping that can give the same result with less work. Three
changes, each with its own switch (on by default on Linux, `=0` = the behaviour before; the Windows build keeps the
old path unless a switch asks for the new one):

| Switch | What it does |
| --- | --- |
| `SR_NATIVE_PM4_FRONT_FETCH_ONLY` | The render thread rebuilt the whole GPU register state from the game's PM4 packets in its own mirror but reads only the texture fetch constants and the resolve copy state from it; the replay worker rebuilds the whole state itself, float constants included, from the same captured bytes. The render thread's mirror now skips the two banks of float constants (2 x 1,024 registers written per draw): the same packets are parsed, the same memory is captured, every other register is the same. `2` = verification: a second, full mirror next to it, every command compared (log line "native PM4 front mirror"). |
| `SR_NATIVE_TEXTURE_LOOKUP_CACHE` | A bound texture slot whose fetch words differ from that slot's previous draw looked its entry up in the map of captured textures. A direct-mapped cache of 1,024 lines (fetch words -> entry) now sits in front of the map; the map only loses entries in its pruning, which empties the cache first, so a hit is the map's own answer. About 82 % of these lookups hit in the street. `2` = verification: every hit is compared with the map's entry (log line "native texture lookup cache"). |
| `SR_NATIVE_COMMAND_IN_PLACE` | Each captured command (about 3,700 a frame in the street) was filled in a member, moved into the batch at its end (35 texture and shader references and the rest, about 0.7 KB) and the member reset through a temporary. It is now made in the batch's command list and filled there: the same commands in the same order. |

Checked over the whole street and Midtown routes (title, loads, gameplay) with both verification modes: 13.1 million
commands compared between the reduced and the full mirror and 13.1 million cache hits compared with the map, 0
differences. Same-moment pictures look the same. The game runs at its normal speed (29.98-30.00 world steps a second,
game time / wall time 0.999-1.000 in every run).

Before and after (one warm copy, the programs in turn; two runs per program in the street at 30, without a limit and
in Midtown, one run elsewhere; median per picture):

| Scene, limit | Render thread CPU | Replay worker | Vulkan recorder | FPS |
| --- | --- | --- | --- | --- |
| Street, limit 30, standing | 28.1-28.5 / 26.5-27.2 ms | 14.6-14.7 / 14.9-15.0 ms | 24.8-26.3 / 25.3-25.8 ms | 29.9 / 29.9 |
| Street, limit 30, flying | 26.1-28.3 / 25.1-27.1 ms | 14.2-14.6 / 14.3-15.2 ms | 23.6-26.9 / 23.8-26.6 ms | 30.0 / 30.0 |
| Street, limit 45, standing / flying | 28.6 / 27.5 -> 27.6 / 25.7 ms | 16.1 / 15.6 -> 16.8 / 15.6 ms | 26.6 / 26.5 -> 27.2 / 25.4 ms | 32.9 / 35.0 -> 33.6 / 35.8 |
| Street, no limit, standing (5 / 3 runs) | 28.5-29.0 / 27.9-28.4 ms | 15.6-16.2 / 16.6-17.1 ms | 26.3-27.1 / 27.1-27.8 ms | 32.8-33.6 / 32.7-33.0 |
| Street, no limit, flying (5 / 3 runs) | 26.6-28.5 / 27.5-27.8 ms | 14.8-16.4 / 16.7-17.1 ms | 25.5-27.7 / 27.6-28.1 ms | 33.4-35.4 / 33.8-34.2 |
| Midtown, no limit | 22.5-23.5 / 22.5 ms (*) | 12.2-12.6 / 12.9 ms | 21.6-22.5 / 22.5 ms | 40.3-42.1 / 41.0 (*) |
| Title flyover, no limit | 21.7 / 19.6 ms | 11.9 / 11.3 ms | 20.9 / 19.5 ms | 45.5 / 48.6 |

(*) The other Midtown run of the new program was slower in every stage, the GPU included (35.6 FPS, render thread 26.2
ms); kept in the raw measurements, left out of this row.

- The render thread needs about 1-2 ms less per picture at the 30 and 45 limits and in the flyover (4-10 %). The
  capture's detail rows (one run per switch turned off) put the three parts at about -0.25 to -0.5 ms (the mirror),
  -0.25 to -0.35 ms net (the command in place) and 0 to -0.15 ms (the lookup cache); single runs differ by about
  1 ms in the whole thread, so only the sum is clear.
- The frame rate: unchanged at 30 (already 30.0), +0.7 FPS at 45 in the street, +3 FPS in the flyover (single runs).
  Without a limit in the street it did not rise. While flying there, every program shows two kinds of runs: about
  35 FPS with the render thread at 26.6 ms, or about 33.5-34 FPS with the render thread, the replay worker and the
  recorder each 1.5-2 ms slower per picture (the program before: 3 runs of the first kind, 2 of the second; the new
  program with all three switches off: 1 and 1; with them on: 0 and 3). Within that spread; not separated further.
- The target of about 22 ms per picture for a steady 45 is not reached in the street (25-28 ms); Midtown and the
  flyover are there.

### The count register option (`ctr_as_local`)

The code generator can keep the PowerPC count register in a local variable of each function instead of the shared
context structure (the original author measured about +8 % on Windows). Built in a separate folder and compared
function by function: the 33,229 generated functions are identical apart from where the count register lives, and no
function can read it before writing it (details in [building.md](building.md#the-count-register-as-a-local-variable-ctr_as_local-optional)).
Measured on top of the three changes above (same runs as the table): the render thread's time per picture moved by
-1.0 to +1.0 ms between the two programs, in both directions (street at 30: 25.1-27.2 without, 26.1-27.5 ms with;
flyover 19.6 / 18.6 ms, 48.6 / 50.5 FPS, single runs). No measurable gain on the Deck, so it stays off by default
(`ctr_as_local = false` in the manifest, as before; the Windows build is unchanged either way).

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

1. Steadier first (done, see "Hitches at loads, on a first start, and frame pacing"): the vblank thread's spin, the
   city-load frame, pipelines prepared before the title from a description list on several threads, the write
   watch in 64 KB blocks, and the presenter's wait for a picture that comes just late. Left: the runtime's timer
   thread (13-15 % of a core in a spin wait inside the runtime: needs the SDK), the first touch of guest memory and
   the first capture of new textures when an area loads (50-170 ms frames), the exact screen rate for pacing
   (VK_EXT_present_timing).
2. Cut the port's own CPU costs for a steady 45 and then 60: on the render thread the per-draw copies and checks of
   the capture (about half of its time; 4-7 ms are done, see "The render thread's capture", "Texture hashing and
   the Vulkan recorder" and "The render thread, part 3"; the rest is mostly copies and checks that must happen at
   the draw), in the Vulkan recorder the descriptor lookups and the resource lookups of every draw (it
   still holds the pictures as much as the render thread), in the replay worker the copies. The GPU then needs a higher clock or render scale 75 % with AMD
   FSR 1 for 60.
3. The game's own render code is about 15-16 ms a picture in the street: a real 60 is just possible, a real 90 is
   not. The pictures between the world's 30 steps are already blended by the game itself (the camera, objects and
   skeletons between the last two steps); `SR_MOTION_SMOOTHING=1` makes that blend even and about 40-50 ms more recent
   ([motion-smoothing.md](motion-smoothing.md)). Left for 90 on screen: more pictures per second (the CPU and GPU
   costs above) and even frame pacing on the 90 Hz screen.

## Other plans (not done)

- SMAA as a post antialiasing choice next to FXAA ([antialiasing.md](antialiasing.md#not-available)).
- Game options found in the game code: field of view, draw distance, cheats.
- A single-file AppImage with its own data folder.

## Background

The original project's notes on CPU and frame pacing: the FPS unlock
([English translation](../upstream-notes/xenia-canary-fps-unlock-2026-10-27.en.md)) and the
[index of all notes](../upstream-notes/README.md) (most notes are in Portuguese).
