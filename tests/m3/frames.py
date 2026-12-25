# SPDX-License-Identifier: AGPL-3.0-or-later
"""Shared helpers for the M3 comparison (FibonacciSpiral vs Manim)."""
import subprocess

FPS = 60
# 16 sample times in seconds; frame index = round(t * FPS). Decoding frames
# from both mp4 files keeps the H.264 colour conversion identical on both sides.
# 2.4 and 13.9 s fall inside FadeIn windows, where a stroke-width mismatch
# (updaters kept running under FadeIn) showed up and the other times did not.
TIMES = [0.4, 1.5, 2.4, 3.0, 4.5, 6.0, 8.0, 10.0, 12.0, 13.9, 14.0, 16.0, 18.0, 20.0, 21.5, 22.5]


def frame_index(t):
    return round(t * FPS)


def name(t):
    return "fib_%05.2fs.png" % t


def extract(ffmpeg, video, t, out_png):
    """Decode the frame at time t (by index, not by seek time) to a PNG."""
    n = frame_index(t)
    subprocess.run(
        [ffmpeg, "-v", "error", "-y", "-i", video, "-vf",
         "select=eq(n\\,%d)" % n, "-frames:v", "1", out_png],
        check=True)
