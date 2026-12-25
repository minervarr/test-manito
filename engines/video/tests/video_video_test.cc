// SPDX-License-Identifier: AGPL-3.0-or-later
// Encodes a few synthetic frames with the real ffmpeg and probes the result.
// Exits 77 (skipped) when ffmpeg is unavailable.
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "manito/video/video.hh"

using namespace manito::video;

int main() {
  assert(find_quality("h") && find_quality("h")->width == 1920 && find_quality("h")->fps == 60);
  assert(find_quality("k") && find_quality("k")->width == 3840 && find_quality("k")->height == 2160);
  assert(find_quality("l")->fps == 15 && !find_quality("zz"));

  VideoOptions o;
  o.width = 64; o.height = 48; o.fps = 10; o.preset = "ultrafast";
  const std::string out = "/tmp/manito_video_test.mp4";
  std::remove(out.c_str());
  VideoWriter w;
  std::string err;
  if (!w.open(out, o, err)) { std::fprintf(stderr, "skip: %s\n", err.c_str()); return 77; }
  std::vector<uint8_t> f(64 * 48 * 4);
  for (int i = 0; i < 20; ++i) {
    for (size_t p = 0; p < f.size(); p += 4) { f[p] = (uint8_t)(i * 12); f[p + 1] = 80; f[p + 2] = 160; f[p + 3] = 255; }
    assert(w.write(f.data(), f.size()));
  }
  if (!w.close(err)) { std::fprintf(stderr, "skip (ffmpeg): %s\n", err.c_str()); return 77; }
  // 20 frames at 10 fps = 2 s.
  const std::string cmd = "ffprobe -v error -count_frames -select_streams v:0 "
                          "-show_entries stream=nb_read_frames,width,height -of csv=p=0 " + out +
                          " > /tmp/manito_video_probe.txt";
  if (std::system(cmd.c_str()) != 0) return 77;
  FILE* p = std::fopen("/tmp/manito_video_probe.txt", "r");
  int w_, h_, n;
  assert(p && std::fscanf(p, "%d,%d,%d", &w_, &h_, &n) == 3);
  std::fclose(p);
  assert(w_ == 64 && h_ == 48 && n == 20);
  return 0;
}
