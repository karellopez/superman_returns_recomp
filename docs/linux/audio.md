# Sound on Linux

On Windows the game's sound goes through XAudio2. On Linux the ReXGlue runtime uses SDL3 (PipeWire on SteamOS). This
fork adds its own SDL output, the **paced output**, because the SDK's SDL output made the sound crackle.

## The paced output (default on Linux)

The game's sound code mixes one audio frame of 256 samples (5.33 ms at 48 kHz) per call.

- **The SDK's SDL output** hands the game the next frame only when SDL's callback takes one from its queue. SDL3
  opens PipeWire devices with 1024-sample blocks, so every 21.3 ms the callback takes 4 frames at once and the game
  mixes 4 frames back to back. In such a burst the game's music and voice streams (XMA) sometimes cannot keep up,
  and a whole frame comes out silent: a hole of 256 (sometimes 512) samples, heard as a click or crackle.
- **The paced output** (`port/src/audio_out/paced_output.cpp`) opens the same SDL device the same way (5.1 on a
  device with more than 2 channels, the stereo fold otherwise), but a clock thread asks the game for one frame every
  5.33 ms, like the Xbox does. Frames wait in a short queue that SDL's callback reads: the device's block plus 4
  frames queued or being made (about 43 ms with 1024-sample blocks). While the queue is below one device block it
  asks for 2 frames per tick, so it follows the device's clock.

`SR_AUDIO_PACED=0` selects the SDK's SDL output again. Windows keeps XAudio2 (the paced output is Linux only).

Log lines:

```
paced audio: endpoint '<name>': <channels> ch, <rate> Hz, <n> samples per device block; ...
paced audio: <n> frames played, <n> device takes, <n> underrun frames in <n> takes, <n> queued     (every ~10 s)
```

## How it was checked (without speakers)

All tests were silent. A test-only stand-in for the device (below) takes 1024 samples every 21.33 ms like SDL and
writes what it would have played to a WAV file, which was only analysed as numbers.

- Same route in every run (new game, tutorial street, pause menu, a screen effect, the scripted take-off; about 2
  minutes of sound); four of the runs below started instead from a loaded save in Midtown (two per output).
- SDK output: 12, 18, 16, 15, 14 and 9 whole-frame holes in six runs. Paced output: 0 in all five runs (four test
  runs and one run of the finished play folder). The SDK's logic with a device that takes 256 samples at a time
  also gave 0, which points at the 4-frame burst as the cause.
- Device underruns: 3 frames at the very first device take of every run (the stand-in starts before the game's
  first frames are queued), none afterwards, with both outputs.
- Short holes of 68-556 samples at the same moments in both outputs (in the intro cinematic) belong to the game's own
  mix and are unchanged.

A recording from a real Deck before the fix had holes of 235-258 samples (and some of 467-508) about 0.6-0.9 times a
second while flying and fighting: the same kind of hole, more often because more streams play at once.

**Not checked yet:** the paced output has never played through a real speaker or headphones. If anything sounds
worse, start the game with `SR_AUDIO_PACED=0` (Steam: Properties -> Launch Options `SR_AUDIO_PACED=0 %command%`).

Seen once in the tests: the port's XMA fix gave up on one stream ("no progress", its output ring full) and the game
then asked that finished sound for samples about 375 times a second ("nothing queued"). It is harmless by design, and
the Windows logs show the same give-up. Worth a look if a sound ever stops in a long session.

## Test switches

| Switch | Meaning |
| --- | --- |
| `SR_AUDIO_NULL=1` | silent output: the audio system runs as usual (voices, XMA decoding, callbacks), each frame is converted like a real output and then thrown away; a timer hands the frame back at the real rate. No audio device or sound server is opened. Log: `null audio: silent output selected (SR_AUDIO_NULL=1), no audio device is opened` and `null audio: <n> frames consumed` every 10 s. |
| `SR_AUDIO_SIM_BLOCK=<samples>` | only with `SR_AUDIO_NULL=1`: a simulated device that takes that many samples per block at the real rate, fed like the paced output (or like the SDK's SDL output with `SR_AUDIO_PACED=0`); logs underruns and the queue every 10 s |
| `SR_AUDIO_SIM_WAV=<file>` | with the simulated device: write what it would have played to a WAV file (never played) |

The start scripts' test mode (`SR_PLAY_TEST=1`, see [packaging.md](packaging.md#test-mode-for-automated-checks))
sets `SR_AUDIO_NULL=1` and also makes every sound server unreachable, so a test run cannot make a sound.

## The game's own audio fixes (from the original project)

The XMA hook in `port/src/xma_fixes.cpp` keeps the game's mixer from waiting forever on the XMA decoder (an audio hang
and crash after 1-2 minutes in 3D scenes, and stutter when Jor-El starts speaking). It is described in the
[README](../../README.md#game-specific-fixes-from-the-original-project).
