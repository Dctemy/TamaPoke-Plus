#include "battle_loot.h"
namespace bt {
namespace {

struct Row { uint8_t item; int8_t w0, perTier; uint8_t qtyMax; };
const Row kRows[] = {
  {IT_POKEBALL,    30,  0, 3}, {IT_GREATBALL, 12,  4, 2}, {IT_ULTRABALL,   3,  3, 1},
  {IT_POTION,      24, -4, 2}, {IT_SUPERPOTION, 10, 2, 2}, {IT_HYPERPOTION, 3,  3, 1},
  {IT_XATTACK,      4,  1, 1}, {IT_XDEFEND,     4,  1, 1}, {IT_XSPEED,      4,  1, 1},
  {IT_RARECANDY,    3,  3, 1},
  {IT_PROTEIN,      2,  1, 1}, {IT_IRON,        2,  1, 1}, {IT_CARBOS,      2,  1, 1},
};
const int kNRows = (int)(sizeof kRows / sizeof kRows[0]);

int weight(const Row& r, int tier) { int w = r.w0 + r.perTier * tier; return w < 1 ? 1 : w; }

// index into a list of weights
int pick(Rng& r, const int* w, int n) {
  int total = 0; for (int i = 0; i < n; i++) total += w[i];
  int x = (int)r.range((uint32_t)total);
  for (int i = 0; i < n; i++) { if (x < w[i]) return i; x -= w[i]; }
  return n - 1;
}
}  // namespace

int lootTierFromCatchRate(int c) { return c <= 45 ? 2 : (c <= 120 ? 1 : 0); }

int rollLoot(Rng& r, int tier, bool caught, Drop out[8]) {
  if (tier < 0) tier = 0;
  if (tier > 2) tier = 2;
  // how many draws: 0..4 (+1 bonus when caught)
  int cw[5] = {30 - 5 * tier, 36, 20, 10 + 3 * tier, 4 + 2 * tier};
  int draws = pick(r, cw, 5);
  if (caught && r.range(100) < 55) draws++;

  int w[sizeof kRows / sizeof kRows[0]];
  for (int i = 0; i < kNRows; i++) w[i] = weight(kRows[i], tier);

  int n = 0;
  for (int d = 0; d < draws; d++) {
    const Row& row = kRows[pick(r, w, kNRows)];
    int qty = 1;
    while (qty < row.qtyMax && r.range(100) < 35) qty++;
    if (r.range(100) < 2) qty *= 2;                       // jackpot
    if (qty > 5) qty = 5;
    int slot = -1;
    for (int i = 0; i < n; i++) if (out[i].item == row.item) slot = i;
    if (slot >= 0) { int q = out[slot].qty + qty; out[slot].qty = (uint8_t)(q > 9 ? 9 : q); }
    else if (n < 8) out[n++] = Drop{row.item, (uint8_t)qty};
  }
  return n;
}

}  // namespace bt
