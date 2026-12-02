#include "battle_sfx.h"

namespace bt {
namespace {

struct Info { uint8_t prio; uint16_t durMs; };      // prio: 0 low, 1 mid, 2 high
const Info kInfo[SX_COUNT] = {
  /* NONE   */ {0, 0},
  /* TAP    */ {0, 40},  /* BACK   */ {0, 40},
  /* MOVE   */ {1, 120}, /* HIT    */ {1, 150}, /* SUPER  */ {1, 260}, /* WEAK   */ {1, 150}, /* MISS   */ {1, 150},
  /* FAINT  */ {2, 500}, /* SENDOUT*/ {1, 200},
  /* THROW  */ {1, 150}, /* SHAKE  */ {1, 150}, /* CAUGHT */ {2, 900}, /* BREAK  */ {1, 250},
  /* HEAL   */ {1, 350}, /* BOOST  */ {1, 250}, /* ITEM   */ {1, 120}, /* RUN    */ {1, 250},
  /* WIN    */ {2, 1000}, /* LOSE   */ {2, 1700}, /* BADGE  */ {2, 1200},
};

struct Req { Sfx id; uint32_t t; };
Req q[kSfxQueue];
int n = 0;
uint32_t lastQueued[SX_COUNT];
bool seen[SX_COUNT];
uint32_t lastPlay = 0;
uint32_t busyDur = 0;                   // how long the sound handed over last is expected to play
bool everPlayed = false;
uint8_t busyPrio = 0;
SfxBackend backend = nullptr;
SfxStats stats = {0, 0, 0};

inline uint32_t age(uint32_t now, uint32_t t) { return (uint32_t)(now - t); }
inline bool before(uint32_t a, uint32_t b) { return (int32_t)(a - b) < 0; }   // wrap-safe a < b

void removeAt(int i) { for (int k = i; k < n - 1; k++) q[k] = q[k + 1]; n--; }

}  // namespace

void sfxSetBackend(SfxBackend fn) { backend = fn; }

void sfxClear() { n = 0; }
SfxStats sfxStats() { return stats; }

void sfxQueue(Sfx id, uint32_t now) {
  if (id == SX_NONE || id >= SX_COUNT || !backend) return;
  stats.queued++;
  if (seen[id] && age(now, lastQueued[id]) < kSfxDedupMs) { stats.dropped++; return; }
  seen[id] = true; lastQueued[id] = now;

  if (n == kSfxQueue) {                               // full: evict the least important, oldest request
    int v = 0;
    for (int i = 1; i < n; i++) {
      uint8_t pi = kInfo[q[i].id].prio, pv = kInfo[q[v].id].prio;
      if (pi < pv || (pi == pv && before(q[i].t, q[v].t))) v = i;
    }
    if (kInfo[q[v].id].prio > kInfo[id].prio) { stats.dropped++; return; }   // new one is the least important
    removeAt(v); stats.dropped++;
  }
  q[n++] = Req{id, now};
}

void sfxPump(uint32_t now) {
  if (!backend) { n = 0; return; }
  for (int i = 0; i < n;) {                           // drop requests that waited too long
    uint32_t lim = kInfo[q[i].id].prio == 2 ? kSfxStaleHighMs : kSfxStaleMs;
    if (age(now, q[i].t) > lim) { removeAt(i); stats.dropped++; } else i++;
  }
  if (n == 0) return;
  if (everPlayed && age(now, lastPlay) < kSfxMinGapMs) return;

  int best = 0;                                       // most important first, then oldest
  for (int i = 1; i < n; i++) {
    uint8_t pi = kInfo[q[i].id].prio, pb = kInfo[q[best].id].prio;
    if (pi > pb || (pi == pb && before(q[i].t, q[best].t))) best = i;
  }
  uint8_t prio = kInfo[q[best].id].prio;
  if (everPlayed && age(now, lastPlay) < busyDur && prio <= busyPrio) return;   // equal/better still playing: wait

  Sfx id = q[best].id;
  removeAt(best);
  backend(id);
  everPlayed = true; lastPlay = now; busyDur = kInfo[id].durMs; busyPrio = prio;
  stats.played++;
}

}  // namespace bt
