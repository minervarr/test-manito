#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Decode the reference frames from Manim's FibonacciSpiral.mp4 into
tests/reference/. Run once; the PNGs are kept in the repository.
Usage: extract_reference.py MANIM_MP4"""
import os, sys
sys.path.insert(0, os.path.dirname(__file__))
import frames

out = os.path.join(os.path.dirname(__file__), "..", "reference")
os.makedirs(out, exist_ok=True)
for t in frames.TIMES:
    frames.extract("ffmpeg", sys.argv[1], t, os.path.join(out, frames.name(t)))
    print("wrote", frames.name(t))
