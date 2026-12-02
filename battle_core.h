// battle_core.h - hardware-independent turn-based battle engine.
// No Arduino/LVGL includes: runs on the ESP32-S3 and on a desktop PC.
//
// Design rules:
//  1. The engine never draws. step() resolves ONE turn and returns an
//     EventLog; the UI plays the events back as animations/text.
//  2. Deterministic: all randomness comes from Rng(seed). Same seed +
//     same actions => identical events. This is what makes LAN battles
//     (lockstep: exchange Actions only) and replays/debugging possible.
#pragma once
#include <stdint.h>

namespace bt {

enum Type : uint8_t {
  T_NORMAL, T_FIRE, T_WATER, T_ELECTRIC, T_GRASS, T_ICE, T_FIGHTING,
  T_POISON, T_GROUND, T_FLYING, T_PSYCHIC, T_BUG, T_ROCK, T_GHOST,
  T_DRAGON, T_STEEL, T_DARK, T_COUNT
};

// Effectiveness in tenths: 0, 5 (half), 10 (normal), 20 (double).
uint8_t typeMul(Type atk, Type def);
// Effectiveness of an attack type against a (possibly single-typed) defender, in tenths:
// 0, 2 (x0.25), 5, 10, 20, 40. A mono-type species lists its type twice and counts ONCE.
uint16_t effAgainst(Type atk, const Type defTypes[2]);

struct Move {
  const char* name;
  Type    type;
  uint8_t power;      // 0 = no damage (status moves come later)
  uint8_t accuracy;   // 1..100
  uint8_t pp;
  int8_t  priority;   // higher acts first
};

struct Species {
  uint16_t    id;
  const char* name;
  Type        types[2];          // use same type twice for mono-type
  uint8_t     baseHp, baseAtk, baseDef, baseSpd;
  uint8_t     catchRate;         // 3..255, higher = easier
};

struct Mon {
  const Species* species;
  uint8_t  level;
  uint16_t maxHp, hp, atk, def, spd;
  const Move* moves[4];
  uint8_t  pp[4];
  uint8_t  boostMask;   // bit0 atk, bit1 def, bit2 spd: X-items used this battle (one each)
};

// Inventory slots. Balls are 0..2 and match Action::arg for A_BALL.
enum ItemId : uint8_t {
  IT_POKEBALL, IT_GREATBALL, IT_ULTRABALL,
  IT_POTION, IT_SUPERPOTION, IT_HYPERPOTION,
  IT_XATTACK, IT_XDEFEND, IT_XSPEED,
  IT_RARECANDY,                 // outside battle: +1 level
  IT_PROTEIN, IT_IRON, IT_CARBOS,   // outside battle: +training in ATK / DEF / SPD
  IT_COUNT
};
const char* itemName(uint8_t id);            // "Potion", "X Attack", ...
uint16_t    potionHeal(uint8_t id);          // HP restored by IT_POTION..IT_HYPERPOTION

// All HP is multiplied by (kHpPercentBase + level)%. Move power grows with level tier while
// Gen-1 HP only grows linearly, so without this high-level fights are over in one hit.
// Tuned with test/balance_sim.cpp: ~4 turns at Lv7, ~2.5 turns at Lv50.
constexpr int kHpPercentBase = 160;

// iv: 0..31 applied equally for now; per-stat IVs/EVs plug in here later.
Mon makeMon(const Species& s, uint8_t level, uint8_t iv, const Move* m0,
            const Move* m1 = nullptr, const Move* m2 = nullptr,
            const Move* m3 = nullptr);

// Gen-1 style build: stat = ((base + dv) * 2 + bonus) * level / 100 + 5
// dv[4] = {hp, atk, def, spd} 0..15 (genes), bonus[4] 0..63 (training / "stat exp").
// makeMon() with iv = 2*dv is the same formula with bonus 0.
Mon makeMonGen1(const Species& s, uint8_t level, const uint8_t dv[4],
                const uint8_t bonus[4], const Move* const moves[4]);

// For the pet game: ATK/DEF/SPD come from Pet (genes + training), HP is derived.
Mon makeMonFromStats(const Species& s, uint8_t level, uint16_t atk, uint16_t def,
                     uint16_t spd, const Move* const moves[4]);

struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  uint32_t range(uint32_t n) { return next() % n; }
};

enum ActionKind : uint8_t { A_NONE, A_FIGHT, A_BALL, A_RUN, A_ITEM };
struct Action {
  ActionKind kind = A_NONE;
  uint8_t    arg  = 0;   // A_FIGHT: move slot 0-3 | A_BALL: 0..2 | A_ITEM: ItemId (potion / X-item)
};

enum EventKind : uint8_t {
  E_MOVE_USED,   // side, a=slot
  E_NO_PP,       // side, a=slot
  E_MISS,        // side
  E_EFFECT,      // side=attacker, a=effectiveness x10 (0/5/20)
  E_DAMAGE,      // side=target, a=damage, b=new hp
  E_FAINT,       // side
  E_BALL_THROW,  // a=ball type
  E_SHAKE,       // a=shake number (1..3)
  E_CAUGHT,
  E_BROKE_FREE,
  E_RUN_OK,
  E_RUN_FAIL,
  E_HEAL,        // side, a=hp restored, b=new hp
  E_BOOST        // side, a=stat (0 atk, 1 def, 2 spd), b=1 applied / 0 no effect
};
struct Event { EventKind kind; uint8_t side; uint16_t a; uint16_t b; };

struct EventLog {
  Event   ev[24];
  uint8_t n = 0;
  void push(EventKind k, uint8_t side = 0, uint16_t a = 0, uint16_t b = 0) {
    if (n < 24) ev[n++] = Event{k, side, a, b};
  }
};

enum Outcome : uint8_t { O_ONGOING, O_WON, O_LOST, O_CAUGHT, O_FLED };

// side 0 = player, side 1 = foe/opponent.
class Battle {
 public:
  Battle(const Mon& player, const Mon& foe, bool wild, uint32_t seed);

  // Foe AI. With probability aiSkill% it plays the move with the best expected
  // damage (type matchup, STAB, accuracy); otherwise a random usable move.
  Action foeAI();
  // Best expected-damage move for `side` (first slot wins ties). Also handy for tests.
  Action bestAction(uint8_t side) const;
  // Expected-damage score of a move slot, -1 if unusable.
  static int moveScore(const Mon& atk, uint8_t slot, const Mon& def);
  uint8_t aiSkill = 70;

  // Resolve one full turn. For LAN, both devices call this with the same
  // (playerAction, foeAction) pair and the same seed.
  void step(Action playerAct, Action foeAct, EventLog& out);

  Mon     mon[2];
  Outcome outcome = O_ONGOING;
  bool    wild;
  Rng     rng;

 private:
  uint8_t runAttempts = 0;
  bool throwBall(uint8_t ballType, EventLog& out);
  bool tryRun(EventLog& out);
  void useItem(uint8_t id, EventLog& out);
  void doMove(uint8_t side, uint8_t slot, EventLog& out);
};

}  // namespace bt
