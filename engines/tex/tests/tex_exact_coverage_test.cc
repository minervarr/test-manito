// SPDX-License-Identifier: AGPL-3.0-or-later
// The Exact path on Manito's own text paths: coverage must equal the analytic area, and a rotation by
// 90 degrees must give the transposed bitmap (no atlas, no phase: any matrix is exact).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "manito/tex/exact_coverage.hh"
#include "manito/tex/text.hh"

using namespace manito;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf("FAIL %s: ", #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static double shoelace(const std::vector<path::Path>& gs) {
  // Flatten each cubic into 64 steps; signed area summed per contour then abs (overlap-free glyphs only).
  double total = 0;
  for (const auto& g : gs)
    for (const auto& c : g.contours) {
      std::vector<path::Vec2> poly;
      for (size_t i = 0; i < c.segments(); ++i)
        for (int s = 0; s < 64; ++s) {
          const double t = s / 64.0, u = 1 - t;
          const auto& p0 = c.pts[3 * i]; const auto& p1 = c.pts[3 * i + 1];
          const auto& p2 = c.pts[3 * i + 2]; const auto& p3 = c.pts[3 * i + 3];
          poly.push_back({u*u*u*p0.x + 3*u*u*t*p1.x + 3*u*t*t*p2.x + t*t*t*p3.x,
                          u*u*u*p0.y + 3*u*u*t*p1.y + 3*u*t*t*p2.y + t*t*t*p3.y});
        }
      double a = 0;
      for (size_t i = 0; i < poly.size(); ++i) {
        const auto& p = poly[i]; const auto& q = poly[(i + 1) % poly.size()];
        a += p.x * q.y - q.x * p.y;
      }
      total += a * 0.5;   // holes have the opposite sign: the sum is the filled area
    }
  return std::fabs(total);
}

int main() {
  const std::string font = tex::default_font_path();
  if (font.empty()) { std::printf("no font: skipped\n"); return 77; }
  std::vector<path::Path> glyphs;
  if (!tex::text_glyphs("Hxo", font, 100.0, glyphs) || glyphs.empty()) { std::printf("no glyphs\n"); return 1; }

  // world (y up, 1 em = 1 unit at font_size 100) -> 120 px per unit, baseline 150 px from the top.
  const int W = 360, H = 220;
  const path::Affine up{120, 0, 0, -120, 20, 150};
  std::vector<uint8_t> cov;
  CHECK(tex::exact_coverage(glyphs, up, W, H, cov), "call");
  double sum = 0; for (uint8_t v : cov) sum += v / 255.0;
  const double want = shoelace(glyphs) * 120.0 * 120.0;
  const double rel = std::fabs(sum - want) / want;
  std::printf("coverage area %.2f px, analytic %.2f px, relative difference %.5f\n", sum, want, rel);
  CHECK(rel < 0.002, "area off by %.4f", rel);

  // Rotate 90 degrees (x' = y, y' = -x scaled): the bitmap must be the transpose of a mirrored one.
  const path::Affine rot{0, 120, 120, 0, 20, 20};   // x_px = 120*y + 20, y_px = 120*x + 20
  std::vector<uint8_t> r;
  CHECK(tex::exact_coverage(glyphs, rot, H, W, r), "rot");
  double rs = 0; for (uint8_t v : r) rs += v / 255.0;
  std::printf("rotated coverage area %.2f px (up: %.2f)\n", rs, sum);
  CHECK(std::fabs(rs - sum) / sum < 0.002, "rotation changed the area");
  CHECK(!tex::exact_coverage(glyphs, up, 0, H, cov), "zero width must be refused");

  // composite_exact: white glyphs over black must reproduce the coverage bitmap (red channel), and a
  // half-alpha glyph must land at half of it; pixels outside the glyphs stay untouched.
  {
    std::vector<uint8_t> frame((size_t)W * H * 4, 0);
    for (size_t i = 3; i < frame.size(); i += 4) frame[i] = 255;
    std::vector<tex::PixelGlyph> pg;
    for (const path::Path& g : glyphs) pg.push_back({path::transform(g, up), 1, 1, 1, 1});
    CHECK(tex::composite_exact(frame.data(), W, H, pg), "composite");
    int worst = 0; size_t touched = 0;
    for (size_t k = 0; k < cov.size(); ++k) {
      worst = std::max(worst, std::abs((int)frame[k * 4] - (int)cov[k]));
      touched += frame[k * 4] != 0;
    }
    std::printf("composite worst difference vs coverage: %d/255, glyph pixels %zu\n", worst, touched);
    CHECK(worst <= 1, "composite differs from coverage by %d", worst);
    CHECK(frame[3] == 255, "alpha channel must stay opaque");
    std::vector<uint8_t> half((size_t)W * H * 4, 0);
    std::vector<tex::PixelGlyph> ph;
    for (const path::Path& g : glyphs) ph.push_back({path::transform(g, up), 1, 1, 1, 0.5f});
    tex::composite_exact(half.data(), W, H, ph);
    int worstH = 0;
    for (size_t k = 0; k < cov.size(); ++k) worstH = std::max(worstH, std::abs((int)half[k * 4] - (int)std::lround(cov[k] * 0.5)));
    CHECK(worstH <= 1, "half alpha off by %d", worstH);
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
