#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""End-to-end check of the second scene, QuadraticFormula.

 * 480x270@60 mp4: 786 frames (timeline rounds every play/wait up to whole
   frames: 72+18+60+90+24+150+30+90+60+72+120).
 * Final frame (1920x1080, t=13.5 s) pixel checks: background colour, the
   translucent backing under the formula, the root dots on the axis, and the
   title moved off the centre (the shift animation).
Exit 77 when ffmpeg or the GPU is unavailable."""
import argparse, os, shutil, subprocess, sys, tempfile
import numpy as np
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

with tempfile.TemporaryDirectory() as tmp:
    mp4, png = os.path.join(tmp, "q.mp4"), os.path.join(tmp, "q.png")
    run(["--res", "480x270", "--fps", "60", "-o", mp4, "QuadraticFormula"])
    n = int(subprocess.check_output(
        [ffprobe, "-v", "error", "-count_frames", "-select_streams", "v:0",
         "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", mp4]).split()[0])
    check(n == 786, "frame count %d (expected 786)" % n)

    run(["--png", png, "--at", "13.5", "QuadraticFormula"])
    im = Image.open(png).convert("RGB")
    check(im.size == (1920, 1080), "png size %s" % (im.size,))
    check(near(im.getpixel((1000, 900)), (11, 15, 25), 2), "background 0b0f19")
    check(near(im.getpixel((60, 520)), (19, 54, 69), 6), "translucent backing under the formula")
    for name, x in (("x1", 1371), ("x2", 1574)):
        check(near(im.getpixel((x, 567)), (244, 211, 69), 12), "root dot %s on the axis" % name)
    # Title: bright pixels near the top, none left in the screen centre.
    def bright(box):
        return int((np.asarray(im.crop(box), dtype=np.int32).sum(axis=2) > 384).sum())
    check(bright((680, 80, 1250, 160)) > 200, "title at the top")
    check(bright((930, 480, 1230, 600)) == 0, "title no longer in the centre")
sys.exit(0 if ok else 1)
