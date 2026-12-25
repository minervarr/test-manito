// SPDX-License-Identifier: AGPL-3.0-or-later
#include <cstdio>
#include <vector>
#include "canvas.hh"
#include "manito/scene/scene.hh"
using namespace manito::scene;
struct S : Scene {
  void construct() override {
    auto sq = make_square(2.0, palette::WHITE, palette::BLUE_D, 0.35);
    add(sq);
    play({fade_in(sq, 0.8), create(make_arc({0, 0}, 1, 0, 1.5, palette::GOLD))}, 1.0);
  }
};
int main() {
  S s;
  s.build(1920, 1080, 60);
  std::vector<float> curves, shapes;
  Canvas cv(curves, 1920, 1080, 0, 0, 0, 0);
  cv.useShapes(&shapes);
  s.render(manito::anim::seconds(0.5), cv, 1920, 1080);
  std::printf("%zu %zu\n", curves.size(), shapes.size());
  return 0;
}
