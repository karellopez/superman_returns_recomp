// Motion smoothing: every picture above 30 drawn between the last two world steps (the game's own state buffer).
//
// The simulation step 821494C0 (FGGameSim, 30 Hz) opens a stream of the render state buffer with its time
// (82787650, the SIM scheduler's +80), writes every render packet of the step into it and publishes it (82787730).
// The render step 821491A0 (FGGameRender, variable step) passes its own clock (the render scheduler's +80) to
// 82787520, which locks the newest published stream at or before that time (+60) and the oldest after it (+56) and
// stores the fraction (time - older) / (newer - older) at +44. The 22 packet readers (all through 827877A8) read the
// older stream; 13 of them blend the newer one in by that fraction: the camera (8277A168 -> 8277A048), the rigid
// objects (six readers -> 822E9160: rotation quaternion and position; 822FC400 -> 822F1390 the same and more), the
// skinned characters (823077C0 and 8230EB00 -> 822E9420: the root and every bone), and three more (822E54E8,
// 822E7860, the radar 822E66A0).
// When no newer stream exists the clock is set back to the newest step (+48 -> the render scheduler's +80) and
// nothing is blended.
//
// SR_MOTION_SMOOTHING=1 replaces the time the render step passes to 82787520 with a clock that trails the newest
// published step by one step, advanced by the wall clock (motion_smoothing_policy.h), so that every picture lands
// between two steps at an even spacing. Only the render step's own state-buffer query changes: the simulation, its
// streams, the game's clocks and the sound's state buffer (+4) are untouched; the blended values exist only in the
// render step's packet copies, never in the simulation's objects. Default (unset or 0): the game's own clock.
//
// SR_MOTION_TRACE=<file> writes one line per picture and per world step (diagnostics, both modes):
//   S <wall ns> <step time ns>                              a world step published (simulation thread)
//   P <picture> <wall ns> <game clock> <used> <found> <fraction> <older> <newer> <newest> <second> <sim updates>
//     <latency ns> <hook cost ns>                           a render step's state-buffer query
//   C <picture> <x> <y> <z>                                 the camera position the render step consumed
//   K <picture> <object> <x> <y> <z> <render time>          a cloth object (the cape) after its render-side update
//   V <picture> <object> <m12> <m13> <m14> <m3> <m7> <m11>  a vehicle renderable's matrix at +128
//   B <picture> <object> <reader> <bones> <x> <y> <z> <q1 x y z w> <qm x y z w>   a skinned character after its packet
//     read (823077C0 / 8230EB00 -> blend 822E9420): the root position (+1840) and two bone rotations (+1856 + 16 i)
#include "motion_smoothing.h"
#include "motion_smoothing_policy.h"

#include <array>
#include <atomic>
#include <bit>
#include <chrono>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc.h>

REX_EXTERN(__imp__sub_82787520);
REX_EXTERN(__imp__sub_82787730);
REX_EXTERN(__imp__sub_823077C0);
REX_EXTERN(__imp__sub_8230EB00);

namespace superman_returns::motion {
namespace {
// *(*(*(829A93C8))) = the render state buffer (the simulation publishes into it, 821491A0 reads it); +4 = the
// sound's state buffer (8234AFE0), left alone.
constexpr uint32_t kStateBufferRoot = 0x829A93C8;
constexpr uint32_t kSimSchedulerGlobal = 0x8296D8E0;

bool Valid(uint32_t address, uint32_t size) {
  return address >= 0x10000 && uint64_t(address) + size <= 0x100000000ull;
}
uint32_t Be32(const uint8_t* base, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, base + address, 4);
  return __builtin_bswap32(v);
}
int64_t Be64(const uint8_t* base, uint32_t address) {
  uint64_t v;
  std::memcpy(&v, base + address, 8);
  return int64_t(__builtin_bswap64(v));
}
float BeFloat(const uint8_t* base, uint32_t address) { return std::bit_cast<float>(Be32(base, address)); }

uint32_t RenderStateBuffer(const uint8_t* base) {
  uint32_t p = Be32(base, kStateBufferRoot);
  if (!Valid(p, 4)) return 0;
  p = Be32(base, p);
  if (!Valid(p, 4)) return 0;
  p = Be32(base, p);
  return Valid(p, 100) ? p : 0;
}

bool SmoothingOn() {
  static const bool on = [] {
    const char* v = std::getenv("SR_MOTION_SMOOTHING");
    const bool enabled = v && v[0] == '1' && v[1] == 0;
    if (enabled) REXLOG_INFO("motion smoothing: on (pictures one world step behind the newest step, wall-clock paced)");
    return enabled;
  }();
  return on;
}

std::mutex g_trace_mutex;
FILE* Trace() {
  static FILE* file = [] {
    const char* v = std::getenv("SR_MOTION_TRACE");
    if (!v || !*v) return static_cast<FILE*>(nullptr);
    FILE* f = std::fopen(v, "w");
    if (f) std::setvbuf(f, nullptr, _IOFBF, 1 << 20);
    REXLOG_INFO("motion smoothing trace: {} ({})", v, f ? "open" : "failed");
    return f;
  }();
  return file;
}

int64_t Now() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The world steps published lately: their time and the wall clock at publication (simulation thread writes,
// render thread reads; an entry is rewritten only 32 steps later).
struct Published {
  std::atomic<int64_t> time{0}, wall{0};
};
std::array<Published, 32> g_published;
std::atomic<uint32_t> g_published_count{0};
constexpr uint32_t kLatencyWindow = 30;  // about one second of steps

ClockState g_clock;                  // render thread only
std::atomic<uint64_t> g_picture{0};  // render steps seen (the trace's picture number)
}  // namespace

void NoteCamera(uint8_t* base, uint32_t consumer) {
  FILE* f = Trace();
  if (!f || !Valid(consumer, 96 + 80)) return;
  const uint32_t packet = consumer + 96;
  std::lock_guard lock(g_trace_mutex);
  std::fprintf(f, "C %llu %.4f %.4f %.4f\n", (unsigned long long)g_picture.load(std::memory_order_relaxed),
               BeFloat(base, packet + 64), BeFloat(base, packet + 68), BeFloat(base, packet + 72));
}

void NoteCloth(uint8_t* base, uint32_t object, double render_time) {
  FILE* f = Trace();
  if (!f || !Valid(object, 28176 + 12)) return;
  std::lock_guard lock(g_trace_mutex);
  std::fprintf(f, "K %llu %08X %.4f %.4f %.4f %.6f\n", (unsigned long long)g_picture.load(std::memory_order_relaxed),
               object, BeFloat(base, object + 28176), BeFloat(base, object + 28180), BeFloat(base, object + 28184),
               render_time);
}
void NoteVehicle(uint8_t* base, uint32_t object) {
  FILE* f = Trace();
  if (!f || !Valid(object, 192)) return;
  std::lock_guard lock(g_trace_mutex);
  std::fprintf(f, "V %llu %08X %.4f %.4f %.4f %.4f %.4f %.4f\n",
               (unsigned long long)g_picture.load(std::memory_order_relaxed), object,
               BeFloat(base, object + 128 + 48), BeFloat(base, object + 128 + 52), BeFloat(base, object + 128 + 56),
               BeFloat(base, object + 128 + 12), BeFloat(base, object + 128 + 28), BeFloat(base, object + 128 + 44));
}
}  // namespace superman_returns::motion

using namespace superman_returns::motion;

// The simulation publishes a step of the render state buffer.
REX_HOOK_RAW(sub_82787730) {
  const uint32_t buffer = ctx.r3.u32;
  const bool active = SmoothingOn() || Trace();
  const bool render = active && buffer && buffer == RenderStateBuffer(base);
  const int64_t time = render ? Be64(base, buffer + 64) : 0;
  __imp__sub_82787730(ctx, base);
  if (!render) return;
  const int64_t wall = Now();
  const uint32_t n = g_published_count.load(std::memory_order_relaxed);
  auto& entry = g_published[n % g_published.size()];
  entry.time.store(time, std::memory_order_relaxed);
  entry.wall.store(wall, std::memory_order_relaxed);
  g_published_count.store(n + 1, std::memory_order_release);
  if (FILE* f = Trace()) {
    std::lock_guard lock(g_trace_mutex);
    std::fprintf(f, "S %lld %lld\n", (long long)wall, (long long)time);
  }
}

// The render step's (and the sound's) state-buffer query: r3 = state buffer, r4 = time (ns). Returns r3 = 1 when a
// step was found.
REX_HOOK_RAW(sub_82787520) {
  const uint32_t buffer = ctx.r3.u32;
  const bool smoothing = SmoothingOn();
  FILE* trace = Trace();
  if ((!smoothing && !trace) || !buffer || buffer != RenderStateBuffer(base)) {
    __imp__sub_82787520(ctx, base);
    return;
  }
  const int64_t start = Now();
  const int64_t original = int64_t(ctx.r4.u64);
  // The two newest published streams (state 2).
  int64_t newest = LLONG_MIN, second = LLONG_MIN;
  const uint32_t count = Be32(base, buffer + 84), array = Be32(base, buffer + 96);
  if (count <= 16 && Valid(array, count * 4)) {
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t stream = Be32(base, array + 4 * i);
      if (!Valid(stream, 16) || Be32(base, stream + 12) != 2) continue;
      const int64_t t = Be64(base, stream);
      if (t > newest) {
        second = newest;
        newest = t;
      } else if (t > second) {
        second = t;
      }
    }
  }
  int64_t used = original;
  if (smoothing && newest != LLONG_MIN) {
    // The recent steps: the publication latency (wall clock minus step time) of each, and the step length from the
    // two newest publications (the stream scan can miss a step that the simulation is rewriting at this moment).
    const uint32_t n = g_published_count.load(std::memory_order_acquire);
    std::array<int64_t, kLatencyWindow> latencies{};
    uint32_t count_latencies = 0;
    bool found = false;
    int64_t step = 0, previous_time = 0;
    for (uint32_t k = 1; k <= std::min<uint32_t>(n, kLatencyWindow); ++k) {
      const auto& entry = g_published[(n - k) % g_published.size()];
      const int64_t t = entry.time.load(std::memory_order_relaxed), w = entry.wall.load(std::memory_order_relaxed);
      latencies[count_latencies++] = w - t;
      found = found || t == newest;
      if (k == 2) step = previous_time - t;
      previous_time = t;
    }
    if (found) {
      used = SmoothRenderTime(g_clock, start, newest, step, LatencyTarget(latencies.data(), count_latencies));
      ctx.r4.u64 = uint64_t(used);
    }
  }
  const int64_t cost = Now() - start;
  __imp__sub_82787520(ctx, base);
  const uint64_t picture = g_picture.fetch_add(1, std::memory_order_relaxed) + 1;
  if (!trace) return;
  const uint32_t found = ctx.r3.u32 & 0xFF;
  const auto stream_time = [&](uint32_t offset) -> long long {
    const int32_t index = int32_t(Be32(base, buffer + offset));
    if (index < 0 || uint32_t(index) >= count) return -1;
    const uint32_t stream = Be32(base, array + 4 * uint32_t(index));
    return Valid(stream, 8) ? (long long)Be64(base, stream) : -1;
  };
  const uint32_t sim = Be32(base, kSimSchedulerGlobal);
  const uint32_t sim_updates = Valid(sim, 132) ? Be32(base, sim + 128) : 0;
  std::lock_guard lock(g_trace_mutex);
  std::fprintf(trace, "P %llu %lld %lld %lld %u %.5f %lld %lld %lld %lld %u %lld %lld\n",
               (unsigned long long)picture, (long long)start, (long long)original, (long long)used, found,
               BeFloat(base, buffer + 44), stream_time(60), stream_time(56),
               newest == LLONG_MIN ? -1LL : (long long)newest, second == LLONG_MIN ? -1LL : (long long)second,
               sim_updates, (long long)g_clock.latency, (long long)cost);
  if (picture % 128 == 0) std::fflush(trace);
}

// The two skinned-character packet readers (their blend 822E9420 = the root 822E9160 plus every bone's rotation and
// position): diagnostics only, the object after the read.
namespace {
void NoteCharacter(uint8_t* base, uint32_t object, uint32_t reader) {
  FILE* f = Trace();
  if (!f || !Valid(object, 5568)) return;
  uint32_t bones = 0;
  {
    uint16_t raw;
    std::memcpy(&raw, base + object + 5564, 2);
    bones = __builtin_bswap16(raw);
  }
  if (bones > 103) return;
  const uint32_t mid = bones > 2 ? bones / 2 : 0;
  const auto q = [&](uint32_t i, int c) { return BeFloat(base, object + 1856 + 16 * i + 4 * c); };
  std::lock_guard lock(g_trace_mutex);
  std::fprintf(f, "B %llu %08X %08X %u %.4f %.4f %.4f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n",
               (unsigned long long)g_picture.load(std::memory_order_relaxed), object, reader, bones,
               BeFloat(base, object + 1840), BeFloat(base, object + 1844), BeFloat(base, object + 1848),
               q(1, 0), q(1, 1), q(1, 2), q(1, 3), q(mid, 0), q(mid, 1), q(mid, 2), q(mid, 3));
}
}  // namespace

REX_HOOK_RAW(sub_823077C0) {
  const uint32_t object = ctx.r3.u32;
  __imp__sub_823077C0(ctx, base);
  NoteCharacter(base, object, 0x823077C0);
}
REX_HOOK_RAW(sub_8230EB00) {
  const uint32_t object = ctx.r3.u32;
  __imp__sub_8230EB00(ctx, base);
  NoteCharacter(base, object, 0x8230EB00);
}
