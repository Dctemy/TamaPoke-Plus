#include "species_db.h"
#if __has_include("bdex.h")
#include "bdex.h"
#define HAVE_BDEX 1
#else
#define HAVE_BDEX 0
#include "dex.h"
#endif

namespace sdb {

#if HAVE_BDEX

int count() { return BDEX_COUNT; }
bool full() { return true; }
bool get(int dex, Info& o) {
  if (dex < 1 || dex > BDEX_COUNT) return false;
  const BDexEntry& e = BDEX_TBL[dex];
  if (e.gen == 0) return false;                      // hole in the table
  o = Info{e.name, e.gen, e.type, e.type2, e.hp, e.atk, e.def, e.spd, e.catchRate, e.minLevel,
           (e.flags & 1) != 0, (e.flags & 2) != 0};
  return true;
}
int genOf(int dex) { return (dex < 1 || dex > BDEX_COUNT) ? 0 : BDEX_TBL[dex].gen; }

#else  // fallback: original 151

namespace {
uint8_t minLevel[DEX_COUNT + 1];
void build() {
  static bool done = false;
  if (done) return;
  done = true;
  for (int i = 0; i <= DEX_COUNT; i++) minLevel[i] = 1;
  for (int i = 1; i <= DEX_COUNT; i++) {
    int to = DEX_TBL[i].evolvesTo;
    if (to > 0 && to <= DEX_COUNT && DEX_TBL[i].evolveLevel > minLevel[to]) minLevel[to] = DEX_TBL[i].evolveLevel;
  }
}
}  // namespace

int count() { return DEX_COUNT; }
bool full() { return false; }
bool get(int dex, Info& o) {
  if (dex < 1 || dex > DEX_COUNT) return false;
  build();
  const DexEntry& d = DEX_TBL[dex];
  o = Info{d.name, 1, d.type, d.type2, d.bHp, d.bAtk, d.bDef, d.bSpe, d.catchRate, minLevel[dex],
           d.rarity == R_LEGENDARIO, false};
  return true;
}
int genOf(int dex) { return (dex >= 1 && dex <= DEX_COUNT) ? 1 : 0; }

#endif

}  // namespace sdb
