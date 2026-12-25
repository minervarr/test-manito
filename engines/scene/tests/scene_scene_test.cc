// SPDX-License-Identifier: AGPL-3.0-or-later
#undef NDEBUG
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

#include "canvas.hh"
#include "manito/scene/scene.hh"

using namespace manito;
using namespace manito::scene;
static bool near(double a, double b, double e = 1e-6) { return std::fabs(a - b) < e; }

// A scene that exercises every animation kind.
struct TestScene : Scene {
  MobPtr sq, arc, text;
  void construct() override {
    sq = make_square(2.0, scene::palette::WHITE, scene::palette::BLUE_D, 0.35);
    sq->move_to({1, 1});
    arc = make_arc({0, 0}, 1.0, 0.0, 1.5707963267948966, scene::palette::GOLD);
    text = make_glyph_group({path::rectangle(0, 0, 1, 1), path::rectangle(2, 0, 3, 1)},
                            scene::palette::WHITE);
    play({fade_in(sq, 0.8)}, 1.0);
    play({create(arc)}, 1.0);
    play({write(text)}, 2.0);
    play({camera_to(&camera, camera.width, camera.center, 4.0, {1, 1})}, 1.0);
    play({fade_out(sq)}, 1.0);
    wait(1.0);
  }
};

int main() {
  // ---- layout helpers ----
  MobPtr s = make_square(2.0, scene::palette::WHITE, scene::palette::WHITE, 1.0);
  s->move_to({1, 1});
  assert(near(s->center().x, 1) && near(s->center().y, 1) && near(s->width(), 2));
  s->set_height(4.0);
  assert(near(s->width(), 4) && near(s->center().x, 1));
  MobPtr below = make_square(1.0, scene::palette::WHITE, scene::palette::WHITE, 0);
  below->next_to({0, 0}, {0, 1}, 0.5);  // sits above (0,0) with a 0.5 gap
  assert(near(below->bounds().min.y, 0.5) && near(below->center().x, 0));

  // ---- camera mapping ----
  Camera cam;
  cam.aspect = 2.0;
  cam.width = 10;
  cam.center = {1, 1};
  assert(near(cam.height(), 5));
  path::Vec2 px = cam.to_pixel({1, 1}, 1000, 500);
  assert(near(px.x, 500) && near(px.y, 250));
  px = cam.to_pixel({6, 3.5}, 1000, 500);  // right-top corner of the frame
  assert(near(px.x, 1000) && near(px.y, 0));
  assert(near(cam.bottom().y, -1.5));

  // ---- timeline of a whole scene ----
  TestScene sc;
  sc.build(1600, 900);
  assert(near(sc.camera.aspect, 16.0 / 9.0));
  assert(sc.duration() == anim::seconds(7.0));
  // Manim rounds each play up to whole frames: 0.72 s at 60 fps -> 44 frames.
  struct Q : Scene {
    void construct() override {
      MobPtr m = make_square(1, scene::palette::WHITE, scene::palette::WHITE, 1);
      for (int i = 0; i < 10; ++i) play({create(m)}, 0.72);
    }
  } q;
  q.build(1920, 1080, 60);
  assert(q.duration() == anim::frame_time(440, 60));
  Q q30;
  q30.build(1920, 1080, 30);  // 0.72 s at 30 fps -> 22 frames each
  assert(q30.duration() == anim::frame_time(220, 30));

  auto frame = [&](double sec) {
    std::vector<float> curves, shapes;
    Canvas cv(curves, 1600, 900, 0, 0, 0, 0);
    cv.useShapes(&shapes);
    sc.render(anim::seconds(sec), cv, 1600, 900);
    return std::make_pair(curves.size() / 20, shapes.size() / (14 * 6));
  };
  // Before anything: only the background rect.
  auto f0 = frame(0.0);
  std::fprintf(stderr, "f0 curves=%zu shapes=%zu\n", f0.first, f0.second);
  assert(f0.second == 1 && f0.first == 0);
  assert(near(sc.sq->t.opacity, 0.0) && near(sc.sq->t.scale, 0.8));
  // Mid fade-in: opacity strictly between, scale grows.
  frame(0.5);
  assert(sc.sq->t.opacity > 0.4 && sc.sq->t.opacity < 0.6);
  assert(near(sc.sq->t.scale, 0.9, 1e-3));
  // After it, before Create: square fully there, arc not drawn.
  auto f1 = frame(1.0);
  assert(near(sc.sq->t.opacity, 1.0) && near(sc.arc->t.draw_b, 0.0));
  assert(f1.second >= 3);   // background + fill + outline
  // Mid Create (smooth rate): half way is still half.
  frame(1.5);
  assert(near(sc.arc->t.draw_b, 0.5, 1e-9));
  // Write: at 2.0 nothing yet; at the end the fill is full and the outline gone.
  frame(2.0);
  assert(near(sc.text->children[0]->t.fill_mul, 0.0));
  frame(3.0);
  const double fm = sc.text->children[0]->t.fill_mul;
  assert(fm > 0.0 && fm < 1.0 + 1e-9);
  frame(4.0);
  for (const MobPtr& c : sc.text->children) {
    assert(near(c->t.fill_mul, 1.0) && near(c->t.stroke_mul, 0.0));
  }
  // Camera tween ends at the target; the start is the construct-time value.
  frame(4.0);
  assert(near(sc.camera.width, 8.0 * 16.0 / 9.0, 1e-9));
  frame(5.0);
  assert(near(sc.camera.width, 4.0) && near(sc.camera.center.x, 1));
  // Random access: going back in time restores the earlier state exactly.
  frame(1.5);
  assert(near(sc.arc->t.draw_b, 0.5, 1e-9));
  assert(near(sc.camera.width, 8.0 * 16.0 / 9.0, 1e-9));
  assert(near(sc.sq->t.opacity, 1.0));
  // FadeOut at the end.
  frame(6.5);
  assert(near(sc.sq->t.opacity, 0.0));
  // Updaters are never paused: Manim reverts a mobject to its default stroke
  // width while it is animated, which makes lines change thickness when an
  // animation starts and ends. Manito keeps the width constant on screen.
  // The result is a pure function of time (seek back and forth).
  struct U : Scene {
    MobPtr sq, arc;
    void construct() override {
      sq = make_square(1, scene::palette::WHITE, scene::palette::WHITE, 1);
      arc = make_arc({0, 0}, 1.0, 0.0, 1.5, scene::palette::GOLD);
      add_updater(sq, [this] { sq->set_stroke_width(7.0); });
      add_updater(arc, [this] { arc->set_stroke_width(7.0); });
      play({fade_in(sq)}, 1.0);
      play({create(arc)}, 1.0);
      play({camera_to(&camera, camera.width, camera.center, 5.0, {0, 0})}, 1.0);
    }
  } u;
  u.build(1920, 1080, 60);
  auto at = [&](double sec) {
    std::vector<float> c, sh;
    Canvas cv(c, 1920, 1080, 0, 0, 0, 0);
    cv.useShapes(&sh);
    u.render(anim::seconds(sec), cv, 1920, 1080);
  };
  at(0.5);  assert(near(u.sq->style.stroke_width, 7.0));    // during FadeIn
  at(1.5);  assert(near(u.arc->style.stroke_width, 7.0));   // during Create: no pop to the default
  at(2.5);  assert(near(u.arc->style.stroke_width, 7.0));   // afterwards
  at(0.0);  assert(near(u.arc->style.stroke_width, 7.0));   // seeking back changes nothing

  // shift(): an offset animation. The start is explicit, so chained shifts pass
  // the previous end; random access and the renderer both honour the offset.
  struct Sh : Scene {
    MobPtr m;
    void construct() override {
      m = make_square(1, scene::palette::WHITE, scene::palette::WHITE, 1);
      add(m);
      play({shift(m, {2, 0})}, 1.0);
      play({shift(m, {2, 3}, {2, 0})}, 1.0);
    }
  } sh;
  sh.build(1920, 1080, 60);
  auto shapes_at = [&](double sec) {
    std::vector<float> c, v;
    Canvas cv(c, 1920, 1080, 0, 0, 0, 0);
    cv.useShapes(&v);
    sh.render(anim::seconds(sec), cv, 1920, 1080);
    return v;
  };
  const auto s0 = shapes_at(0.0);
  assert(near(sh.m->t.shift.x, 0) && near(sh.m->t.shift.y, 0));
  const auto s1 = shapes_at(1.0);
  assert(near(sh.m->t.shift.x, 2) && near(sh.m->t.shift.y, 0));
  assert(s0.size() == s1.size() && s0 != s1);  // the rectangle moved on screen
  shapes_at(0.5);  // rate smooth(0.5) = 0.5
  assert(near(sh.m->t.shift.x, 1.0, 1e-9));
  shapes_at(1.5);
  assert(near(sh.m->t.shift.x, 2) && near(sh.m->t.shift.y, 1.5, 1e-9));
  shapes_at(2.0);
  assert(near(sh.m->t.shift.x, 2) && near(sh.m->t.shift.y, 3));
  shapes_at(0.5);  // seeking back
  assert(near(sh.m->t.shift.x, 1.0, 1e-9) && near(sh.m->t.shift.y, 0));
  return 0;
}
