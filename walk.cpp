#include "walk.h"

namespace pk {

namespace {
struct Entry { uint8_t item; uint8_t weight; uint8_t maxQty; };
// walking mostly turns up balls and potions; the rare finds are the vitamins and, very rarely, a Rare Candy
const Entry kTable[] = {
  {bt::IT_POKEBALL, 30, 3}, {bt::IT_POTION, 28, 2}, {bt::IT_GREATBALL, 10, 1}, {bt::IT_SUPERPOTION, 9, 1},
  {bt::IT_XATTACK, 4, 1}, {bt::IT_XDEFEND, 4, 1}, {bt::IT_XSPEED, 4, 1},
  {bt::IT_PROTEIN, 3, 1}, {bt::IT_IRON, 3, 1}, {bt::IT_CARBOS, 3, 1},
  {bt::IT_ULTRABALL, 2, 1}, {bt::IT_HYPERPOTION, 2, 1}, {bt::IT_RARECANDY, 1, 1},
};
constexpr int kN = (int)(sizeof kTable / sizeof kTable[0]);
constexpr int kChancePct = 55;   // of the rolls that turn up something
}  // namespace

int walkTableSize() { return kN; }
uint8_t walkTableItem(int i) { return kTable[i].item; }
int walkTableWeight(int i) { return kTable[i].weight; }

bool walkWeekAdd(Collection& c, uint32_t n, uint32_t day) {
  Collection::Walk& w = c.walk;
  if (!day) return false;
  uint32_t week = (day + 3) / 7;                  // epoch day 0 was a Thursday: +3 makes weeks start on Monday
  if (w.weekId != week) { w.weekId = week; w.weekSteps = 0; w.weekDone = false; }
  w.weekSteps += n;
  if (!w.weekDone && w.weekSteps >= WEEKLY_GOAL_STEPS) { w.weekDone = true; return true; }
  return false;
}

int walkAdd(Collection& c, uint32_t n, uint32_t day, bt::Rng& rng, WalkFind* out, int max) {
  Collection::Walk& w = c.walk;
  w.total += n;
  if (day) {
    if (w.day != day) { w.day = day; w.today = 0; }
    uint32_t t = (uint32_t)w.today + n;
    w.today = t > 65535 ? 65535 : (uint16_t)t;
    if (w.today > w.best) w.best = w.today;
  }
  int found = 0;
  uint32_t acc = (uint32_t)w.sinceRoll + n;
  while (acc >= (uint32_t)WALK_ROLL_STEPS) {
    acc -= WALK_ROLL_STEPS;
    if ((int)rng.range(100) >= kChancePct) continue;
    int total = 0; for (int i = 0; i < kN; i++) total += kTable[i].weight;
    int pick = (int)rng.range((uint32_t)total), k = 0;
    while (k < kN - 1 && pick >= kTable[k].weight) { pick -= kTable[k].weight; k++; }
    uint8_t qty = (uint8_t)(1 + (kTable[k].maxQty > 1 ? rng.range(kTable[k].maxQty) : 0));
    c.addItem(kTable[k].item, qty);
    w.finds++;
    if (found < max) { out[found].item = kTable[k].item; out[found].qty = qty; }
    found++;
  }
  w.sinceRoll = (uint16_t)acc;
  return found < max ? found : max;
}

}  // namespace pk
