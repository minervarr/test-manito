// SPDX-License-Identifier: AGPL-3.0-or-later
#undef NDEBUG
#include <cassert>
#include <cmath>

#include "manito/path/path.hh"

using namespace manito::path;
static bool near(double a, double b, double e = 1e-6) { return std::fabs(a - b) < e; }
static const double kPi = 3.14159265358979323846;

int main() {
  // Quarter arc: radius is honoured at every flattened point.
  Path a = arc({1, 2}, 3.0, 0.0, kPi / 2);
  assert(a.contours.size() == 1 && a.contours[0].segments() == 1);
  assert(near(a.contours[0].pts.front().x, 4) && near(a.contours[0].pts.front().y, 2));
  assert(near(a.contours[0].pts.back().x, 1, 1e-9) && near(a.contours[0].pts.back().y, 5, 1e-9));
  for (const Polyline& pl : flatten(a, 1e-4))
    for (Vec2 p : pl.pts)
      assert(std::fabs(std::hypot(p.x - 1, p.y - 2) - 3.0) < 1e-3);  // cubic quarter-arc error is ~2.7e-4 * r

  // Negative and multi-quadrant arcs.
  Path half = arc({0, 0}, 1, 0, kPi);
  assert(half.contours[0].segments() == 2);
  Path cw = arc({0, 0}, 1, kPi / 2, -kPi / 2);
  assert(near(cw.contours[0].pts.back().x, 1, 1e-9) && near(cw.contours[0].pts.back().y, 0, 1e-9));
  assert(arc({0, 0}, 1, 0, 2 * kPi).contours[0].closed);

  // Rectangle: closed, 4 segments, exact bounds.
  Path r = rectangle(-1, -2, 3, 4);
  assert(r.contours[0].closed && r.segments() == 4);
  Bounds b = bounds(r);
  assert(b.valid && near(b.min.x, -1) && near(b.min.y, -2) && near(b.max.x, 3) && near(b.max.y, 4));
  assert(near(b.center().x, 1) && near(b.width(), 4) && near(b.height(), 6));
  assert(!bounds(Path{}).valid);

  // Transform: scale about the centre keeps the centre.
  Path t = transform(r, Affine::scale_about(2.0, {1, 1}));
  Bounds tb = bounds(t);
  assert(near(tb.center().x, 1) && near(tb.center().y, 1) && near(tb.width(), 8));
  Path moved = transform(r, Affine::translate(5, -1));
  assert(near(bounds(moved).min.x, 4) && near(bounds(moved).min.y, -3));

  // Flatten of a straight rectangle gives exactly its corners' extent; a closed
  // contour drops the duplicated end point.
  std::vector<Polyline> fl = flatten(r, 0.01);
  assert(fl.size() == 1 && fl[0].closed);
  assert(near(fl[0].pts.front().x, -1) && near(fl[0].pts.front().y, -2));
  // Tolerance controls point count.
  assert(flatten(a, 0.1)[0].pts.size() < flatten(a, 1e-5)[0].pts.size());

  // partial: endpoints and length are monotone in the fraction.
  Path full = arc({0, 0}, 1, 0, kPi);       // 2 segments
  assert(partial(full, 0, 1).segments() == 2);
  assert(partial(full, 0, 0).empty());
  Path half_p = partial(full, 0, 0.5);
  assert(half_p.segments() == 1);
  assert(near(half_p.contours[0].pts.back().x, 0, 1e-9) && near(half_p.contours[0].pts.back().y, 1, 1e-9));
  Path q = partial(full, 0, 0.75);          // 1.5 segments
  assert(q.segments() == 2);
  const Vec2 end = q.contours[0].pts.back();
  assert(near(std::hypot(end.x, end.y), 1.0, 1e-3));  // still on the circle
  assert(end.x < 0 && end.y > 0);                     // 3/4 of the half arc
  Path mid = partial(full, 0.25, 0.75);
  assert(mid.segments() == 2 && !mid.contours[0].closed);
  // A cut closed contour opens; a full one stays closed.
  assert(partial(r, 0, 1).contours[0].closed);
  assert(!partial(r, 0, 0.5).contours[0].closed);
  assert(partial(r, 0, 0.5).segments() == 2);
  // Partial across several contours.
  Path two = r;
  two.contours.push_back(transform(r, Affine::translate(10, 0)).contours[0]);
  assert(two.segments() == 8);
  assert(partial(two, 0, 0.5).contours.size() == 1);
  assert(partial(two, 0, 0.75).contours.size() == 2);

  // interpolate
  Path r2 = transform(r, Affine::translate(2, 0));
  Path m = interpolate(r, r2, 0.5);
  assert(near(bounds(m).min.x, 0));
  assert(interpolate(r, a, 0.5).segments() == r.segments());  // mismatch -> a

  // PathBuilder: close adds the closing segment; quad elevates to cubic.
  PathBuilder pb;
  pb.move_to({0, 0}); pb.quad_to({1, 2}, {2, 0}); pb.close();
  Path qp = pb.finish();
  assert(qp.contours[0].closed && qp.segments() == 2);
  // Quadratic elevation keeps the on-curve midpoint (t=.5 of the quad = (1,1)).
  Polyline qpl = flatten(qp, 1e-4)[0];
  bool hit = false;
  for (Vec2 p : qpl.pts) hit |= std::hypot(p.x - 1, p.y - 1) < 2e-3;
  assert(hit);
  return 0;
}
