// SPDX-License-Identifier: AGPL-3.0-or-later
#undef NDEBUG
#include <cassert>
#include <cmath>

#include "manito/anim/tween.hh"

using namespace manito::anim;

static bool near(double a, double b, double e = 1e-9) { return std::fabs(a - b) < e; }

struct V2 {
  double x, y;
};
static V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
static V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
static V2 operator*(V2 a, double s) { return {a.x * s, a.y * s}; }

int main() {
  // tween on double and on a vector type.
  double x = 0;
  V2 v{0, 0};
  Timeline tl;
  tl.play(tween(&x, 10.0, 20.0, seconds(2.0), linear));
  tl.play(tween(&v, V2{0, 0}, V2{4, -2}, seconds(1.0), linear));
  tl.evaluate(seconds(1.0));  assert(near(x, 15.0));
  tl.evaluate(seconds(2.5));  assert(near(x, 20.0) && near(v.x, 2.0) && near(v.y, -1.0));
  tl.evaluate(seconds(3.0));  assert(near(v.x, 4.0) && near(v.y, -2.0));

  // group: children run together, duration is the longest end.
  double a = -1, b = -1;
  Animation g = group({{seconds(1.0), linear, [&](double p) { a = p; }},
                       {seconds(2.0), linear, [&](double p) { b = p; }}});
  assert(g.duration == seconds(2.0));
  Timeline t2;
  t2.play(g);
  t2.evaluate(seconds(1.0));  assert(near(a, 1.0) && near(b, 0.5));
  t2.evaluate(seconds(2.0));  assert(near(b, 1.0));

  // group with offsets: second child starts 1 s in.
  a = b = -1;
  Animation g2 = group({{seconds(1.0), linear, [&](double p) { a = p; }},
                        {seconds(1.0), linear, [&](double p) { b = p; }}},
                       {0, seconds(1.0)});
  assert(g2.duration == seconds(2.0));
  Timeline t3;
  t3.play(g2);
  t3.evaluate(seconds(0.5));  assert(near(a, 0.5) && near(b, 0.0));
  t3.evaluate(seconds(1.5));  assert(near(a, 1.0) && near(b, 0.5));

  // lagged_start: ratio 0 = together, 1 = sequential, 0.5 = half overlap.
  auto mk = [&](double ratio) {
    a = b = -1;
    return lagged_start({{seconds(1.0), linear, [&](double p) { a = p; }},
                         {seconds(1.0), linear, [&](double p) { b = p; }}}, ratio);
  };
  assert(mk(0.0).duration == seconds(1.0));
  assert(mk(1.0).duration == seconds(2.0));
  assert(mk(0.5).duration == seconds(1.5));
  Timeline t4;
  t4.play(mk(0.5));
  t4.evaluate(seconds(0.75));  assert(near(a, 0.75) && near(b, 0.25));

  // updater: called with time since `from`, only inside its window.
  Tick seen = -1;
  Timeline t5;
  t5.wait(seconds(5.0));
  t5.updater(seconds(1.0), seconds(3.0), [&](Tick local) { seen = local; });
  t5.evaluate(seconds(0.5));  assert(seen == -1);
  t5.evaluate(seconds(2.0));  assert(seen == seconds(1.0));
  t5.evaluate(seconds(3.5));  assert(seen == seconds(1.0));  // past `to`: untouched
  Tick forever = -1;
  t5.updater(0, Timeline::kForever, [&](Tick l) { forever = l; });
  t5.evaluate(seconds(4.0));  assert(forever == seconds(4.0));
  return 0;
}
