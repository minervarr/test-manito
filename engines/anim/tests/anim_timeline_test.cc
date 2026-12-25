// SPDX-License-Identifier: AGPL-3.0-or-later
#undef NDEBUG
#include <cassert>
#include <cmath>

#include "manito/anim/timeline.hh"

using namespace manito::anim;

static bool near(double a, double b, double e = 1e-9) { return std::fabs(a - b) < e; }

int main() {
  // Time helpers: exact and drift-free.
  assert(seconds(1.0) == kTicksPerSecond);
  assert(near(to_seconds(seconds(2.5)), 2.5));
  assert(frame_time(0, 60) == 0);
  assert(frame_time(60, 60) == kTicksPerSecond);
  assert(frame_time(120 * 3600, 120) == 3600 * kTicksPerSecond);  // 1 h at 120 fps
  assert(frame_count(seconds(1.0), 60) == 60);
  assert(frame_count(seconds(1.0) + 1, 60) == 61);
  assert(frame_count(seconds(2.0), 120) == 240);

  // play / wait lay out sequentially.
  double a = -1, b = -1;
  Timeline tl;
  tl.play({seconds(2.0), linear, [&](double p) { a = p; }});
  tl.wait(seconds(1.0));
  tl.play({seconds(1.0), linear, [&](double p) { b = p; }});
  assert(tl.duration() == seconds(4.0));

  tl.evaluate(0);                       assert(near(a, 0.0) && near(b, 0.0));  // unstarted -> initial
  tl.evaluate(seconds(1.0));            assert(near(a, 0.5) && near(b, 0.0));
  tl.evaluate(seconds(2.0));            assert(near(a, 1.0) && near(b, 0.0));
  tl.evaluate(seconds(3.0) - 1);        assert(near(b, 0.0));  // during wait
  tl.evaluate(seconds(3.5));            assert(near(a, 1.0) && near(b, 0.5));
  tl.evaluate(tl.duration());           assert(near(b, 1.0));
  tl.evaluate(seconds(100.0));          assert(near(a, 1.0) && near(b, 1.0));

  // The rate function is applied to running animations.
  double c = -1;
  Timeline t2;
  t2.play({seconds(1.0), [](double x) { return x * x; }, [&](double p) { c = p; }});
  t2.evaluate(seconds(0.5));
  assert(near(c, 0.25));

  // Determinism: evaluating the same time twice gives the same value.
  t2.evaluate(seconds(0.3)); double c1 = c;
  t2.evaluate(seconds(0.9));
  t2.evaluate(seconds(0.3)); assert(c == c1);

  // Zero-duration animation snaps to 1 and negative durations are clamped.
  double d = -1;
  Timeline t3;
  t3.play({0, linear, [&](double p) { d = p; }});
  t3.wait(-5);
  assert(t3.duration() == 0);
  t3.evaluate(0);
  assert(near(d, 1.0));
  // Two animations on the same property: the earliest one's initial state
  // wins before both, and the last one wins after both.
  double o = -1;
  Timeline t4;
  t4.play({seconds(1.0), linear, [&](double p) { o = p; }});            // 0 -> 1
  t4.play({seconds(1.0), linear, [&](double p) { o = 1.0 - p; }});      // 1 -> 0
  t4.evaluate(0);              assert(near(o, 0.0));
  t4.evaluate(seconds(1.0));   assert(near(o, 1.0));
  t4.evaluate(seconds(1.5));   assert(near(o, 0.5));
  t4.evaluate(seconds(5.0));   assert(near(o, 0.0));
  return 0;
}
