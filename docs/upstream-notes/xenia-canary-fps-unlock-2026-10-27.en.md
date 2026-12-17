# FPS: the Xenia Canary mechanism and its port to the native renderer

*English translation of [xenia-canary-fps-unlock-2026-10-27.md](xenia-canary-fps-unlock-2026-10-27.md), a note by the original author of the project (Portuguese). The original is the reference if they differ.*

## Reference and observations

Official code consulted on 2026-10-27, branch `canary_experimental`, commit
`72c2afa3ba2b1b232f89de71577251d6edafb1bd`:

- [graphics_system.cc](https://github.com/xenia-canary/xenia-canary/blob/72c2afa3ba2b1b232f89de71577251d6edafb1bd/src/xenia/gpu/graphics_system.cc#L148): pacing selection and vblank thread.
- [MarkVblank](https://github.com/xenia-canary/xenia-canary/blob/72c2afa3ba2b1b232f89de71577251d6edafb1bd/src/xenia/gpu/graphics_system.cc#L429): counter and interrupt callback.
- [MMIO read](https://github.com/xenia-canary/xenia-canary/blob/72c2afa3ba2b1b232f89de71577251d6edafb1bd/src/xenia/gpu/graphics_system.cc#L360): reading the register state.

Code observation, without claiming that Canary was run: with `vsync=false` and
`framerate_limit=0`, Canary calls `MarkVblank()` and sleeps 1 ms on each pass.
With VSync on and a zero limit, it picks 60 vblanks/s. It also advances the
`D1MODE_V_COUNTER` register by the image height; it does not return a constant height.

The full tree snapshot of `xenia-canary/game-patches` that was consulted was
`fe957a050e37f5a1e3f485ca43c2e37ee2a9c92d`, 520 entries, not truncated.
There was no file with `Superman` or Title ID `454107ED` in the path. This is
a result limited to that snapshot, not a claim about private patches
or all versions. The mechanism ported here comes from the emulator code.

## Corrected differences

| Situation | Before | Now |
| --- | --- | --- |
| Native, no limit and no VSync | Fixed 240 Hz, with a deadline on the guest clock | Vblank followed by a 1 ms wait, as in Canary; nominal 1000 Hz |
| Native, no limit and with VSync | Ignored the option in the vblank thread | 60 Hz, following Canary's fallback |
| `D1MODE_V_COUNTER` via MMIO | Always returned the height | Returns the atomic register, which advances on each vblank |
| New launcher / default native run with no limit | VSync on by default | VSync off; an explicit choice is preserved |

The existing 30/60/120 FPS selectors keep their previous unit of two
vblanks per frame: 60/120/240 Hz. This is a conversion done by this
project's interface; it is not equivalent to passing these same numbers in Canary's
`framerate_limit`. The diagnostic control `sr_native_unlocked_vblank_hz` is still
available, now with a default of 1000. The 1 ms wait does not guarantee 1000 actual
interrupts per second: dispatch and scheduling also take time.

The guest clock, the simulation constants and the video waits were not
changed. The earlier profile of the 30 Hz callbacks identified SIM/RENDER methods
of `AptAuxCore`; it did not prove a physics lock. The functions `825F7780` and
`825F7828` are timers, with no frame wait. Do not replace the
1/30 animation/reticle constants because of a numeric coincidence.

## REA skill and limits of the evidence

The `reverse-engineer-anything` skill was consulted, along with its guides on native
artifacts and evidence. The Canary inspection was done on the full
source code, a route for which the skill itself says to use normal
repository tools. In the first stage, the REA diagnostic found the native providers missing,
the MCP registration missing and Node outside the supported versions. No provider was
installed and no client configuration was changed. There was no
decompilation by REA and no Evidence IDs from that tool; the observations
of that stage are not attributed to it. Log: `logs/cpu_unlock_20261027_rea_doctor.log`.
The state changed in the continuation below: REA 6.8.0 connected, Ghidra 12.1.4
available and runtime observations through Frida. It was not necessary to install
or reconfigure tools in this continuation.

## Verification

- The policy test first failed on three checks of the old
  behavior: unlimited mode not selected and VSync not choosing 60 Hz.
- The launcher test first failed because the default still sent `vsync=true`.
- After the port: 495 native tests with no failures, CTest 3/3 and launcher tests
  with no failures. Explicit values 30/60/120 and VSync on can still be selected.
- The game's Release build and the local publish of the launcher passed.

## How unlocks work in other games

The search of the official patches showed a second layer beyond the configuration:
some patches replace instructions with NOP and change the game's own interval
choice. Example: the official patch for
[007: Quantum of Solace](https://github.com/xenia-canary/game-patches/blob/main/patches/415607FF%20-%20007%20Quantum%20of%20Solace.patch.toml)
swaps instructions and documents its own values for 30/60/unlimited. The one for
[BioShock Infinite](https://github.com/xenia-canary/game-patches/blob/main/patches/5454085D%20-%20Bioshock%20Infinite.patch.toml)
also changes an instruction and a configuration byte of the game. These addresses and
hashes belong to the respective executables; they do not apply to Superman.
The [official guide](https://github.com/xenia-canary/game-patches/blob/main/.github/README.md)
requires porting the patch when the module hash differs.

## Candidate result

`canary_unlock_20261027`, D3D12/RTX 2060, 1280×720, scale 1, MSAA 1,
no frame generation, no CPU/clock profiles and no timeline. The command passes
a zero limit and `vsync=false`; the log confirms:

```text
Canary pacing target=0 vsync=false unlocked=true vblank_hz=1000 scanline_counter=advancing
```

| Window | Average guest FPS | Lowest sample |
| --- | ---: | ---: |
| Standing still in the city | 25.8 | 17.6 |
| Movement | 23.6 | 19.7 |

The windows are short and the camera is not deterministic. The historical
26–30 FPS measurements use other framings and some include instrumentation; they do not
allow a gain or regression to be attributed to this port. The captures show the character,
the city and the HUD. There is no validation of the simulation at 60 FPS nor visual equivalence
against an Xbox. The Canary mechanism is active, but the run did not prove
sustained FPS above 30 nor the removal of every possible internal limiter.

The review also fixed passing the VSync option on to
`NativeProviderConfig` in Vulkan; before, it stayed `true` even with the option
off. The Vulkan FIFO/Mailbox policy passed the tests. The gameplay result
above is D3D12; it is not a Vulkan performance measurement.

VSync gets the `RequiresRestart` lifecycle when configuring the native backend, because
both the pacing and the Vulkan swapchain read the option at startup.
The user has to restart to apply the change; Xenos keeps its previous
lifecycle. This avoids announcing an instant change that would leave one of the
two components with the old value.

Final verification: native CTest 3/3 (495 cases), Vulkan 1/1 (108 cases),
tracing runtime 4/4, launcher tests including VSync persistence,
Python 169 tests and 4 subtests, Release build and `git diff --check` passed.
The logs and captures use `logs/canary_unlock*` and `logs/bench_canary_unlock*`.

## Specific check of the device interval

Analysis of the generated code identified the setter `820F1D10`, which writes
`device+0x33A4`, and the pre-Swap consumer `82111EC8`. The value `0x80000000`
skips building the present synchronization commands. This is a
specific candidate, not proof of an active 30 FPS lock.

The run `present_interval_probe_20261027` was rejected by the HUD detector
after 200 s. Its capture shows the city with the HUD hidden; its FPS are not accepted,
and this run is not presented as a passed gameplay test. The trigger that
depended on the HUD capture did not fire.

A separate probe was then run, explicitly for startup/title,
with a limit of 128 samples per routine, without changing parameters or results.
Result in `logs/present_interval_probe_analysis.json`:

- 128 pre-Swap calls: interval always `1`, gate active in 127 of them;
  average 0.001568 ms, maximum 0.0218 ms.
- 128 Swap fence waits: average 0.000480 ms, maximum 0.0026 ms.
- The initial setter received `0`, and the consumer later observed `1`.
  This does not prove that all writes to the field go through the setter.

No 33 ms wait was observed in these routines in the measured stretch. No NOP
or override of the field was applied, for lack of evidence that it would remove
the targeted limit. The GPU completion waits were preserved. The search
does not cover all external controllers, states or phases of the game.

## REA continuation: internal render scheduler

The vblank unlock did not remove the minimum period of the game's own
scheduler. The source was identified in the generated code:

- `82177F90` reads byte `+1` of the tables `82911888/8291188C/82911890`.
- `82166178 → 827209D8 → 82720418` builds the render scheduler,
  in mode `1`, computing approximately `1e9 / rate` and writing `object+72`.
- `82720B50` and `827206B8` only release callbacks when accumulated time and
  credit reach that period. The fallback uses yield, not Sleep(33).
- In mode `1`, `82720740` writes the actually elapsed time to `+120` and
  its conversion to seconds to `+132`. The minimum period is not the fixed
  simulation delta in this mode. The SIM class is a different one, with mode `0`.

Sources: `port/generated/default/superman_returns_recomp.117.cpp:2036`,
`.27.cpp:2129`, `.108.cpp:25053`, `.126.cpp:25252`, `.8.cpp:25862`,
`.35.cpp:26296`. The render callback `82166210` reaches the render graph;
the separate SIM callback is `82166328`. The exploration does not prove the absence of
indirect effects of all callbacks in all phases of the game.

### Runtime observation

The `PPCFuncMappings` table was recovered from the PE, at offset `0x327B800`.
All 33,445 entries match the order and the guest addresses of the generated
code; the host pointers belong to executable sections. This made it possible to
observe a single Swap entry to get the `base` argument and remove
that hook immediately. The following reads did not intercept Windows APIs.

REA observed 55 snapshots of the render object `05AE7830`: vtable `82005B98`,
mode `1`, rate `30`, period `33333334 ns`. The three tables contained
`60,30,30,60`. The `+120` field and the `+132` delta varied with the elapsed time.
The `+168` field, first named `interpolation_168` in the script, is a
measured frequency statistic; that probe name was wrong.

Runtime evidence: `ev_4481d1999194bfc699e776980a13c60e1b51819ff65a6c4269c40215f85fe954`,
full bundle `logs/rea_scheduler_20261027_evidence.json`.
The Frida provider does not give an automatic cryptographic identity of the artifact.
The association uses the PID, the observed module path and the local file hash:
`E72732AEC592EA4F26865956078067260B80996807FD319033D1365B9999371F`
(executable from before the new hook). There was no Ghidra decompilation at this stage.

An earlier capture intercepting five NtWait/NtDelay APIs interfered with the
run and was **rejected**. Its timings do not establish a game bottleneck.
The script was unloaded and removed from `tools/`; the session was closed and the
diagnostic process was ended. Record kept in
`logs/rea_waits_20261027_evidence.json` and `rea_waits_20261027_game.log`.

The later observation without hooks queried GetThreadTimes: in 3.001 s,
the frame thread used 2.96875 s of CPU and the worker 1.890625 s
(0.989 and 0.630 of a core). Evidence
`ev_7b5fd02c8c4bac7faa53220f0d2d33055f7874edc4eea3a6486b8fbe67cb3393`,
bundle `logs/rea_cpu_20261027_evidence.json`. In the gameplay windows,
the external time query confirmed 0.955/0.952 of a core on the frame
thread and 0.646/0.585 on the worker. Busy CPU does not distinguish useful
processing from polling. The 25.3/23.8 FPS of that run are from before the new hook;
they are not an A/B comparison.

Limited external sampling of the frame thread: 391 contexts, process
identity checked, zero ResumeThread failures. No PC was attributed
to the scheduler routines in that window; 207 PCs in the executable remained
unattributed to a guest entry. The identification uses the exact unwind
range of the PE, not the nearest name. It is an intrusive and partial sample,
with no basis for promising an FPS gain. Files `logs/rea_scheduler_20261027_pc*`.

### Render period fix

`guest_render_scheduler.cpp` runs the original constructor once and only
changes `object+72` before the caller publishes the new object. It requires the
original type, mode, rate and period to be confirmed. A read failure or a
different layout keeps the original behavior. It only acts on the native backend.

- FPS `0`: floor of `1 ms`, aligned with the nominal 1000 Hz unlimited vblank
  and with the highest supported FPS target. The 30 Hz gate is no longer there.
- FPS `30`: keeps the original period, no write.
- FPS `60/120`: `ceil(1e9/FPS)`, respecting the configuration limits.
- `sr_native_guest_render_scheduler=false`: keeps this original scheduler,
  allowing comparison with the same executable and the same vblank policy.

The other bytes of the object, the configuration tables, the SIM/core peers,
the clocks, the GPU waits and the normal update of `+120/+132` are preserved.
This preservation applies to the direct write and the algorithm: the new period also
indirectly changes the time seed at start/restart and the subtraction/limit
of the `+112` credit. It is not claimed that every delta produced stays identical.
This removes a confirmed render gate; it does not change the fixed tick of the
SIM peer, nor does it on its own show correct simulation in all states above 30 FPS.

The tests first failed on six checks with the old policy.
After the fix, native CTest 3/3 passed (498 cases): explicit limits,
preservation of the other bytes and rejection of unknown classes/modes/periods.
The external helper `tools/analysis/sample_thread_pc.ps1` also passed the
syntax check and a 1 s exercise with a separate throwaway process:
33 contexts, zero resume failures. It is not used in clean benchmarks.

The attempt `rea_scheduler_title_ab` was rejected as a comparison: counting
11 samples did not guarantee a stable title screen, and there were long interruptions
during startup in both runs. The averages in that JSON are neither a
gain nor a regression. With the gate changed, the Swap counter reached
179.2 / 207.8 / 179.7 FPS during startup; this shows that this
counter goes above 30, but it does not measure unique images or gameplay at 60 FPS.

### Validation of the consumers and choice of the floor

With the 1 ns prototype, eight calls of the consumer
`82720740` were observed. In all of them, `delta_ns` came from
`accumulated_before + last_after - last_before`; the conversion to seconds
matched within a tolerance of `1e-7`, the accumulator went back to zero and the credit
followed the subtraction/limit of the original code. Observed deltas: 92, 24, 25,
20, 24, 19, 18 and 15 ms. This does not cover the first startup call nor
all restart paths. Evidence
`ev_3896ccb2ba172e9870e01e71a9b41722d89c185552da2696d89476243d493ed9`,
bundle `logs/rea_scheduler_fixed_20261027_evidence.json`.

The prototype's gameplay run measured 12.0/14.2 FPS, with a different
camera/tutorial state. It did not show a gain; it led to toggling within the
same process before keeping the change. The benchmark script can leave
the game paused when it keeps repeating the six skip commands, and the HUD disappears during
idle. In the following run, the pause was observed and explicitly resumed.
The 30 s synthetic movement had already expired before the toggles.

Five periods were toggled on the Swap thread, without restarting, with
5 s per step and the first second discarded:

| Period / step | Swap entries per second |
| --- | ---: |
| Original 33.333334 ms, A | 16.52 |
| 1 ns prototype | 15.66 |
| 1 ms floor, A | 18.33 |
| Original 33.333334 ms, B | 18.30 |
| 1 ms floor, B | 18.50 |

The field was restored at the end and the session closed. Evidence
`ev_52870fcaa8e6c68ef3eaff017b9fc045317365b1f23775e12ec868a400f8c211`,
bundle `logs/rea_period_ab_20261027_evidence.json`. These are short,
instrumented windows, with camera animation/idle; they are not a clean benchmark nor
statistical proof of a gain. The capture shows Superman next to a wall,
unlike the old open views of the city. The aggregated averages of the
benchmark wrapper are not accepted either: the final HUD test failed.
The delta minimum serialized as `null` in this probe is not used as
evidence of timing correctness; the delta validation comes from the consumer above.

The final policy uses 1 ms, instead of the 1 ns prototype. It is a conservative
scheduling choice, consistent with the maximum target and the native vblank;
no proven CPU/FPS gain is attributed to it. The floor regression test
first failed on one check, before the policy was changed.
