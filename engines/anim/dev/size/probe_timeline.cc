// SPDX-License-Identifier: AGPL-3.0-or-later
#include <cstdio>
#include "manito/anim/tween.hh"
int main() {
  double x = 0;
  manito::anim::Timeline tl;
  tl.play(manito::anim::tween(&x, 0.0, 1.0));
  tl.evaluate(manito::anim::seconds(0.5));
  std::printf("%f\n", x);
  return 0;
}
