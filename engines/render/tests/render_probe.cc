// SPDX-License-Identifier: AGPL-3.0-or-later
// GPU probe: draws a filled square, an outline, a triangle and a polyline and
// writes probe.png. Exit 77 when the machine cannot render headless.
#include <cstdio>

#include "manito/render/frame_renderer.hh"

int main(int argc, char** argv) {
  try {
    manito::render::FrameRenderer fr(960, 540);
    std::printf("device: %s\n", fr.device_name().c_str());
    manito::render::Frame f;
    bool ok = fr.render([](Canvas& c) {
      c.rect(0, 0, 960, 540, Color{0.04f, 0.06f, 0.10f, 1});
      c.rect(100, 100, 200, 200, Color{0.2f, 0.4f, 0.9f, 0.35f});
      c.rectOutline(100, 100, 200, 200, Color{1, 1, 1, 1}, 0, 3);
      c.triangle(400, 100, 600, 100, 500, 300, Color{0.9f, 0.7f, 0.1f, 1});
      float pts[] = {650, 300, 700, 120, 800, 200, 880, 100};
      c.polyline(pts, 4, 6, Color{1, 0.8f, 0.2f, 1});
    }, f);
    if (!ok) { std::fprintf(stderr, "render failed\n"); return 1; }
    const char* out = argc > 1 ? argv[1] : "probe.png";
    manito::render::write_png(out, f);
    std::printf("wrote %s (%ux%u)\n", out, f.width, f.height);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "render_probe: %s\n", e.what());
    return 77;
  }
  return 0;
}
