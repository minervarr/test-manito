// SPDX-License-Identifier: AGPL-3.0-or-later
// (a) 3 parts of a tiny scene, joined, equal a single-shot render frame by frame.
#include "parte_gpu_common.hh"
using namespace manito::parte;
using namespace ptest;

int main() {
  std::vector<std::string> ref;
  if (!single_shot_hashes(ref)) return 77;
  assert(ref.size() == size_t(kFrames));
  const std::string dir = tmpdir("join");
  std::vector<std::string> paths;
  std::string err;
  for (int k = 3; k >= 1; --k) {  // out of order on purpose
    paths.push_back(dir + "/p" + std::to_string(k) + kExtension);
    assert(render_part(tiny_plan(k, 3, paths.back()), err));
  }
  JoinInfo info;
  std::vector<std::string> joined;
  int64_t expect = 0;
  assert(join_parts(paths, JoinOptions{}, info, [&](const Manifest&, int64_t i, const std::vector<uint8_t>& px) {
    assert(i == expect++);
    joined.push_back(sha256_hex(std::string_view(reinterpret_cast<const char*>(px.data()), px.size())));
    return true;
  }, err));
  assert(joined == ref);
  assert(info.fingerprints.size() == 1);
  // the manifest hashes of each part are the same frames' hashes
  std::vector<std::string> from_files;
  for (int k = 1; k <= 3; ++k) {
    ScanResult s = scan(dir + "/p" + std::to_string(k) + kExtension);
    from_files.insert(from_files.end(), s.hashes.begin(), s.hashes.end());
  }
  assert(from_files == ref);
  std::printf("parte_join_test ok (%lld frames, %s)\n", (long long)kFrames, info.fingerprints[0].c_str());
  fs::remove_all(dir);
  return 0;
}
