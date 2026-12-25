// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include "manito/anim/timeline.hh"
#include "manito/render/frame_renderer.hh"
#include "manito/scenes/registry.hh"
#include "test_util.hh"

namespace ptest {
constexpr int kW = 160, kH = 90, kFps = 15;
constexpr int64_t kFrames = 45;
inline manito::parte::RenderPlan tiny_plan(int k, int n, const std::string& out) {
  manito::parte::RenderPlan p;
  p.scene_name = "FibonacciShort";
  p.width = kW; p.height = kH; p.fps = kFps; p.frame_limit = kFrames;
  p.part_k = k; p.part_n = n; p.out_path = out;
  return p;
}
// Hashes of a single-shot render of the same frames; returns false without a GPU.
inline bool single_shot_hashes(std::vector<std::string>& out) {
  try {
    auto sc = manito::scenes::make_scene("FibonacciShort");
    sc->build(kW, kH, kFps);
    manito::render::FrameRenderer fr(kW, kH);
    manito::render::Frame frame;
    for (int64_t i = 0; i < kFrames; ++i) {
      const auto t = manito::anim::frame_time(i, kFps);
      if (!fr.render([&](Canvas& c) { sc->render(t, c, kW, kH); }, frame)) return false;
      out.push_back(manito::parte::sha256_hex(
          std::string_view(reinterpret_cast<const char*>(frame.rgba.data()), frame.rgba.size())));
    }
    return true;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "skip (no GPU): %s\n", e.what());
    return false;
  }
}
}  // namespace ptest
