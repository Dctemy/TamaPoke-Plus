// test_moves.cpp - real learnsets, move ids, player picks. Build twice: with and without movedb.h.
#include "../../battle_data.h"
#include <stdio.h>
#include <string.h>
using namespace bt;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)
static bool has(const Move* a[], int n, const char* nm) { for (int i = 0; i < n; i++) if (a[i] && !strcmp(a[i]->name, nm)) return true; return false; }
int main() {
  static const Species CHZ {6, "Charizard", {T_FIRE, T_FLYING}, 78, 84, 78, 100, 45};
  static const Species SPR {21, "Spearow", {T_NORMAL, T_FLYING}, 40, 60, 30, 70, 255};
  const Move* a[kMaxLearn]; const Move* m[4];
  printf("real move data: %s\n", realMoveData() ? "yes" : "no (ladder fallback)");
  // ids round-trip for every learnable move
  int n = learnable(CHZ, 100, a);
  CHECK(n > 0, "charizard learns something");
  for (int i = 0; i < n; i++) CHECK(moveById(moveId(a[i])) == a[i], "id round trip");
  CHECK(moveId(nullptr) == 0 && moveById(0) == nullptr && moveById(60000) == nullptr, "bad ids are safe");
  if (realMoveData()) {
    n = learnable(CHZ, 10, a);
    CHECK(has(a, n, "Ember") && has(a, n, "Scratch"), "charizard knows Ember + Scratch early");
    CHECK(!has(a, n, "Peck") && !has(a, n, "Flamethrower"), "no spearow / late moves at level 10");
    resolveMoves(SPR, 20, nullptr, m);
    CHECK(has(m, 4, "Peck") && has(m, 4, "Quick Attack"), "spearow keeps its own moves");
    n = learnable(CHZ, 60, a);
    CHECK(has(a, n, "Flamethrower") && has(a, n, "Outrage"), "late moves unlock");
    // a species not in the table falls back to the ladder
    static const Species MAG {129, "Magikarp", {T_WATER, T_WATER}, 20, 10, 55, 80, 255};
    resolveMoves(MAG, 5, nullptr, m);
    CHECK(m[0] != nullptr, "species without data still has a move");
  }
  // picks
  n = learnable(CHZ, 60, a);
  uint16_t pick[4] = {moveId(a[n - 1]), 0, 0, 0};
  resolveMoves(CHZ, 60, pick, m);
  CHECK(m[0] == a[n - 1], "pick respected in slot 0");
  for (int i = 1; i < 4; i++) if (m[i]) for (int j = 0; j < i; j++) CHECK(m[i] != m[j], "no duplicates");
  uint16_t dup[4] = {moveId(a[0]), moveId(a[0]), 0, 0};
  resolveMoves(CHZ, 60, dup, m);
  CHECK(m[1] != m[0], "duplicate pick is not used twice");
  uint16_t bad[4] = {999, 0, 0, 0};
  resolveMoves(CHZ, 60, bad, m);
  CHECK(m[0] != nullptr, "invalid pick falls back to automatic");
  // a pick above the level is rejected
  n = learnable(CHZ, 100, a); int low = learnable(CHZ, 1, a); (void)low;
  const Move* top[kMaxLearn]; int nt = learnable(CHZ, 100, top);
  uint16_t hi[4] = {moveId(top[nt - 1]), 0, 0, 0};
  const Move* at1[4]; resolveMoves(CHZ, 1, hi, at1);
  if (nt > learnable(CHZ, 1, a)) CHECK(at1[0] != top[nt - 1], "move not yet learnt cannot be used");
  // all four slots resolve to distinct, non-null moves when enough are learnt
  const Move* z[4]; resolveMoves(CHZ, 100, nullptr, z);
  for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) if (z[i] && z[j]) CHECK(z[i] != z[j], "default set distinct");
  // learned-between
  const Move* nm[8]; int c = movesLearnedBetween(CHZ, 1, 100, nm);
  CHECK(c <= 8, "learned-between bounded");
  printf(fails ? "FAILED %d\n" : "moves: all tests passed\n", fails);
  return fails != 0;
}
