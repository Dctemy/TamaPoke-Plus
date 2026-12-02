#include "battle_core.h"
#include <math.h>

namespace bt {

static uint16_t scaleHp(uint32_t hp, uint8_t level) {
  uint32_t v = hp * (uint32_t)(kHpPercentBase + level) / 100;
  return (uint16_t)(v > 65535 ? 65535 : v);
}


// Gen 2-5 type chart (Steel and Dark exist, no Fairy), sparse: anything not listed is x1.
// Values are tenths: 0, 5 (half), 20 (double).
struct TE { Type a, d; uint8_t m; };
static const TE kChart[] = {
  {T_NORMAL,T_ROCK,5},{T_NORMAL,T_STEEL,5},{T_NORMAL,T_GHOST,0},
  {T_FIRE,T_FIRE,5},{T_FIRE,T_WATER,5},{T_FIRE,T_ROCK,5},{T_FIRE,T_DRAGON,5},
  {T_FIRE,T_GRASS,20},{T_FIRE,T_ICE,20},{T_FIRE,T_BUG,20},{T_FIRE,T_STEEL,20},
  {T_WATER,T_WATER,5},{T_WATER,T_GRASS,5},{T_WATER,T_DRAGON,5},
  {T_WATER,T_FIRE,20},{T_WATER,T_GROUND,20},{T_WATER,T_ROCK,20},
  {T_ELECTRIC,T_ELECTRIC,5},{T_ELECTRIC,T_GRASS,5},{T_ELECTRIC,T_DRAGON,5},{T_ELECTRIC,T_GROUND,0},
  {T_ELECTRIC,T_WATER,20},{T_ELECTRIC,T_FLYING,20},
  {T_GRASS,T_FIRE,5},{T_GRASS,T_GRASS,5},{T_GRASS,T_POISON,5},{T_GRASS,T_FLYING,5},{T_GRASS,T_BUG,5},
  {T_GRASS,T_DRAGON,5},{T_GRASS,T_STEEL,5},{T_GRASS,T_WATER,20},{T_GRASS,T_GROUND,20},{T_GRASS,T_ROCK,20},
  {T_ICE,T_FIRE,5},{T_ICE,T_WATER,5},{T_ICE,T_ICE,5},{T_ICE,T_STEEL,5},
  {T_ICE,T_GRASS,20},{T_ICE,T_GROUND,20},{T_ICE,T_FLYING,20},{T_ICE,T_DRAGON,20},
  {T_FIGHTING,T_POISON,5},{T_FIGHTING,T_FLYING,5},{T_FIGHTING,T_PSYCHIC,5},{T_FIGHTING,T_BUG,5},{T_FIGHTING,T_GHOST,0},
  {T_FIGHTING,T_NORMAL,20},{T_FIGHTING,T_ICE,20},{T_FIGHTING,T_ROCK,20},{T_FIGHTING,T_DARK,20},{T_FIGHTING,T_STEEL,20},
  {T_POISON,T_POISON,5},{T_POISON,T_GROUND,5},{T_POISON,T_ROCK,5},{T_POISON,T_GHOST,5},{T_POISON,T_STEEL,0},
  {T_POISON,T_GRASS,20},
  {T_GROUND,T_GRASS,5},{T_GROUND,T_BUG,5},{T_GROUND,T_FLYING,0},
  {T_GROUND,T_FIRE,20},{T_GROUND,T_ELECTRIC,20},{T_GROUND,T_POISON,20},{T_GROUND,T_ROCK,20},{T_GROUND,T_STEEL,20},
  {T_FLYING,T_ELECTRIC,5},{T_FLYING,T_ROCK,5},{T_FLYING,T_STEEL,5},
  {T_FLYING,T_GRASS,20},{T_FLYING,T_FIGHTING,20},{T_FLYING,T_BUG,20},
  {T_PSYCHIC,T_PSYCHIC,5},{T_PSYCHIC,T_STEEL,5},{T_PSYCHIC,T_DARK,0},
  {T_PSYCHIC,T_FIGHTING,20},{T_PSYCHIC,T_POISON,20},
  {T_BUG,T_FIRE,5},{T_BUG,T_FIGHTING,5},{T_BUG,T_POISON,5},{T_BUG,T_FLYING,5},{T_BUG,T_GHOST,5},{T_BUG,T_STEEL,5},
  {T_BUG,T_GRASS,20},{T_BUG,T_PSYCHIC,20},{T_BUG,T_DARK,20},
  {T_ROCK,T_FIGHTING,5},{T_ROCK,T_GROUND,5},{T_ROCK,T_STEEL,5},
  {T_ROCK,T_FIRE,20},{T_ROCK,T_ICE,20},{T_ROCK,T_FLYING,20},{T_ROCK,T_BUG,20},
  {T_GHOST,T_NORMAL,0},{T_GHOST,T_DARK,5},{T_GHOST,T_STEEL,5},{T_GHOST,T_PSYCHIC,20},{T_GHOST,T_GHOST,20},
  {T_DRAGON,T_STEEL,5},{T_DRAGON,T_DRAGON,20},
  {T_STEEL,T_FIRE,5},{T_STEEL,T_WATER,5},{T_STEEL,T_ELECTRIC,5},{T_STEEL,T_STEEL,5},{T_STEEL,T_ICE,20},{T_STEEL,T_ROCK,20},
  {T_DARK,T_FIGHTING,5},{T_DARK,T_DARK,5},{T_DARK,T_STEEL,5},{T_DARK,T_PSYCHIC,20},{T_DARK,T_GHOST,20},
};

uint8_t typeMul(Type atk, Type def) {
  for (const TE& e : kChart)
    if (e.a == atk && e.d == def) return e.m;
  return 10;
}

Mon makeMon(const Species& s, uint8_t level, uint8_t iv, const Move* m0,
            const Move* m1, const Move* m2, const Move* m3) {
  Mon m{};
  m.species = &s;
  m.level = level;
  auto stat = [&](uint8_t base) -> uint16_t {
    return (uint16_t)(((2 * base + iv) * level) / 100 + 5);
  };
  m.maxHp = scaleHp(((2 * s.baseHp + iv) * level) / 100 + level + 10, level);
  m.hp = m.maxHp;
  m.atk = stat(s.baseAtk);
  m.def = stat(s.baseDef);
  m.spd = stat(s.baseSpd);
  const Move* ms[4] = {m0, m1, m2, m3};
  for (int i = 0; i < 4; i++) {
    m.moves[i] = ms[i];
    m.pp[i] = ms[i] ? ms[i]->pp : 0;
  }
  return m;
}

uint16_t effAgainst(Type atk, const Type d[2]) {
  uint16_t e = typeMul(atk, d[0]);
  if (d[1] != d[0]) e = (uint16_t)(e * typeMul(atk, d[1]) / 10);
  return e;
}

const char* itemName(uint8_t id) {
  static const char* const n[IT_COUNT] = {"Poke Ball", "Great Ball", "Ultra Ball", "Potion", "Super Potion",
                                          "Hyper Potion", "X Attack", "X Defend", "X Speed", "Rare Candy",
                                          "Protein", "Iron", "Carbos"};
  return id < IT_COUNT ? n[id] : "?";
}
uint16_t potionHeal(uint8_t id) { return id == IT_POTION ? 20 : id == IT_SUPERPOTION ? 50 : id == IT_HYPERPOTION ? 120 : 0; }

Mon makeMonGen1(const Species& s, uint8_t level, const uint8_t dv[4],
                const uint8_t bonus[4], const Move* const moves[4]) {
  Mon m{};
  m.species = &s;
  m.level = level;
  m.maxHp = scaleHp((((s.baseHp + dv[0]) * 2 + bonus[0]) * level) / 100 + level + 10, level);
  m.hp = m.maxHp;
  m.atk = (uint16_t)((((s.baseAtk + dv[1]) * 2 + bonus[1]) * level) / 100 + 5);
  m.def = (uint16_t)((((s.baseDef + dv[2]) * 2 + bonus[2]) * level) / 100 + 5);
  m.spd = (uint16_t)((((s.baseSpd + dv[3]) * 2 + bonus[3]) * level) / 100 + 5);
  for (int i = 0; i < 4; i++) {
    m.moves[i] = moves[i];
    m.pp[i] = moves[i] ? moves[i]->pp : 0;
  }
  return m;
}

Mon makeMonFromStats(const Species& s, uint8_t level, uint16_t atk, uint16_t def,
                     uint16_t spd, const Move* const moves[4]) {
  Mon m{};
  m.species = &s;
  m.level = level;
  m.maxHp = scaleHp(((2 * s.baseHp + 15) * level) / 100 + level + 10, level);
  m.hp = m.maxHp;
  m.atk = atk; m.def = def; m.spd = spd;
  for (int i = 0; i < 4; i++) {
    m.moves[i] = moves[i];
    m.pp[i] = moves[i] ? moves[i]->pp : 0;
  }
  return m;
}

Battle::Battle(const Mon& player, const Mon& foe, bool isWild, uint32_t seed)
    : wild(isWild), rng(seed) {
  mon[0] = player;
  mon[1] = foe;
}

int Battle::moveScore(const Mon& a, uint8_t slot, const Mon& d) {
  const Move* m = slot < 4 ? a.moves[slot] : nullptr;
  if (!m || a.pp[slot] == 0) return -1;
  if (m->power == 0) return 0;
  int eff = effAgainst(m->type, d.species->types);
  int v = m->power * eff / 10;
  if (m->type == a.species->types[0] || m->type == a.species->types[1]) v = v * 3 / 2;
  return v * m->accuracy / 100;
}

Action Battle::bestAction(uint8_t side) const {
  Action a; a.kind = A_FIGHT; a.arg = 0;
  int best = -2;
  for (uint8_t i = 0; i < 4; i++) {
    int sc = moveScore(mon[side], i, mon[side ^ 1]);
    if (sc > best) { best = sc; a.arg = i; }
  }
  return a;
}

Action Battle::foeAI() {
  bool smart = rng.range(100) < aiSkill;      // always one draw: keeps replays deterministic
  if (smart) return bestAction(1);
  uint8_t usable[4], n = 0;
  for (uint8_t i = 0; i < 4; i++)
    if (mon[1].moves[i] && mon[1].pp[i] > 0) usable[n++] = i;
  Action a;
  a.kind = A_FIGHT;
  a.arg = n ? usable[rng.range(n)] : 0;
  return a;
}

void Battle::doMove(uint8_t side, uint8_t slot, EventLog& out) {
  Mon& atk = mon[side];
  Mon& def = mon[side ^ 1];
  const Move* mv = (slot < 4) ? atk.moves[slot] : nullptr;
  if (!mv) return;
  if (atk.pp[slot] == 0) { out.push(E_NO_PP, side, slot); return; }
  atk.pp[slot]--;
  out.push(E_MOVE_USED, side, slot);

  if (rng.range(100) >= mv->accuracy) { out.push(E_MISS, side); return; }
  if (mv->power == 0) return;  // status effects: future work

  uint16_t eff = effAgainst(mv->type, def.species->types);
  if (eff != 10) out.push(E_EFFECT, side, eff);

  uint32_t dmg = ((2u * atk.level / 5 + 2) * mv->power * atk.atk / def.def) / 50 + 2;
  if (mv->type == atk.species->types[0] || mv->type == atk.species->types[1])
    dmg = dmg * 3 / 2;  // STAB
  dmg = dmg * eff / 10;
  dmg = dmg * (85 + rng.range(16)) / 100;
  if (eff > 0 && dmg == 0) dmg = 1;

  def.hp = (dmg >= def.hp) ? 0 : (uint16_t)(def.hp - dmg);
  out.push(E_DAMAGE, side ^ 1, (uint16_t)dmg, def.hp);
  if (def.hp == 0) out.push(E_FAINT, side ^ 1);
}

bool Battle::throwBall(uint8_t ballType, EventLog& out) {
  out.push(E_BALL_THROW, 0, ballType);
  if (!wild) { out.push(E_BROKE_FREE); return false; }
  static const uint8_t mult10[3] = {10, 15, 20};
  const Mon& f = mon[1];
  float a = (3.0f * f.maxHp - 2.0f * f.hp) * f.species->catchRate *
            (mult10[ballType > 2 ? 2 : ballType] / 10.0f) / (3.0f * f.maxHp);
  if (a >= 255.0f) {
    for (uint8_t i = 1; i <= 3; i++) out.push(E_SHAKE, 1, i);
    out.push(E_CAUGHT); outcome = O_CAUGHT; return true;
  }
  float b = 1048560.0f / sqrtf(sqrtf(16711680.0f / a));
  for (uint8_t i = 1; i <= 3; i++) {
    if (rng.range(65536) >= (uint32_t)b) { out.push(E_BROKE_FREE); return false; }
    out.push(E_SHAKE, 1, i);
  }
  if (rng.range(65536) >= (uint32_t)b) { out.push(E_BROKE_FREE); return false; }
  out.push(E_CAUGHT); outcome = O_CAUGHT; return true;
}

void Battle::useItem(uint8_t id, EventLog& out) {
  Mon& m = mon[0];
  if (id >= IT_POTION && id <= IT_HYPERPOTION) {
    uint16_t heal = potionHeal(id), room = (uint16_t)(m.maxHp - m.hp);
    if (heal > room) heal = room;
    m.hp = (uint16_t)(m.hp + heal);
    out.push(E_HEAL, 0, heal, m.hp);
  } else if (id >= IT_XATTACK && id <= IT_XSPEED) {
    uint8_t stat = (uint8_t)(id - IT_XATTACK), bit = (uint8_t)(1u << stat);
    if (m.boostMask & bit) { out.push(E_BOOST, 0, stat, 0); return; }   // already boosted
    m.boostMask |= bit;
    uint16_t* v = stat == 0 ? &m.atk : stat == 1 ? &m.def : &m.spd;
    *v = (uint16_t)(*v * 3 / 2);
    out.push(E_BOOST, 0, stat, 1);
  }
}

bool Battle::tryRun(EventLog& out) {
  if (!wild) { out.push(E_RUN_FAIL); return false; }
  runAttempts++;
  uint32_t f = (mon[0].spd * 128u / (mon[1].spd ? mon[1].spd : 1) + 30u * runAttempts);
  if (mon[0].spd >= mon[1].spd || rng.range(256) < (f & 0xFF)) {
    out.push(E_RUN_OK); outcome = O_FLED; return true;
  }
  out.push(E_RUN_FAIL); return false;
}

void Battle::step(Action pa, Action fa, EventLog& out) {
  out.n = 0;
  if (outcome != O_ONGOING) return;

  // Items and fleeing happen before any move.
  if (pa.kind == A_BALL) { if (throwBall(pa.arg, out)) return; pa.kind = A_NONE; }
  else if (pa.kind == A_RUN) { if (tryRun(out)) return; pa.kind = A_NONE; }
  else if (pa.kind == A_ITEM) { useItem(pa.arg, out); pa.kind = A_NONE; }
  if (fa.kind != A_FIGHT) fa.kind = A_NONE;  // foe items/run: future work

  Action acts[2] = {pa, fa};
  int8_t pri[2];
  for (int s = 0; s < 2; s++) {
    const Move* m = (acts[s].kind == A_FIGHT && acts[s].arg < 4)
                        ? mon[s].moves[acts[s].arg] : nullptr;
    pri[s] = m ? m->priority : 0;
  }
  uint8_t first = 0;
  if (pri[1] != pri[0]) first = pri[1] > pri[0] ? 1 : 0;
  else if (mon[1].spd != mon[0].spd) first = mon[1].spd > mon[0].spd ? 1 : 0;
  else first = (uint8_t)rng.range(2);

  for (int i = 0; i < 2; i++) {
    uint8_t s = i == 0 ? first : first ^ 1;
    if (mon[s].hp == 0 || acts[s].kind != A_FIGHT) continue;
    doMove(s, acts[s].arg, out);
    if (mon[s ^ 1].hp == 0) {
      outcome = (s == 0) ? O_WON : O_LOST;
      return;
    }
  }
}

}  // namespace bt
