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
| `hud edges: widget movie=Main_Hud depth=... name=... edge=... at x,y` | 16:10 with the HUD at the screen edges: a HUD widget was seen and where it goes (`edge=` top, bottom or centre) (again with `(moved by the game)` when the game moves it) |
| `settings: <folder>/settings.ini resolution=... fps_limit=... vsync=...` | the in-game settings read at start (`(not there yet: defaults)` = no file yet) |
| `settings: <key>=<value> from the command line (overrides the settings file for this start)` | an override from the start script's environment or an extra argument |
| `settings: <key>=<value> (applied at once)` / `(applies after a restart)` | a change made in the GRAPHICS OPTIONS screen, and where it was saved |
| `native APT menu: installed original Pause/Toggle assets, ...` | the GRAPHICS OPTIONS entry was added to the pause menu |
| `native Vulkan: FXAA on, anisotropic filtering 16 (device anisotropy enabled)` | the picture options were taken |
| `native Vulkan: shadow quality 2 (shadow map 2x the game's size in each direction)` and `stacked resolve: created volume 1280x1280x4 ...` | the shadow quality in use and the size of the shadow cascades ([shadows.md](shadows.md)) |
| `native Vulkan: render scale 75 %, upscaler AMD FSR 1, FSR 1 sharpness 80 %` and `render scale: 75 % (960x600 -> 1280x800), AMD FSR 1 (EASU + RCAS sharpness 80 %)` | the render scale at start, then the sizes and the upscaler in use (again after a change in the menu); no second line at 100 % ([render-scale.md](render-scale.md)) |
| `native Vulkan: MSAA 4x for the 3D scene` (or `off`) | the MSAA setting in use, read at start ([antialiasing.md](antialiasing.md)); `MSAA Nx is not offered by this GPU; MSAA off` if the GPU cannot do it |
| `native graphics: Canary pacing target=30 vsync=true ...` | the frame limit and VSync in use (`live pacing ...` after a change in the menu) |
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
- `Native Vulkan currently requires sr_native_render_scale=1` (or `msaa_samples`, `bloom_quality`): the Vulkan
  renderer only accepts `1` for these Direct3D 12 options (its own MSAA option is `--sr_native_scene_msaa`). `Native Vulkan needs sr_native_shadow_quality 1 to 4`: the shadow
  quality must be 1 to 4 (the menu offers 1, 2 and 4).
- In Steam, the entry must not have a compatibility tool (Proton) set: it is a Linux program.

**The pause menu has no GRAPHICS OPTIONS entry.** The log says why: `native APT menu: unknown UI archive` = your
game files are a different version than the one the screen was made for (the entry is then left out and the game's
menu file is used unchanged); `native APT menu: no folder ...` or `cannot create ...` = neither
`shader_cache/native_apt/` next to the program nor `~/.cache/superman_returns/` could be written. The settings file
still works: edit `userdata/settings.ini` by hand ([settings-menu.md](settings-menu.md#where-it-is-saved)).

**A setting from the menu is not taken at the next start.** Look for a `from the command line` line in the log: an
override (`SR_ASPECT`, `SR_FPS_LIMIT`, `SR_WIDTH`/`SR_HEIGHT`, an extra argument, `play-superman-16x9.sh`) wins for
that start. To go back to the defaults, delete `userdata/settings.ini`.

**A HUD element sits in the wrong place in 16:10, or does not line up with what it marks.** Switch the HUD to the
16:9 area (pause menu -> GRAPHICS OPTIONS -> HUD: 16:9 AREA, at once): that is the placement from before the
screen-edge HUD. A note of the element and the place in the game helps
([aspect-16-10.md](aspect-16-10.md#the-hud-at-the-screen-edges) lists which widgets move).

**The picture looks wrong in 16:10.** Try 16:9: pause menu -> GRAPHICS OPTIONS -> ASPECT RATIO 16:9 and restart, or
`play-superman-16x9.sh`, or the launch option `SR_ASPECT=16:9 %command%`. If 16:9 is fine, the problem is in the
16:10 code; a note of the place in the game helps.
Known limits are listed in [aspect-16-10.md](aspect-16-10.md#limits-and-open-points).

**The sound crackles, stutters or is silent.** Try the SDK's original output: launch option
`SR_AUDIO_PACED=0 %command%`. The log's `paced audio:` lines report the device block size and any underruns
([audio.md](audio.md)).

**Short hitches the first time something new appears.** A shader that is not in the library is made at that moment
(about 0.2 s each, two at a time). Each one is made only once; running `scripts/linux/build_shader_library.sh` again
moves them into the library ([shader-tools.md](shader-tools.md)). If many shaders are made in every start, check that
`shader_cache/vulkan/` is writable and that the tools in `shader_tools/` were not changed (a changed tool invalidates
the stored results).

**Stutters in the first minutes after an update, or a few seconds more before the title.** The renderer prepares
every drawing state (Vulkan pipeline) it knows from `shader_cache/vulkan/driver.cache.descriptions` before the title
screen, on several threads; one it does not know yet is made during play the first time it is needed (a hitch of
0.1-1 s, once). From the second start all of them are prepared before the title. The log line
`Vulkan description prewarm: observed=... ready=... pruned=... threads=... ms=...` shows how many were prepared and how
long it took (a few milliseconds when the GPU driver's cache `driver.cache` is current; seconds after a driver update
or with an empty cache, before the title, not during play). To keep the known set when the cache folder is emptied
or a new program is installed, copy the descriptions next to the program:
`cp shader_cache/vulkan/driver.cache.descriptions superman_returns_vulkan.pipelines` (in the play folder); the program
merges that file in at every start ([performance.md](performance.md#hitches-at-loads-on-a-first-start-and-frame-pacing-december-2026)).
These files are made on your own machine from your game; they are not part of the source.

**A shader fails to compile.** The renderer stops at a draw whose shader failed. Check that `shader_tools/dxc` runs
(`<play folder>/shader_tools/dxc --version`) and that `/usr/bin/python3` exists. `SR_VULKAN_SKIP_FAILED_SHADERS=1`
drops such draws instead (for diagnosis only: something will be missing from the picture).

**The Deck runs low on memory after a crash.** The runtime keeps the 4.8 GB guest memory in
`/dev/shm/xenia_memory_<n>` and removes it only on a clean exit. The start script removes leftover files that belong
to you and that no running process uses, before and after each start. Without the start script, remove them yourself
when the game is not running.

**Long frames without a frame limit.** Without a limit the first city load and the uneven pacing on the 90 Hz screen
show; use the default limit of 30 ([performance.md](performance.md)).

**A higher FPS limit does not make the game faster.** In gameplay the game itself stays at about 28-30 FPS on the
Deck whatever the limit (measured in the tutorial street); the title-screen flyover reaches 58-60 at a limit of 60.
More speed in play is future work ([performance.md](performance.md)).

**Videos or cutscenes play very slowly.** This was a Linux-only bug (page-fault handling) fixed by the QueryProtect
change; it needs Linux 6.11 or newer for the fast path. `SR_QUERY_PROTECT_PROCMAP=0` switches the fix off (only for
comparisons).

**Render scale: the 3D picture looks soft, or the game is slower.**

- Below 100 % the 3D picture is drawn smaller and enlarged: AMD FSR 1 keeps edges sharper than bilinear, and more
  FSR 1 SHARPNESS makes it crisper (it can also show a light halo along strong edges). 85 % or 75 % look close to
  100 %; 50 % is visibly softer. The HUD and the text are never scaled.
- Above 100 % (supersampling) costs GPU time roughly in proportion to the pixels (150 % draws 2.25 times as many):
  on the Deck it can drop below the frame limit ([performance.md](performance.md#render-scale-and-amd-fsr-1)).
- The change applies at the next frame; the log line `render scale: ...` shows the sizes in use.

**Shadows: steps along the edges, or slower after changing SHADOW QUALITY.**

- LOW draws the game's own 640x640 shadow maps: the edges of large shadows show small steps there, as the game's
  own size does. MEDIUM (the default) and HIGH draw larger maps with smooth reads.
- HIGH costs much more GPU time: in the tutorial street the Deck drops to about 24 FPS with it. Use MEDIUM on the
  Deck ([shadows.md](shadows.md#cost)).
- The setting applies at the next start; the log line `native Vulkan: shadow quality N ...` shows the one in use.
- After updating from a version before the shadow fix, rebuild the shader tools and the play folder's shader library
  ([shader-tools.md](shader-tools.md)): the fix is in the shader translator.

## Diagnostic switches

| Switch | What it does |
| --- | --- |
| `SR_LOG_FPS=1` | writes the game's FPS to the log every 2 s |
| `SR_FRAME_TIMELINE=<file>` | per-frame timing of the game thread, the renderer, the recorder and the GPU (`tools/analysis/frame_timeline_report.py` summarises it); on Linux also the render thread's own CPU and kernel time, page faults and waits per frame, page-watch counts, and the recorder's wait for shaders, pipelines made during play, the pipeline cache checkpoint and the live buffers/images ([performance.md](performance.md#stutters-and-hitches)) |
| `SR_FRAME_TIMELINE_DETAIL=1` | with the timeline: finer parts of the game thread's capture |
| `SR_VULKAN_PROFILE=1` | the Vulkan recorder's time split, averaged over 120 frames |
| `SR_VULKAN_DUMP_FRAME=<n>` or `SR_VULKAN_DUMP_TRIGGER=<file>`, with `SR_VULKAN_DUMP_DIR=<folder>` | dump the draws and textures of one frame |
| `SR_VULKAN_BUFFER_BLOCKS=0` | one GPU memory allocation per buffer (old behaviour; very slow on the Deck) |
| `SR_VULKAN_STACKED_VOLUMES=0` | keep the stacked shadow texture as a 2D array (old behaviour; no sun shadows) |
| `SR_VULKAN_SHADOW_SMOOTH=0` | at shadow quality 2 and 4: plain filtered reads of the shadow cascades instead of the smooth ones (for comparisons) |
| `SR_AUDIO_WORKER_WAIT_SLEEP=0` | the runtime's audio worker waits for its sound clients the runtime's own way again (it spins: about 80 % of a CPU core); default: it sleeps 0.5 ms between checks ([performance.md](performance.md#switches-for-steadier-frames-december-2026)) |
| `SR_NATIVE_TEXTURE_RECHECK_SPREAD=0` | unchanged textures are re-checked all in the same frame every 16 frames again (the old schedule; a longer frame twice a second) |
| `SR_VULKAN_REPEAT_HZ=<n>` | without a frame limit: show a repeated picture at most n times a second (default 120; `0` = no limit, the old behaviour) |
| `SR_ALLOC_FIXED_PROCMAP=0` | the runtime commits guest memory the old way, reading `/proc/self/maps` for every 4 KB (a 0.3-0.5 s frame when the title loads the city); default: one `PROCMAP_QUERY` ioctl per mapping ([performance.md](performance.md#hitches-at-loads-on-a-first-start-and-frame-pacing-december-2026)) |
| `SR_WATCH_UNWATCH_KB=<n>` | on a write into a watched texture page, unwatch (and re-check) the aligned n KB block around it (default 64; `4` = the page only, the old behaviour) |
| `SR_VBLANK_PRECISE_SLEEP=0` | the vblank thread yields in a loop for the last 2 ms before each vblank again (about 9 % of a CPU core); default: it sleeps until 0.2 ms before |
| `SR_VULKAN_PREWARM_THREADS=<n>` | threads that prepare the described pipelines at start (default half the CPU threads, at most 4; `1` = one after the other, the old way) |
| `SR_VULKAN_PRUNE_DESCRIPTIONS=0` | keep pipeline descriptions whose shaders are not in the shader library (default: they are dropped; they can never be prepared) |
| `SR_VULKAN_PIPELINE_SEED_FILE=0` | ignore `superman_returns_vulkan.pipelines` next to the program |
| `SR_PRESENT_LATE_GRACE_US=<n>` | with a frame limit and VSync on: wait up to n microseconds after a picture's slot for a late picture instead of showing the last one again for a whole slot (default one refresh of the screen less 1 ms; `0` = no wait, the old way) |
| `SR_NATIVE_PHYSICAL_READ_CHECK=<n>` | how the capture proves that guest physical memory it reads is mapped: `1` (default) the runtime's page table, then a plain copy; `0` a `process_vm_readv` system call per read (the old way); `2` both for every read, disagreements counted in the log line "native physical reads" ([performance.md](performance.md#the-render-threads-capture-december-2026)) |
| `SR_NATIVE_PM4_SIMD_WRITE=0` | the PM4 mirror writes constant banks one register at a time again (default: four at a time) |
| `SR_NATIVE_PM4_DIRECT_DEPS=0` | the memory PM4 packets reference is staged in a second copy before it is added to the batch (the old way) |
| `SR_NATIVE_TEXTURE_HASH_MAP=0` | the captured texture entries are kept in an ordered map (the old way; default: a hash map) |
| `SR_NATIVE_SHADER_LOOKUP_ONCE=0` | a draw's shaders are registered and looked up under three locks of the shader registry (the old way; default: one) |
| `SR_NATIVE_TEXTURE_HASH_IN_PLACE=<n>` | how the capture hashes a texture to see whether it changed: `1` (default) in place after the runtime's page table says it is readable; `0` a `process_vm_readv` copy of the texture first (the old way); `2` both for every range, disagreements counted in the log line "native texture hashes" ([performance.md](performance.md#texture-hashing-and-the-vulkan-recorder-december-2026)) |
| `SR_VULKAN_CONSTANT_SNAPSHOT_REUSE=<n>` | `1` (default) a draw that shares the previous copied constant bank binds that copy; `0` every bank is copied for every draw (the old way); `2` every reuse is compared with the bank (log: `constant_reuse_checks` / `constant_reuse_disagree` in the `SR_VULKAN_PROFILE=1` line) |
| `SR_VULKAN_DESCRIPTOR_REPEAT=<n>` | `1` (default) a draw that binds exactly what the previous draw bound reuses its descriptor sets without the cache lookup; `0` the lookup for every draw (the old way); `2` the lookup anyway, compared (log: `repeat_checks` / `repeat_disagree`) |
| `SR_VULKAN_RELEASE_PACKETS_ON_PRODUCER=0` | the Vulkan recorder destroys a recorded frame's packets itself before it takes the next frame (the old way; default: the replay worker releases them after the next hand-over) |
| `SR_VULKAN_HOLD_BUFFER=0` | an unchanged buffer is fetched as a pointer copy for every draw (the old way) |
| `SR_VULKAN_WAIT_SHADERS_SET=0` | a frame's shaders are collected with a linear search (the old way) |
| `SR_NATIVE_SINK_POLICY_ONCE=0` | the replay worker reads the packet failure policy from the environment for every packet (the old way) |
| `SR_NATIVE_PM4_FRONT_FETCH_ONLY=<n>` | the render thread's PM4 mirror: `1` (default) skips the float constants, which only the replay worker's own mirror needs; `0` the full mirror (the old way); `2` a full mirror next to it, every command compared (log line "native PM4 front mirror") ([performance.md](performance.md#the-render-thread-part-3-december-2026)) |
| `SR_NATIVE_TEXTURE_LOOKUP_CACHE=<n>` | `1` (default) a cache of 1,024 lines (fetch words -> entry) in front of the map of captured textures; `0` the map for every slot whose texture changed (the old way); `2` every hit is compared with the map (log line "native texture lookup cache") |
| `SR_NATIVE_COMMAND_IN_PLACE=0` | each captured command is filled in a member and moved into the batch at its end (the old way; default: it is made in the batch) |
| `SR_VULKAN_SHADER_RESULT_REUSE=0` | always go through the shader script, even for a cached result |
| `SR_BENCH_INPUT=<file>` | a test pad inside the game that reads button and stick commands from a file every 100 ms (for automated runs) |

The renderer also writes a log line for every frame that takes longer than 100 ms, with its parts.
