#include "gym_data.h"
namespace gym {

// type indices: 0 normal 1 fire 2 water 3 electric 4 grass 5 ice 6 fighting 7 poison 8 ground 9 flying
//               10 psychic 11 bug 12 rock 13 ghost 14 dragon 15 steel 16 dark
static const Gym kGyms[kRegions][kGymsPerRegion] = {
  { // ---- Kanto (Red / Blue / Yellow)
    {"BROCK",     "Boulder",  12, 2, {{74, 12}, {95, 14}}},
    {"MISTY",     "Cascade",   2, 2, {{120, 18}, {121, 21}}},
    {"LT. SURGE", "Thunder",   3, 3, {{100, 21}, {25, 18}, {26, 24}}},
    {"ERIKA",     "Rainbow",   4, 3, {{71, 29}, {114, 24}, {45, 29}}},
    {"KOGA",      "Soul",      7, 4, {{109, 37}, {89, 39}, {109, 37}, {110, 43}}},
    {"SABRINA",   "Marsh",    10, 4, {{64, 38}, {122, 37}, {49, 38}, {65, 43}}},
    {"BLAINE",    "Volcano",   1, 4, {{58, 42}, {77, 40}, {78, 42}, {59, 47}}},
    {"GIOVANNI",  "Earth",     8, 5, {{111, 45}, {51, 42}, {31, 44}, {34, 45}, {112, 50}}},
  },
  { // ---- Johto (Gold / Silver / Crystal)
    {"FALKNER",   "Zephyr",    9, 2, {{16, 7}, {17, 9}}},
    {"BUGSY",     "Hive",     11, 3, {{11, 14}, {14, 14}, {123, 16}}},
    {"WHITNEY",   "Plain",     0, 2, {{35, 17}, {241, 19}}},
    {"MORTY",     "Fog",      13, 4, {{92, 21}, {93, 21}, {93, 23}, {94, 25}}},
    {"CHUCK",     "Storm",     6, 2, {{57, 27}, {62, 30}}},
    {"JASMINE",   "Mineral",  15, 3, {{81, 30}, {81, 30}, {208, 35}}},
    {"PRYCE",     "Glacier",   5, 3, {{86, 27}, {87, 29}, {221, 31}}},
    {"CLAIR",     "Rising",   14, 4, {{148, 37}, {148, 37}, {148, 37}, {230, 40}}},
  },
  { // ---- Hoenn (Ruby / Sapphire / Emerald)
    {"ROXANNE",   "Stone",    12, 3, {{74, 14}, {74, 14}, {299, 15}}},
    {"BRAWLY",    "Knuckle",   6, 3, {{66, 16}, {296, 16}, {297, 19}}},
    {"WATTSON",   "Dynamo",    3, 4, {{81, 20}, {100, 20}, {82, 22}, {310, 24}}},
    {"FLANNERY",  "Heat",      1, 4, {{322, 26}, {218, 26}, {323, 28}, {324, 29}}},
    {"NORMAN",    "Balance",   0, 4, {{327, 27}, {288, 27}, {264, 29}, {289, 31}}},
    {"WINONA",    "Feather",   9, 4, {{277, 29}, {279, 30}, {227, 31}, {334, 33}}},
    {"TATE&LIZA", "Mind",     10, 2, {{344, 41}, {178, 41}}},
    {"JUAN",      "Rain",      2, 5, {{370, 41}, {340, 41}, {364, 43}, {342, 43}, {230, 46}}},
  },
  { // ---- Sinnoh (Platinum)
    {"ROARK",     "Coal",     12, 3, {{74, 12}, {95, 12}, {408, 14}}},
    {"GARDENIA",  "Forest",    4, 3, {{420, 20}, {387, 20}, {407, 22}}},
    {"FANTINA",   "Relic",    13, 3, {{355, 24}, {93, 24}, {429, 26}}},
    {"MAYLENE",   "Cobble",    6, 3, {{307, 28}, {67, 29}, {448, 32}}},
    {"WAKE",      "Fen",       2, 3, {{130, 33}, {195, 34}, {419, 37}}},
    {"BYRON",     "Mine",     15, 3, {{436, 37}, {208, 38}, {411, 41}}},
    {"CANDICE",   "Icicle",    5, 4, {{308, 40}, {215, 40}, {460, 42}, {461, 44}}},
    {"VOLKNER",   "Beacon",    3, 4, {{26, 46}, {424, 47}, {224, 46}, {405, 50}}},
  },
  { // ---- Unova (Black / White)
    {"CILAN",     "Trio",      4, 2, {{506, 12}, {511, 14}}},
    {"LENORA",    "Basic",     0, 2, {{507, 18}, {505, 20}}},
    {"BURGH",     "Insect",   11, 3, {{544, 21}, {557, 21}, {542, 23}}},
    {"ELESA",     "Bolt",      3, 3, {{587, 25}, {180, 25}, {523, 27}}},
    {"CLAY",      "Quake",     8, 3, {{552, 29}, {536, 29}, {530, 31}}},
    {"SKYLA",     "Jet",       9, 3, {{528, 33}, {561, 33}, {581, 35}}},
    {"BRYCEN",    "Freeze",    5, 3, {{583, 37}, {615, 37}, {614, 39}}},
    {"DRAYDEN",   "Legend",   14, 3, {{611, 41}, {621, 41}, {612, 43}}},
  },
};

const char* regionName(int r) {
  static const char* const n[kRegions] = {"KANTO", "JOHTO", "HOENN", "SINNOH", "UNOVA"};
  return n[r < 0 ? 0 : (r >= kRegions ? kRegions - 1 : r)];
}

const Gym& get(int r, int i) {
  if (r < 0) r = 0;
  if (r >= kRegions) r = kRegions - 1;
  if (i < 0) i = 0;
  if (i >= kGymsPerRegion) i = kGymsPerRegion - 1;
  return kGyms[r][i];
}

int maxDex(int r) {
  int m = 0;
  for (int i = 0; i < kGymsPerRegion; i++) {
    const Gym& g = get(r, i);
    for (int k = 0; k < g.n; k++) if (g.team[k].dex > m) m = g.team[k].dex;
  }
  return m;
}

void levelRange(const Gym& g, int& lo, int& hi) {
  lo = 100; hi = 0;
  for (int k = 0; k < g.n; k++) {
    if (g.team[k].level < lo) lo = g.team[k].level;
    if (g.team[k].level > hi) hi = g.team[k].level;
  }
}

}  // namespace gym
