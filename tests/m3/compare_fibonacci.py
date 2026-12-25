#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""M3 check: render FibonacciSpiral with Manito and compare decoded frames
against the Manim reference frames in tests/reference/.

Metric (same as the manual M3 check): both frames are reduced to half
resolution, d = sum over R,G,B of |a - b| (0..765) per pixel.
  mean(d)        must be <= MAX_MEAN
  share(d > 60)  must be <= MAX_BAD_SHARE
Also checks frame count and duration against the Manim values.
Manim is a reference, not a specification: the thresholds check that layout,
timing and colours agree. A deliberate improvement (ROADMAP decision D16) may
shift pixels; record it as a decision rather than loosening the thresholds.
Exit 77 when a needed tool or the reference frames are missing."""
import argparse, os, shutil, subprocess, sys, tempfile
import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
import frames

MAX_MEAN = 5.0         # measured 0.35 .. 2.67 on 2026-12-10 (16 frames)
MAX_BAD_SHARE = 0.010  # measured 0.00026 .. 0.0060
BAD_LEVEL = 60
REF_FRAMES = 1382

ap = argparse.ArgumentParser()
ap.add_argument("--manito", required=True, help="path to the manito CLI")
ap.add_argument("--reference", default=os.path.join(os.path.dirname(__file__), "..", "reference"))
ap.add_argument("--video", help="reuse an already rendered 1080p60 mp4")
a = ap.parse_args()

ffmpeg, ffprobe = shutil.which("ffmpeg"), shutil.which("ffprobe")
refs = [os.path.join(a.reference, frames.name(t)) for t in frames.TIMES]
if not (ffmpeg and ffprobe and os.path.exists(a.manito) and all(map(os.path.exists, refs))):
    print("skip: ffmpeg, manito or reference frames missing")
    sys.exit(77)

# The reference frames were rendered by Manim on a machine whose fontconfig
# serif was IPAMincho, so the digits are IPAMincho. Manito's own default font
# is a proportional Latin face now (it rejects IPAMincho: dual-width, CJK), so
# the check pins the reference face through MANITO_FONT. Without IPAMincho the
# glyph shapes cannot match and the check is skipped (measured 2026-12-19 with
# FreeSerif instead: 6 of 16 frames fail, mean up to 10.95).
def reference_font():
    fc = shutil.which("fc-match")
    if not fc:
        return None
    out = subprocess.run([fc, "-f", "%{family[0]}\t%{file}", "IPAMincho"],
                         capture_output=True, text=True).stdout.split("\t")
    return out[1] if len(out) == 2 and out[0] == "IPAMincho" and os.path.exists(out[1]) else None

def half(path):
    im = Image.open(path).convert("RGB")
    im = im.resize((im.width // 2, im.height // 2), Image.BOX)
    return np.asarray(im, dtype=np.int16)

font = os.environ.get("MANITO_FONT") or reference_font()
if not a.video and not font:
    print("skip: the reference frames use IPAMincho, which is not installed")
    sys.exit(77)
if font:
    os.environ["MANITO_FONT"] = font

with tempfile.TemporaryDirectory() as tmp:
    video = a.video
    if not video:
        video = os.path.join(tmp, "fib.mp4")
        # The reference frames are decoded from Manim's H.264 yuv420p file and the
        # thresholds were calibrated against the same H.264 path, so render with
        # --encoder x264 (the check is about rendering, not about the default
        # HEVC encoder). Measured 2026-12-19: HEVC upload fails t=18 s (mean 5.47)
        # and --master (exact RGB) too (5.28), because the reference itself carries
        # H.264 chroma loss that the exact frames do not share.
        subprocess.run([a.manito, "-q", "h", "--encoder", "x264", "-o", video, "FibonacciSpiral"],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    n = int(subprocess.check_output(
        [ffprobe, "-v", "error", "-count_frames", "-select_streams", "v:0",
         "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", video]).split()[0])
    ok = True
    if n != REF_FRAMES:
        print("FAIL frame count %d, expected %d" % (n, REF_FRAMES)); ok = False
    for t, ref in zip(frames.TIMES, refs):
        out = os.path.join(tmp, frames.name(t))
        frames.extract(ffmpeg, video, t, out)
        d = np.abs(half(out) - half(ref)).sum(axis=2)
        mean, bad = float(d.mean()), float((d > BAD_LEVEL).mean())
        good = mean <= MAX_MEAN and bad <= MAX_BAD_SHARE
        print("%s t=%5.2fs mean=%5.2f bad=%.4f%%" % ("ok  " if good else "FAIL", t, mean, bad * 100))
        ok = ok and good
sys.exit(0 if ok else 1)
