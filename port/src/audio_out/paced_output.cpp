#include "audio_out/paced_output.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>

#include <rex/audio/audio_driver.h>
#include <rex/audio/conversion.h>
#include <rex/audio/downmix.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/thread.h>

#ifndef _WIN32
#include <SDL3/SDL.h>
#endif

namespace superman_returns::audio_out {

void FrameQueue::Push(const float* interleaved) {
  const size_t n = size_t(kPacedFrameSamples) * channels_;
  std::lock_guard lock(mutex_);
  std::vector<float> frame;
  if (!spare_.empty()) {
    frame = std::move(spare_.back());
    spare_.pop_back();
  }
  frame.assign(interleaved, interleaved + n);
  frames_.push_back(std::move(frame));
}

uint32_t FrameQueue::Pop(float* out, uint32_t frames) {
  const size_t n = size_t(kPacedFrameSamples) * channels_;
  std::lock_guard lock(mutex_);
  uint32_t taken = 0;
  for (; taken < frames && !frames_.empty(); ++taken) {
    std::memcpy(out + taken * n, frames_.front().data(), n * sizeof(float));
    spare_.push_back(std::move(frames_.front()));
    frames_.pop_front();
  }
  if (taken < frames) std::memset(out + taken * n, 0, (frames - taken) * n * sizeof(float));
  return taken;
}

uint32_t FrameQueue::Size() {
  std::lock_guard lock(mutex_);
  return uint32_t(frames_.size());
}

FramePacer::FramePacer(rex::thread::Semaphore* semaphore, FrameQueue* queue, uint32_t in_flight,
                       uint32_t device_block)
    : semaphore_(semaphore), queue_(queue), in_flight_(int32_t(in_flight)),
      device_block_(std::max<uint32_t>(device_block, 1)) {
  thread_ = std::thread([this] { Main(); });
}

FramePacer::~FramePacer() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
}

void FramePacer::OnSubmit() {
  if (in_flight_.fetch_sub(1) <= 0) in_flight_ = 0;
}

void FramePacer::NoteDeviceTake(uint32_t frames) {
  if (frames) device_block_ = frames;
}

void FramePacer::Main() {
  using Clock = std::chrono::steady_clock;
  const auto period = std::chrono::nanoseconds(1'000'000'000ull * kPacedFrameSamples / kPacedRate);
  auto next = Clock::now();
  while (!stop_) {
    std::this_thread::sleep_until(next);
    next += period;
    const auto now = Clock::now();
    if (now - next > std::chrono::milliseconds(100)) next = now;  // the machine stalled: restart the grid
    // Keep the device's block plus 4 frames (21 ms) queued or being made. One frame per tick; a second one while
    // the queue holds less than one device block (the device clock runs a little faster than this one).
    const int32_t block = int32_t(device_block_.load());
    const int32_t queued = int32_t(queue_->Size());
    const int32_t limit = block + 4;
    int32_t level = queued + std::max(in_flight_.load(), 0);
    int32_t releases = 0;
    if (level < limit) {
      ++releases;
      ++level;
      if (queued < block && level < limit) ++releases;
    }
    for (int32_t i = 0; i < releases; ++i) {
      // The semaphore holds at most the audio system's queue length; a full one means the game is behind.
      if (!semaphore_->Release(1, nullptr)) break;
      ++in_flight_;
    }
  }
}

bool PacedAudioSelected() {
  const char* value = std::getenv("SR_AUDIO_PACED");
  return !(value && value[0] == '0');
}

uint32_t InitialQueuedFrames() {
  int32_t frames = 8;
  try {
    frames = rex::cvar::Query<int32_t>("audio_maxqframes");
  } catch (...) {
  }
  return uint32_t(std::clamp(frames, 4, 64));  // as the SDK's audio system
}

#ifndef _WIN32
namespace {

class PacedSdlDriver final : public rex::audio::AudioDriver {
 public:
  PacedSdlDriver(rex::memory::Memory* memory, rex::thread::Semaphore* semaphore)
      : AudioDriver(memory), semaphore_(semaphore) {}
  ~PacedSdlDriver() override { Shutdown(); }

  bool Initialize() {
    SDL_SetHint(SDL_HINT_AUDIO_CATEGORY, "playback");
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
      REXAPU_ERROR("paced audio: SDL_InitSubSystem(SDL_INIT_AUDIO) failed: {}", SDL_GetError());
      return false;
    }
    sdl_initialized_ = true;
    // As the SDK's SDL output: 5.1 to a device with more than two channels, the stereo fold otherwise.
    SDL_AudioSpec spec{SDL_AUDIO_F32LE, 6, int(kPacedRate)};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Callback, this);
    if (!stream_) {
      REXAPU_ERROR("paced audio: SDL_OpenAudioDeviceStream() failed: {}", SDL_GetError());
      return false;
    }
    SDL_AudioSpec device{};
    int device_samples = 0;
    SDL_AudioDeviceID id = SDL_GetAudioStreamDevice(stream_);
    if (!id || !SDL_GetAudioDeviceFormat(id, &device, &device_samples)) device = spec;
    if (device.channels <= 2) {
      SDL_DestroyAudioStream(stream_);
      spec.channels = 2;
      stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, Callback, this);
      if (!stream_) {
        REXAPU_ERROR("paced audio: SDL_OpenAudioDeviceStream() stereo failed: {}", SDL_GetError());
        return false;
      }
      id = SDL_GetAudioStreamDevice(stream_);
    }
    channels_ = uint32_t(spec.channels);
    scratch_.resize(size_t(kPacedFrameSamples) * channels_);
    queue_ = std::make_unique<FrameQueue>(channels_);
    const uint32_t block = device_samples > 0 ? uint32_t((device_samples + 255) / 256) : 4;
    pacer_ = std::make_unique<FramePacer>(semaphore_, queue_.get(), InitialQueuedFrames(), block);
    const char* name = id ? SDL_GetAudioDeviceName(id) : nullptr;
    REXAPU_INFO("paced audio: endpoint '{}': {} ch, {} Hz, {} samples per device block; submitting {} ch, game "
                "frames on a 5.33 ms clock (SR_AUDIO_PACED=0: the SDK's SDL output)",
                name ? name : "?", device.channels, device.freq, device_samples, channels_);
    ready_ = true;
    if (!id || !SDL_ResumeAudioDevice(id)) {
      REXAPU_ERROR("paced audio: SDL_ResumeAudioDevice() failed: {}", SDL_GetError());
      return false;
    }
    return true;
  }

  void Shutdown() {
    if (stream_) SDL_DestroyAudioStream(stream_);  // no callback runs after this returns
    stream_ = nullptr;
    pacer_.reset();
    if (sdl_initialized_) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    sdl_initialized_ = false;
  }

  void SubmitFrame(uint32_t frame_ptr) override {
    if (!ready_) return;
    const auto input = memory_->TranslateVirtual<const float*>(frame_ptr);
    if (rex::cvar::Query<bool>("audio_mute")) {
      std::fill(scratch_.begin(), scratch_.end(), 0.0f);
    } else if (channels_ == 6) {
      rex::audio::conversion::sequential_6_BE_to_interleaved_6_LE(
          scratch_.data(), input, kPacedFrameSamples, rex::audio::GetSurroundMix(), rex::audio::GetOutputGain());
    } else {
      rex::audio::conversion::sequential_6_BE_to_interleaved_2_LE(
          scratch_.data(), input, kPacedFrameSamples, rex::audio::GetStereoFold(), rex::audio::GetOutputGain());
    }
    queue_->Push(scratch_.data());
    pacer_->OnSubmit();
    started_ = true;
  }

 private:
  // SDL's audio thread: the device wants at least `additional` more bytes. Whole frames from the queue, silence
  // for the frames it does not have (counted as underruns once the game has started to play).
  static void Callback(void* user, SDL_AudioStream* stream, int additional, int) {
    auto* self = static_cast<PacedSdlDriver*>(user);
    if (!self || !self->ready_ || additional <= 0) return;
    const uint32_t frame_bytes = kPacedFrameSamples * self->channels_ * sizeof(float);
    const uint32_t frames = (uint32_t(additional) + frame_bytes - 1) / frame_bytes;
    self->device_.resize(size_t(frames) * kPacedFrameSamples * self->channels_);
    const uint32_t taken = self->queue_->Pop(self->device_.data(), frames);
    self->pacer_->NoteDeviceTake(frames);
    SDL_PutAudioStreamData(stream, self->device_.data(), int(frames * frame_bytes));
    ++self->takes_;
    self->played_ += taken;
    if (taken < frames && self->started_) {
      self->underrun_frames_ += frames - taken;
      ++self->underrun_takes_;
    }
    if (self->takes_ % 470 == 0)  // about every 10 s with 1024-sample blocks
      REXAPU_INFO("paced audio: {} frames played, {} device takes, {} underrun frames in {} takes, {} queued",
                  self->played_, self->takes_, self->underrun_frames_, self->underrun_takes_,
                  self->queue_->Size());
  }

  rex::thread::Semaphore* semaphore_;
  SDL_AudioStream* stream_ = nullptr;
  bool sdl_initialized_ = false;
  std::atomic<bool> ready_{false}, started_{false};
  uint32_t channels_ = 2;
  std::vector<float> scratch_, device_;
  std::unique_ptr<FrameQueue> queue_;
  std::unique_ptr<FramePacer> pacer_;
  uint64_t takes_ = 0, played_ = 0, underrun_frames_ = 0, underrun_takes_ = 0;
};

}  // namespace

std::unique_ptr<rex::audio::AudioSystem> PacedSdlAudioSystem::Create(
    rex::runtime::FunctionDispatcher* function_dispatcher) {
  return std::make_unique<PacedSdlAudioSystem>(function_dispatcher);
}

PacedSdlAudioSystem::PacedSdlAudioSystem(rex::runtime::FunctionDispatcher* function_dispatcher)
    : AudioSystem(function_dispatcher) {}

X_STATUS PacedSdlAudioSystem::CreateDriver(size_t, rex::thread::Semaphore* semaphore,
                                           rex::audio::AudioDriver** out_driver) {
  auto driver = std::make_unique<PacedSdlDriver>(memory_, semaphore);
  if (!driver->Initialize()) {
    driver->Shutdown();
    return X_STATUS_UNSUCCESSFUL;
  }
  *out_driver = driver.release();
  return X_STATUS_SUCCESS;
}

void PacedSdlAudioSystem::DestroyDriver(rex::audio::AudioDriver* driver) {
  delete driver;
}
#endif

}  // namespace superman_returns::audio_out
