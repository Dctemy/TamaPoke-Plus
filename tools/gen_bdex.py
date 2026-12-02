#!/usr/bin/env python3
"""Builds bdex.h: the Gen 1-5 species table (649 species) used by the battle code.

Usage (needs internet the first time; PC only, not the ESP32):
    python3 tools/gen_bdex.py                # downloads the PokeAPI CSVs into tools/pokeapi_csv/ if missing
    python3 tools/gen_bdex.py --csv DIR      # use CSV files you already have
    python3 tools/gen_bdex.py --out PATH     # where to write bdex.h (default: bdex.h in the current folder)

Then copy bdex.h next to TamaPoke.ino. Without it the firmware still builds and uses the original 151.

What it computes for each species (data: PokeAPI, https://github.com/PokeAPI/pokeapi):
  - base stats: HP, ATK = max(Attack, Sp.Atk), DEF = average(Defense, Sp.Def), SPD = Speed
  - types as they were in Gen 5 (Fairy did not exist: it becomes Normal / is dropped, see FAIRY_WAS_NORMAL)
  - catch rate, generation, legendary / mythical / baby flags
  - minLevel: the lowest level it appears at in the wild, from its evolution chain
    (level-up evolutions use their real level; stone ~30, trade ~40, friendship ~26, like the original game)
"""
import argparse, csv, os, sys, urllib.request

BASE = "https://raw.githubusercontent.com/PokeAPI/pokeapi/master/data/v2/csv/"
FILES = ["pokemon.csv", "pokemon_species.csv", "pokemon_stats.csv", "pokemon_types.csv", "pokemon_evolution.csv"]
MAX_GEN = 5

# PokeAPI type id -> engine type index (see battle_core.h). 18 = Fairy is handled separately.
TYPE_IDX = {1: 0, 10: 1, 11: 2, 13: 3, 12: 4, 15: 5, 2: 6, 4: 7, 5: 8, 3: 9, 14: 10, 7: 11, 6: 12, 8: 13, 16: 14, 9: 15, 17: 16}
FAIRY = 18
# these were Normal before Gen 6 (Fairy replaced their Normal type); every other Fairy type is simply dropped
FAIRY_WAS_NORMAL = {"clefairy", "clefable", "cleffa", "jigglypuff", "wigglytuff", "igglybuff",
                    "togepi", "togetic", "togekiss", "snubbull", "granbull", "azurill"}
NORMAL = 0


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
        print("downloading", name, "...")
        try:
            urllib.request.urlretrieve(BASE + name, path)
        except Exception as e:                      # noqa
            sys.exit("could not download %s (%s).\nDownload the 5 CSV files from\n  %s\nby hand into %s and run again."
                     % (name, e, BASE, dest))


def build(csv_dir):
    species = {int(need(r, "id", "pokemon_species.csv")): r for r in read_csv(os.path.join(csv_dir, "pokemon_species.csv"))}
    pokemon = read_csv(os.path.join(csv_dir, "pokemon.csv"))
    stats_rows = read_csv(os.path.join(csv_dir, "pokemon_stats.csv"))
    types_rows = read_csv(os.path.join(csv_dir, "pokemon_types.csv"))
    evo_rows = read_csv(os.path.join(csv_dir, "pokemon_evolution.csv"))

    # default form of every species -> the pokemon id that carries stats and types
    default_form = {}
    for r in pokemon:
        if need(r, "is_default", "pokemon.csv") == "1":
            default_form[int(need(r, "species_id", "pokemon.csv"))] = int(need(r, "id", "pokemon.csv"))

    stats = {}
    for r in stats_rows:
        stats.setdefault(int(need(r, "pokemon_id", "pokemon_stats.csv")), {})[int(need(r, "stat_id", "pokemon_stats.csv"))] = \
            int(need(r, "base_stat", "pokemon_stats.csv"))
    types = {}
    for r in types_rows:
        types.setdefault(int(need(r, "pokemon_id", "pokemon_types.csv")), []).append(
            (int(need(r, "slot", "pokemon_types.csv")), int(need(r, "type_id", "pokemon_types.csv"))))

    # evolution level of each species (from the row that makes it)
    evo_level = {}
    for r in evo_rows:
        to = int(need(r, "evolved_species_id", "pokemon_evolution.csv"))
        trig = to_int(r.get("evolution_trigger_id"), 1)
        lvl = to_int(r.get("minimum_level"))
        if trig == 1 and lvl:
            guess = lvl
        elif trig == 1:
            guess = 26                              # friendship / time of day / known move ...
        elif trig == 2:
            guess = 40                              # trade
        else:
            guess = 30                              # evolution stone and everything else
        evo_level[to] = min(evo_level.get(to, 999), guess)

    memo = {}

    def min_level(s):
        if s in memo:
            return memo[s]
        frm = to_int(species[s].get("evolves_from_species_id"))
        if not frm or frm not in species:
            memo[s] = 1
        else:
            parent_baby = species[frm].get("is_baby") == "1"
            lvl = evo_level.get(s, 30)
            if parent_baby and lvl == 26:
                lvl = 20
            memo[s] = max(min_level(frm), lvl)
        return memo[s]

    out = {}
    for sid, sp in sorted(species.items()):
        gen = to_int(sp.get("generation_id"), 99)
        if gen > MAX_GEN or sid not in default_form:
            continue
        ident = sp["identifier"]
        pid = default_form[sid]
        st = stats.get(pid)
        if not st or len(st) < 6:
            sys.exit("species %s (%d) has no complete stats in pokemon_stats.csv" % (ident, sid))
        hp, atk, dfn, spa, spd_, spe = st[1], st[2], st[3], st[4], st[5], st[6]

        tlist = [t for _, t in sorted(types.get(pid, []))]
        mapped = []
        for t in tlist:
            if t == FAIRY:
                if ident in FAIRY_WAS_NORMAL:
                    mapped.append(NORMAL)
            else:
                mapped.append(TYPE_IDX[t])
        if not mapped:
            mapped = [NORMAL]
        t1, t2 = mapped[0], (mapped[1] if len(mapped) > 1 else mapped[0])

        flags = (1 if sp.get("is_legendary") == "1" else 0) | (2 if sp.get("is_mythical") == "1" else 0) | \
                (4 if sp.get("is_baby") == "1" else 0)
        name = "".join(c for c in ident.upper().replace("-", " ") if 32 <= ord(c) < 127)
        out[sid] = dict(name=name, gen=gen, t1=t1, t2=t2, hp=min(hp, 255), atk=min(max(atk, spa), 255),
                        dfn=min((dfn + spd_ + 1) // 2, 255), spe=min(spe, 255),
                        catch=min(max(to_int(sp.get("capture_rate"), 45), 3), 255),
                        minlvl=min(min_level(sid), 100), flags=flags)
    return out


def write(table, path):
    top = max(table)
    lines = ["#pragma once", "#include <stdint.h>", "",
             "// GENERATED by tools/gen_bdex.py from the PokeAPI CSV data - do not edit.",
             "// Gen 1-5 species for the battle code. types: indices of bt::Type (battle_core.h).", "",
             "#define BDEX_COUNT %d" % top, "",
             "struct BDexEntry {",
             "  const char *name;",
             "  uint8_t gen, type, type2;",
             "  uint8_t hp, atk, def, spd;     // base stats (atk = max(Atk, SpA), def = avg(Def, SpD))",
             "  uint8_t catchRate, minLevel;",
             "  uint8_t flags;                 // bit0 legendary, bit1 mythical, bit2 baby",
             "};", "", "static const BDexEntry BDEX_TBL[BDEX_COUNT + 1] = {",
             '  { "?", 0, 0, 0, 50, 50, 50, 50, 45, 1, 0 },  // 0: unused']
    for i in range(1, top + 1):
        e = table.get(i)
        if not e:
            lines.append('  { "?", 0, 0, 0, 50, 50, 50, 50, 45, 1, 0 },  // %d: not in Gen 1-5' % i)
        else:
            lines.append('  { "%s", %d, %d, %d, %d, %d, %d, %d, %d, %d, %d },  // %d' % (
                e["name"], e["gen"], e["t1"], e["t2"], e["hp"], e["atk"], e["dfn"], e["spe"], e["catch"], e["minlvl"], e["flags"], i))
    lines.append("};")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "pokeapi_csv"))
    ap.add_argument("--out", default="bdex.h")
    a = ap.parse_args()
    if not all(os.path.exists(os.path.join(a.csv, f)) for f in FILES):
        download(a.csv)
    table = build(a.csv)
    write(table, a.out)
    print("wrote %s: %d species (Gen 1-%d), highest #%d" % (a.out, len(table), MAX_GEN, max(table)))
    if len(table) < 649:
        print("WARNING: expected 649 species, got %d - check the CSV files" % len(table))


if __name__ == "__main__":
    main()
