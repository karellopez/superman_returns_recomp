// Linux: the runtime's audio worker waits for its clients without spinning.
//
// The runtime's audio worker (the thread named "Audio Worker") waits for any of its client semaphores with
// rex::thread::WaitAny (alertable, 500 ms time-out) and then runs the game's audio callback for the client that was
// signalled. On Linux the runtime implements a wait on several objects by checking the objects again and again;
// measured on the Steam Deck (perf, every gameplay route), this thread does not sleep between those checks: it
// keeps about 80 % of one CPU core busy for the whole game (pthread_mutex_trylock, clock_gettime and signaled()
// inside rex::thread::PosixConditionBase::WaitMultiple), on a CPU with 4 cores that the game's render thread, the
// replay worker and the Vulkan recorder need. On Windows the same call is one WaitForMultipleObjects.
//
// This definition in the executable replaces the runtime's rex::thread::WaitMultiple for the whole process: the
// runtime calls it through its GOT and the executable exports the symbol (CMakeLists.txt). Only calls from the
// audio worker change: the objects are checked by the runtime's own code (a zero-time wait, so which object is
// taken and how its state changes stay the runtime's), and between two checks the thread sleeps 0.5 ms instead of
// spinning. A signalled client is therefore served at most about 0.5 ms later; the game's audio frames are 5.33 ms
// long and the output keeps several frames queued. Every other thread and every other kind of call goes to the
// runtime's version unchanged. The audio worker's check does not run user callbacks (APCs) queued to it; nothing
// queues any to this runtime thread. SR_AUDIO_WORKER_WAIT_SLEEP=0 = the runtime's own wait for every thread (as
// before).
#include <rex/thread.h>

#include <dlfcn.h>
#include <pthread.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <utility>

namespace {

using WaitMultipleFn = std::pair<rex::thread::WaitResult, size_t> (*)(rex::thread::WaitHandle**, size_t, bool,
                                                                      bool, std::chrono::milliseconds);
constexpr char kWaitMultipleSymbol[] =
    "_ZN3rex6thread12WaitMultipleEPPNS0_10WaitHandleEmbbNSt6chrono8durationIlSt5ratioILl1ELl1000EEEE";
constexpr auto kPollSleep = std::chrono::microseconds(500);

bool SleepWanted() {
  const char* value = std::getenv("SR_AUDIO_WORKER_WAIT_SLEEP");
  return !(value && value[0] == '0');
}

std::atomic<WaitMultipleFn> runtime_wait_multiple{nullptr};
std::atomic<bool> sleep_wanted{false};
struct Setup {
  Setup() {
    runtime_wait_multiple.store(reinterpret_cast<WaitMultipleFn>(dlsym(RTLD_NEXT, kWaitMultipleSymbol)));
    sleep_wanted.store(SleepWanted());
  }
} setup;

WaitMultipleFn Runtime() {
  WaitMultipleFn fn = runtime_wait_multiple.load(std::memory_order_relaxed);
  if (!fn) {
    fn = reinterpret_cast<WaitMultipleFn>(dlsym(RTLD_NEXT, kWaitMultipleSymbol));
    runtime_wait_multiple.store(fn, std::memory_order_relaxed);
  }
  return fn;
}

// The runtime names the thread "Audio Worker" (the kernel keeps the first 15 characters, e.g. "Audio Worker (F").
bool OnAudioWorker() {
  thread_local int known = -1;
  if (known < 0) {
    char name[16] = {};
    known = pthread_getname_np(pthread_self(), name, sizeof(name)) == 0 &&
            std::strncmp(name, "Audio Worker", 12) == 0;
  }
  return known == 1;
}

}  // namespace

namespace rex::thread {

std::pair<WaitResult, size_t> WaitMultiple(WaitHandle* wait_handles[], size_t wait_handle_count, bool wait_all,
                                           bool is_alertable, std::chrono::milliseconds timeout) {
  WaitMultipleFn runtime = Runtime();
  if (!runtime) return {WaitResult::kFailed, 0};
  if (!sleep_wanted.load(std::memory_order_relaxed) || wait_all || wait_handle_count < 2 ||
      timeout == std::chrono::milliseconds::zero() || !OnAudioWorker())
    return runtime(wait_handles, wait_handle_count, wait_all, is_alertable, timeout);
  const bool forever = timeout == std::chrono::milliseconds::max();
  const auto deadline = forever ? std::chrono::steady_clock::time_point::max()
                                : std::chrono::steady_clock::now() + timeout;
  for (;;) {
    auto result = runtime(wait_handles, wait_handle_count, false, false, std::chrono::milliseconds::zero());
    if (result.first != WaitResult::kTimeout) return result;
    const auto now = std::chrono::steady_clock::now();
    if (!forever && now >= deadline) return {WaitResult::kTimeout, 0};
    std::this_thread::sleep_for(forever ? std::chrono::steady_clock::duration(kPollSleep)
                                        : std::min<std::chrono::steady_clock::duration>(deadline - now, kPollSleep));
  }
}

}  // namespace rex::thread
