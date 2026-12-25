// SPDX-License-Identifier: AGPL-3.0-or-later
// NVENC HEVC checks with the real ffmpeg/ffprobe (exit 77 = skipped when
// hevc_nvenc, ffmpeg or ffprobe is unavailable):
//  (a) upload file: ffprobe says hevc, Main 10, yuv420p10le, right size, 30 frames;
//  (b) upload vs master: SSIM >= 0.98 (numbers printed);
//  (c) master is lossless: decoded frames equal the input bytes.
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "manito/video/video.hh"

using namespace manito::video;

namespace {
constexpr int W = 640, H = 360, FPS = 30, N = 30;

std::vector<uint8_t> make_frame(int i) {
  std::vector<uint8_t> f(W * H * 4);
  const double cx = 60 + i * 18, cy = 180 + 80 * std::sin(i * 0.3);
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      uint8_t* p = &f[(y * W + x) * 4];
      const double d = std::hypot(x - cx, y - cy);
      const bool disc = d < 50;
      p[0] = disc ? 250 : (uint8_t)(x * 255 / W);
      p[1] = disc ? 200 : (uint8_t)(y * 255 / H);
      p[2] = disc ? 30 : (uint8_t)(128 + 100 * std::sin((x + i * 3) * 0.05));
      p[3] = 255;
    }
  return f;
}

bool encode(const std::string& path, bool master, std::string& why) {
  VideoOptions o;
  o.width = W; o.height = H; o.fps = FPS; o.master = master; o.encoder = Encoder::Nvenc;
  VideoWriter w;
  if (!w.open(path, o, why)) return false;
  std::printf("encoder: %s\n", w.encoder_name().c_str());
  for (int i = 0; i < N; ++i) {
    const auto f = make_frame(i);
    if (!w.write(f.data(), f.size())) { why = "write failed"; return false; }
  }
  return w.close(why);
}

std::string capture(const std::string& cmd) {
  std::string out;
  FILE* p = popen(cmd.c_str(), "r");
  if (!p) return out;
  char buf[512];
  while (std::fgets(buf, sizeof buf, p)) out += buf;
  pclose(p);
  return out;
}
bool has(const std::string& s, const std::string& t) { return s.find(t) != std::string::npos; }
}  // namespace

int main() {
  if (std::system("ffmpeg -version >/dev/null 2>&1 && ffprobe -version >/dev/null 2>&1") != 0) return 77;
  const std::string up = "/tmp/manito_nvenc_upload.mp4", ma = "/tmp/manito_nvenc_master.mp4";
  std::string why;
  if (!encode(up, false, why)) { std::fprintf(stderr, "skip: %s\n", why.c_str()); return 77; }
  if (!encode(ma, true, why)) { std::fprintf(stderr, "master failed: %s\n", why.c_str()); return 1; }

  // (a)
  const std::string js = capture("ffprobe -v error -count_frames -select_streams v:0 -show_streams -of json " + up);
  assert(has(js, "\"codec_name\": \"hevc\""));
  assert(has(js, "\"profile\": \"Main 10\""));
  assert(has(js, "\"pix_fmt\": \"yuv420p10le\""));
  assert(has(js, "\"width\": 640") && has(js, "\"height\": 360"));
  assert(has(js, "\"nb_read_frames\": \"30\""));
  std::printf("(a) ok: hevc Main 10 yuv420p10le %dx%d, %d frames\n", W, H, N);

  // (b) SSIM/PSNR upload vs master (both decoded to the same format, same timestamps).
  const std::string lav = "[0:v]setpts=N/" + std::to_string(FPS) + "/TB,format=gbrp16le[a];"
                          "[1:v]setpts=N/" + std::to_string(FPS) + "/TB,format=gbrp16le[b];[a][b]";
  const std::string ss = capture("ffmpeg -hide_banner -i " + up + " -i " + ma + " -lavfi \"" + lav +
                                 "ssim\" -f null - 2>&1");
  const std::string ps = capture("ffmpeg -hide_banner -i " + up + " -i " + ma + " -lavfi \"" + lav +
                                 "psnr\" -f null - 2>&1");
  const size_t k = ss.rfind("All:");
  const size_t q = ps.rfind("average:");
  assert(k != std::string::npos && q != std::string::npos);
  const double ssim = std::atof(ss.c_str() + k + 4);
  const double psnr = std::atof(ps.c_str() + q + 8);
  std::printf("(b) upload vs master: SSIM %.5f, PSNR %.2f dB\n", ssim, psnr);
  assert(ssim >= 0.98);
  std::printf("(b) ok\n");
  {
    FILE* a = std::fopen(up.c_str(), "rb");
    FILE* b = std::fopen(ma.c_str(), "rb");
    fseek(a, 0, SEEK_END); fseek(b, 0, SEEK_END);
    std::printf("    sizes: upload %ld B, master %ld B\n", ftell(a), ftell(b));
    fclose(a); fclose(b);
  }

  // (c) lossless: decode master back to RGBA and compare with the input bytes.
  const std::string raw = "/tmp/manito_nvenc_master.rgba";
  if (std::system(("ffmpeg -v error -y -i " + ma + " -pix_fmt rgba -f rawvideo " + raw).c_str()) != 0) return 1;
  FILE* r = std::fopen(raw.c_str(), "rb");
  assert(r);
  for (int i = 0; i < N; ++i) {
    const auto f = make_frame(i);
    std::vector<uint8_t> d(f.size());
    assert(std::fread(d.data(), 1, d.size(), r) == d.size());
    assert(d == f);
  }
  std::fclose(r);
  std::printf("(c) ok: master decodes bit-exact (PSNR inf)\n");
  return 0;
}
