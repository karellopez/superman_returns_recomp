# Troubleshooting

## Where the logs are

- `<play folder>/logs/game-<date>.log`: the game's log of each start.
- `<play folder>/logs/stdout-<date>.txt`: what the program printed, with the start settings in the first line and
  the exit code in the last.
- The newest 10 of each are kept.

Useful lines in `game-*.log`:

| Line | Meaning |
| --- | --- |
| `sr_aspect=16:10: engine render size 1280x800, ...` | 16:10 is on |
| `sr_aspect=16:10 needs the native renderer with sr_native_api=vulkan; using 16:9` | 16:10 was asked for but is not possible with this renderer |
| `native Vulkan: FXAA on, anisotropic filtering 16 (device anisotropy enabled)` | the picture options were taken |
| `paced audio: endpoint '...'` and `paced audio: ... frames played ...` | the paced sound output is running ([audio.md](audio.md)) |
| `null audio: silent output selected ...` | the silent test output is on (`SR_AUDIO_NULL=1`): no sound by design |
| `watchdog: no swap for 6 s` once at start | normal: the first picture takes about 12 s |
| `Rendering cancelled` at the end | normal when the game is closed |

## Common problems

**Nothing happens, or it closes at once.** Read `stdout-*.txt` and the end of `game-*.log`.

- `Game data not found: ... (needs default.xex and DATA/; set SR_GAME_DATA)`: the start script cannot find your game
  folder. Set `SR_GAME_DATA` or make the play folder again with the right `--game-data`.
- The runtime refuses a command line that names an option twice and then ignores all options (it would try
  Direct3D 12 and stop). The start script removes its own copy when you pass the same option, but check your Steam
  launch options for duplicates.
- `Native Vulkan currently requires sr_native_render_scale=1` (or `msaa_samples`, `shadow_quality`,
  `bloom_quality`): the Vulkan renderer only accepts `1` for these today.
- In Steam, the entry must not have a compatibility tool (Proton) set: it is a Linux program.

**The picture looks wrong in 16:10.** Try 16:9: `play-superman-16x9.sh`, or the launch option
`SR_ASPECT=16:9 %command%`. If 16:9 is fine, the problem is in the 16:10 code; a note of the place in the game helps.
Known limits are listed in [aspect-16-10.md](aspect-16-10.md#limits-and-open-points).

**The sound crackles, stutters or is silent.** Try the SDK's original output: launch option
`SR_AUDIO_PACED=0 %command%`. The log's `paced audio:` lines report the device block size and any underruns
([audio.md](audio.md)).

**Short hitches the first time something new appears.** A shader that is not in the library is made at that moment
(about 0.2 s each, two at a time). Each one is made only once; running `scripts/linux/build_shader_library.sh` again
moves them into the library ([shader-tools.md](shader-tools.md)). If many shaders are made in every start, check that
`shader_cache/vulkan/` is writable and that the tools in `shader_tools/` were not changed (a changed tool invalidates
the stored results).

**A shader fails to compile.** The renderer stops at a draw whose shader failed. Check that `shader_tools/dxc` runs
(`<play folder>/shader_tools/dxc --version`) and that `/usr/bin/python3` exists. `SR_VULKAN_SKIP_FAILED_SHADERS=1`
drops such draws instead (for diagnosis only: something will be missing from the picture).

**The Deck runs low on memory after a crash.** The runtime keeps the 4.8 GB guest memory in
`/dev/shm/xenia_memory_<n>` and removes it only on a clean exit. The start script removes leftover files that belong
to you and that no running process uses, before and after each start. Without the start script, remove them yourself
when the game is not running.

**Long frames without a frame limit.** Without a limit the first city load and the uneven pacing on the 90 Hz screen
show; use the default limit of 30 ([performance.md](performance.md)).

**Videos or cutscenes play very slowly.** This was a Linux-only bug (page-fault handling) fixed by the QueryProtect
change; it needs Linux 6.11 or newer for the fast path. `SR_QUERY_PROTECT_PROCMAP=0` switches the fix off (only for
comparisons).

## Diagnostic switches

| Switch | What it does |
| --- | --- |
| `SR_LOG_FPS=1` | writes the game's FPS to the log every 2 s |
| `SR_FRAME_TIMELINE=<file>` | per-frame timing of the game thread, the renderer, the recorder and the GPU (`tools/analysis/frame_timeline_report.py` summarises it) |
| `SR_FRAME_TIMELINE_DETAIL=1` | with the timeline: finer parts of the game thread's capture |
| `SR_VULKAN_PROFILE=1` | the Vulkan recorder's time split, averaged over 120 frames |
| `SR_VULKAN_DUMP_FRAME=<n>` or `SR_VULKAN_DUMP_TRIGGER=<file>`, with `SR_VULKAN_DUMP_DIR=<folder>` | dump the draws and textures of one frame |
| `SR_VULKAN_BUFFER_BLOCKS=0` | one GPU memory allocation per buffer (old behaviour; very slow on the Deck) |
| `SR_VULKAN_STACKED_VOLUMES=0` | keep the stacked shadow texture as a 2D array (old behaviour; no sun shadows) |
| `SR_VULKAN_SHADER_RESULT_REUSE=0` | always go through the shader script, even for a cached result |
| `SR_BENCH_INPUT=<file>` | a test pad inside the game that reads button and stick commands from a file every 100 ms (for automated runs) |

The renderer also writes a log line for every frame that takes longer than 100 ms, with its parts.
