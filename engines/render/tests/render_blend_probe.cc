// SPDX-License-Identifier: AGPL-3.0-or-later
// Blend probe for the ordered compute path (ADR 0001, revised).
//  1  rect over rect                      painter order
//  2  translucent rect over a fill        painter order (was: hidden)
//  3  translucent fill over a rect
//  4  two overlapping translucent fills   they stack
//  5  opaque fill, translucent fill after
//  6  translucent fill, opaque fill after
//  7  translucent stroke with a joint     no double blend at the joint
//  8  fill edge on a half-pixel           antialiased, not a hard step
// Prints the RGB at the centre of each overlap and asserts painter order, so a
// framework change that breaks compositing fails here. Exit 77 without a GPU.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "manito/render/frame_renderer.hh"

using manito::render::Frame;

static void px(const Frame& f, int x, int y, int out[3]) {
  const uint8_t* p = &f.rgba[(size_t(y) * f.width + x) * 4];
  out[0] = p[0]; out[1] = p[1]; out[2] = p[2];
}

// Square polygon (one contour) through the winding pass.
static void poly(Canvas& c, float x, float y, float s, Color col) {
  float xy[] = {x, y, x + s, y, x + s, y + s, x, y + s};
  int len[] = {4};
  c.fillPolygons(xy, len, 1, col);
}

int main() {
  try {
    manito::render::FrameRenderer fr(1000, 300);
    Frame f;
    const Color white{1, 1, 1, 1}, green{0, 1, 0, 1};
    const Color red50{1, 0, 0, 0.5f}, blue50{0, 0, 1, 0.5f};
    bool ok = fr.render([&](Canvas& c) {
      c.rect(0, 0, 1000, 300, Color{0, 0, 0, 1});
      // 1: white SDF, red50 SDF on top (overlap x 60..120)
      c.rect(20, 100, 100, 100, white);
      c.rect(60, 100, 100, 100, red50);
      // 2: green winding fill first, blue50 SDF after (overlap x 280..320)
      poly(c, 240, 100, 100, green);
      c.rect(280, 100, 100, 100, blue50);
      // 3: white SDF, red50 winding fill after (overlap x 560..620)
      c.rect(500, 100, 100, 100, white);
      poly(c, 560, 100, 100, red50);
      // 4: two red50 winding fills (overlap x 820..880)
      poly(c, 780, 100, 100, red50);
      poly(c, 820, 100, 100, red50);
      // 5: green winding, red50 winding after (overlap x 60..120, y 220..)
      poly(c, 20, 200, 80, green);
      poly(c, 60, 200, 80, red50);
      // 6: red50 winding, green winding after
      poly(c, 240, 200, 80, red50);
      poly(c, 280, 200, 80, green);
      // 7: translucent L-shaped stroke over white; the corner is at (500,250)
      c.rect(400, 230, 200, 60, white);
      float lp[] = {420, 250, 500, 250, 500, 280};
      c.polyline(lp, 3, 16.0f, red50);
      // 8: fill whose left edge sits on a half pixel (x = 100.5)
      float hx[] = {100.5f, 10, 160.5f, 10, 160.5f, 40, 100.5f, 40};
      int hl[] = {4};
      c.fillPolygons(hx, hl, 1, white);
      // 9: a busy row. 60 squares right of a half-pixel one exceed the
      // shader's per-pixel candidate list, which takes the rescan fallback.
      for (int q = 0; q < 61; ++q) {
        float x0 = (q == 0) ? 10.5f : 30.0f + 12.0f * q;
        float bx[] = {x0, 290, x0 + 6, 290, x0 + 6, 296, x0, 296};
        c.fillPolygons(bx, hl, 1, white);
      }
      // 10: a wide fill (diamond-free square, but its own group) under 12 small
      // fills to its right. The ray from a pixel inside it crosses the small
      // fills first; each takes a slot, and the wide fill must still get one.
      float wx[] = {600, 40, 990, 40, 990, 75, 600, 75};
      c.fillPolygons(wx, hl, 1, green);
      for (int q = 0; q < 12; ++q) {
        float x0 = 640 + 28.0f * q;
        float sx[] = {x0, 50, x0 + 10, 50, x0 + 10, 60, x0, 60};
        c.fillPolygons(sx, hl, 1, white);
      }
      // 13: 40 separate fills right of a pixel inside a wide one (more than the
      // shader's slots): the wide fill and a translucent one stacked on it must
      // both still show, which needs the multi-round path.
      float wx2[] = {20, 120, 990, 120, 990, 150, 20, 150};
      c.fillPolygons(wx2, hl, 1, Color{0, 0, 1, 1});
      float tx2[] = {20, 120, 400, 120, 400, 150, 20, 150};
      c.fillPolygons(tx2, hl, 1, Color{1, 0, 0, 0.5f});
      for (int q = 0; q < 40; ++q) {
        float x0 = 430 + 13.0f * q;
        float sx[] = {x0, 128, x0 + 6, 128, x0 + 6, 140, x0, 140};
        c.fillPolygons(sx, hl, 1, white);
      }
      // 11: triangle() is a legacy record (group 0): it composites above every
      // SDF record, even one drawn later, like glyph text in existing UIs.
      c.triangle(700, 200, 760, 200, 730, 260, green);
      c.rect(700, 200, 60, 60, Color{1, 0, 0, 1});
    }, f);
    if (!ok) { std::fprintf(stderr, "render failed\n"); return 1; }
    int many_a[3], many_b[3], legacy[3], wide[3], busy_half[3], busy_in[3], p5[3], p6[3], a[3], b[3], d[3], e[3], g[3], h[3], k[3], m[3], j[3], jl[3], half[3], full[3], none[3];
    px(f, 90, 150, a);   // 1 overlap
    px(f, 40, 150, b);   // 1 white only
    px(f, 300, 150, d);  // 2 overlap
    px(f, 260, 150, e);  // 2 green only
    px(f, 590, 150, g);  // 3 overlap
    px(f, 530, 150, h);  // 3 white only
    px(f, 850, 150, k);  // 4 overlap
    px(f, 800, 150, m);  // 4 single
    px(f, 90, 240, p5);  // 5 overlap
    px(f, 310, 240, p6); // 6 overlap
    px(f, 500, 250, j);  // 7 joint
    px(f, 440, 250, jl); // 7 plain segment
    px(f, 10, 293, busy_half); px(f, 35 + 12 * 20, 293, busy_in);
    px(f, 610, 55, wide);
    px(f, 730, 215, legacy);
    px(f, 30, 135, many_a); px(f, 700, 134, many_b);
    px(f, 100, 20, half); px(f, 120, 20, full); px(f, 90, 20, none);  // 8
    std::printf("1 sdf/sdf     overlap %3d %3d %3d   (white only %3d %3d %3d)\n",
                a[0], a[1], a[2], b[0], b[1], b[2]);
    std::printf("2 winding<sdf overlap %3d %3d %3d   (green only %3d %3d %3d)\n",
                d[0], d[1], d[2], e[0], e[1], e[2]);
    std::printf("3 sdf<winding overlap %3d %3d %3d   (white only %3d %3d %3d)\n",
                g[0], g[1], g[2], h[0], h[1], h[2]);
    std::printf("4 win/win     overlap %3d %3d %3d   (single    %3d %3d %3d)\n",
                k[0], k[1], k[2], m[0], m[1], m[2]);
    std::printf("5 green<red50 overlap %3d %3d %3d\n", p5[0], p5[1], p5[2]);
    std::printf("6 red50<green overlap %3d %3d %3d\n", p6[0], p6[1], p6[2]);
    auto is = [](const int v[3], int r, int g, int bl) {
      return std::abs(v[0] - r) <= 3 && std::abs(v[1] - g) <= 3 && std::abs(v[2] - bl) <= 3;
    };
    assert(is(a, 255, 127, 127));  // 1: painter order, sRGB blend
    assert(is(d, 0, 127, 127));    // 2: blue50 over the green fill
    assert(is(g, 255, 127, 127));  // 3: red50 fill over white
    assert(is(k, 191, 0, 0));      // 4: red50 over red50 over black
    assert(is(p5, 127, 127, 0));   // 5: red50 over green
    assert(is(p6, 0, 255, 0));     // 6: later opaque fill covers the earlier one
    assert(is(j, 255, 127, 127));  // 7: one layer of red50, also at the joint
    assert(is(jl, 255, 127, 127)); // 7: and on a plain segment
    assert(half[0] > 90 && half[0] < 165);  // 8: ~50 % coverage
    assert(full[0] == 255 && none[0] == 0);
    assert(busy_half[0] > 90 && busy_half[0] < 165);  // 9: still ~50 % coverage
    assert(busy_in[0] == 255);
    assert(is(many_a, 127, 0, 127));  // 13: red50 over blue, left of 40 groups
    assert(is(many_b, 0, 0, 255));  // blue backing between two small fills
    assert(is(legacy, 0, 255, 0));  // 11: legacy stays on top of a later rect
    assert(is(wide, 0, 255, 0));  // 10: the wide fill survives 12 groups to its right
    // 12: the edge grid is a host choice. Grid 1 samples each pixel once (the
    // old cost, hard edges); a finer grid gives proportional coverage. The edge
    // sits at x = 100.7, so the pixel [100, 101) is 30 % covered.
    {
      auto edge_px = [&](int grid) {
        fr.set_fill_grid(grid);
        Frame g;
        bool good = fr.render([&](Canvas& c) {
          c.rect(0, 0, 1000, 300, Color{0, 0, 0, 1});
          float ex[] = {100.7f, 10, 160.7f, 10, 160.7f, 40, 100.7f, 40};
          int el[] = {4};
          c.fillPolygons(ex, el, 1, white);
        }, g);
        assert(good);
        int o[3]; px(g, 100, 20, o); return o[0];
      };
      const int hard = edge_px(1), fine = edge_px(8), dflt = edge_px(4);
      std::printf("12 edge grid  1: %3d   4: %3d   8: %3d   (true 30 %%, sampled 25 %% = 64)\n", hard, dflt, fine);
      assert(hard == 0 || hard == 255);
      // Columns at (i + 0.5) / G beyond 0.7: 2 of 8 and 1 of 4, both 25 % = 64.
      assert(std::abs(fine - 64) <= 3);
      assert(std::abs(dflt - 64) <= 3);
    }
    std::printf("render_blend_probe: ok\n");
  } catch (const std::exception& ex) {
    std::fprintf(stderr, "render_blend_probe: %s\n", ex.what());
    return 77;
  }
  return 0;
}
