// SPDX-License-Identifier: AGPL-3.0-or-later
// manito [-q l|m|h|p|k] [--res WxH] [--fps N] [-o out.mp4] [--master]
//        [--encoder auto|nvenc|x265|x264] [--crf N]
//        [--png out.png --at SECONDS] [--png-dir DIR] [--list] SceneName
//        [--gpu nvidia|intel|amd|default|FILE.json]   (or env MANITO_GPU)
//        [-j N]   N worker processes render interleaved frames, one encode
// manito render --parte K/N [-q ..] [-o base] SceneName   -> base.parteK-of-N.manitoparte
// manito unir PART... [-o out.mp4] [--master] [--encoder ..] [--allow-mixed]
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include <cerrno>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "manito/anim/timeline.hh"
#include "manito/parte/parte.hh"
#include "manito/tex/exact_coverage.hh"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include "manito/anim/profile.hh"
#include "manito/render/frame_renderer.hh"
#include "manito/tex/exact_coverage.hh"
#include "exact_gpu.hh"
#include "manito/scenes/registry.hh"
#include "manito/video/video.hh"

using namespace manito;

namespace {

// Hands finished frames to a thread that writes them to ffmpeg, so the next
// frame renders while the pipe drains. Two buffers; order is preserved.
class AsyncWriter {
 public:
  explicit AsyncWriter(video::VideoWriter& vw) : vw_(vw), th_([this] { run(); }) {}
  ~AsyncWriter() { finish(); }
  // Takes the pixels by swapping (the caller's vector becomes a free buffer).
  bool push(std::vector<std::uint8_t>& px) {
    std::unique_lock<std::mutex> lk(m_);
    cv_.wait(lk, [&] { return q_.size() < 2 || failed_; });
    if (failed_) return false;
    if (spare_.empty()) spare_.emplace_back();
    q_.emplace_back();
    q_.back().swap(px);
    px.swap(spare_.back());
    spare_.pop_back();
    cv_.notify_all();
    return true;
  }
  bool finish() {  // drains the queue, joins; true when every write succeeded
    { std::lock_guard<std::mutex> lk(m_); done_ = true; }
    cv_.notify_all();
    if (th_.joinable()) th_.join();
    return !failed_;
  }
  bool failed() const { return failed_; }

 private:
  void run() {
    for (;;) {
      std::vector<std::uint8_t> px;
      {
        std::unique_lock<std::mutex> lk(m_);
        cv_.wait(lk, [&] { return !q_.empty() || done_; });
        if (q_.empty()) return;
        px.swap(q_.front());
        q_.pop_front();
        cv_.notify_all();
      }
      const bool ok = vw_.write(px.data(), px.size());
      std::lock_guard<std::mutex> lk(m_);
      spare_.push_back(std::move(px));
      if (!ok) { failed_ = true; cv_.notify_all(); }
    }
  }
  video::VideoWriter& vw_;
  std::mutex m_;
  std::condition_variable cv_;
  std::deque<std::vector<std::uint8_t>> q_;
  std::vector<std::vector<std::uint8_t>> spare_;
  bool done_ = false;
  std::atomic<bool> failed_{false};
  std::thread th_;
};
void usage() {
  std::fprintf(stderr,
      "usage: manito [-q l|m|h|p|k] [--res WxH] [--fps N] [--plain-text] [-o out.mp4]\n"
      "              [--master] [--encoder auto|nvenc|x265|x264] [--crf N (x264 only)]\n"
      "              [--png out.png --at SECONDS] [--png-dir DIR] [--list] SceneName\n"
      "              [--gpu nvidia|intel|amd|default|FILE.json]   (or env MANITO_GPU)\n"
      "              [-j N]   render with N worker processes (default 1)\n"
      "       manito render --parte K/N [options] SceneName   (writes OUT.parteK-of-N%s)\n"
      "       manito unir PART... [-o out.mp4] [--master] [--encoder ..] [--allow-mixed]\n"
      "       (render and unir also answer to: --part, join)\n", parte::kExtension);
}

// Picks one Vulkan driver (ICD) so the frames come from a known GPU. Must run
// before anything touches Vulkan. Empty = keep the loader's default order.
bool select_gpu(std::string want) {
  // Default: the NVIDIA GPU when its driver is installed and a display exists
  // (its driver has no headless surface; Manito renders through an unmapped
  // X11 window). Measured 2026-12-19, Fibonacci -q h: NVIDIA 19.9 s vs Intel
  // 46.1 s. "--gpu default" keeps the loader's own order.
  if (want.empty()) {
    const bool display = std::getenv("DISPLAY") != nullptr;
    for (const char* dir : {"/usr/share/vulkan/icd.d/", "/etc/vulkan/icd.d/"})
      if (display && std::filesystem::exists(std::string(dir) + "nvidia_icd.json")) want = "nvidia";
    if (want.empty()) return true;
  }
  if (want == "default") return true;
  static const char* names[][2] = {{"intel", "intel_icd.json"}, {"nvidia", "nvidia_icd.json"},
                                   {"amd", "radeon_icd.json"}, {"radeon", "radeon_icd.json"},
                                   {"nouveau", "nouveau_icd.json"}, {"cpu", "lvp_icd.json"},
                                   {"lavapipe", "lvp_icd.json"}};
  std::string file = want;
  for (auto& n : names)
    if (want == n[0]) {
      file.clear();
      for (const char* dir : {"/usr/share/vulkan/icd.d/", "/etc/vulkan/icd.d/", "/usr/local/share/vulkan/icd.d/"})
        if (std::filesystem::exists(std::string(dir) + n[1])) { file = std::string(dir) + n[1]; break; }
      if (file.empty()) { std::fprintf(stderr, "no Vulkan driver file for --gpu %s\n", want.c_str()); return false; }
    }
  if (!std::filesystem::exists(file)) { std::fprintf(stderr, "--gpu: %s not found\n", file.c_str()); return false; }
  setenv("VK_DRIVER_FILES", file.c_str(), 1);
  setenv("VK_ICD_FILENAMES", file.c_str(), 1);
  return true;
}

bool parse_parte(const std::string& s, int& k, int& n) {
  return std::sscanf(s.c_str(), "%d/%d", &k, &n) == 2 && n >= 1 && k >= 1 && k <= n;
}

int run_unir(const std::vector<std::string>& parts, std::string out, bool master, video::Encoder encoder,
             int crf, bool allow_mixed) {
  using namespace manito;
  parte::JoinInfo info;
  parte::JoinOptions jo;
  jo.allow_mixed = allow_mixed;
  std::string err;
  if (!parte::verify_parts(parts, jo, info, err)) { std::fprintf(stderr, "unir: %s\n", err.c_str()); return 1; }
  const parte::Manifest& m = info.first;
  if (out.empty()) out = m.scene_name + ".mp4";
  std::printf("%s: %dx%d @ %d fps, %lld frames, %d parts verified\n", m.scene_name.c_str(), m.width, m.height,
              m.fps, (long long)m.total_frames, m.part_n);
  for (const std::string& f : info.fingerprints) std::printf("renderer: %s\n", f.c_str());
  if (info.fingerprints.size() > 1) std::printf("warning: parts mix %zu different renderers (--allow-mixed)\n", info.fingerprints.size());
  video::VideoWriter vw;
  video::VideoOptions o;
  o.width = m.width; o.height = m.height; o.fps = m.fps; o.crf = crf;
  o.master = master; o.encoder = encoder;
  if (!vw.open(out, o, err)) { std::fprintf(stderr, "ffmpeg: %s\n", err.c_str()); return 1; }
  std::printf("encoder: %s\n", vw.encoder_name().c_str());
  bool ok = parte::join_parts(parts, jo, info, [&](const parte::Manifest&, int64_t i, const std::vector<uint8_t>& px) {
    if (i % 30 == 0) { std::printf("\r  frame %lld/%lld", (long long)(i + 1), (long long)m.total_frames); std::fflush(stdout); }
    return vw.write(px.data(), px.size());
  }, err);
  std::printf("\n");
  std::string cerr;
  if (!vw.close(cerr) && ok) { err = cerr; ok = false; }
  if (!ok) { std::fprintf(stderr, "unir: %s\n", err.c_str()); return 1; }
  std::printf("wrote %s\n", out.c_str());
  return 0;
}


// -j N: N worker processes, each a full renderer (own Vulkan device) that draws
// the frames f = K-1, K-1+N, ... (`--stripe K/N`, internal) and writes them raw
// to a pipe. This process reads frame f from pipe f mod N, so the order is the
// serial order, the pipes give back-pressure (memory stays at a few frames) and
// one encoder sees exactly the pixels of a serial render. Frames are a pure
// function of time, hence the output equals `-j 1` (test parallel_render).
// Parts files (docs/parte.tex) were tried first: hashing and zlib on both sides
// plus two verification passes cost more than the rendering they parallelise
// (ROADMAP, phase log).
bool read_full(int fd, uint8_t* p, size_t n) {
  while (n > 0) {
    const ssize_t r = read(fd, p, n);
    if (r < 0 && errno == EINTR) continue;
    if (r <= 0) return false;
    p += r; n -= (size_t)r;
  }
  return true;
}

int run_parallel(int jobs, const std::vector<std::string>& worker_args, const std::string& scene,
                 std::int64_t frames, int width, int height, int fps, const std::string& out, bool master,
                 video::Encoder encoder, int crf) {
  jobs = (int)std::min<std::int64_t>(jobs, frames);
  std::printf("rendering %lld frames with %d worker processes\n", (long long)frames, jobs);
  std::fflush(stdout);
  video::VideoWriter vw;
  video::VideoOptions o;
  std::string err;
  o.width = width; o.height = height; o.fps = fps; o.crf = crf; o.master = master; o.encoder = encoder;
  if (!vw.open(out, o, err)) { std::fprintf(stderr, "ffmpeg: %s\n", err.c_str()); return 1; }
  std::printf("encoder: %s\n", vw.encoder_name().c_str());

  std::vector<pid_t> pids;
  std::vector<int> rd;  // read ends, one per worker
  bool ok = true;
  for (int k = 1; k <= jobs && ok; ++k) {
    int fd[2];
    if (pipe2(fd, O_CLOEXEC) != 0) { ok = false; break; }
    fcntl(fd[0], F_SETPIPE_SZ, 1 << 20);
    std::vector<std::string> a = {"manito", "render", "--stripe", std::to_string(k) + "/" + std::to_string(jobs)};
    a.insert(a.end(), worker_args.begin(), worker_args.end());
    a.push_back(scene);
    std::vector<char*> argv;
    for (std::string& x : a) argv.push_back(x.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, fd[1], 1);  // the worker's stdout is its frame pipe
    pid_t pid;
    if (posix_spawn(&pid, "/proc/self/exe", &fa, nullptr, argv.data(), environ) != 0) ok = false;
    else { pids.push_back(pid); rd.push_back(fd[0]); }
    posix_spawn_file_actions_destroy(&fa);
    close(fd[1]);
    if (!ok) close(fd[0]);
  }
  std::vector<uint8_t> px((size_t)width * height * 4);
  const auto t0 = std::chrono::steady_clock::now();
  for (std::int64_t f = 0; ok && f < frames; ++f) {
    if (!read_full(rd[(size_t)(f % jobs)], px.data(), px.size())) {
      std::fprintf(stderr, "\nerror: render worker %d stopped at frame %lld\n", (int)(f % jobs) + 1, (long long)f);
      ok = false;
    } else if (!vw.write(px.data(), px.size())) {
      std::fprintf(stderr, "\nffmpeg pipe closed at frame %lld\n", (long long)f);
      ok = false;
    } else if (f % 30 == 0 || f + 1 == frames) {
      const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      std::printf("\r  frame %lld/%lld  %.1f fps", (long long)(f + 1), (long long)frames, (f + 1) / std::max(el, 1e-9));
      std::fflush(stdout);
    }
  }
  std::printf("\n");
  for (int fd : rd) close(fd);  // a worker still writing gets SIGPIPE and ends
  for (pid_t pid : pids) {
    int st = 0;
    if (waitpid(pid, &st, 0) < 0) ok = false;
    else if (ok && (!WIFEXITED(st) || WEXITSTATUS(st) != 0)) { std::fprintf(stderr, "error: a render worker failed\n"); ok = false; }
  }
  if (!vw.close(err) && ok) { std::fprintf(stderr, "ffmpeg: %s\n", err.c_str()); ok = false; }
  if (!ok) return 1;
  std::printf("wrote %s\n", out.c_str());
  return 0;
}
}  // namespace

// One frame: the canvas draw, then (Exact text) the glyphs composited from their exact coverage.
// `gpu` is the Exact rasterizer on the renderer's device, or null for the CPU model.
bool render_frame(render::FrameRenderer& fr, vfe::exact::Rasterizer* gpu, scene::Scene& sc, bool exact,
                  anim::Tick t, int width, int height, render::Frame& out) {
  if (!fr.render([&](Canvas& c) { sc.render(t, c, width, height); }, out)) return false;
  if (!exact) return true;
  std::vector<tex::PixelGlyph> pg;
  for (const scene::ExactGlyph& g : sc.exact_glyphs())
    pg.push_back({g.px, (float)g.color.r, (float)g.color.g, (float)g.color.b, (float)g.alpha});
  return tex::composite_exact(out.rgba.data(), (int)out.width, (int)out.height, pg, gpu);
}

int main(int argc, char** argv) {
  using namespace manito;
  int width = 1920, height = 1080, fps = 60, crf = 18, jobs = 1;
  bool master = false;
  video::Encoder encoder = video::Encoder::Auto;
  std::string out, png, png_dir, scene_name;
  double at = -1;
  bool list = false, allow_mixed = false, is_unir = false;
  std::string parte_arg, stripe_arg, gpu, quality_name = "custom";
  long long frame_limit = -1;
  bool exact_text = true;  // default: glyphs through the font engine's Exact coverage; --plain-text turns it off
  std::vector<std::string> positionals;
  if (const char* g = std::getenv("MANITO_GPU")) gpu = g;
  int first_arg = 1;
  if (argc > 1) {
    const std::string c = argv[1];
    if (c == "render") first_arg = 2;
    else if (c == "unir" || c == "join") { first_arg = 2; is_unir = true; }
  }
  for (int i = first_arg; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "-q") {
      const video::Quality* q = video::find_quality(next());
      if (!q) { std::fprintf(stderr, "unknown quality (use l, m, h, p or k)\n"); return 2; }
      width = q->width; height = q->height; fps = q->fps; quality_name = q->name;
    } else if (a == "--res") {
      if (std::sscanf(next(), "%dx%d", &width, &height) != 2) { usage(); return 2; }
    } else if (a == "--fps") fps = std::atoi(next());
    else if (a == "--crf") crf = std::atoi(next());
    else if (a == "--master") master = true;
    else if (a == "--encoder") {
      if (!video::parse_encoder(next(), encoder)) { usage(); return 2; }
    }
    else if (a == "-o") out = next();
    else if (a == "--exact-text") exact_text = true;  // the default; kept so old command lines work
    else if (a == "--plain-text") exact_text = false;
    else if (a == "--png") png = next();
    else if (a == "--at") at = std::atof(next());
    else if (a == "--png-dir") png_dir = next();
    else if (a == "--list") list = true;
    else if (a == "--parte" || a == "--part") parte_arg = next();
    else if (a == "--stripe") stripe_arg = next();  // internal: worker of -j
    else if (a == "--gpu") gpu = next();
    else if (a == "--frames") frame_limit = std::atoll(next());
    else if (a == "-j" || (a.size() > 2 && a.compare(0, 2, "-j") == 0)) {
      jobs = a == "-j" ? std::atoi(next()) : std::atoi(a.c_str() + 2);
      if (jobs < 1) { std::fprintf(stderr, "-j wants N >= 1\n"); return 2; }
    }
    else if (a == "--allow-mixed") allow_mixed = true;
    else if (!a.empty() && a[0] != '-') { scene_name = a; positionals.push_back(a); }
    else { usage(); return 2; }
  }
  if (!select_gpu(gpu)) return 2;
  if (is_unir) {
    if (positionals.empty()) { usage(); return 2; }
    return run_unir(positionals, out, master, encoder, crf, allow_mixed);
  }
  if (list) {
    for (const auto& e : scenes::all_scenes()) std::printf("%s\n", e.name);
    return 0;
  }
  if (scene_name.empty() || width <= 0 || height <= 0 || fps <= 0) { usage(); return 2; }
  if (!parte_arg.empty()) {
    parte::RenderPlan plan;
    if (!parse_parte(parte_arg, plan.part_k, plan.part_n)) { std::fprintf(stderr, "--parte wants K/N with 1 <= K <= N\n"); return 2; }
    plan.scene_name = scene_name; plan.width = width; plan.height = height; plan.fps = fps;
    const video::Quality* q = video::find_quality(quality_name);
    plan.quality = (q && q->width == width && q->height == height && q->fps == fps) ? quality_name : "custom";
    plan.frame_limit = frame_limit;
    std::string base = out.empty() ? scene_name : out;
    if (base.size() > 4 && base.compare(base.size() - 4, 4, ".mp4") == 0) base.resize(base.size() - 4);
    plan.out_path = base + ".parte" + std::to_string(plan.part_k) + "-of-" + std::to_string(plan.part_n) + parte::kExtension;
    plan.on_device = [](const std::string& fp) { std::printf("renderer: %s\n", fp.c_str()); };
    const auto t0 = std::chrono::steady_clock::now();
    plan.progress = [&](int64_t done, int64_t total) {
      const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
      std::printf("\r  part %d/%d frame %lld/%lld  %.1f s", plan.part_k, plan.part_n, (long long)done, (long long)total, el);
      std::fflush(stdout);
    };
    std::string err;
    std::printf("%s part %d/%d -> %s\n", scene_name.c_str(), plan.part_k, plan.part_n, plan.out_path.c_str());
    if (!parte::render_part(plan, err)) { std::fprintf(stderr, "\nerror: %s\n", err.c_str()); return 1; }
    std::printf("\nwrote %s\n", plan.out_path.c_str());
    return 0;
  }
  std::unique_ptr<scene::Scene> sc = scenes::make_scene(scene_name);
  if (!sc) { std::fprintf(stderr, "unknown scene '%s' (try --list)\n", scene_name.c_str()); return 2; }
  if (out.empty() && png.empty() && png_dir.empty()) out = scene_name + ".mp4";

  try {
    sc->build(width, height, fps);
    const anim::Tick total = sc->duration();
    std::int64_t frames = anim::frame_count(total, fps);
    if (frame_limit >= 0) frames = std::min<std::int64_t>(frames, frame_limit);
    if (stripe_arg.empty())
      std::printf("%s: %dx%d @ %d fps, %.2f s, %lld frames\n", scene_name.c_str(), width, height,
                  fps, anim::to_seconds(total), static_cast<long long>(frames));

    if (!stripe_arg.empty()) {  // internal worker of -j: raw frames K-1, K-1+N, ... to stdout
      int k = 0, n = 0;
      if (!parse_parte(stripe_arg, k, n)) return 2;
      render::FrameRenderer wr(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
      render::Frame wf;
      sc->set_exact_text(exact_text);
      vfe::exact::Rasterizer wgpu;  // destroyed before `wr`
      const bool wgpu_on = exact_text && wr.init_exact_gpu(wgpu);
      for (std::int64_t f = k - 1; f < frames; f += n) {
        const anim::Tick t = anim::frame_time(f, fps);
        if (!render_frame(wr, wgpu_on ? &wgpu : nullptr, *sc, exact_text, t, width, height, wf)) return 1;
        const uint8_t* p = wf.rgba.data();
        size_t left = wf.rgba.size();
        while (left > 0) {
          const ssize_t w = write(1, p, left);
          if (w < 0 && errno == EINTR) continue;
          if (w <= 0) return 1;
          p += w; left -= (size_t)w;
        }
      }
      return 0;
    }

    if (jobs > 1 && !out.empty() && png.empty() && png_dir.empty() && frames > 0) {
      std::vector<std::string> wa;
      if (quality_name != "custom") { wa.push_back("-q"); wa.push_back(quality_name); }
      if (!exact_text) wa.push_back("--plain-text");
      wa.push_back("--res"); wa.push_back(std::to_string(width) + "x" + std::to_string(height));
      wa.push_back("--fps"); wa.push_back(std::to_string(fps));
      if (frame_limit >= 0) { wa.push_back("--frames"); wa.push_back(std::to_string(frame_limit)); }
      return run_parallel(jobs, wa, scene_name, frames, width, height, fps, out, master, encoder, crf);
    }
    if (jobs > 1) std::fprintf(stderr, "note: -j only applies to video output; rendering serially\n");

    render::FrameRenderer fr(static_cast<uint32_t>(width), static_cast<uint32_t>(height));
    std::printf("device: %s\nrenderer: %s\n", fr.device_name().c_str(), fr.fingerprint().c_str());
    render::Frame frame;
    sc->set_exact_text(exact_text);
    vfe::exact::Rasterizer exact_gpu;  // destroyed before `fr` (declared after it)
    bool exact_on_gpu = false;
    if (exact_text) {
      std::string why;
      exact_on_gpu = fr.init_exact_gpu(exact_gpu, &why);
      std::printf("exact text: %s%s%s\n", exact_on_gpu ? "GPU (vk_compute on the renderer's device)" : "CPU model",
                  exact_on_gpu ? "" : " - ", exact_on_gpu ? "" : why.c_str());
      if (exact_on_gpu)  // true only when the renderer's device has bufferDeviceAddress
        std::printf("exact text: device output (bufferDeviceAddress) %s\n", exact_gpu.deviceOutputAvailable() ? "yes" : "no");
    }
    auto draw_at = [&](anim::Tick t) {
      bool ok = render_frame(fr, exact_on_gpu ? &exact_gpu : nullptr, *sc, exact_text, t, width, height, frame);
      if (profile::enabled()) {  // callback = scene eval + path work + emission (timed inside)
        profile::add(profile::GpuDraw, fr.last_timing().draw_ns);
        profile::add(profile::Readback, fr.last_timing().readback_ns);
        if (fr.last_timing().reused) ++profile::reused();
      }
      return ok;
    };

    if (!png.empty()) {  // a single frame
      const double sec = at >= 0 ? at : 0.0;
      if (!draw_at(anim::seconds(sec)) || !render::write_png(png, frame)) {
        std::fprintf(stderr, "failed to render %s\n", png.c_str());
        return 1;
      }
      std::printf("wrote %s (t=%.3f s)\n", png.c_str(), sec);
      return 0;
    }

    video::VideoWriter vw;
    std::string err;
    if (!out.empty()) {
      video::VideoOptions o;
      o.width = width; o.height = height; o.fps = fps; o.crf = crf;
      o.master = master; o.encoder = encoder;
      if (!vw.open(out, o, err)) { std::fprintf(stderr, "ffmpeg: %s\n", err.c_str()); return 1; }
      std::printf("encoder: %s\n", vw.encoder_name().c_str());
    }
    if (!png_dir.empty()) std::filesystem::create_directories(png_dir);

    std::unique_ptr<AsyncWriter> aw;
    if (!out.empty()) aw = std::make_unique<AsyncWriter>(vw);
    const auto t0 = std::chrono::steady_clock::now();
    for (std::int64_t f = 0; f < frames; ++f) {
      if (!draw_at(anim::frame_time(f, fps))) { std::fprintf(stderr, "frame %lld failed\n", (long long)f); return 1; }
      if (!png_dir.empty()) {
        char name[64];
        std::snprintf(name, sizeof name, "frame_%05lld.png", (long long)f);
        render::write_png((std::filesystem::path(png_dir) / name).string(), frame);
      }
      if (aw) {
        const std::int64_t t_w = profile::enabled() ? profile::now() : 0;
        const bool pushed = aw->push(frame.rgba);  // blocks only when the writer is 2 frames behind
        if (t_w) profile::add(profile::Write, profile::now() - t_w);  // = time main waits for ffmpeg
        if (!pushed) { std::fprintf(stderr, "ffmpeg pipe closed at frame %lld\n", (long long)f); return 1; }
      }
      if (f % 30 == 0 || f + 1 == frames) {
        const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("\r  frame %lld/%lld  %.1f fps", (long long)(f + 1), (long long)frames, (f + 1) / std::max(el, 1e-9));
        std::fflush(stdout);
      }
    }
    std::printf("\n");
    if (aw && !aw->finish()) { std::fprintf(stderr, "ffmpeg pipe closed while writing\n"); return 1; }
    profile::report(frames, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    if (!out.empty()) {
      if (!vw.close(err)) { std::fprintf(stderr, "ffmpeg: %s\n", err.c_str()); return 1; }
      std::printf("wrote %s\n", out.c_str());
    }
  } catch (const std::exception& e) {
    std::fprintf(stderr, "error: %s\n", e.what());
    return 1;
  }
  return 0;
}
