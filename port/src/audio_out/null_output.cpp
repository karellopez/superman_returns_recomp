#include "audio_out/null_output.h"
#include "audio_out/paced_output.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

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

// Test only (SR_AUDIO_NULL=1 plus SR_AUDIO_SIM_BLOCK=<samples>): a silent stand-in for a real playback device
// that takes <samples> sample frames every <samples>/48000 s, fed the way the Linux output feeds a real device:
// - SR_AUDIO_PACED=0: as the SDK's SDL output (rex::audio::sdl::SDLAudioDriver): whole queued 256-sample frames,
//   the client semaphore released for every frame the device takes, so the game makes its frames in bursts of
//   one device block;
// - otherwise as the paced output (paced_output.h): the frames are asked for on the 5.33 ms frame clock.
// A device take that finds too few frames plays silence for them (an underrun: a 5.33 ms hole per frame).
// Underruns, the queue at each take and the game's delivery times are logged every 10 s.
// SR_AUDIO_SIM_WAV=<path> writes what the device would have played (stereo float WAV, never played).
class SimDriver final : public rex::audio::AudioDriver {
 public:
  SimDriver(rex::memory::Memory* memory, rex::thread::Semaphore* semaphore, uint32_t block, const char* wav)
      : AudioDriver(memory), semaphore_(semaphore), block_(block), queue_(2) {
    if (wav && *wav) wav_ = std::fopen(wav, "wb");
    if (wav_) WriteHeader();
    if (PacedAudioSelected())
      pacer_ = std::make_unique<FramePacer>(semaphore_, &queue_, InitialQueuedFrames(),
                                            (block_ + kFrameSamples - 1) / kFrameSamples);
    REXAPU_INFO("audio sim: {} (SR_AUDIO_PACED{})", pacer_ ? "paced output, frames on the 5.33 ms clock"
                                                           : "the SDK's SDL output, frames released per device take",
                pacer_ ? "" : "=0");
    device_ = std::thread([this] { DeviceMain(); });
  }

  ~SimDriver() override {
    stop_ = true;
    if (device_.joinable()) device_.join();
    pacer_.reset();
    if (wav_) {
      WriteHeader();
      std::fclose(wav_);
    }
  }

  void SubmitFrame(uint32_t frame_ptr) override {
    const auto input = memory_->TranslateVirtual<const float*>(frame_ptr);
    rex::audio::conversion::sequential_6_BE_to_interleaved_2_LE(
        scratch_.data(), input, kFrameSamples, rex::audio::GetStereoFold(), rex::audio::GetOutputGain());
    const auto now = std::chrono::steady_clock::now();
    {
      std::lock_guard lock(mutex_);
      if (released_ > 0) {
        // How long the game took to deliver a frame after the device let it make one (SDK mode).
        const auto waited = now - release_times_[(release_head_ - released_) % release_times_.size()];
        --released_;
        window_.delivery_max = std::max(window_.delivery_max, waited);
      }
      ++window_.submitted;
    }
    queue_.Push(scratch_.data());
    if (pacer_) pacer_->OnSubmit();
  }

 private:
  struct Window {
    uint64_t takes = 0, frames = 0, holes = 0, hole_takes = 0, submitted = 0;
    uint32_t min_queue = UINT32_MAX;
    std::array<uint64_t, 10> queue_hist{};  // whole frames queued when the device takes, 0..8, 9 = more
    std::chrono::steady_clock::duration delivery_max{}, late_max{};
  };

  void DeviceMain() {
    using Clock = std::chrono::steady_clock;
    const auto period = std::chrono::nanoseconds(1'000'000'000ull * block_ / kRate);
    const uint32_t frames_per_take = (block_ + kFrameSamples - 1) / kFrameSamples;
    std::vector<float> frames(size_t(frames_per_take) * kFrameSamples * 2);
    std::vector<float> carry;  // samples of taken frames beyond the block, played first next time
    std::vector<float> out(size_t(block_) * 2);
    // The device starts with the first frame (silence before it is not an underrun of the game).
    while (!stop_ && queue_.Size() == 0) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    auto next = Clock::now();
    auto log_at = next + std::chrono::seconds(10);
    uint64_t total_holes = 0, total_takes = 0, total_hole_takes = 0;
    while (!stop_) {
      std::this_thread::sleep_until(next);
      const auto now = Clock::now();
      window_.late_max = std::max(window_.late_max, now - next);
      next += period;
      if (now - next > std::chrono::milliseconds(200)) next = now;  // the test machine itself stalled
      size_t filled = std::min(carry.size(), out.size());
      std::copy_n(carry.begin(), filled, out.begin());
      carry.erase(carry.begin(), carry.begin() + filled);
      const uint32_t need = uint32_t((out.size() - filled + kFrameSamples * 2 - 1) / (kFrameSamples * 2));
      const uint32_t queued = queue_.Size();
      const uint32_t taken = need ? queue_.Pop(frames.data(), need) : 0;
      if (pacer_ && need) pacer_->NoteDeviceTake(need);
      const size_t n = out.size() - filled;
      std::copy_n(frames.begin(), n, out.begin() + filled);
      carry.insert(carry.end(), frames.begin() + n, frames.begin() + size_t(need) * kFrameSamples * 2);
      {
        std::lock_guard lock(mutex_);
        window_.min_queue = std::min(window_.min_queue, queued);
        ++window_.queue_hist[std::min<uint32_t>(queued, 9)];
        if (!pacer_)
          for (uint32_t i = 0; i < taken; ++i) {
            release_times_[release_head_++ % release_times_.size()] = now;
            ++released_;
          }
        ++window_.takes;
        window_.frames += taken;
        window_.holes += need - taken;
        window_.hole_takes += taken < need;
      }
      if (!pacer_ && taken) semaphore_->Release(int(taken), nullptr);
      if (wav_) {
        std::fwrite(out.data(), sizeof(float), out.size(), wav_);
        bytes_ += uint32_t(out.size() * sizeof(float));
        if (++writes_ % 64 == 0) {
          WriteHeader();
          std::fseek(wav_, 0, SEEK_END);
          std::fflush(wav_);
        }
      }
      if (now >= log_at) {
        log_at += std::chrono::seconds(10);
        Window w;
        {
          std::lock_guard lock(mutex_);
          w = window_;
          window_ = {};
        }
        total_holes += w.holes;
        total_takes += w.takes;
        total_hole_takes += w.hole_takes;
        auto ms = [](auto d) { return std::chrono::duration<double, std::milli>(d).count(); };
        REXAPU_INFO(
            "audio sim: block {} {} | last 10 s: takes {} frames {} submitted {} underrun frames {} in {} takes; "
            "queue min {} hist[0..8,9+] {} {} {} {} {} {} {} {} {} {}; delivery max {:.1f} ms; device late max "
            "{:.1f} ms | total underrun frames {} in {} of {} takes",
            block_, pacer_ ? "paced" : "sdk", w.takes, w.frames, w.submitted, w.holes, w.hole_takes,
            w.min_queue == UINT32_MAX ? 0 : w.min_queue, w.queue_hist[0], w.queue_hist[1], w.queue_hist[2],
            w.queue_hist[3], w.queue_hist[4], w.queue_hist[5], w.queue_hist[6], w.queue_hist[7], w.queue_hist[8],
            w.queue_hist[9], ms(w.delivery_max), ms(w.late_max), total_holes, total_hole_takes, total_takes);
      }
    }
  }

  void WriteHeader() {
    const uint16_t format = 3, channels = 2, bits = 32, align = 8;
    const uint32_t fmt_size = 16, rate = kRate, byte_rate = kRate * align, riff = 36 + bytes_;
    std::fseek(wav_, 0, SEEK_SET);
    std::fwrite("RIFF", 1, 4, wav_);
    std::fwrite(&riff, 4, 1, wav_);
    std::fwrite("WAVEfmt ", 1, 8, wav_);
    std::fwrite(&fmt_size, 4, 1, wav_);
    std::fwrite(&format, 2, 1, wav_);
    std::fwrite(&channels, 2, 1, wav_);
    std::fwrite(&rate, 4, 1, wav_);
    std::fwrite(&byte_rate, 4, 1, wav_);
    std::fwrite(&align, 2, 1, wav_);
    std::fwrite(&bits, 2, 1, wav_);
    std::fwrite("data", 1, 4, wav_);
    std::fwrite(&bytes_, 4, 1, wav_);
  }

  rex::thread::Semaphore* semaphore_;
  const uint32_t block_;
  std::array<float, kFrameSamples * 2> scratch_{};
  FrameQueue queue_;
  std::unique_ptr<FramePacer> pacer_;
  std::FILE* wav_ = nullptr;
  uint32_t bytes_ = 0, writes_ = 0;
  std::mutex mutex_;
  std::array<std::chrono::steady_clock::time_point, 128> release_times_{};
  uint64_t release_head_ = 0;
  uint32_t released_ = 0;
  Window window_;
  std::atomic<bool> stop_{false};
  std::thread device_;
};

uint32_t SimBlock() {
  const char* value = std::getenv("SR_AUDIO_SIM_BLOCK");
  const long block = value ? std::strtol(value, nullptr, 10) : 0;
  return block >= 64 && block <= 8192 ? uint32_t(block) : 0;
}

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
  if (const uint32_t block = SimBlock()) {
    REXAPU_INFO("null audio: device simulation, {} samples per take (SR_AUDIO_SIM_BLOCK)", block);
    *out_driver = new SimDriver(memory_, semaphore, block, std::getenv("SR_AUDIO_SIM_WAV"));
    return X_STATUS_SUCCESS;
  }
  *out_driver = new NullDriver(memory_, semaphore);
  return X_STATUS_SUCCESS;
}

void NullAudioSystem::DestroyDriver(rex::audio::AudioDriver* driver) {
  delete driver;
}

}  // namespace superman_returns::audio_out
