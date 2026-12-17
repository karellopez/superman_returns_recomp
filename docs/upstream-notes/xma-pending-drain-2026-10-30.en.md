# Draining pending XMA PCM — 2026-10-30

*English translation of [xma-pending-drain-2026-10-30.md](xma-pending-drain-2026-10-30.md), a note by the original author of the project (Portuguese). The original is the reference if they differ.*

Fourth candidate from the [Canary research](xenia-canary-opportunities-2026-10-29.md).
The fix is in the runtime used by the project's default build, as a canonical
patch separate from the tracking one. It does not change the FFmpeg codec or
replace the audio.

## Reproduced failure and change

The synchronous `Work()` disables the context when it starts. `Consume()` delivers
at most `max(1, subframe_decode_count)` blocks of 256 bytes per pass. The old loop
exited as soon as the inputs stopped being valid or `error_status == 4`, even
with the rest of a PCM frame already decoded and space available in the output.
Waiting/polling does not deliver that rest: another kick from the guest would be
needed.

The new loop stops because of missing input/error 4 only after draining the
pending frame or reaching the space limit. It keeps the kick's first Decode
attempt, even with error 4 previously recorded, preserving recovery.
The consume-only path (both packet counts zero) also drains only while the
space admission allows. A zero-capacity output returns before the modulo
operation in the RingBuffer.

The idea was adapted from
`xma_context_new.cc` in Canary pinned at
`48b318a2ad7c36f8f3901a94e290ba70ae0ffec5`, without copying its offset-based
stall condition. In our SDK, switching buffers can keep the same numeric offset.
The guard compares offset, current buffer, valid flags, loop count, error,
pending blocks, output budget, write offset and carry/skip/limit state.
A pass with no change in these fields returns, avoiding a synchronous spin.

`Consume()`, start-padding realignment, final carry, loop truncation/skip and
`StoreContextMerged()` stay as before. The budget includes padding and is not
rebuilt from the ring on each pass: a full wrap can make read and write equal
without meaning free space. Stereo still counts blocks of 256 bytes, with eight
per frame versus four in mono. The admission keeps `max(1, SDC) + padding`, even
if the rest of the frame is smaller than SDC.

The guard recognizes a completely unchanged state; it does not prove that every
malformed cycle with multiple states terminates. No arbitrary limit was added
that would interrupt productive work and require another kick.

The [existing final flush](xma-audio-takeoff-fix-2026-10-27.md) is still needed:
the carry that is still waiting for the next frame is different from the PCM
blocks ready to be consumed. This change does not introduce waiting/yield in the
mixer.

## Distribution and setup

- `tools/patches/rexglue/v0.10.0/0002-xma-drain-pending.patch` applies to SDK
  `f5337cdc947ff6d4c4196737e2c807a48f2a1fc2`; it includes the Work change and the
  contract comment in `include/rex/audio/xma/context.h`, without changing the ABI.
- The setup now validates both patches by content and by distinct paths, with
  a preflight of all inputs before applying/copying. It migrates a checkout
  with only 0001 and updates the manifest with both hashes; it keeps the legacy
  `patch_sha256` field for 0001. It rejects partial patches and unknown local
  changes, without overwriting them.
- The diff comparison pins `suppressBlankEmpty=false` and `interHunkContext=0`.
  Besides the diff, a temporary index rebuilt from HEAD applies the canonical
  sources to get the expected full blobs. The real files are compared before
  any change and before the manifest, regardless of
  `assume-unchanged`/`skip-worktree`; the user's index is not changed.
  Only CRLF/LF is normalized in this UTF-8 text comparison.
- The default build (`SR_MEMORY_TRACKING_SDK=ON`) applies and verifies the patch.
  The option to use the stock SDK does not include this fix. No additional
  runtime variable is needed; the previous graphics defaults remain.

## Verification

The tests call the **runtime's real Work/Consume**, with the context/ring in
guest memory and PCM blocks marked beforehand. Test access to the private
members uses the same member-pointer technique as the flush hook, with no
guessed offsets, new ABI, replaced codec or copy of the production loop.

1. Before the patch: five initial tests produced **79 failed checks** on the
   project's previous runtime; PCM, pending count and write offsets showed the
   partial consumption (`logs/xma_drain_red.log`).
2. An input with an invalid offset and unchanged state did not return within 1 s
   on the stock Release runtime; the test process was terminated. The same
   fixture returned with the fixed runtime. This scenario depends on asserts
   being disabled in Release and runs in a separate process with a CTest timeout.
3. Nine final XMA tests passed, plus the isolated stall process. They cover
   mono/stereo, SDC 0/1/2, exhausted input, error 4, insufficient space, padding,
   partial/full wrap, resuming after space is freed, loop limits/skip, preserved
   guest fields, consume-only and zero capacity.
4. A buffer switch with offset 32 in both continued correctly. With a prior
   error 4, the first Decode attempt was still run.
5. Integrated CTest: **6/6**, including the four existing tracking tests and two
   XMA processes. Existing native suite: **5/5** in CTest, with no failures.
6. Setup: clean install of two patches, migration of an old manifest, reverse
   mixed state, VerifyOnly, idempotence of hashes/timestamps, authorized
   canonical update, and rejection without writing of partial edits, unknown
   edits and unsuitable paths/revisions all passed.
7. An independent review found two gaps in the setup, reproduced before the
   adjustment: diff preferences could reject canonical sources, and an edit
   hidden by assume-unchanged could be recorded as trusted. The full suite
   passed after the fix. Additional fixtures start from a valid install and
   require the exact content-based rejection for both hiding flags, in the
   normal setup and in VerifyOnly, without changing sources or the manifest.
   The final review recorded no remaining problems.

The first real in-game test completed 5 s of warm-up and 20 s of measurement
with the Realtek endpoint active, writing `benchmark-20261030-063505.json`.
There was a watchdog warning about a missing swap during startup, before the
measurement began, and the game went on until it finished. The 44.6 FPS result
is only evidence that it ran: there was no A/B pair and no FPS gain is
attributed to the audio fix.

Reproduction: default Release build; then:

```powershell
$ctest='C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe'
& $ctest --test-dir port/out/build/win-amd64-release -R '^(sr_memory_tracking_|sr_xma_)' --output-on-failure
powershell -NoProfile -ExecutionPolicy Bypass -File tests/tools/test_memory_tracking_setup.ps1
```

Evidence logs in `logs/xma_drain_*`. The standalone test must use the fixed
runtime; the old stock package is only for the negative reproduction.
The fixtures inject already-decoded PCM: on their own they do not validate codec
quality, real music content or continuity after takeoff. Listening and a full
takeoff run-through remain unconfirmed at this stage.

Final builds SHA256:

| Artifact | SHA256 |
| --- | --- |
| `superman_returns.exe` | `3A188EDBC183197D92F1D94194E47221E55FF2592F1380BDE9F7CA53B370FFE4` |
| `rexruntime.dll` | `3D4681E7726FA28408CC68863D2713C2FB95F8FAC9F80DB1DB68EB03AFC7BB4A` |
| patch 0002 | `731A99A9FF31C96951AAA6DA6A744C0AA5F038F5007C9B54B5039C019AF8F6F1` |
