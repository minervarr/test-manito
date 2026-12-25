// SPDX-License-Identifier: AGPL-3.0-or-later
// Shared helpers of the part tests.
#pragma once
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include <unistd.h>
#include <filesystem>
#include <string>
#include <vector>

#include "manito/parte/parte.hh"
#include "manito/parte/sha256.hh"

namespace ptest {
namespace fs = std::filesystem;

inline std::string tmpdir(const char* name) {
  fs::path d = fs::temp_directory_path() / (std::string("manito_") + name + "_" + std::to_string(::getpid()));
  fs::remove_all(d);
  fs::create_directories(d);
  return d.string();
}

// A fake frame (no GPU): deterministic from its seed.
inline std::vector<uint8_t> fake_frame(int w, int h, int seed) {
  std::vector<uint8_t> f(size_t(w) * h * 4);
  for (size_t i = 0; i < f.size(); i += 4) {
    f[i] = uint8_t((i / 4) % w * 3 + seed); f[i + 1] = uint8_t(seed * 7); f[i + 2] = uint8_t((i / 4) / w); f[i + 3] = 255;
  }
  return f;
}

inline manito::parte::Manifest fake_manifest(const std::string& scene, int k, int n, int64_t total,
                                             const std::string& fp = "vendor=0xTEST") {
  manito::parte::Manifest m;
  m.scene_name = scene;
  m.scene_hash = manito::parte::scene_hash(scene, 123456789);
  m.width = 16; m.height = 8; m.fps = 15; m.quality = "custom";
  m.total_frames = total; m.part_k = k; m.part_n = n;
  manito::parte::split_range(total, k, n, m.first_frame, m.end_frame);
  m.manito_version = manito::parte::manito_version();
  m.framework_version = manito::parte::framework_version();
  m.fingerprint = fp;
  return m;
}

// Writes a full synthetic part. `corrupt_frame` >= 0 flips one payload byte of that record.
inline std::string write_fake_part(const std::string& dir, const manito::parte::Manifest& m) {
  const std::string path = dir + "/p" + std::to_string(m.part_k) + manito::parte::kExtension;
  fs::remove(path);
  manito::parte::PartWriter w;
  int64_t resumed = 0;
  std::string err;
  assert(w.open(path, m, resumed, err));
  for (int64_t i = m.first_frame; i < m.end_frame; ++i) {
    auto f = fake_frame(m.width, m.height, int(i));
    assert(w.append(f.data(), f.size(), err));
  }
  return path;
}

inline std::vector<uint8_t> slurp(const std::string& p) {
  FILE* f = std::fopen(p.c_str(), "rb");
  assert(f);
  std::vector<uint8_t> v;
  uint8_t buf[65536];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) v.insert(v.end(), buf, buf + n);
  std::fclose(f);
  return v;
}
inline void spit(const std::string& p, const uint8_t* d, size_t n) {
  FILE* f = std::fopen(p.c_str(), "wb");
  assert(f && std::fwrite(d, 1, n, f) == n);
  std::fclose(f);
}
}  // namespace ptest
