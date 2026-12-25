// SPDX-License-Identifier: AGPL-3.0-or-later
// Linked and referenced but only run with an argument (it would start ffmpeg).
#include <cstdio>
#include "manito/video/video.hh"
int main(int argc, char** argv) {
  manito::video::VideoWriter w;
  std::string err;
  if (argc > 1 && w.open(argv[1], manito::video::VideoOptions{}, err)) w.close(err);
  std::printf("%zu\n", err.size());
  return 0;
}
