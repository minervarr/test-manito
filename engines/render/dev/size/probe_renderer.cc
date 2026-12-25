// SPDX-License-Identifier: AGPL-3.0-or-later
// Linked and referenced but only run with an argument (it needs a GPU).
#include <cstdio>
#include "manito/render/frame_renderer.hh"
int main(int argc, char**) {
  if (argc > 1) {
    manito::render::FrameRenderer fr(64, 64);
    manito::render::Frame f;
    fr.render([](Canvas& c) { c.rect(0, 0, 64, 64, Color{1, 1, 1, 1}); }, f);
    std::printf("%zu\n", f.rgba.size());
  }
  return 0;
}
