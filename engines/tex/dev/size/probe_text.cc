// SPDX-License-Identifier: AGPL-3.0-or-later
#include <cstdio>
#include "manito/tex/text.hh"
int main() {
  std::vector<manito::path::Path> out;
  bool ok = manito::tex::text_glyphs("a", manito::tex::default_font_path(), 12, out);
  std::printf("%d %zu\n", ok, out.size());
  return 0;
}
