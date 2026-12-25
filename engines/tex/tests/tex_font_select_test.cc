// SPDX-License-Identifier: AGPL-3.0-or-later
// Font selection without fontconfig: the candidates are injected.
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "manito/tex/text.hh"

using namespace manito::tex;

int main() {
  // What `fc-match -s serif` returned on the machine where the title looked
  // monospaced: IPAMincho (dual width, CJK, still lists "en") came first.
  const FontCandidate ipa{"/usr/share/fonts/OTF/ipam.ttf", "IPAMincho", 90, "en|ja|de"};
  const FontCandidate mono{"/usr/share/fonts/TTF/DejaVuSansMono.ttf", "DejaVu Sans Mono", 100, "en|de"};
  const FontCandidate cell{"/usr/share/fonts/misc/term.pcf", "Terminus", 110, "en"};
  const FontCandidate cjk{"/usr/share/fonts/TTF/batang.ttf", "Baekmuk Batang", 0, "ko|ja"};
  const FontCandidate nolatin{"/usr/share/fonts/TTF/thai.ttf", "Thai Serif", 0, "th|lo"};
  const FontCandidate free_serif{"/usr/share/fonts/gnu-free/FreeSerif.otf", "FreeSerif", 0, "aa|en|fr"};
  const FontCandidate lib_serif{"/usr/share/fonts/liberation/LiberationSerif-Regular.ttf",
                                "Liberation Serif", 0, "en|de"};

  // Each unsuitable class is rejected on its own.
  assert(!font_candidate_ok(ipa));      // spacing=dual and CJK
  assert(!font_candidate_ok(mono));     // spacing=mono
  assert(!font_candidate_ok(cell));     // spacing=charcell
  assert(!font_candidate_ok(cjk));      // proportional but a CJK face
  assert(!font_candidate_ok(nolatin));  // no English coverage
  assert(!font_candidate_ok(FontCandidate{}));  // no path
  // A dual-width face is rejected even if its language list looks Latin only.
  assert(!font_candidate_ok(FontCandidate{"/x/y.ttf", "Y", 90, "en"}));
  assert(font_candidate_ok(free_serif));
  assert(font_candidate_ok(FontCandidate{"/x/z.ttf", "Z", 0, ""}));  // unknown lang is accepted

  // The first acceptable candidate wins; rejected ones before it are skipped.
  assert(select_font({ipa, mono, cjk, free_serif, lib_serif}) == free_serif.path);
  assert(select_font({mono, lib_serif, free_serif}) == lib_serif.path);
  // Only bad candidates: nothing is chosen (the caller falls back).
  assert(select_font({ipa, mono, cell, cjk, nolatin}).empty());
  assert(select_font({}).empty());

  // The real default is never one of the faces rejected above.
  const std::string d = default_font_path();
  if (d.empty()) { std::fprintf(stderr, "no system font, default check skipped\n"); return 0; }
  assert(d != ipa.path && d != mono.path && d != cjk.path);
  return 0;
}
