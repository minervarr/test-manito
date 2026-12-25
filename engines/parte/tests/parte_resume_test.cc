// SPDX-License-Identifier: AGPL-3.0-or-later
// (b) A part cut mid-frame resumes to exactly the bytes and hashes of an
// uninterrupted part.
#include "parte_gpu_common.hh"
using namespace manito::parte;
using namespace ptest;

int main() {
  const std::string dir = tmpdir("resume");
  std::string err;
  const std::string full = dir + "/full" + kExtension;
  try {
    if (!render_part(tiny_plan(2, 3, full), err)) {
      std::fprintf(stderr, "skip: %s\n", err.c_str());
      return 77;
    }
  } catch (...) { return 77; }
  const ScanResult ref = scan(full);
  assert(ref.header_ok && ref.error.empty() && ref.hashes.size() == 15);
  const auto bytes = slurp(full);

  // mid-manifest, mid-frame record, and the last byte lost.
  const size_t cut_points[3] = {20, bytes.size() / 3, bytes.size() - 1};
  for (size_t cut : cut_points) {
    const std::string p = dir + "/cut" + kExtension;
    spit(p, bytes.data(), cut);
    assert(render_part(tiny_plan(2, 3, p), err));
    ScanResult s = scan(p);
    assert(s.header_ok && s.error.empty() && s.hashes == ref.hashes);
    assert(slurp(p) == bytes);  // deterministic: identical bytes
  }
  // garbage appended after a good prefix is dropped too
  {
    const std::string p = dir + "/junk" + kExtension;
    auto b = bytes;
    b.resize(bytes.size() / 2);
    for (int i = 0; i < 1000; ++i) b.push_back(uint8_t(i * 31));
    spit(p, b.data(), b.size());
    assert(render_part(tiny_plan(2, 3, p), err));
    assert(slurp(p) == bytes);
  }
  // an already complete part is a no-op
  assert(render_part(tiny_plan(2, 3, full), err) && slurp(full) == bytes);
  std::puts("parte_resume_test ok");
  fs::remove_all(dir);
  return 0;
}
