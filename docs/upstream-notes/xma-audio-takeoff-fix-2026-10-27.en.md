# Superman Returns Recomp — XMA Final Block Flush & Takeoff Audio Fix

*English translation of [xma-audio-takeoff-fix-2026-10-27.md](xma-audio-takeoff-fix-2026-10-27.md), a note by the original author of the project (Portuguese). The original is the reference if they differ.*

**Update 2026-10-30:** the runtime now drains the pending PCM blocks before
stopping because of missing input/error 4, with a real Work/Consume test. The
carry flush is still needed. [Evidence and limits](xma-pending-drain-2026-10-30.md).

**Date:** October 27, 2026  
**Update 2026-10-29:** the audit found and fixed two remaining defects
in the flush (packet capacity in bits and the argument of the second kick). The
XDK tests cited below verify draws, not audio; they do not prove that the music
continues after takeoff. See [current fixes and validation](reference-optimizations-2026-10-29.md).

**Status:** Implemented and validated in a Release build, native tests (518/518 PASS) and XDK differential oracle (2,048/2,048 PASS)  
**Modified files:**
- [`port/src/xma_fixes.cpp`](file:///C:/Users/Gusta/Documents/outros-projetos/superman_returns_recomp/port/src/xma_fixes.cpp)
- [`port/src/xma_flush_policy.h`](file:///C:/Users/Gusta/Documents/outros-projetos/superman_returns_recomp/port/src/xma_flush_policy.h)
- [`tests/native/test_xma_flush_policy.cpp`](file:///C:/Users/Gusta/Documents/outros-projetos/superman_returns_recomp/tests/native/test_xma_flush_policy.cpp)

---

## 1. Context and Observed Problem

### User Report
> *"Before takeoff, music was playing and Jor-El was talking, then everything cut out."*  
> *"It came back at the start, but then everything cut out again."*  
> *"I just tested it and the sound got worse"* (after the first attempt at waiting/spinning in the mixer).

In the previous version, audio worked during the intro/Fortress of Solitude, but at the moment of takeoff toward Metropolis all audio (flight music, wind, voices) went completely silent.

In the first fix attempt, adding `yield()` with busy waiting on the mixer thread caused a severe stall:
- The audio thread got stuck looping in the mixer, with 17.5 million refusals recorded in the log in ~88 seconds.
- Disk I/O and the CPU were saturated by excessive logging, causing massive stutters (*audio crackle/stutter*).

---

## 2. Reverse Engineering (REA) and Diagnosis of the Root Causes

An in-depth analysis of the recompiled code (`superman_returns_recomp.35.cpp`, `superman_returns_recomp.52.cpp`, `superman_returns_recomp.118.cpp`) and of the ReXGlue runtime (`xma_context.cpp`) revealed the exact chain of events:

### A. The Architectural Inversion of Packet Feeding (`sub_826586A0`)
In the recompiled code (`superman_returns_recomp.35.cpp` line 23076, `loc_82659658`), the routine responsible for feeding new input packets into the XMA stream buffers (`sub_826586A0`) is called **after** the stream mixing loop (`loc_826593C8`).
- Packet feeding runs **on the same thread** as the mixer, sequentially.
- If `XmaKickStarvedContext` keeps `r26 != 0` while trying to wait with `yield()`, execution never leaves the mixing loop and **never reaches `sub_826586A0`**.
- This creates a *deadlock*: the mixer waits for packets that would only be supplied after the mixer itself leaves the loop.
- **Fundamental rule:** `XmaKickStarvedContext` **must never spin or yield**. If a synchronous kick does not produce new samples, `r26` must be zeroed immediately so that execution proceeds to `sub_826586A0`.

### B. Semantic Inversion of `output_buffer_valid` in ReXGlue
In ReXGlue (`xma_context.cpp` line 146):
```cpp
if (output_rb.empty()) {
  data.output_buffer_valid = 0; // Zera quando vazio!
}
```
And at the start of `XmaContext::Work()`:
```cpp
if (!data.output_buffer_valid) {
  return true; // Aborta sem decodificar!
}
```
On real Xbox 360 hardware:
- `output_buffer_valid == 1` means that the buffer is valid/ready for the hardware to write.
- The hardware only clears `output_buffer_valid = 0` when the circular buffer becomes **completely full**, to signal the CPU to stop submitting decoding.
- When `read_offset == write_offset`, the game tests `XMAIsOutputBufferValid`:
  - If it returns `1`: the buffer is **empty** (`r30 = 0`).
  - If it returns `0`: the buffer is **full** (`r30 += 6144`).

ReXGlue inverted these semantics:
1. When the game read the last samples, the buffer emptied and ReXGlue cleared `output_buffer_valid = 0`.
2. When `sub_826586A0` put new packets into the input buffer and called `XMAEnableContext`, ReXGlue saw `!data.output_buffer_valid` and **refused to decode the packets**.
3. When the mixer inspected the empty buffer (`read == write`), it saw `output_buffer_valid == 0` and wrongly added 6144 phantom samples.
4. The stream went into a permanent stall, the sound's sample counter was drained and the sound was destroyed.

---

## 3. Implemented Fix

1. **`EnsureContextsValid` in `sub_826586A0` and `sub_826592F0`:**
   Ensures that all XMA contexts of each active sound have `output_buffer_valid = 1` before and after the calls to the packet feeder (`sub_826586A0`) and to the mixer (`sub_826592F0`).
   - ReXGlue now immediately decodes all packets delivered by `sub_826586A0`.
   - The mixer does not mistake empty buffers for full ones.

2. **Removal of Spin Loops and Yields:**
   In `XmaKickStarvedContext`:
   - If the kick decodes samples (`after.dword0 != before.dword0`), it allows at most 2 attempts to mix the new samples.
   - If there is no progress, it sets `r26 = 0` immediately, letting the mixer finish the pass and run `sub_826586A0`.
   - Removal of any artificial change to `sound + 36`.

3. **Optimization and Throttling of `TryFlushFinalBlock`:**
   - Immediate return (`false`) when it is not the sound's final request (`!IsFinalXmaRequest`), with zero cost for normal sounds during the game.
   - Strict limit of at most 10 refusal messages over the game's whole run time, removing log saturation.

---

## 4. Verification and Tests

1. **Native Unit Tests (`build/tests-native/sr_native_tests.exe`):**
   - **518/518 tests passed with 0 failures**.
2. **XDK Differential Oracle (`tests/xdk/out/build/sr_xdk_draw_tests.exe`):**
   - **2,048/2,048 generated streams validated byte by byte**.
3. **Release Build (`superman_returns.exe`):**
   - Compiled and linked successfully in Release mode with no errors.

---

## 5. Diagnosis and Resolution of the Startup Crash (`0xc0000005`)

### Symptom
When starting the game after the first version of `EnsureContextsValid`, the game closed by itself right at startup.
The Windows log and `game.log` recorded:
```text
[error] [sys] [t27280] Unhandled guest access violation: read of guest 0x00000019 (host 0x0000000100000019) on thread 0xF80000E4
Fault offset: 0x0000000002de2e95 (superman_returns.exe)
Exception code: 0xc0000005
```

### Root Cause
1. In `REX_HOOK_RAW(sub_826586A0)` and `REX_HOOK_RAW(sub_826592F0)`, the native `__imp__` function was run and modified `ctx.r3` (the PowerPC return-value register), leaving `ctx.r3.u32 = 1`.
2. The second call to `EnsureContextsValid(base, ctx.r3.u32)` received `sound = 1`.
3. When computing the offset of the stream array (`sound + 24`), the address read became `1 + 24 = 25` (`0x00000019`), accessing the unmapped zero page and triggering the Access Violation.
4. `EnsureContextsValid` also did not check whether the guest memory pointers were in the mapped range (`IsValidGuestPtr`).

### Applied Fix
1. **Preserving `sound`:** The hooks now store `const uint32_t sound = ctx.r3.u32;` before the `__imp__` call and pass `sound` to both calls.
2. **Strict Bounds Validation (`IsValidGuestPtr`):** Every guest access now checks `ptr >= 0x00010000 && ptr <= 0xFFFF0000 - 4`. `Load32` and `ReadState` safely return 0 if an invalid pointer is given, removing any risk of a memory protection fault.
