#include "profile.h"
namespace pk {
static const AchDef kDefs[ACH_COUNT] = {
  {"First Win",      "Win your first battle"},
  {"Rookie",         "Win 10 battles"},
  {"Veteran",        "Win 50 battles"},
  {"Champion",       "Win 200 battles"},
  {"Gotcha!",        "Catch your first Pokemon"},
  {"Catcher",        "Catch 10 Pokemon"},
  {"Collector",      "Catch 50 Pokemon"},
  {"First Badge",    "Earn a gym badge"},
  {"Region Sweep",   "All 8 badges of one region"},
  {"Badge Hunter",   "Earn 20 badges"},
  {"Badge Master",   "Earn all 40 badges"},
  {"Dex Starter",    "Register 10 Pokemon"},
  {"Dex Fan",        "Register 50 Pokemon"},
  {"Dex Expert",     "Register 100 Pokemon"},
  {"Dex Scholar",    "Register 300 Pokemon"},
  {"Pokedex Master", "Register all 649"},
  {"Kanto Expert", "Finish the Kanto Pokedex"},
  {"Johto Expert", "Finish the Johto Pokedex"},
  {"Hoenn Expert", "Finish the Hoenn Pokedex"},
  {"Sinnoh Expert","Finish the Sinnoh Pokedex"},
  {"Unova Expert", "Finish the Unova Pokedex"},
  {"Shiny Luck",     "Catch a shiny Pokemon"},
  {"First Cycle",    "Complete a full pet cycle"},
  {"Good Farewell",  "Say goodbye with a happy pet"},
  {"Bad Farewell",   "Your pet ran away"},
  {"Three Cycles",   "Complete 3 pet cycles"},
  {"Full Party",     "Have 6 Pokemon in your party"},
  {"Box Keeper",     "Keep 20 Pokemon in the box"},
  {"Hard Lesson",    "Lose a battle"},
  {"Hello, Trainer", "Choose your own name"},
};
const AchDef& achDef(int i) { return kDefs[i < 0 ? 0 : i >= ACH_COUNT ? ACH_COUNT - 1 : i]; }

const char* achDefName(int i) { return achDef(i).name; }
const char* achDefDesc(int i) { return achDef(i).desc; }

int achCount(const Collection& c) { int n = 0; for (int i = 0; i < ACH_COUNT; i++) n += (c.prof.ach >> i) & 1; return n; }

uint32_t achEvaluate(Collection& c, const AchInput& in) {
  const Collection::Profile& p = c.prof;
  int dex = 0; for (int r = 0; r < 5; r++) dex += in.dexOwned[r];
  bool ok[ACH_COUNT] = {};
  ok[0] = p.wins >= 1;  ok[1] = p.wins >= 10; ok[2] = p.wins >= 50; ok[3] = p.wins >= 200;
  ok[4] = p.catches >= 1; ok[5] = p.catches >= 10; ok[6] = p.catches >= 50;
  ok[7] = in.badges >= 1; ok[8] = in.badgesMaxRegion >= 8; ok[9] = in.badges >= 20; ok[10] = in.badges >= 40;
  ok[11] = dex >= 10; ok[12] = dex >= 50; ok[13] = dex >= 100; ok[14] = dex >= 300; ok[15] = dex >= 649;
  for (int r = 0; r < 5; r++) ok[16 + r] = in.dexTotal[r] > 0 && in.dexOwned[r] >= in.dexTotal[r];
  ok[21] = p.shinies >= 1;
  ok[22] = p.cycles >= 1; ok[23] = p.goodBye >= 1; ok[24] = p.badBye >= 1; ok[25] = p.cycles >= 3;
  ok[26] = in.partyCount >= 6; ok[27] = in.boxCount >= 20;
  ok[28] = p.losses >= 1; ok[29] = p.named;
  uint32_t fresh = 0;
  for (int i = 0; i < ACH_COUNT; i++) if (ok[i] && !((c.prof.ach >> i) & 1)) fresh |= 1u << i;
  c.prof.ach |= fresh;
  return fresh;
}
}  // namespace pk
