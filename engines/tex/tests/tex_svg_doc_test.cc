// SPDX-License-Identifier: AGPL-3.0-or-later
#undef NDEBUG
#include <cassert>
#include <cmath>

#include "manito/tex/mathtex.hh"

using namespace manito;
static bool near(double a, double b, double e = 1e-9) { return std::fabs(a - b) < e; }

int main() {
  // The shape dvisvgm writes: defs with glyph paths, <use> placements, <rect>.
  const char* svg =
      "<?xml version='1.0'?>\n"
      "<svg xmlns='http://www.w3.org/2000/svg' xmlns:xlink='http://www.w3.org/1999/xlink'>\n"
      "<defs>\n"
      "<path id='g0-1' d='M0 0H2V3H0Z'/>\n"
      "<path id='g0-2' d='M0 0L1 0L1 1Z'/>\n"
      "</defs>\n"
      "<g id='page1'>\n"
      "<use x='10' y='-5' xlink:href='#g0-1'/>\n"
      "<use x='20' y='-5' xlink:href='#g0-2'/>\n"
      "<use x='30' y='0' xlink:href='#missing'/>\n"
      "<rect x='1' y='-9.5' height='.4' width='9.9'/>\n"
      "</g></svg>";
  std::vector<path::Path> v;
  assert(tex::svg_to_paths(svg, v));
  assert(v.size() == 3);  // missing href is skipped; rect becomes a path
  path::Bounds b0 = path::bounds(v[0]);
  assert(near(b0.min.x, 10) && near(b0.max.x, 12) && near(b0.min.y, -5) && near(b0.max.y, -2));
  path::Bounds b1 = path::bounds(v[1]);
  assert(near(b1.min.x, 20) && near(b1.max.x, 21));
  path::Bounds b2 = path::bounds(v[2]);
  assert(near(b2.min.x, 1) && near(b2.width(), 9.9, 1e-6) && near(b2.height(), 0.4, 1e-6));
  assert(!tex::svg_to_paths("<svg></svg>", v));
  return 0;
}
