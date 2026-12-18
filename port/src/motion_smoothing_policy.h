#pragma once
// Motion smoothing: the render clock that picks where between two world steps a picture is drawn.
//
// The game already keeps the last world steps in a state buffer (82787xxx): the simulation (FGGameSim, a fixed
// 30 Hz step) writes every render packet of a step into a stream stamped with its own time and publishes it; the
// render step (FGGameRender, variable step) asks for the two streams around its own clock (82787520), and the packet
// readers blend them by the fraction (time - older) / (newer - older) (13 of the 22 readers: the camera, rigid
// objects, skinned characters and a few more; motion_smoothing.cpp). The game's own render clock advances by the
// measured length of each render step and only falls back when it passes the newest step, so it wanders: the world
// time shown advances unevenly from picture to picture, and the picture trails the newest step by an amount that
// depends on how the clock started (about two steps measured on the Deck).
//
// This clock keeps the picture one world step behind the newest published step, advanced by the wall clock:
//   time = now - latency - margin - step
// where latency is a high recent (publish wall time - step time) (LatencyTarget) and margin a few ms more, so the
// newest step is normally already there when a picture wants a time just below it. The result never goes
// backwards, never passes the newest step, and the latency estimate rises at once and falls slowly (a fall moves the
// picture forwards a little faster than the wall clock for a while).
#include <algorithm>
#include <cstdint>

namespace superman_returns::motion {

struct ClockState {
  bool have_latency = false;
  int64_t latency = 0;    // ns, wall clock minus world time at publication (largest recent)
  bool have_last = false;
  int64_t last = 0;       // the last time given to the game (world time, ns)
};

// The fall of the latency estimate per picture (ns): at least this, or 1/32 of the excess.
constexpr int64_t kLatencyFallPerPicture = 300000;
// Planned on top of the latency target (ns): covers most of the rest of the publication spread (measured: the
// 98th-99th percentile is 4-8 ms above the median) for 4 ms more delay.
constexpr int64_t kLatencyMargin = 4000000;
// A world step when only one step is known (ns): the game's 30 Hz period.
constexpr int64_t kDefaultStep = 33333334;

// The latency the clock plans for, from the latencies of the recent steps: the third largest (about the 90th
// percentile of a second of steps), so that one late step (a simulation hitch) does not hold every picture of the
// next second further back; a picture that would pass the newest step is held at it instead.
inline int64_t LatencyTarget(int64_t* latencies, uint32_t count) {
  if (count == 0) return 0;
  const uint32_t rank = std::min<uint32_t>(2, count - 1);
  std::nth_element(latencies, latencies + rank, latencies + count, [](int64_t a, int64_t b) { return a > b; });
  return latencies[rank];
}

// now: wall clock (ns); newest: the newest published step's time; step: newest - the one before (0 = unknown);
// latency_target: the largest recent publication latency. Returns the world time the picture is drawn at.
inline int64_t SmoothRenderTime(ClockState& s, int64_t now, int64_t newest, int64_t step, int64_t latency_target) {
  if (step <= 0 || step > 4 * kDefaultStep) step = kDefaultStep;
  if (!s.have_latency || latency_target > s.latency) s.latency = latency_target;
  else s.latency = std::max(latency_target,
                            s.latency - std::max(kLatencyFallPerPicture, (s.latency - latency_target) / 32));
  s.have_latency = true;
  int64_t t = now - s.latency - kLatencyMargin - step;
  t = std::min(t, newest);
  // The world clock restarted (a new game / level): forget the old time.
  if (s.have_last && s.last > newest) s.have_last = false;
  if (s.have_last) t = std::max(t, s.last);
  s.last = t;
  s.have_last = true;
  return t;
}

}  // namespace superman_returns::motion
