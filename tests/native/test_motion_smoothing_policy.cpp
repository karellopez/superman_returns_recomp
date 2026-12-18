#include "../../port/src/motion_smoothing_policy.h"
#include "test_main.h"
using superman_returns::motion::ClockState;
using superman_returns::motion::SmoothRenderTime;
using superman_returns::motion::kLatencyMargin;
namespace {
constexpr int64_t kStep = 33333334;
}
SR_TEST(motion_clock_trails_the_newest_step_by_one_step_at_the_wall_rate) {
  ClockState s;
  // A step published 10 ms after its time: the picture is one step plus that latency (and the margin) behind the
  // wall clock.
  const int64_t latency = 10000000;
  int64_t newest = 10 * kStep;
  SR_CHECK(SmoothRenderTime(s, newest + latency, newest, kStep, latency) == newest - kStep - kLatencyMargin);
  // 20 ms later (no new step yet): 20 ms further, still below the newest step.
  SR_CHECK(SmoothRenderTime(s, newest + latency + 20000000, newest, kStep, latency) ==
           newest - kStep - kLatencyMargin + 20000000);
  // Later than one step without a new step: held at the newest step, never past it.
  SR_CHECK(SmoothRenderTime(s, newest + latency + 2 * kStep, newest, kStep, latency) == newest);
}
SR_TEST(motion_clock_never_goes_backwards_and_latency_falls_slowly) {
  ClockState s;
  const int64_t newest = 100 * kStep;
  const int64_t a = SmoothRenderTime(s, newest + 5000000, newest, kStep, 5000000);
  // A larger latency would move the picture back: it is held instead.
  SR_CHECK(SmoothRenderTime(s, newest + 6000000, newest, kStep, 30000000) == a);
  SR_CHECK(s.latency == 30000000);
  // A smaller latency is followed slowly (1/32 of the excess, at least 0.3 ms per picture).
  SmoothRenderTime(s, newest + 7000000, newest, kStep, 5000000);
  SR_CHECK(s.latency == 30000000 - 781250);
}
SR_TEST(motion_clock_restarts_with_the_world_clock) {
  ClockState s;
  SmoothRenderTime(s, 1000 * kStep, 1000 * kStep, kStep, 0);
  // The world clock restarted (a new game): the old time is forgotten.
  const int64_t t = SmoothRenderTime(s, 1001 * kStep, 3 * kStep, kStep, 998 * kStep);
  SR_CHECK(t <= 3 * kStep && t >= 2 * kStep - kLatencyMargin);
  // An unknown step uses the game's 30 Hz period.
  ClockState u;
  SR_CHECK(SmoothRenderTime(u, 50 * kStep, 50 * kStep, 0, 0) == 49 * kStep - kLatencyMargin);
}
SR_TEST(motion_latency_target_ignores_one_or_two_late_steps) {
  using superman_returns::motion::LatencyTarget;
  int64_t a[6] = {10, 12, 11, 45, 13, 70};
  SR_CHECK(LatencyTarget(a, 6) == 13);
  int64_t b[2] = {5, 9};
  SR_CHECK(LatencyTarget(b, 2) == 5);
  int64_t c[1] = {7};
  SR_CHECK(LatencyTarget(c, 1) == 7);
  SR_CHECK(LatencyTarget(c, 0) == 0);
}
