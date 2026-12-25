// SPDX-License-Identifier: AGPL-3.0-or-later
// Format basics without a GPU: SHA-256 vectors, even split, manifest round trip,
// write/read, torn tail truncation, deterministic bytes.
#include "test_util.hh"
using namespace manito::parte;
using namespace ptest;

int main() {
  assert(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  assert(sha256_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

  int64_t f, e, sum = 0;
  for (int k = 1; k <= 7; ++k) { split_range(100, k, 7, f, e); assert(f == sum && e - f >= 14 && e - f <= 15); sum = e; }
  assert(sum == 100);

  Manifest m = fake_manifest("S", 2, 3, 10);
  Manifest back;
  assert(Manifest::parse(m.serialize(), back) && back.serialize() == m.serialize());

  const std::string dir = tmpdir("format");
  const std::string a = write_fake_part(dir, m);
  ScanResult s = scan(a);
  assert(s.header_ok && s.error.empty() && s.hashes.size() == size_t(m.frame_count()) && s.valid_bytes == s.file_bytes);
  auto f0 = fake_frame(16, 8, int(m.first_frame));
  assert(s.hashes[0] == sha256_hex(std::string_view(reinterpret_cast<const char*>(f0.data()), f0.size())));

  // Same input, same bytes (deterministic).
  fs::create_directories(dir + "/b");
  const std::string b = write_fake_part(dir + "/b", m);
  assert(slurp(a) == slurp(b));

  // Torn tail: cut inside the last record, resume, same bytes again.
  auto bytes = slurp(a);
  spit(b, bytes.data(), bytes.size() - 5);
  s = scan(b);
  assert(s.header_ok && !s.error.empty() && s.hashes.size() + 1 == size_t(m.frame_count()));
  PartWriter w;
  int64_t resumed = 0;
  std::string err;
  assert(w.open(b, m, resumed, err) && resumed == m.frame_count() - 1);
  auto fl = fake_frame(16, 8, int(m.end_frame - 1));
  assert(w.append(fl.data(), fl.size(), err));
  w.close();
  assert(slurp(a) == slurp(b));

  // A resume with a different manifest is refused, never overwritten.
  PartWriter w2;
  Manifest other = fake_manifest("S", 2, 3, 10, "vendor=0xOTHER");
  assert(!w2.open(b, other, resumed, err));
  // A file that is not a part is refused.
  spit(dir + "/junk", bytes.data() + 100, 200);
  assert(!w2.open(dir + "/junk", m, resumed, err));
  fs::remove_all(dir);
  std::puts("parte_format_test ok");
  return 0;
}
