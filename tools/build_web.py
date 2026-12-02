#!/usr/bin/env python3
"""Builds the web loader's data (the page itself is web/index.html) so the whole web/ folder can be published
with GitHub Pages.

  python3 tools/build_web.py --version "Plus 1.0"

Inputs (all optional, whatever is missing is skipped and shows as "not built" on the page):
  --build      the exported binaries: Arduino IDE 2 -> Sketch -> Export Compiled Binary
               (default build/esp32.esp32.esp32s3); the four parts are copied to web/firmware/
  --mons       folder with pNNN.bin / psNNN.bin (+ thumbs.bin)   default tools/sdcard/mons  (made by pack_pmd.py / pack_range.py)
  --music      folder with battle.pcm / win.pcm                  default music/             (made by make_music.py)
  --out        default web/
  --firmware-only  copy only the firmware parts + manifest (the release workflow uses it)
  --no-music   build without the music pack (public builds; the songs are Nintendo's, keep them local)

Output: web/manifest.json, web/firmware/{bootloader,partitions,boot_app0,app}.bin, web/packs/index.json, web/packs/region0..4.pack, web/packs/music.pack
A pack = "TPAK", u32 count, count x (u16 pathLen, path, u32 size), then the files back to back (little endian).
"""
import argparse, json, os, re, shutil, struct

REGIONS = [(0, "Kanto", 1, 151), (1, "Johto", 152, 251), (2, "Hoenn", 252, 386), (3, "Sinnoh", 387, 493), (4, "Unova", 494, 649)]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def write_pack(path, entries):
    """entries: [(device path, file on disk)] -> bytes written"""
    with open(path, "wb") as f:
        f.write(b"TPAK" + struct.pack("<I", len(entries)))
        for dev, src in entries:
            p = dev.encode()
            f.write(struct.pack("<H", len(p)) + p + struct.pack("<I", os.path.getsize(src)))
        for dev, src in entries:
            with open(src, "rb") as s:
                shutil.copyfileobj(s, f)
    return os.path.getsize(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", default=os.path.join(ROOT, "build", "esp32.esp32.esp32s3"),
                    help="folder with the exported binaries (Arduino IDE: Sketch > Export Compiled Binary)")
    ap.add_argument("--version", default="Plus 1.0")
    ap.add_argument("--mons", default=os.path.join(ROOT, "tools", "sdcard", "mons"))
    ap.add_argument("--music", default=os.path.join(ROOT, "music"))
    ap.add_argument("--out", default=os.path.join(ROOT, "web"))
    ap.add_argument("--firmware-only", action="store_true", help="only copy the firmware parts + manifest (used by the release workflow, which has no Gen 2-5 sprites)")
    ap.add_argument("--no-music", action="store_true", help="leave the music pack out (use this for a public build: the songs are not ours to publish)")
    a = ap.parse_args()
    os.makedirs(os.path.join(a.out, "packs"), exist_ok=True)

    # The four parts the installer flashes, each at its own offset. They skip the NVS (0x9000-0xE000), so updating
    # keeps the saved Pokemon, the party/box and the profile. (The *.merged.bin would overwrite the NVS with 0xFF.)
    parts = [("bootloader.bin", "TamaPoke.ino.bootloader.bin", 0x0), ("partitions.bin", "TamaPoke.ino.partitions.bin", 0x8000),
             ("boot_app0.bin", "boot_app0.bin", 0xE000), ("app.bin", "TamaPoke.ino.bin", 0x10000)]
    if all(os.path.exists(os.path.join(a.build, s)) for _, s, _ in parts):
        os.makedirs(os.path.join(a.out, "firmware"), exist_ok=True)
        for dst, s, _ in parts:
            shutil.copyfile(os.path.join(a.build, s), os.path.join(a.out, "firmware", dst))
        man = {"name": "TamaPoke Plus", "version": a.version, "new_install_prompt_erase": True,
               "builds": [{"chipFamily": "ESP32-S3",
                           "parts": [{"path": "firmware/" + d, "offset": o} for d, _, o in parts]}]}
        json.dump(man, open(os.path.join(a.out, "manifest.json"), "w"), indent=2)
        print("firmware: app %.0f KB" % (os.path.getsize(os.path.join(a.out, "firmware", "app.bin")) / 1024))
    else:
        print("no exported binaries in %s: compile first (Sketch > Export Compiled Binary). Keeping the old firmware/manifest." % a.build)

    if a.firmware_only:
        print("firmware only: packs left untouched")
        return

    index = {"version": a.version, "regions": [], "music": None}
    have = {}
    if os.path.isdir(a.mons):
        for n in os.listdir(a.mons):
            m = re.fullmatch(r"ps?(\d{3,4})\.bin", n)
            if m:
                have.setdefault(int(m.group(1)), []).append(n)
    for rid, name, lo, hi in REGIONS:
        ents = []
        for d in range(lo, hi + 1):
            for n in sorted(have.get(d, [])):
                ents.append(("/mons/" + n, os.path.join(a.mons, n)))
        if rid == 0 and os.path.exists(os.path.join(a.mons, "thumbs.bin")):
            ents.append(("/mons/thumbs.bin", os.path.join(a.mons, "thumbs.bin")))
        file = "region%d.pack" % rid
        size = write_pack(os.path.join(a.out, "packs", file), ents) if ents else 0
        if not ents and os.path.exists(os.path.join(a.out, "packs", file)):
            os.remove(os.path.join(a.out, "packs", file))
        if size > 95 * 1048576:
            print("WARNING: %s is %d MB; GitHub refuses files over 100 MB" % (file, size // 1048576))
        index["regions"].append({"id": rid, "name": name, "first": lo, "last": hi, "files": len(ents), "file": file, "bytes": size})
        print("%-7s %4d files  %6.1f MB" % (name, len(ents), size / 1048576))

    mus = [] if a.no_music else [(("/mons/" + n), os.path.join(a.music, n)) for n in ("battle.pcm", "win.pcm") if os.path.exists(os.path.join(a.music, n))]
    if not mus and os.path.exists(os.path.join(a.out, "packs", "music.pack")):
        os.remove(os.path.join(a.out, "packs", "music.pack"))
    if mus:
        size = write_pack(os.path.join(a.out, "packs", "music.pack"), mus)
        index["music"] = {"file": "music.pack", "bytes": size}
        print("music   %d files  %6.1f MB" % (len(mus), size / 1048576))
    json.dump(index, open(os.path.join(a.out, "packs", "index.json"), "w"), indent=1)
    print("done ->", a.out)


if __name__ == "__main__":
    main()
