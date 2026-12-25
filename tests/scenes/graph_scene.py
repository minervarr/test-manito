#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Render smoke test of GraphDemo (axes, sin(x) drawn with Create, a label).

 * -q l (854x480, 15 fps) mp4: 110 frames (15+23+38+18+15 = 109, plus the final frame, every play/wait is
   rounded up to whole frames).
 * Frames (-q l): background, the x axis, the arrow tip, a tick label; while
   the curve is being created (t=3.75 s, half way) its left crest is drawn and
   its right crest is not; at the end both crests and the yellow label are.
Exit 77 when ffmpeg or the GPU is unavailable."""
import argparse, os, shutil, subprocess, sys, tempfile
from PIL import Image

ap = argparse.ArgumentParser()
ap.add_argument("--manito", required=True)
a = ap.parse_args()
ffprobe = shutil.which("ffprobe")
if not (ffprobe and shutil.which("ffmpeg") and os.path.exists(a.manito)):
    print("skip: ffmpeg or manito missing"); sys.exit(77)

def run(args):
    r = subprocess.run([a.manito] + args, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stderr.strip()[-400:])
        sys.exit(77 if "VK_EXT_headless_surface not available" in r.stderr else 1)

ok = True
def check(cond, msg):
    global ok
    print("%s %s" % ("ok  " if cond else "FAIL", msg))
    ok = ok and cond

def near(px, rgb, tol):
    return all(abs(px[i] - rgb[i]) <= tol for i in range(3))

def find(im, cx, cy, rgb, tol=14, r=4):
    """Any pixel of colour rgb within r pixels of (cx, cy)."""
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            if near(im.getpixel((x, y)), rgb, tol):
                return True
    return False

TEAL, GREY, YELLOW, BG = (92, 208, 179), (187, 187, 187), (244, 211, 69), (11, 15, 25)
# World -> pixel at 854x480: 8 units tall, so 60 px per unit, origin at (427, 240).
# Axes: x -7..7 over 12 units, y -1.5..1.5 over 5.4 units, centred at (0, -0.3).
def px(x, y):
    return round(427 + 60 * 12 / 14 * x), round(240 - 60 * (-0.3 + 5.4 / 3 * y))

with tempfile.TemporaryDirectory() as tmp:
    mp4 = os.path.join(tmp, "g.mp4")
    run(["-q", "l", "-o", mp4, "GraphDemo"])
    n = int(subprocess.check_output(
        [ffprobe, "-v", "error", "-count_frames", "-select_streams", "v:0",
         "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", mp4]).split()[0])
    check(n == 110, "frame count %d (expected 110)" % n)

    def frame(at):
        png = os.path.join(tmp, "g%s.png" % at)
        run(["-q", "l", "--png", png, "--at", str(at), "GraphDemo"])
        return Image.open(png).convert("RGB")

    mid = frame(3.75)
    check(mid.size == (854, 480), "png size %s" % (mid.size,))
    check(near(mid.getpixel((20, 460)), BG, 2), "background 0b0f19")
    check(find(mid, 427 - 100, 240 + 18, GREY, tol=45, r=2), "x axis line (mid-animation, lines already drawn)")
    check(find(mid, *px(-3 * 3.14159265 / 2, 1), TEAL), "left crest drawn at half way")
    check(not find(mid, *px(3.14159265 / 2, 1), TEAL, r=8), "right crest not drawn yet at half way")

    end = frame(9.5)
    check(find(end, *px(-3 * 3.14159265 / 2, 1), TEAL), "left crest at the end")
    check(find(end, *px(3.14159265 / 2, 1), TEAL), "right crest at the end")
    check(find(end, *px(0, 0), TEAL, r=3), "curve passes the origin")
    check(find(end, *px(7, 0), GREY, r=10), "arrow tip at the end of the x axis")
    yel = sum(1 for x in range(427, 700) for y in range(60, 200) if near(end.getpixel((x, y)), YELLOW, 20))
    check(yel > 40, "yellow label near the curve (%d px)" % yel)
sys.exit(0 if ok else 1)
