#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Render the same output twice and require identical bytes.

 1. Single frames (PNG) at several times: first run with a cold, private
    LaTeX cache ($MANITO_CACHE), second run with the warm cache.
 2. A whole clip at 640x360, 30 fps, twice: the decoded video stream (ffmpeg
    md5 of the raw frames) must match.
Same machine and driver only; this does not claim cross-GPU equality.
Exit 77 when ffmpeg or the GPU is unavailable."""
import argparse, hashlib, os, shutil, subprocess, sys, tempfile

TIMES = [0.5, 8.0, 14.0, 22.0]

ap = argparse.ArgumentParser()
ap.add_argument("--manito", required=True)
ap.add_argument("--scene", default="FibonacciSpiral")
a = ap.parse_args()
ffmpeg = shutil.which("ffmpeg")
if not (ffmpeg and os.path.exists(a.manito)):
    print("skip: ffmpeg or manito missing"); sys.exit(77)

def run(args, cache):
    env = dict(os.environ, MANITO_CACHE=cache)
    r = subprocess.run([a.manito] + args, env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stderr.strip()[-400:])
        # no headless Vulkan on this machine is a skip; any other error is a failure
        sys.exit(77 if "VK_EXT_headless_surface not available" in r.stderr else 1)

def sha(path):
    return hashlib.sha256(open(path, "rb").read()).hexdigest()

def stream_md5(path):
    out = subprocess.check_output([ffmpeg, "-v", "error", "-i", path, "-map", "0:v:0",
                                   "-f", "md5", "-"], text=True)
    return out.strip()

ok = True
with tempfile.TemporaryDirectory() as tmp:
    cold = os.path.join(tmp, "cache")  # empty: forces a real latex run
    for t in TIMES:
        p1, p2 = (os.path.join(tmp, "a%g_%d.png" % (t, i)) for i in (1, 2))
        run(["--png", p1, "--at", str(t), a.scene], cold)   # cold on the first frame
        run(["--png", p2, "--at", str(t), a.scene], cold)   # warm
        same = sha(p1) == sha(p2)
        print("%s frame t=%5.2fs" % ("ok  " if same else "FAIL", t))
        ok = ok and same
    v1, v2 = os.path.join(tmp, "v1.mp4"), os.path.join(tmp, "v2.mp4")
    for v in (v1, v2):
        run(["--res", "640x360", "--fps", "30", "-o", v, a.scene], cold)
    same = stream_md5(v1) == stream_md5(v2)
    print("%s clip 640x360@30 (decoded stream md5)" % ("ok  " if same else "FAIL"))
    ok = ok and same
sys.exit(0 if ok else 1)
