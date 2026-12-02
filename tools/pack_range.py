#!/usr/bin/env python3
"""Packs sprite ranges with the existing pack_pmd.py (same folder), resumable.

    python3 tools/pack_range.py 152-251            # Gen 2, normal + shiny
    python3 tools/pack_range.py 252-386 normal     # Gen 3, normal only
    python3 tools/pack_range.py 152-649            # everything up to Gen 5 (hours + ~130 MB)
    python3 tools/pack_range.py 387-493 494-649    # several ranges

Files already in tools/sdcard/mons are skipped, so you can stop and run it again. Needs Pillow
(pip install pillow) and internet. Afterwards copy the new pNNN.bin / psNNN.bin files to the SD card
the same way you did for the first 151 (tools/send_sd.py, or copy them into /mons on the card).
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pack_pmd as P

def main():
    args = sys.argv[1:]
    only_normal = "normal" in args
    nums = []
    for a in args:
        if "-" in a:
            lo, hi = a.split("-", 1)
            nums += list(range(int(lo), int(hi) + 1))
        elif a.isdigit():
            nums.append(int(a))
    if not nums:
        sys.exit(__doc__)
    failed = []
    for n in nums:
        for sh in ([False] if only_normal else [False, True]):
            path = os.path.join(P.OUT, "p%s%03d.bin" % ("s" if sh else "", n))
            if os.path.exists(path):
                continue
            try:
                print("#%03d%s" % (n, " shiny" if sh else ""))
                P.pack(n, sh)
            except Exception as e:                      # noqa
                print("  FAILED:", e)
                failed.append((n, sh))
    print("failed (run again to retry): %s" % failed if failed else "ALL PACKED")

if __name__ == "__main__":
    main()
