// SPDX-License-Identifier: AGPL-3.0-or-later
// Adaptive sampling: error bound against the true function, monotone x, point
// economy, and breaks at poles and outside the clip range.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>

#include "manito/path/sample.hh"

using namespace manito::path;

// Largest |f(x) - polyline(x)| over a fine grid inside every run.
static double max_error(const std::function<double(double)>& f, const std::vector<std::vector<Vec2>>& runs) {
  double worst = 0;
  for (const auto& r : runs)
    for (size_t i = 0; i + 1 < r.size(); ++i)
      for (int k = 0; k <= 50; ++k) {
        const double u = k / 50.0, x = r[i].x + u * (r[i + 1].x - r[i].x);
        const double y = r[i].y + u * (r[i + 1].y - r[i].y);
        worst = std::max(worst, std::fabs(f(x) - y));
      }
  return worst;
}

static bool monotone(const std::vector<std::vector<Vec2>>& runs) {
  double last = -1e300;
  for (const auto& r : runs)
    for (const Vec2& p : r) {
      if (!(p.x > last)) return false;
      last = p.x;
    }
  return true;
}

int main() {
  const double kPi = 3.14159265358979323846;
  struct Case { const char* name; std::function<double(double)> f; double a, b; };
  const Case cases[] = {
      {"sin", [](double x) { return std::sin(x); }, -2 * kPi, 2 * kPi},
      {"x^3", [](double x) { return x * x * x; }, -3, 3},
      {"sin(1/x) away from 0", [](double x) { return std::sin(1 / x); }, 0.05, 1},
      {"gauss", [](double x) { return std::exp(-x * x); }, -4, 4},
      {"abs (kink)", [](double x) { return std::fabs(x - 0.3); }, -1, 1},
  };
  for (double tol : {1e-2, 1e-3, 1e-4}) {
    for (const Case& c : cases) {
      SampleOptions o;
      o.tolerance = tol;
      auto runs = sample_adaptive(c.f, c.a, c.b, o);
      assert(runs.size() == 1);
      assert(monotone(runs));
      assert(runs[0].front().x == c.a && runs[0].back().x == c.b);
      const double err = max_error(c.f, runs);
      std::printf("%-22s tol %.0e: %5zu points, max error %.2e\n", c.name, tol, runs[0].size(), err);
      assert(err <= tol);
    }
  }
  // Economy: a straight line needs only the initial grid, a coarse tolerance
  // needs far fewer points than a fine one.
  {
    auto line = sample_adaptive([](double x) { return 2 * x + 1; }, 0, 5);
    assert(line.size() == 1 && line[0].size() == 17);
    SampleOptions coarse, fine;
    coarse.tolerance = 1e-2;
    fine.tolerance = 1e-5;
    auto f = [](double x) { return std::sin(x); };
    assert(sample_adaptive(f, 0, 6, coarse)[0].size() * 3 < sample_adaptive(f, 0, 6, fine)[0].size());
  }
  // Pole: tan on (0, pi) with a clip box breaks into two runs, x still monotone,
  // nothing outside the box.
  {
    SampleOptions o;
    o.y_min = -4;
    o.y_max = 4;
    auto runs = sample_adaptive([](double x) { return std::tan(x); }, 0.1, 3.0, o);
    assert(runs.size() == 2 && monotone(runs));
    for (const auto& r : runs)
      for (const Vec2& p : r) assert(p.y >= -4 && p.y <= 4);
    assert(runs[0].back().x < kPi / 2 && runs[1].front().x > kPi / 2);
  }
  // Domain hole: sqrt(x) for x in [-1, 1] only keeps x >= 0.
  {
    auto runs = sample_adaptive([](double x) { return std::sqrt(x); }, -1, 1);
    assert(runs.size() == 1 && runs[0].front().x >= 0 && monotone(runs));
    assert(max_error([](double x) { return std::sqrt(x); }, runs) <= 1e-3 + 1e-12);
  }
  // Degenerate input.
  assert(sample_adaptive([](double) { return 0.0; }, 1, 1).empty());
  Path p = runs_to_path(sample_adaptive([](double x) { return x; }, 0, 1));
  assert(p.contours.size() == 1 && !p.contours[0].closed);
  std::puts("path_sample_test ok");
  return 0;
}
