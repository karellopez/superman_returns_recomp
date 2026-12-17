// Paced audio output for the SDK's SDL backend (Linux).
//
// The SDK's SDL output hands the game a new audio frame (256 samples, 5.33 ms)
// only when the device takes one. A device takes whole blocks: SDL's default is
// 1024 samples at 48 kHz, so the game's audio callback runs four times back to
// back every 21.3 ms. The game's mixer cannot keep its XMA streams fed through
// such a burst and now and then mixes a whole frame of silence: a 5.33 ms hole
// in the sound, heard as crackling.
//
// Here the frames are asked for on a steady 5.33 ms clock, as on the console,
// whatever block size the device takes. Finished frames wait in a short queue
// that the device reads from. The clock asks for a frame only while the queue
// (with the frames still being made) is below the device's block plus a margin,
// and for two while the queue runs low, so the device's own clock is followed.
// SR_AUDIO_PACED=0 selects the SDK's own SDL output (the earlier behaviour).
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include <rex/audio/audio_system.h>

namespace superman_returns::audio_out {

using rex::X_STATUS;

constexpr uint32_t kPacedRate = 48000;
constexpr uint32_t kPacedFrameSamples = 256;  // per channel

// Converted frames waiting for the device.
class FrameQueue {
 public:
  explicit FrameQueue(uint32_t channels) : channels_(channels) {}
  uint32_t channels() const { return channels_; }
  void Push(const float* interleaved);
  // Fills `frames` whole frames into `out` (interleaved); silence for the frames
  // the queue does not have. Returns the number of frames taken from the queue.
  uint32_t Pop(float* out, uint32_t frames);
  uint32_t Size();

 private:
  const uint32_t channels_;
  std::mutex mutex_;
  std::deque<std::vector<float>> frames_;
  std::vector<std::vector<float>> spare_;
};

// Releases the game's audio semaphore on a steady frame clock.
class FramePacer {
 public:
  // in_flight: frames the game may already make (the audio system's initial
  // semaphore count). device_block: frames the device takes at once.
  FramePacer(rex::thread::Semaphore* semaphore, FrameQueue* queue, uint32_t in_flight,
             uint32_t device_block);
  ~FramePacer();
  void OnSubmit();  // the game delivered a frame
  void NoteDeviceTake(uint32_t frames);  // a device take of this many frames (the block size may change)

 private:
  void Main();
  rex::thread::Semaphore* semaphore_;
  FrameQueue* queue_;
  std::atomic<int32_t> in_flight_;
  std::atomic<uint32_t> device_block_;
  std::atomic<bool> stop_{false};
  std::thread thread_;
};

// True unless the environment variable SR_AUDIO_PACED is "0".
bool PacedAudioSelected();
// The audio system's initial semaphore count (the SDK's audio_maxqframes, 4..64).
uint32_t InitialQueuedFrames();

#ifndef _WIN32
// The SDL output with the frame clock above (Linux default).
class PacedSdlAudioSystem final : public rex::audio::AudioSystem {
 public:
  static std::unique_ptr<rex::audio::AudioSystem> Create(
      rex::runtime::FunctionDispatcher* function_dispatcher);
  explicit PacedSdlAudioSystem(rex::runtime::FunctionDispatcher* function_dispatcher);

 protected:
  X_STATUS CreateDriver(size_t index, rex::thread::Semaphore* semaphore,
                        rex::audio::AudioDriver** out_driver) override;
  void DestroyDriver(rex::audio::AudioDriver* driver) override;
};
#endif

}  // namespace superman_returns::audio_out
