// SPDX-License-Identifier: AGPL-3.0-or-later
#include <cstdio>
#include "manito/video/video.hh"
int main() {
  const manito::video::Quality* q = manito::video::find_quality("h");
  std::printf("%d\n", q ? q->width : 0);
  return 0;
}
