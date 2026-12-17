// Silent audio output for tests (SR_AUDIO_NULL=1).
//
// The game's audio keeps working exactly as with a real device: voices, XMA
// decoding and the client callbacks all run, and every submitted frame is
// converted like the SDL/XAudio2 outputs do. The converted samples are then
// thrown away instead of being sent to a device, and a timer thread hands the
// client semaphore back at the real rate (256 samples at 48 kHz = 5.33 ms per
// frame), so the game's audio thread is paced as if the sound were playing.
// No audio device or sound server is ever opened.
#pragma once

#include <memory>

#include <rex/audio/audio_system.h>

namespace superman_returns::audio_out {

using rex::X_STATUS;

class NullAudioSystem final : public rex::audio::AudioSystem {
 public:
  static std::unique_ptr<rex::audio::AudioSystem> Create(
      rex::runtime::FunctionDispatcher* function_dispatcher);
  explicit NullAudioSystem(rex::runtime::FunctionDispatcher* function_dispatcher);

 protected:
  X_STATUS CreateDriver(size_t index, rex::thread::Semaphore* semaphore,
                        rex::audio::AudioDriver** out_driver) override;
  void DestroyDriver(rex::audio::AudioDriver* driver) override;
};

// True when the environment variable SR_AUDIO_NULL is "1".
bool NullAudioSelected();

}  // namespace superman_returns::audio_out
