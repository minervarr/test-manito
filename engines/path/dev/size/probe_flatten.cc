// SPDX-License-Identifier: AGPL-3.0-or-later
#include <cstdio>
#include "manito/path/path.hh"
int main() {
  auto f = manito::path::flatten(manito::path::arc({0, 0}, 1, 0, 1.5), 0.01);
  std::printf("%zu\n", f.size());
  return 0;
}
