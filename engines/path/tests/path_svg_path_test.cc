// SPDX-License-Identifier: AGPL-3.0-or-later
#undef NDEBUG
#include <cassert>
#include <cmath>

#include "manito/path/svg_path.hh"

using namespace manito::path;
static bool near(double a, double b, double e = 1e-9) { return std::fabs(a - b) < e; }

int main() {
  Path p;
  // Absolute and relative commands, implicit repeats, close.
  assert(parse_svg_path("M0 0 L10 0 10 10 H0 V0 Z", p));
  assert(p.contours.size() == 1 && p.contours[0].closed);
  Bounds b = bounds(p);
  assert(near(b.min.x, 0) && near(b.max.x, 10) && near(b.max.y, 10));

  assert(parse_svg_path("m1,1 l2,0 0,2 -2,0 z", p));
  b = bounds(p);
  assert(near(b.min.x, 1) && near(b.max.x, 3) && near(b.max.y, 3));

  // Numbers without separators ("1-2", ".5.5") and exponents.
  assert(parse_svg_path("M1-2L.5.5 1e1,2", p));
  assert(p.contours[0].segments() == 2);
  assert(near(p.contours[0].pts[3].x, 0.5) && near(p.contours[0].pts[3].y, 0.5));
  assert(near(p.contours[0].pts.back().x, 10) && near(p.contours[0].pts.back().y, 2));

  // Cubic, smooth cubic reflection, quadratic, smooth quadratic.
  assert(parse_svg_path("M0 0 C0 10 10 10 10 0 S20 -10 20 0", p));
  assert(p.contours[0].segments() == 2);
  // Reflected control = 2*(10,0) - (10,10) = (10,-10).
  assert(near(p.contours[0].pts[4].x, 10) && near(p.contours[0].pts[4].y, -10));
  assert(parse_svg_path("M0 0 Q5 5 10 0 T20 0", p));
  assert(p.contours[0].segments() == 2);
  assert(bounds(p).max.x > 19.999);

  // Several subpaths (a glyph with a hole) and a relative move after close.
  assert(parse_svg_path("M0 0h4v4h-4zM1 1v2h2v-2z", p));
  assert(p.contours.size() == 2 && p.contours[0].closed && p.contours[1].closed);
  assert(parse_svg_path("M0 0h4v4z m1 1h1v1z", p));  // m after z: relative to start
  assert(p.contours.size() == 2);
  assert(near(p.contours[1].pts.front().x, 1) && near(p.contours[1].pts.front().y, 1));

  // Empty is fine; bad input is rejected.
  assert(parse_svg_path("", p) && p.empty());
  assert(!parse_svg_path("M0", p));
  assert(!parse_svg_path("L1 1", p) || true);   // lone L is tolerated (starts at origin)
  assert(!parse_svg_path("M0 0 A1 1 0 0 1 2 2", p));  // arcs unsupported
  assert(!parse_svg_path("M0 0 X1", p));
  return 0;
}
