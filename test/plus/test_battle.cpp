#include "../../battle_core.h"
#include "../../battle_data.h"
#include <stdio.h>
#include <string.h>
using namespace bt;

static const Move TACKLE   {"Tackle",    T_NORMAL, 40, 100, 35, 0};
static const Move EMBER    {"Ember",     T_FIRE,   40, 100, 25, 0};
static const Move WATERGUN {"Water Gun", T_WATER,  40, 100, 25, 0};
static const Move QUICK    {"Quick Atk", T_NORMAL, 40, 100, 30, 1};
static const Species CHAR {4,  "Charmander", {T_FIRE,  T_FIRE},  39, 52, 43, 65, 45};
static const Species SQUI {7,  "Squirtle",   {T_WATER, T_WATER}, 44, 48, 65, 43, 45};
static const Species PIDG {16, "Pidgey",     {T_NORMAL,T_FLYING},40, 45, 40, 56, 255};

static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static void runBattle(uint32_t seed, EventLog* all, int* total) {
  Battle b(makeMon(CHAR, 12, 15, &EMBER, &TACKLE),
           makeMon(SQUI, 12, 15, &WATERGUN, &TACKLE), false, seed);
  *total = 0;
  for (int turn = 0; turn < 60 && b.outcome == O_ONGOING; turn++) {
    Action pa{A_FIGHT, (uint8_t)(turn % 2)};
    EventLog log;
    b.step(pa, b.foeAI(), log);
    for (int i = 0; i < log.n && *total < 4000; i++) all[(*total)++ / 24].ev[(*total) % 24] = log.ev[i];
  }
}

int main() {
  // 1. Determinism: same seed -> same outcome and same event stream.
  static EventLog a[200], c[200]; int na, nc;
  memset(a, 0, sizeof a); memset(c, 0, sizeof c);
  runBattle(1234, a, &na); runBattle(1234, c, &nc);
  CHECK(na == nc && memcmp(a, c, sizeof a) == 0, "same seed must replay identically");

  // 2. Type effectiveness.
  CHECK(typeMul(T_WATER, T_FIRE) == 20, "water > fire");
  CHECK(typeMul(T_FIRE, T_WATER) == 5,  "fire < water");
  CHECK(typeMul(T_ELECTRIC, T_GROUND) == 0, "ground immune to electric");

  // 3. Priority: Quick Attack user moves first even when slower.
  { Battle b(makeMon(SQUI, 10, 10, &QUICK), makeMon(CHAR, 10, 10, &TACKLE), false, 7);
    EventLog l; b.step({A_FIGHT,0}, {A_FIGHT,0}, l);
    CHECK(l.ev[0].kind == E_MOVE_USED && l.ev[0].side == 0, "priority move goes first"); }

  // 4. Wild battle to the finish, then catch odds by HP.
  int caughtFull = 0, caughtLow = 0, N = 2000;
  for (int i = 0; i < N; i++) {
    for (int low = 0; low < 2; low++) {
      Mon foe = makeMon(PIDG, 5, 10, &TACKLE);
      if (low) foe.hp = 1;
      Battle b(makeMon(CHAR, 10, 10, &EMBER), foe, true, 1000 + i);
      EventLog l; b.step({A_BALL, 0}, {A_FIGHT, 0}, l);
      if (b.outcome == O_CAUGHT) (low ? caughtLow : caughtFull)++;
    }
  }
  printf("Pidgey (rate 255) catch @full HP: %d/%d, @1 HP: %d/%d\n", caughtFull, N, caughtLow, N);
  CHECK(caughtLow >= caughtFull, "lower HP must not lower catch chance");

  // 5. Trainer battles cannot be caught or fled from.
  { Battle b(makeMon(CHAR,10,10,&EMBER), makeMon(SQUI,10,10,&WATERGUN), false, 3);
    EventLog l; b.step({A_BALL,0}, {A_NONE,0}, l);
    CHECK(b.outcome == O_ONGOING, "can't catch trainer mon");
    b.step({A_RUN,0}, {A_NONE,0}, l);
    CHECK(b.outcome == O_ONGOING, "can't flee trainer battle"); }

  // 6. Type chart sanity + mono-type counted once (regression: it used to be squared).
  { Type grass[2] = {T_GRASS, T_GRASS}, rockground[2] = {T_ROCK, T_GROUND}, fire[2] = {T_FIRE, T_FIRE},
         normFly[2] = {T_NORMAL, T_FLYING}, ghost[2] = {T_GHOST, T_GHOST};
    CHECK(effAgainst(T_FIRE, grass) == 20, "fire x2 vs mono grass (not x4)");
    CHECK(effAgainst(T_WATER, fire) == 20, "water x2 vs mono fire");
    CHECK(effAgainst(T_FIRE, fire) == 5,   "fire x0.5 vs mono fire (not x0.25)");
    CHECK(effAgainst(T_WATER, rockground) == 40, "water x4 vs rock/ground");
    CHECK(effAgainst(T_ELECTRIC, normFly) == 20, "electric x2 vs normal/flying");
    CHECK(effAgainst(T_NORMAL, ghost) == 0, "normal x0 vs ghost");
    CHECK(effAgainst(T_GROUND, normFly) == 0, "ground x0 vs flying");
    Type steelFlying[2] = {T_STEEL, T_FLYING}, dark[2] = {T_DARK, T_DARK}, psy[2] = {T_PSYCHIC, T_PSYCHIC}, bug[2] = {T_BUG, T_BUG}, poison[2] = {T_POISON, T_POISON};
    CHECK(effAgainst(T_PSYCHIC, dark) == 0, "psychic x0 vs dark");
    CHECK(effAgainst(T_GHOST, psy) == 20, "ghost x2 vs psychic (Gen 2+ fix)");
    CHECK(effAgainst(T_POISON, steelFlying) == 0, "poison x0 vs steel");
    CHECK(effAgainst(T_FIRE, steelFlying) == 20, "fire x2 vs steel/flying");
    CHECK(effAgainst(T_ELECTRIC, steelFlying) == 20, "electric x2 vs steel/flying (steel is neutral to electric)");
    CHECK(effAgainst(T_GRASS, steelFlying) == 2, "grass x0.5 * x0.5 = x0.25 vs steel/flying");
    CHECK(effAgainst(T_BUG, poison) == 5, "bug x0.5 vs poison (Gen 2+ fix)");
    CHECK(effAgainst(T_FIGHTING, dark) == 20, "fighting x2 vs dark"); }

  // 7. Learnsets: <=4 moves, level-gated, always something to fight with.
  { Species fireM {4, "CHARMANDER", {T_FIRE, T_FIRE}, 39, 52, 43, 65, 45};
    Species grPoi {1, "BULBASAUR", {T_GRASS, T_POISON}, 45, 49, 49, 45, 45};
    const Move* m[4];
    movesetAt(fireM, 1, m);
    CHECK(m[0] && m[1] && !m[2] && !m[3], "level 1: exactly 2 moves (Tackle + type move)");
    movesetAt(fireM, 12, m);
    int cnt = 0; for (int i = 0; i < 4; i++) cnt += m[i] != nullptr;
    CHECK(cnt == 4, "level 12 has 4 moves");
    bool hasFlameWheel = false; for (int i = 0; i < 4; i++) if (m[i] && m[i]->power == 60 && m[i]->type == T_FIRE) hasFlameWheel = true;
    CHECK(hasFlameWheel, "fire tier-2 unlocks at 12");
    movesetAt(grPoi, 50, m);
    int maxPow = 0; for (int i = 0; i < 4; i++) { CHECK(m[i] != nullptr, "level 50 has 4 moves"); if (m[i] && m[i]->power > maxPow) maxPow = m[i]->power; }
    CHECK(maxPow >= 120, "level 50 knows a tier-4 move");
    const Move* nw[8]; int c = movesLearnedBetween(fireM, 5, 12, nw);
    CHECK(c == 2, "Quick Attack (6) and Flame Wheel (12) learned between 5 and 12"); }

  // 8. Items: potion caps at max HP, X item boosts once.
  { Species sp {4, "A", {T_FIRE, T_FIRE}, 39, 52, 43, 65, 45};
    const Move* mv[4] = {&moveForType(T_FIRE), nullptr, nullptr, nullptr};
    uint8_t dv[4] = {7,7,7,7}, bn[4] = {0,0,0,0};
    Mon me = makeMonGen1(sp, 20, dv, bn, mv), foe = makeMonGen1(sp, 20, dv, bn, mv);
    me.hp = me.maxHp - 5;
    Battle b(me, foe, true, 5); EventLog l;
    b.step({A_ITEM, IT_HYPERPOTION}, {A_NONE, 0}, l);
    CHECK(l.ev[0].kind == E_HEAL && l.ev[0].a == 5 && b.mon[0].hp == b.mon[0].maxHp, "potion heals only the missing HP");
    uint16_t atk0 = b.mon[0].atk;
    b.step({A_ITEM, IT_XATTACK}, {A_NONE, 0}, l);
    CHECK(b.mon[0].atk == atk0 * 3 / 2 && l.ev[0].b == 1, "X Attack x1.5");
    b.step({A_ITEM, IT_XATTACK}, {A_NONE, 0}, l);
    CHECK(b.mon[0].atk == atk0 * 3 / 2 && l.ev[0].b == 0, "X Attack does not stack"); }

  printf(fails ? "\n%d test(s) FAILED\n" : "\nAll tests passed\n", fails);
  return fails != 0;
}
