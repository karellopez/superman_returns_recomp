# Performance on the Steam Deck

What has been measured so far, and the plan toward higher frame rates. Numbers are from runs on one Steam Deck with
a 90 Hz screen; only runs made the same way are compared.

## How it was measured

- The game's own benchmark (`--sr_benchmark=true`): the title-screen city flyover, 5 s warm-up and 60 s measured,
  no input; it reports average FPS, 1 % low and frame-time percentiles ([game-options.md](game-options.md#benchmark)).
- Headless gamescope at 1280x800, 90 Hz, so nothing is on the screen; sound silent (test mode).
- Render scale 1, shadow quality 1, MSAA 1; CPU and GPU clocks on automatic (never changed).
- The flyover is not exactly the same every run (Superman's flight differs), so runs of the same setting differ by
  a few FPS, more without a frame limit. Every run is listed; none was removed.

## The play folder build (start-script settings: FXAA on, anisotropic filtering 16x)

Limit 30, VSync on:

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

- An in-game settings menu that works with the controller: resolution, 16:9 / 16:10, frame limit
  (30 / 45 / 60 / 90 / none), VSync, render scale, AMD FSR 1, antialiasing, texture filtering.
- Game options found in the game code: field of view, draw distance, cheats.
- A single-file AppImage with its own data folder.

## Background

The original project's notes on CPU and frame pacing: the FPS unlock
([English translation](../upstream-notes/xenia-canary-fps-unlock-2026-10-27.en.md)) and the
[index of all notes](../upstream-notes/README.md) (most notes are in Portuguese).
