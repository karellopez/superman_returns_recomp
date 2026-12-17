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

Not measured again since the fix.

## Where the time goes (no limit, before the fix)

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

1. Measure what the render thread does in a long frame (a more detailed frame timeline: CPU time, kernel time,
   faults, waits, write-watch work).
2. Cut the Linux-only CPU costs: the per-draw copy of the device state that only the Vulkan back end makes, the
   recorder's descriptor and binding work, texture memory (textures still get one allocation each).
3. Then show more pictures than the world's 30 updates: in-between pictures drawn by the renderer from the game's own
   camera and object positions, with the game world kept at its own 30 steps.

Rough estimate from the measurements: a real 90 (world and picture both 90 times a second) does not fit the Deck's 4
CPU cores; a steady 45 looks reachable after step 2. These are estimates.

## Other plans (not done)

- SMAA as a post antialiasing choice next to FXAA ([antialiasing.md](antialiasing.md#not-available)).
- Game options found in the game code: field of view, draw distance, cheats.
- A single-file AppImage with its own data folder.

## Background

The original project's notes on CPU and frame pacing: the FPS unlock
([English translation](../upstream-notes/xenia-canary-fps-unlock-2026-10-27.en.md)) and the
[index of all notes](../upstream-notes/README.md) (most notes are in Portuguese).
