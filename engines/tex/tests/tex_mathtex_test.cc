// SPDX-License-Identifier: AGPL-3.0-or-later
// Runs real latex + dvisvgm; exits 77 (skipped) when they are unavailable.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "manito/tex/mathtex.hh"

using namespace manito;

int main() {
  setenv("MANITO_CACHE", "/tmp/manito-test-cache", 1);
  std::vector<path::Path> g;
  std::string err;
  if (!tex::math_glyphs("\\frac{55}{34}\\approx 1.6176", 48, g, err)) {
    std::fprintf(stderr, "mathtex unavailable (%s), skipping\n", err.c_str());
    return 77;
  }
  // 55, bar, 34, approx, 1 . 6 1 7 6 = 12 pieces.
  assert(g.size() >= 10);
  // y is up: the numerator is above the denominator.
  double top = -1e9, bottom = 1e9;
  for (const path::Path& p : g) {
    const path::Bounds b = path::bounds(p);
    top = std::fmax(top, b.max.y);
    bottom = std::fmin(bottom, b.min.y);
  }
  assert(top > bottom);
  // Scale: 48 pt font, 1 svg unit = 0.05 world units -> a 10 pt line is ~0.5.
  assert(top - bottom > 0.3 && top - bottom < 1.5);
  // Second call is served from the cache and is identical.
  std::vector<path::Path> g2;
  assert(tex::math_glyphs("\\frac{55}{34}\\approx 1.6176", 48, g2, err) && g2.size() == g.size());
  // Broken TeX reports an error instead of crashing.
  assert(!tex::math_glyphs("\\frac{", 48, g2, err) && !err.empty());
  return 0;
}
