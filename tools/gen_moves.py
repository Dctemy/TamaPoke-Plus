#!/usr/bin/env python3
"""Builds movedb.h: real move names / types / power and real level-up learnsets (Gen 1-5).

Usage (PC only; needs internet the first time):
    python3 tools/gen_moves.py                # downloads the PokeAPI CSVs into tools/pokeapi_csv/ if missing
    python3 tools/gen_moves.py --csv DIR      # use CSV files you already have
    python3 tools/gen_moves.py --out PATH     # where to write movedb.h (default: movedb.h in the current folder)

Then copy movedb.h next to TamaPoke.ino (same place as bdex.h). Without it the firmware keeps using
its built-in per-type move ladders, which is what made a Charizard learn Spearow-like moves.

What it keeps (data: PokeAPI, https://github.com/PokeAPI/pokeapi):
  - every damaging move from Gen 1-5 (move id <= 559) with a fixed power; the battle engine has no status
    effects yet, so Growl, Swords Dance... are left out and come back when status moves are implemented.
    Moves the engine cannot model fairly (Explosion, Dream Eater, Focus Punch...) are skipped, see SKIP.
  - the level-up learnset of each species 1..649 from the newest Gen 1-5 game that has data for it
    (Black 2 / White 2 first). Level 0 (learned on evolving) counts as level 1.
Packed entry = (level << 9) | move index, move index 1..511.
"""
import argparse, csv, os, sys, urllib.request

BASE = "https://raw.githubusercontent.com/PokeAPI/pokeapi/master/data/v2/csv/"
FILES = ["moves.csv", "move_names.csv", "pokemon_moves.csv"]
MAX_SPECIES = 649
MAX_MOVE_ID = 559                      # last Gen 5 move (Fusion Bolt = 559)
VERSION_GROUPS = [14, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1]   # BW2, BW, HGSS, Pt, DP, FRLG, E, RS, C, GS, Y, RB
LEVEL_UP = 1
ENGLISH = 9
DAMAGE_CLASSES = (2, 3)                # physical, special
SKIP = {"explosion", "self-destruct", "dream-eater", "focus-punch", "snore", "last-resort",
        "struggle", "fake-out"}  # fake-out only works on the first turn; the engine cannot model that yet
TYPE_IDX = {1: 0, 10: 1, 11: 2, 13: 3, 12: 4, 15: 5, 2: 6, 4: 7, 5: 8, 3: 9, 14: 10, 7: 11, 6: 12, 8: 13, 16: 14, 9: 15, 17: 16}
NORMAL = 0                             # Fairy (18) did not exist before Gen 6


def read_csv(path):
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def need(row, key, file):
    if key not in row:
        sys.exit("%s: expected a column named %r but found %s. PokeAPI may have changed its CSV layout."
                 % (file, key, ", ".join(row.keys())))
    return row[key]


def to_int(v, default=None):
    try:
        return int(v)
    except (TypeError, ValueError):
        return default


def download(dest):
    os.makedirs(dest, exist_ok=True)
    for name in FILES:
        path = os.path.join(dest, name)
        if os.path.exists(path):
            continue
        print("downloading", name, "(this one is large, be patient) ...")
        try:
            urllib.request.urlretrieve(BASE + name, path)
        except Exception as e:                      # noqa
            sys.exit("could not download %s (%s).\nDownload these 3 files from\n  %s\nby hand into %s and run again."
                     % (name, e, BASE, dest))


def build(csv_dir):
    mv_rows = read_csv(os.path.join(csv_dir, "moves.csv"))
    names = {}
    for r in read_csv(os.path.join(csv_dir, "move_names.csv")):
        if to_int(need(r, "local_language_id", "move_names.csv")) == ENGLISH:
            names[to_int(need(r, "move_id", "move_names.csv"))] = need(r, "name", "move_names.csv")

    keep = []                                       # (move id, row) of usable moves
    for r in mv_rows:
        mid = to_int(need(r, "id", "moves.csv"))
        if mid is None or mid > MAX_MOVE_ID:
            continue
        power = to_int(need(r, "power", "moves.csv"))
        if not power or power < 1 or to_int(need(r, "damage_class_id", "moves.csv")) not in DAMAGE_CLASSES:
            continue
        if need(r, "identifier", "moves.csv") in SKIP or mid not in names:
            continue
        keep.append((mid, r))
    keep.sort(key=lambda t: t[0])
    if len(keep) > 511:
        sys.exit("%d usable moves: more than the 9 bits the packed table has room for" % len(keep))
    index = {}                                      # PokeAPI move id -> table index (1-based)
    rows = [("?", 0, 0, 0, 0, 0)]
    for i, (mid, r) in enumerate(keep, 1):
        index[mid] = i
        t = TYPE_IDX.get(to_int(need(r, "type_id", "moves.csv")), NORMAL)
        acc = to_int(r["accuracy"], 100) or 100
        rows.append((names[mid][:15], t, min(to_int(r["power"]), 255), max(1, min(acc, 100)),
                     max(1, min(to_int(r["pp"], 10) or 10, 99)), to_int(r["priority"], 0) or 0))

    # species -> version group -> [(level, order, move id)]
    per = {}
    for r in read_csv(os.path.join(csv_dir, "pokemon_moves.csv")):
        if to_int(need(r, "pokemon_move_method_id", "pokemon_moves.csv")) != LEVEL_UP:
            continue
        p = to_int(need(r, "pokemon_id", "pokemon_moves.csv"))
        vg = to_int(need(r, "version_group_id", "pokemon_moves.csv"))
        m = to_int(need(r, "move_id", "pokemon_moves.csv"))
        if p is None or p > MAX_SPECIES or vg not in VERSION_GROUPS or m not in index:
            continue
        per.setdefault(p, {}).setdefault(vg, []).append(
            (max(1, to_int(r["level"], 1) or 1), to_int(r.get("order"), 0) or 0, m))

    offs, dat = [], []
    for sp in range(0, MAX_SPECIES + 1):
        offs.append(len(dat))
        groups = per.get(sp)
        if not groups:
            continue
        vg = next(v for v in VERSION_GROUPS if v in groups)
        seen = set()
        for lv, _, m in sorted(groups[vg]):
            if m in seen or lv > 100:
                continue
            seen.add(m)
            dat.append((min(lv, 127) << 9) | index[m])
    offs.append(len(dat))
    if len(dat) > 65535:
        sys.exit("learnset table too big for 16-bit offsets")
    return rows, offs, dat


def emit(rows, offs, dat, path):
    o = ["// movedb.h - GENERATED by tools/gen_moves.py from PokeAPI data. Do not edit.",
         "#pragma once", "#include <stdint.h>", "",
         "#define MOVEDB_COUNT %d" % (len(rows) - 1), "#define MOVEDB_SPECIES %d" % MAX_SPECIES, "",
         "struct MoveRow { const char* name; uint8_t type, power, acc, pp; int8_t prio; };",
         "static const MoveRow MOVE_TBL[MOVEDB_COUNT + 1] = {"]
    for i, (n, t, p, a, pp, pr) in enumerate(rows):
        o.append('  {"%s", %d, %d, %d, %d, %d},  // %d' % (n.replace('"', ''), t, p, a, pp, pr, i))
    o += ["};", "", "// learnset of species s = LEARN_DAT[LEARN_OFF[s] .. LEARN_OFF[s+1]), entry = (level << 9) | move index",
          "static const uint16_t LEARN_OFF[MOVEDB_SPECIES + 2] = {"]
    for i in range(0, len(offs), 16):
        o.append("  " + ",".join(str(v) for v in offs[i:i + 16]) + ",")
    o += ["};", "static const uint16_t LEARN_DAT[%d] = {" % max(1, len(dat))]
    for i in range(0, len(dat), 12):
        o.append("  " + ",".join(str(v) for v in dat[i:i + 12]) + ",")
    if not dat:
        o.append("  0,")
    o.append("};")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(o) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv", default=None)
    ap.add_argument("--out", default="movedb.h")
    a = ap.parse_args()
    csv_dir = a.csv
    if not csv_dir:
        csv_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), "pokeapi_csv")
        download(csv_dir)
    rows, offs, dat = build(csv_dir)
    emit(rows, offs, dat, a.out)
    have = sum(1 for i in range(MAX_SPECIES + 1) if offs[i + 1] > offs[i])
    print("wrote %s: %d moves, %d learnset entries, %d/%d species with at least one move"
          % (a.out, len(rows) - 1, len(dat), have, MAX_SPECIES))
    if have < 600:
        print("WARNING: expected nearly all 649 species; check the CSV files are the full PokeAPI ones.")


if __name__ == "__main__":
    main()
