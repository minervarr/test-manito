// SPDX-License-Identifier: AGPL-3.0-or-later
// unir must refuse bad sets of parts (no GPU needed: synthetic frames).
#include "test_util.hh"
using namespace manito::parte;
using namespace ptest;

static bool joins(const std::vector<std::string>& p, bool mixed, std::string& err) {
  JoinInfo info;
  JoinOptions o;
  o.allow_mixed = mixed;
  return verify_parts(p, o, info, err);
}

int main() {
  const std::string dir = tmpdir("reject");
  std::string err;
  std::vector<std::string> good;
  for (int k = 1; k <= 3; ++k) good.push_back(write_fake_part(dir, fake_manifest("A", k, 3, 10)));
  assert(joins(good, false, err));
  // order does not matter
  assert(joins({good[2], good[0], good[1]}, false, err));

  // (c) a part of another scene hash
  fs::create_directories(dir + "/x");
  std::vector<std::string> bad = good;
  bad[1] = write_fake_part(dir + "/x", fake_manifest("B", 2, 3, 10));
  assert(!joins(bad, false, err) && err.find("scene hash") != std::string::npos);
  assert(!joins(bad, true, err) && err.find("scene hash") != std::string::npos);  // --allow-mixed never mixes scenes

  // gap: part 2 missing
  assert(!joins({good[0], good[2]}, false, err) && err.find("missing part 2") != std::string::npos);
  // duplicate
  assert(!joins({good[0], good[0], good[2]}, false, err));

  // different GPU: refused, accepted with --allow-mixed
  Manifest mm = fake_manifest("A", 2, 3, 10, "vendor=0xOTHER");
  bad = good;
  bad[1] = write_fake_part(dir + "/x", mm);
  assert(!joins(bad, false, err) && err.find("--allow-mixed") != std::string::npos);
  assert(joins(bad, true, err));

  // different settings
  Manifest ms = fake_manifest("A", 2, 3, 10);
  ms.fps = 30;
  bad[1] = write_fake_part(dir + "/x", ms);
  assert(!joins(bad, true, err) && err.find("fps") != std::string::npos);

  // incomplete part
  auto bytes = slurp(good[1]);
  fs::create_directories(dir + "/y");
  const std::string cut = dir + "/y/cut" + kExtension;
  spit(cut, bytes.data(), bytes.size() - 7);
  bad = good; bad[1] = cut;
  assert(!joins(bad, true, err));

  // a flipped byte in a frame fails its hash (raw/zlib payload)
  auto flip = bytes;
  flip[flip.size() - 3] ^= 0x55;
  const std::string fl = dir + "/y/flip" + kExtension;
  spit(fl, flip.data(), flip.size());
  bad = good; bad[1] = fl;
  assert(!joins(bad, true, err));
  fs::remove_all(dir);
  std::puts("parte_reject_test ok");
  return 0;
}
