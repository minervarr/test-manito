// SPDX-License-Identifier: AGPL-3.0-or-later
// parte_cmp A.manitoparte B.manitoparte: compares two parts frame by frame
// (same scene and range, usually rendered on different GPUs). Prints how many
// frames differ, the max abs difference per channel and the % of pixels that
// differ. Exit 0 = identical, 1 = differ, 2 = unusable input.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "manito/parte/parte.hh"

using namespace manito::parte;

int main(int argc, char** argv) {
  if (argc != 3) { std::fprintf(stderr, "usage: parte_cmp A B\n"); return 2; }
  ScanResult a = scan(argv[1]), b = scan(argv[2]);
  if (!a.header_ok || !b.header_ok) { std::fprintf(stderr, "bad part file\n"); return 2; }
  std::printf("A: %s\nB: %s\n", a.manifest.fingerprint.c_str(), b.manifest.fingerprint.c_str());
  if (!a.manifest.settings_diff(b.manifest).empty() || a.manifest.first_frame != b.manifest.first_frame ||
      a.hashes.size() != b.hashes.size()) {
    std::fprintf(stderr, "parts are not comparable\n");
    return 2;
  }
  size_t same = 0;
  for (size_t i = 0; i < a.hashes.size(); ++i) same += a.hashes[i] == b.hashes[i];
  std::printf("frames: %zu, identical hashes: %zu\n", a.hashes.size(), same);
  if (same == a.hashes.size()) { std::puts("IDENTICAL"); return 0; }
  std::vector<std::vector<uint8_t>> fa;
  std::string err;
  read_frames(argv[1], [&](int64_t, const std::vector<uint8_t>& px) { fa.push_back(px); return true; }, err);
  int maxd[4] = {0, 0, 0, 0};
  uint64_t diffpx = 0, px_total = 0;
  size_t i = 0;
  read_frames(argv[2], [&](int64_t, const std::vector<uint8_t>& px) {
    const auto& x = fa[i++];
    for (size_t p = 0; p < px.size(); p += 4) {
      bool d = false;
      for (int c = 0; c < 4; ++c) {
        const int v = std::abs(int(x[p + c]) - int(px[p + c]));
        maxd[c] = std::max(maxd[c], v);
        d |= v != 0;
      }
      diffpx += d;
      ++px_total;
    }
    return true;
  }, err);
  std::printf("max abs diff R=%d G=%d B=%d A=%d; differing pixels: %llu of %llu (%.4f %%)\n", maxd[0], maxd[1],
              maxd[2], maxd[3], (unsigned long long)diffpx, (unsigned long long)px_total,
              100.0 * double(diffpx) / double(px_total));
  return 1;
}
