// profile.h - player achievements (pure logic, no Pet / no drawing)
#pragma once
#include "party_store.h"
namespace pk {
enum { ACH_COUNT = 30 };
struct AchDef { const char* name; const char* desc; };
const AchDef& achDef(int i);
const char* achDefName(int i);
const char* achDefDesc(int i);

// everything the achievements are computed from
struct AchInput {
  int dexOwned[5];            // registered per region (Gen 1..5)
  int dexTotal[5];            // species per region
  int badges;                 // 0..40
  int badgesMaxRegion;        // most badges in one region (0..8)
  int partyCount, boxCount;
};
// Re-evaluates every rule; sets newly earned bits in c.prof.ach and returns a mask of just those.
uint32_t achEvaluate(Collection& c, const AchInput& in);
int achCount(const Collection& c);
}  // namespace pk
