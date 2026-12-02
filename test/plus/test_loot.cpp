// g++ -std=c++17 -O1 src/battle_loot.cpp src/battle_core.cpp test/test_loot.cpp -o test_loot && ./test_loot
#include "../../battle_loot.h"
#include <stdio.h>
using namespace bt;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

struct Stat { int trials = 0, empty = 0; long items = 0; int seen[IT_COUNT] = {0}; int maxQty = 0; };
static Stat run(int tier, bool caught, int N, uint32_t seed) {
  Stat s; Rng r(seed);
  for (int i = 0; i < N; i++) {
    Drop d[8]; int n = rollLoot(r, tier, caught, d);
    s.trials++; s.empty += n == 0;
    for (int k = 0; k < n; k++) { s.items += d[k].qty; s.seen[d[k].item]++; if (d[k].qty > s.maxQty) s.maxQty = d[k].qty; }
  }
  return s;
}
int main() {
  const int N = 50000;
  Stat c0 = run(0, false, N, 1), c2 = run(2, false, N, 2), k0 = run(0, true, N, 3);

  printf("common win:  empty %.1f%%, avg items %.2f\n", 100.0 * c0.empty / N, (double)c0.items / N);
  printf("rare win:    empty %.1f%%, avg items %.2f\n", 100.0 * c2.empty / N, (double)c2.items / N);
  printf("common catch: empty %.1f%%, avg items %.2f\n", 100.0 * k0.empty / N, (double)k0.items / N);
  printf("how often each item shows up (common win): ");
  for (int i = 0; i < IT_COUNT; i++) printf("%s %.1f%% | ", itemName(i), 100.0 * c0.seen[i] / N);
  puts("");

  CHECK(c0.empty > N * 0.2 && c0.empty < N * 0.4, "a common win leaves you empty-handed 20-40% of the time");
  CHECK(c2.empty < c0.empty, "rarer Pokemon drop something more often");
  CHECK(c2.items > c0.items, "rarer Pokemon drop more");
  CHECK(k0.items > c0.items, "catching drops more than just winning");
  for (int i = 0; i < IT_COUNT; i++) {
    if (i == IT_POTION - 100) continue;
    CHECK(c0.seen[i] > 0, "every item can drop");
    CHECK(c0.seen[i] < N, "no item is guaranteed");
  }
  CHECK(c0.seen[IT_RARECANDY] < c0.seen[IT_POKEBALL] / 3, "Rare Candy is much rarer than a Poke Ball");
  CHECK(c2.seen[IT_RARECANDY] > c0.seen[IT_RARECANDY] * 2, "Rare Candy is more likely from rare Pokemon");
  CHECK(c0.maxQty >= 3 && c0.maxQty <= 9, "stacks vary (and stay bounded)");
  // no fixed outcome: the first 200 rolls are not all the same
  Rng r(77); Drop d[8]; int first = rollLoot(r, 0, false, d), diff = 0;
  for (int i = 0; i < 200; i++) if (rollLoot(r, 0, false, d) != first) diff++;
  CHECK(diff > 50, "the number of drops varies from roll to roll");
  printf(fails ? "\n%d FAILED\n" : "loot: all tests passed\n", fails);
  return fails != 0;
}
