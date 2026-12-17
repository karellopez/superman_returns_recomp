#include "audio_out/null_output.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <thread>

#include <rex/audio/audio_driver.h>
#include <rex/audio/conversion.h>
#include <rex/audio/downmix.h>
#include <rex/logging.h>

namespace superman_returns::audio_out {

namespace {

constexpr uint32_t kRate = 48000;
constexpr uint32_t kFrameSamples = 256;  // per channel
constexpr auto kFramePeriod = std::chrono::nanoseconds(1'000'000'000ull * kFrameSamples / kRate);

class NullDriver final : public rex::audio::AudioDriver {
 public:
  NullDriver(rex::memory::Memory* memory, rex::thread::Semaphore* semaphore)
      : AudioDriver(memory), semaphore_(semaphore) {
    clock_ = std::thread([this] { ClockMain(); });
  }

  ~NullDriver() override {
    {
      std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wake_.notify_all();
    if (clock_.joinable()) clock_.join();
  }

  void SubmitFrame(uint32_t frame_ptr) override {
    // Same conversion as a real output (stereo fold), into a buffer nobody plays.
    const auto input = memory_->TranslateVirtual<const float*>(frame_ptr);
    rex::audio::conversion::sequential_6_BE_to_interleaved_2_LE(
        scratch_, input, kFrameSamples, rex::audio::GetStereoFold(), rex::audio::GetOutputGain());
    {
      std::lock_guard lock(mutex_);
      ++queued_;
    }
    wake_.notify_all();
  }

 private:
  // "Plays" one queued frame every 5.33 ms and releases the semaphore for it,
  // like a device callback would. Deadlines are absolute so the rate does not drift.
  void ClockMain() {
    auto next = std::chrono::steady_clock::now();
    uint64_t played = 0;
    std::unique_lock lock(mutex_);
    while (!stop_) {
      if (queued_ == 0) {
        wake_.wait(lock, [this] { return stop_ || queued_ > 0; });
        next = std::chrono::steady_clock::now();
        continue;
      }
      next += kFramePeriod;
      if (wake_.wait_until(lock, next, [this] { return stop_; })) break;
      --queued_;
      lock.unlock();
      semaphore_->Release(1, nullptr);
      if (++played % 1875 == 0)  // about every 10 s
        REXAPU_INFO("null audio: {} frames consumed (silent output, no device)", played);
      lock.lock();
    }
  }

  rex::thread::Semaphore* semaphore_;
  float scratch_[kFrameSamples * 2] = {};
  std::mutex mutex_;
  std::condition_variable wake_;
  uint32_t queued_ = 0;
  bool stop_ = false;
  std::thread clock_;
};

}  // namespace

bool NullAudioSelected() {
  const char* value = std::getenv("SR_AUDIO_NULL");
  return value && value[0] == '1' && value[1] == '\0';
}

std::unique_ptr<rex::audio::AudioSystem> NullAudioSystem::Create(
    rex::runtime::FunctionDispatcher* function_dispatcher) {
  return std::make_unique<NullAudioSystem>(function_dispatcher);
}

NullAudioSystem::NullAudioSystem(rex::runtime::FunctionDispatcher* function_dispatcher)
    : AudioSystem(function_dispatcher) {}

X_STATUS NullAudioSystem::CreateDriver(size_t, rex::thread::Semaphore* semaphore,
                                       rex::audio::AudioDriver** out_driver) {
  REXAPU_INFO("null audio: silent output selected (SR_AUDIO_NULL=1), no audio device is opened");
  *out_driver = new NullDriver(memory_, semaphore);
  return X_STATUS_SUCCESS;
}

void NullAudioSystem::DestroyDriver(rex::audio::AudioDriver* driver) {
  delete driver;
}

}  // namespace superman_returns::audio_out
