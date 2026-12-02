// balance_sim.cpp - Monte-Carlo balance check for the battle engine.
//   g++ -std=c++17 -O2 src/battle_core.cpp src/battle_data.cpp test/balance_sim.cpp -o balance_sim && ./balance_sim
#include "../../battle_core.h"
#include "../../battle_data.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
using namespace bt;

static Species S(int id, const char* n, Type a, Type b, int hp, int at, int df, int sp) {
  return Species{(uint16_t)id, n, {a, b}, (uint8_t)hp, (uint8_t)at, (uint8_t)df, (uint8_t)sp, 100};
}
static int HPS = 100;  // experiment: HP multiplier in % applied to both sides
static int PL = 7;   // pet level for the wild sections (./balance_sim level 30)
static Species BULBA = S(1, "Bulbasaur", T_GRASS, T_POISON, 45, 49, 49, 45);
static Species CHARM = S(4, "Charmander", T_FIRE, T_FIRE, 39, 52, 43, 65);
static Species SQUIR = S(7, "Squirtle", T_WATER, T_WATER, 44, 48, 65, 43);
static Species POOL[] = {
  S(10, "Caterpie", T_BUG, T_BUG, 45, 30, 35, 45),     S(13, "Weedle", T_BUG, T_POISON, 40, 35, 30, 50),
  S(16, "Pidgey", T_NORMAL, T_FLYING, 40, 45, 40, 56), S(19, "Rattata", T_NORMAL, T_NORMAL, 30, 56, 35, 72),
  S(25, "Pikachu", T_ELECTRIC, T_ELECTRIC, 35, 55, 40, 90), S(41, "Zubat", T_POISON, T_FLYING, 40, 45, 35, 55),
  S(43, "Oddish", T_GRASS, T_POISON, 45, 50, 55, 30),  S(27, "Sandshrew", T_GROUND, T_GROUND, 50, 75, 85, 40),
  S(66, "Machop", T_FIGHTING, T_FIGHTING, 70, 80, 50, 35), S(74, "Geodude", T_ROCK, T_GROUND, 40, 80, 100, 20),
  S(63, "Abra", T_PSYCHIC, T_PSYCHIC, 25, 20, 15, 90), S(129, "Magikarp", T_WATER, T_WATER, 20, 10, 55, 80),
  S(150, "Mewtwo", T_PSYCHIC, T_PSYCHIC, 106, 110, 90, 130),
};
static const int NPOOL = sizeof(POOL) / sizeof(POOL[0]);

static Mon build(const Species& s, int lvl, int dv);
static Mon build0(const Species& s, int lvl, int dv) {
  const Move* mv[4]; basicMoveset(s, (uint8_t)lvl, mv);
  uint8_t d[4] = {(uint8_t)dv, (uint8_t)dv, (uint8_t)dv, (uint8_t)dv}, b[4] = {0, 0, 0, 0};
  return makeMonGen1(s, (uint8_t)lvl, d, b, mv);
}
static Mon build(const Species& s, int lvl, int dv) { Mon m = build0(s, lvl, dv); int pct = HPS > 0 ? HPS : (HPS == 0 ? 100 : 100 + (-HPS) + lvl);   // HPS<0: (100+|HPS|+level)%
  m.maxHp = (uint16_t)(m.maxHp * pct / 100); m.hp = m.maxHp; return m; }
static void scaleMon(Mon& m, float k) {
  auto f = [&](uint16_t v) { uint16_t r = (uint16_t)(v * k + 0.5f); return r ? r : (uint16_t)1; };
  m.maxHp = f(m.maxHp); m.hp = m.maxHp; m.atk = f(m.atk); m.def = f(m.def); m.spd = f(m.spd);
}
static int bst(const Species& s) { return s.baseHp + s.baseAtk + s.baseDef + s.baseSpd; }

struct Res { bool won; int turns; float hpLeft; int maxHit; };
// skill: % of turns the player picks the best move (rest random)
static Res fight(Mon a, Mon b, uint32_t seed, int playerSkill, int foeSkill) {
  Battle bt(a, b, false, seed); bt.aiSkill = (uint8_t)foeSkill;
  Rng pr(seed * 7919u + 1);
  Res r{false, 0, 0, 0}; EventLog log;
  while (bt.outcome == O_ONGOING && r.turns < 100) {
    Action pa = (int)pr.range(100) < playerSkill ? bt.bestAction(0) : Action{A_FIGHT, (uint8_t)pr.range(3)};
    if (!bt.mon[0].moves[pa.arg]) pa.arg = 0;
    bt.step(pa, bt.foeAI(), log); r.turns++;
    for (int i = 0; i < log.n; i++)
      if (log.ev[i].kind == E_DAMAGE && log.ev[i].side == 1 && log.ev[i].a > r.maxHit) r.maxHit = log.ev[i].a;
  }
  r.won = bt.outcome == O_WON; r.hpLeft = (float)bt.mon[0].hp / bt.mon[0].maxHp;
  return r;
}

static void sweep() {
  puts("foeAI% handicap | expert  casual  random  | turns(expert)");
  const int N = 6000;
  int skills[] = {20, 35, 50, 70};
  float hands[] = {0.80f, 0.90f, 1.00f};
  for (int fs : skills) for (float hd : hands) {
    double win[3] = {0, 0, 0}, turns = 0; int cnt = 0;
    int pl[3] = {100, 50, 0};
    for (int k = 0; k < N; k++) {
      Rng r(k * 2654435761u + 11);
      const Species& sp = POOL[r.range(NPOOL - 1)];                // exclude Mewtwo
      int fl = PL + (int)r.range(5) - 2; if (fl < 1) fl = 1;
      Mon me = build(CHARM, PL, 7), foe = build(sp, fl, (int)r.range(16));
      float kk = (float)bst(CHARM) / bst(sp); kk = kk < 0.8f ? 0.8f : (kk > 1.2f ? 1.2f : kk);
      scaleMon(foe, kk * hd);
      for (int m = 0; m < 3; m++) { Res res = fight(me, foe, 9000 + k, pl[m], fs); win[m] += res.won; if (m == 0) turns += res.turns; }
      cnt++;
    }
    printf("  %3d    %.2f    | %5.1f%% %5.1f%% %5.1f%% | %.1f\n", fs, hd, 100 * win[0] / cnt, 100 * win[1] / cnt, 100 * win[2] / cnt, turns / cnt);
  }
}

int main(int argc, char** argv) {
  if (argc > 3) HPS = atoi(argv[3]);
  if (argc > 2 && !strcmp(argv[1], "level")) PL = atoi(argv[2]);
  else if (argc > 1) { sweep(); return 0; }
  const int N = 3000;
  puts("== Starter triangle, level 12, both sides always pick the best move ==");
  Species* st[3] = {&CHARM, &BULBA, &SQUIR};
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) {
    if (i == j) continue;
    int w = 0; long turns = 0;
    for (int n = 0; n < N; n++) { Res r = fight(build(*st[i], 12, 7), build(*st[j], 12, 7), 100 + n, 100, 100); w += r.won; turns += r.turns; }
    printf("  %-10s vs %-10s : %5.1f%% wins, %.1f turns\n", st[i]->name, st[j]->name, 100.0 * w / N, (double)turns / N);
  }

  printf("\n== Wild encounters for a Lv%d Charmander", PL); puts(" (foe Lv +-2, stats matched to pet)"); if (0) puts(" (foe Lv 5..9, stats matched to pet) ==");
  struct Mode { const char* name; int skill; } modes[] = {{"expert  (always best move)", 100}, {"casual  (50% best move)", 50}, {"random  (button mashing)", 0}};
  for (const Mode& md : modes) {
    int w = 0, n = 0; long turns = 0; double hp = 0; int oneShots = 0, maxHit = 0;
    for (int k = 0; k < N * 4; k++) {
      Rng r(k * 2654435761u + 11);
      const Species& fs = POOL[r.range(NPOOL)];
      if (fs.id == 150 && PL < 40) continue;              // legendaries need level 40+ (same rule as the game)
      int fl = PL + (int)r.range(5) - 2; if (fl < 1) fl = 1;
      Mon me = build(CHARM, PL, 7);
      Mon foe = build(fs, fl, (int)r.range(16));
      float kk = (float)bst(CHARM) / bst(fs); kk = kk < 0.8f ? 0.8f : (kk > 1.2f ? 1.2f : kk);
      scaleMon(foe, kk * 0.85f);                       // = kWildHandicap in battle_glue.cpp
      Res res = fight(me, foe, 5000 + k, md.skill, 40); // = kWildAiSkill
      n++; w += res.won; turns += res.turns; if (res.won) hp += res.hpLeft;
      if (res.maxHit >= foe.maxHp) oneShots++;           // you one-shotted it
      if (res.maxHit > maxHit) maxHit = res.maxHit;
    }
    printf("  %-28s win %5.1f%% | %.1f turns | HP left when won %.0f%% | one-shot kills %.1f%%\n",
           md.name, 100.0 * w / n, (double)turns / n, w ? 100.0 * hp / w : 0.0, 100.0 * oneShots / n);
  }
  return 0;
}
