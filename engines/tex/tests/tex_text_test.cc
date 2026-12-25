// SPDX-License-Identifier: AGPL-3.0-or-later
// Needs a system font; exits 77 (skipped) when none is installed.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>

#include "manito/tex/text.hh"

using namespace manito;

int main() {
  const std::string font = tex::default_font_path();
  if (font.empty()) { std::fprintf(stderr, "no system font, skipping\n"); return 77; }
  std::vector<path::Path> g;
  assert(tex::text_glyphs("Hi 5", font, 48, g));
  assert(g.size() == 3);  // the space produces no glyph
  // Glyphs advance left to right and sit on the baseline (y >= ~0).
  path::Bounds a = path::bounds(g[0]), b = path::bounds(g[1]), c = path::bounds(g[2]);
  assert(a.valid && a.min.x < b.min.x && b.min.x < c.min.x);
  assert(a.min.y > -0.05 && a.max.y > 0.2);      // 'H' is cap height (~0.7 em)
  // Size scales linearly: 96 pt is twice 48 pt.
  std::vector<path::Path> g2;
  assert(tex::text_glyphs("Hi 5", font, 96, g2));
  const double h1 = path::bounds(g[0]).height(), h2 = path::bounds(g2[0]).height();
  assert(std::fabs(h2 / h1 - 2.0) < 1e-6);
  // Em is font_size/100 world units: cap height of 'H' is below one em.
  assert(h1 < 0.48 && h1 > 0.25);
  // Counter ('o') has two contours (outer + hole).
  std::vector<path::Path> o;
  assert(tex::text_glyphs("o", font, 48, o) && o.size() == 1 && o[0].contours.size() == 2);
  assert(!tex::text_glyphs("x", "/nonexistent.ttf", 48, o));

  // GPOS kerning. Modern fonts keep kerning in GPOS, which FreeType's legacy
  // kern table never sees, so the pair 'L','T' used to sit at its plain
  // advance. Fira Sans has no legacy table; kerning must come from shaping.
  std::string fira;
  if (FILE* pf = ::popen("fc-match -f '%{file}' 'Fira Sans' 2>/dev/null", "r")) {
    char buf[512];
    while (std::fgets(buf, sizeof buf, pf)) fira += buf;
    ::pclose(pf);
  }
  if (!fira.empty() && std::ifstream(fira).good() &&
      fira.find("FiraSans") != std::string::npos) {
    std::vector<path::Path> lt, t1, ll;
    assert(tex::text_glyphs("LT", fira, 48, lt) && lt.size() == 2);
    assert(tex::text_glyphs("T", fira, 48, t1) && t1.size() == 1);
    assert(tex::text_glyphs("LL", fira, 48, ll) && ll.size() == 2);
    const double adv_l = path::bounds(ll[1]).min.x - path::bounds(ll[0]).min.x;
    const double lsb_t = path::bounds(t1[0]).min.x;
    const double kern = (path::bounds(lt[1]).min.x - lsb_t) - adv_l;
    // HarfBuzz reports -83 font units (1000/em) for L,T: -83 * 0.48 / 1000.
    assert(std::fabs(kern - (-83 * 0.48 / 1000)) < 1e-4);
  } else {
    std::fprintf(stderr, "Fira Sans not installed, GPOS kerning check skipped\n");
  }
  return 0;
}
