// SPDX-License-Identifier: AGPL-3.0-or-later
#undef NDEBUG
#include <cassert>
#include <cmath>

#include "manito/anim/rate.hh"

using namespace manito::anim;

static bool near(double a, double b, double e = 1e-9) { return std::fabs(a - b) < e; }

int main() {
  using Fn = double (*)(double);
  // Endpoint behaviour: 0 -> 0 and 1 -> 1 for the monotone functions.
  for (Fn f : {Fn(linear), Fn(rush_into), Fn(rush_from), Fn(slow_into),
               Fn(double_smooth), Fn(ease_in_sine), Fn(ease_out_sine),
               Fn(ease_in_out_sine)}) {
    assert(near(f(0.0), 0.0));
    assert(near(f(1.0), 1.0));
  }
  assert(near(smooth(0.0), 0.0) && near(smooth(1.0), 1.0));
  assert(near(smooth(0.5), 0.5));
  assert(smooth(0.25) < 0.25 && smooth(0.75) > 0.75);  // S-shape
  assert(near(smooth(0.3) + smooth(0.7), 1.0));        // point symmetry
  assert(near(double_smooth(0.5), 0.5));
  assert(near(there_and_back(0.0), 0.0) && near(there_and_back(1.0), 0.0));
  assert(near(there_and_back(0.5), 1.0));
  assert(rush_into(0.5) < 0.5 && rush_from(0.5) > 0.5);
  assert(near(ease_in_out_sine(0.5), 0.5));
  // Monotone smooth.
  double prev = -1;
  for (int i = 0; i <= 100; ++i) {
    double v = smooth(i / 100.0);
    assert(v >= prev);
    prev = v;
  }
  return 0;
}
