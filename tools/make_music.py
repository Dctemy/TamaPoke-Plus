#!/usr/bin/env python3
"""Converts an MP3/WAV/OGG into the music format the firmware plays: raw 8-bit unsigned PCM, 16 kHz, mono (.pcm).
Needs ffmpeg on the PATH (https://ffmpeg.org). 1 second = 16 KB, so a 90 s loop is 1.4 MB.

  python3 tools/make_music.py battle.mp3 battle.pcm                 # whole song, used as a loop
  python3 tools/make_music.py victory.mp3 win.pcm --seconds 4       # only the first 4 s (after the silence), fades out

Then put the files on the board with the web loader (page "Music") or with the serial PUT command:
  /mons/battle.pcm   /mons/win.pcm   (the /music folder does not exist on the card and PUT cannot create folders)
"""
import argparse, shutil, subprocess, sys

ap = argparse.ArgumentParser()
ap.add_argument("src"); ap.add_argument("dst")
ap.add_argument("--seconds", type=float, default=0, help="keep only this many seconds (0 = all)")
ap.add_argument("--fade", type=float, default=0.25, help="fade-out length when --seconds is used")
a = ap.parse_args()
if not shutil.which("ffmpeg"):
    sys.exit("ffmpeg not found. Install it (Windows: winget install ffmpeg) and run again.")
f = ["silenceremove=start_periods=1:start_threshold=-50dB", "loudnorm=I=-16:TP=-1.5:LRA=11"]
if a.seconds > 0:
    f += ["atrim=duration=%g" % a.seconds, "afade=t=out:st=%g:d=%g" % (max(0, a.seconds - a.fade), a.fade)]
f += ["afade=t=in:d=0.02"]
cmd = ["ffmpeg", "-v", "error", "-y", "-i", a.src, "-ac", "1", "-af", ",".join(f),
       "-ar", "16000", "-sample_fmt", "u8", "-dither_method", "triangular", "-f", "u8", a.dst]
subprocess.check_call(cmd)
import os
n = os.path.getsize(a.dst)
print("wrote %s: %.1f s, %d KB" % (a.dst, n / 16000.0, n // 1024))
if n > 4 * 1024 * 1024 - 1:
    print("WARNING: bigger than 4 MB, the serial PUT command refuses it. Use --seconds to shorten.")
