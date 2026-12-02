#include "battle_data.h"
#if __has_include("movedb.h")
#include "movedb.h"
#define BT_REAL_MOVES 1
#endif
namespace bt {

// Four tiers per type: ~40 / ~60 / ~90 / ~120 power. Ladders unlock at fixed levels
// (see kLevels below), so a fire Pokemon gets Ember, Flame Wheel, Flamethrower, Fire Blast.
struct Ladder { Move m[4]; };
static const Ladder kLadder[T_COUNT] = {
  /* NORMAL   */ {{{"Tackle",T_NORMAL,40,100,35,0},{"Quick Attack",T_NORMAL,40,100,30,1},{"Body Slam",T_NORMAL,85,100,15,0},{"Hyper Beam",T_NORMAL,150,90,5,0}}},
  /* FIRE     */ {{{"Ember",T_FIRE,40,100,25,0},{"Flame Wheel",T_FIRE,60,100,25,0},{"Flamethrower",T_FIRE,95,100,15,0},{"Fire Blast",T_FIRE,120,85,5,0}}},
  /* WATER    */ {{{"Water Gun",T_WATER,40,100,25,0},{"Bubble Beam",T_WATER,65,100,20,0},{"Surf",T_WATER,90,100,15,0},{"Hydro Pump",T_WATER,120,80,5,0}}},
  /* ELECTRIC */ {{{"Thundershock",T_ELECTRIC,40,100,30,0},{"Spark",T_ELECTRIC,65,100,20,0},{"Thunderbolt",T_ELECTRIC,95,100,15,0},{"Thunder",T_ELECTRIC,120,70,10,0}}},
  /* GRASS    */ {{{"Vine Whip",T_GRASS,45,100,25,0},{"Razor Leaf",T_GRASS,55,95,25,0},{"Giga Drain",T_GRASS,75,100,10,0},{"Solar Beam",T_GRASS,120,100,10,0}}},
  /* ICE      */ {{{"Powder Snow",T_ICE,40,100,25,0},{"Aurora Beam",T_ICE,65,100,20,0},{"Ice Beam",T_ICE,95,100,10,0},{"Blizzard",T_ICE,120,90,5,0}}},
  /* FIGHTING */ {{{"Karate Chop",T_FIGHTING,50,100,25,0},{"Brick Break",T_FIGHTING,75,100,15,0},{"Submission",T_FIGHTING,85,85,20,0},{"Hi Jump Kick",T_FIGHTING,120,90,10,0}}},
  /* POISON   */ {{{"Poison Sting",T_POISON,35,100,35,0},{"Acid",T_POISON,50,100,30,0},{"Sludge",T_POISON,65,100,20,0},{"Sludge Bomb",T_POISON,90,100,10,0}}},
  /* GROUND   */ {{{"Mud Shot",T_GROUND,55,95,15,0},{"Bone Club",T_GROUND,65,85,20,0},{"Dig",T_GROUND,80,100,10,0},{"Earthquake",T_GROUND,100,100,10,0}}},
  /* FLYING   */ {{{"Gust",T_FLYING,40,100,35,0},{"Wing Attack",T_FLYING,60,100,35,0},{"Drill Peck",T_FLYING,80,100,20,0},{"Sky Attack",T_FLYING,120,90,5,0}}},
  /* PSYCHIC  */ {{{"Confusion",T_PSYCHIC,50,100,25,0},{"Psybeam",T_PSYCHIC,65,100,20,0},{"Psychic",T_PSYCHIC,90,100,10,0},{"Psystrike",T_PSYCHIC,100,100,5,0}}},
  /* BUG      */ {{{"Leech Life",T_BUG,40,100,15,0},{"Bug Bite",T_BUG,60,100,20,0},{"Signal Beam",T_BUG,75,100,15,0},{"Megahorn",T_BUG,120,85,10,0}}},
  /* ROCK     */ {{{"Rock Throw",T_ROCK,50,90,15,0},{"Rock Tomb",T_ROCK,60,95,15,0},{"Rock Slide",T_ROCK,75,90,10,0},{"Stone Edge",T_ROCK,100,80,5,0}}},
  /* GHOST    */ {{{"Lick",T_GHOST,40,100,30,0},{"Shadow Punch",T_GHOST,60,100,20,0},{"Shadow Ball",T_GHOST,80,100,15,0},{"Shadow Force",T_GHOST,120,100,5,0}}},
  /* DRAGON   */ {{{"Dragon Breath",T_DRAGON,60,100,20,0},{"Dragon Claw",T_DRAGON,80,100,15,0},{"Dragon Pulse",T_DRAGON,85,100,10,0},{"Outrage",T_DRAGON,120,100,10,0}}},
  /* STEEL    */ {{{"Metal Claw",T_STEEL,50,95,35,0},{"Steel Wing",T_STEEL,65,90,25,0},{"Flash Cannon",T_STEEL,80,100,10,0},{"Iron Tail",T_STEEL,100,75,15,0}}},
  /* DARK     */ {{{"Pursuit",T_DARK,40,100,20,0},{"Bite",T_DARK,60,100,25,0},{"Crunch",T_DARK,80,100,15,0},{"Foul Play",T_DARK,95,100,15,0}}},
};

// Unlock levels per tier. Primary type, secondary type, and the shared Normal ladder
// (given to everything that isn't Normal itself, so every species has Tackle & Quick Attack).
static const uint8_t kLvPrimary[4]   = {1, 12, 28, 44};
static const uint8_t kLvSecondary[4] = {5, 18, 34, 50};
static const uint8_t kLvNormal[4]    = {1, 6, 22, 50};

const Move& moveForType(Type t) { return kLadder[t < T_COUNT ? t : T_NORMAL].m[0]; }

struct Entry { const Move* m; uint8_t lv; };

// All moves of a species with their unlock level, sorted by level (stable).
static int buildLearnset(const Species& s, Entry out[12]) {
  int n = 0;
  auto addLadder = [&](Type t, const uint8_t lv[4]) {
    for (int i = 0; i < 4; i++) out[n++] = Entry{&kLadder[t].m[i], lv[i]};
  };
  bool hasNormal = s.types[0] == T_NORMAL || s.types[1] == T_NORMAL;
  addLadder(s.types[0], kLvPrimary);
  if (s.types[1] != s.types[0]) addLadder(s.types[1], kLvSecondary);
  if (!hasNormal) addLadder(T_NORMAL, kLvNormal);
  for (int i = 1; i < n; i++) {                         // insertion sort, stable
    Entry e = out[i]; int j = i - 1;
    while (j >= 0 && out[j].lv > e.lv) { out[j + 1] = out[j]; j--; }
    out[j + 1] = e;
  }
  return n;
}

static void ladderMoveset(const Species& s, uint8_t level, const Move* out[4]) {
  Entry e[12]; int n = buildLearnset(s, e);
  int known = 0;
  while (known < n && e[known].lv <= level) known++;
  for (int i = 0; i < 4; i++) {
    int idx = known - 4 + i;                            // last 4 learned
    out[i] = idx >= 0 ? e[idx].m : nullptr;
  }
  // compact: if fewer than 4 known, the filled ones are at the end -> shift to the front
  int w = 0;
  for (int i = 0; i < 4; i++) if (out[i]) out[w++] = out[i];
  for (; w < 4; w++) out[w] = nullptr;
}


// ---- ids: 1..MOVEDB_COUNT = movedb.h rows, 1000 + type*4 + tier = fallback ladder moves ----------
#ifdef BT_REAL_MOVES
static Move gDb[MOVEDB_COUNT + 1];
static bool gDbInit = false;
static void initDb() {
  if (gDbInit) return;
  for (int i = 0; i <= MOVEDB_COUNT; i++) {
    const MoveRow& r = MOVE_TBL[i];
    gDb[i] = Move{r.name, (Type)(r.type < (uint8_t)T_COUNT ? r.type : (uint8_t)T_NORMAL), r.power, r.acc, r.pp, r.prio};
  }
  gDbInit = true;
}
bool realMoveData() { return true; }
#else
bool realMoveData() { return false; }
#endif

uint16_t moveId(const Move* m) {
  if (!m) return 0;
#ifdef BT_REAL_MOVES
  initDb();
  if (m >= &gDb[1] && m <= &gDb[MOVEDB_COUNT]) return (uint16_t)(m - gDb);
#endif
  for (int t = 0; t < T_COUNT; t++)
    for (int i = 0; i < 4; i++) if (m == &kLadder[t].m[i]) return (uint16_t)(1000 + t * 4 + i);
  return 0;
}

const Move* moveById(uint16_t id) {
#ifdef BT_REAL_MOVES
  initDb();
  if (id >= 1 && id <= MOVEDB_COUNT) return &gDb[id];
#endif
  if (id >= 1000 && id < 1000 + T_COUNT * 4) return &kLadder[(id - 1000) / 4].m[(id - 1000) % 4];
  return nullptr;
}

int learnable(const Species& s, uint8_t level, const Move* out[kMaxLearn]) {
  int n = 0;
#ifdef BT_REAL_MOVES
  initDb();
  if (s.id >= 1 && s.id <= MOVEDB_SPECIES) {
    for (int i = LEARN_OFF[s.id]; i < LEARN_OFF[s.id + 1] && n < kMaxLearn; i++) {
      int lv = LEARN_DAT[i] >> 9, idx = LEARN_DAT[i] & 511;
      if (lv <= level && idx >= 1 && idx <= MOVEDB_COUNT) out[n++] = &gDb[idx];
    }
    if (n > 0) return n;
    // a species without any damaging level-up move (Magikarp...) falls through to the ladder
  }
#endif
  Entry e[12]; int k = buildLearnset(s, e);
  for (int i = 0; i < k && n < kMaxLearn; i++) if (e[i].lv <= level) out[n++] = e[i].m;
  return n;
}

static void defaultMoves(const Species& s, uint8_t level, const Move* out[4]) {
#ifdef BT_REAL_MOVES
  const Move* all[kMaxLearn];
  int n = learnable(s, level, all);
  if (n > 0 && s.id >= 1 && s.id <= MOVEDB_SPECIES && LEARN_OFF[s.id + 1] > LEARN_OFF[s.id]) {
    for (int i = 0; i < 4; i++) { int idx = n - 4 + i; out[i] = idx >= 0 ? all[idx] : nullptr; }
    int w = 0;
    for (int i = 0; i < 4; i++) if (out[i]) out[w++] = out[i];
    for (; w < 4; w++) out[w] = nullptr;
    return;
  }
#endif
  ladderMoveset(s, level, out);
}

void resolveMoves(const Species& s, uint8_t level, const uint16_t* chosen, const Move* out[4]) {
  bool any = false;
  if (chosen) for (int i = 0; i < 4; i++) if (chosen[i]) any = true;
  if (!any) { defaultMoves(s, level, out); return; }
  const Move* all[kMaxLearn];
  int n = learnable(s, level, all);
  const Move* pick[4] = {nullptr, nullptr, nullptr, nullptr};
  for (int i = 0; i < 4; i++) {
    const Move* m = moveById(chosen[i]);
    bool ok = false;
    for (int k = 0; k < n; k++) if (all[k] == m) ok = true;
    for (int j = 0; j < i; j++) if (pick[j] == m) ok = false;     // no duplicates
    pick[i] = ok ? m : nullptr;
  }
  int next = n - 1;                                               // automatic slots: newest first
  for (int i = 0; i < 4; i++) {
    if (!pick[i]) {                                               // automatic slot, or a pick that is no longer valid
      while (next >= 0) {
        const Move* m = all[next--]; bool used = false;
        for (int j = 0; j < 4; j++) if (pick[j] == m) used = true;
        if (!used) { pick[i] = m; break; }
      }
    }
  }
  for (int i = 0; i < 4; i++) out[i] = pick[i];
  bool none = true;
  for (int i = 0; i < 4; i++) if (out[i]) none = false;
  if (none) defaultMoves(s, level, out);                          // every pick became invalid (evolved...)
}

void movesetAt(const Species& s, uint8_t level, const Move* out[4]) { resolveMoves(s, level, nullptr, out); }
void basicMoveset(const Species& s, uint8_t level, const Move* out[4]) { resolveMoves(s, level, nullptr, out); }

int movesLearnedBetween(const Species& s, uint8_t from, uint8_t to, const Move* out[8]) {
  const Move* a[kMaxLearn]; const Move* b[kMaxLearn];
  int na = learnable(s, from, a), nb = learnable(s, to, b), c = 0;
  for (int i = na; i < nb && c < 8; i++) out[c++] = b[i];      // both lists are ordered by level
  return c;
}

}  // namespace bt
