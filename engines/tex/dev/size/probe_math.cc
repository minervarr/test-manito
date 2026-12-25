// SPDX-License-Identifier: AGPL-3.0-or-later
// Linked and referenced but only run with an argument (it would call latex).
#include <cstdio>
#include "manito/tex/mathtex.hh"
int main(int argc, char**) {
  std::vector<manito::path::Path> out;
  std::string err;
  if (argc > 1) manito::tex::math_glyphs("x", 12, out, err);
  std::printf("%zu\n", out.size());
  return 0;
}
