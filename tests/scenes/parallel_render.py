#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""`manito -j N` must give the same frames as a serial render.

Renders a tiny clip of FibonacciShort (320x180, 15 fps, 20 frames) with -j1
and with -j3 using --master (lossless), decodes both and compares the MD5 of
every frame (ffmpeg -f framemd5). 20 frames over 3 workers also covers uneven
stripes (7+7+6). Exit 77 when ffmpeg or the GPU is unavailable."""
import argparse, os, shutil, subprocess, sys, tempfile

ap = argparse.ArgumentParser()
ap.add_argument("--manito", required=True)
a = ap.parse_args()
ffmpeg = shutil.which("ffmpeg")
if not (ffmpeg and os.path.exists(a.manito)):
    print("skip: ffmpeg or manito missing"); sys.exit(77)

def run(args):
    r = subprocess.run([a.manito] + args, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout.strip()[-400:], r.stderr.strip()[-400:])
        sys.exit(77 if "VK_EXT_headless_surface not available" in r.stderr else 1)

def hashes(mp4):
    out = subprocess.check_output([ffmpeg, "-v", "error", "-i", mp4, "-f", "framemd5", "-"], text=True)
    return [l.split(",")[-1].strip() for l in out.splitlines() if l and not l.startswith("#")]

ok = True
def check(cond, msg):
    global ok
    print("%s %s" % ("ok  " if cond else "FAIL", msg))
    ok = ok and cond

with tempfile.TemporaryDirectory() as tmp:
    common = ["--res", "320x180", "--fps", "15", "--frames", "20", "--master"]
    j1, j3 = os.path.join(tmp, "j1.mp4"), os.path.join(tmp, "j3.mp4")
    run(common + ["-j", "1", "-o", j1, "FibonacciShort"])
    run(common + ["-j", "3", "-o", j3, "FibonacciShort"])
    h1, h3 = hashes(j1), hashes(j3)
    check(len(h1) == 20, "-j1 has %d frames (expected 20)" % len(h1))
    check(len(h3) == 20, "-j3 has %d frames (expected 20)" % len(h3))
    check(h1 == h3, "all %d frame hashes of -j3 equal -j1" % len(h1))
    check(len(set(h1)) > 5, "frames differ from each other (%d distinct)" % len(set(h1)))
sys.exit(0 if ok else 1)
