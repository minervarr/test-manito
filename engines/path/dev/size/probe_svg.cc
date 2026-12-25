// SPDX-License-Identifier: AGPL-3.0-or-later
#include <cstdio>
#include "manito/path/svg_path.hh"
int main(int argc, char**) {
  manito::path::Path p;
  bool ok = manito::path::parse_svg_path("M0 0 L1 1 C1 2 3 4 5 6 Z", p);
  std::printf("%d %zu\n", ok, p.contours.size() + argc);
  return 0;
}
