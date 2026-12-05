// g++ -std=c++17 -O1 -Isrc party_store.cpp walk.cpp battle_core.cpp ... (see run.sh)
#include "../../walk.h"
#include <stdio.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>
using namespace pk;
struct MemStore : Store {
  std::map<std::string, std::vector<uint8_t>> m;
  bool read(const char* k, void* b, size_t n) override { auto it = m.find(k); if (it == m.end() || it->second.size() != n) return false; memcpy(b, it->second.data(), n); return true; }
  bool write(const char* k, const void* b, size_t n) override { m[k] = std::vector<uint8_t>((const uint8_t*)b, (const uint8_t*)b + n); return true; }
};
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)
int main() {
  Collection c; bt::Rng rng(7); WalkFind f[8];
  walkAdd(c, 100, 20000, rng, f, 8);
  CHECK(c.walk.total == 100 && c.walk.today == 100 && c.walk.day == 20000, "counts steps for the day");
  walkAdd(c, 250, 20000, rng, f, 8);
  CHECK(c.walk.today == 350 && c.walk.best == 350, "same day accumulates");
  walkAdd(c, 50, 20001, rng, f, 8);
  CHECK(c.walk.today == 50 && c.walk.best == 350 && c.walk.total == 400, "new day resets today, keeps the best");
  walkAdd(c, 70, 0, rng, f, 8);
  CHECK(c.walk.total == 470 && c.walk.today == 50, "unknown clock still counts the total");

  // roll cadence: one roll per 400 steps; ~55 % find something
  { Collection d; bt::Rng r(99); int finds = 0, rolls = 0;
    for (int i = 0; i < 4000; i++) { finds += walkAdd(d, 400, 20000, r, f, 8); rolls++; }
    printf("walk finds: %d in %d rolls (%.0f%%)\n", finds, rolls, 100.0 * finds / rolls);
    CHECK(finds > rolls * 48 / 100 && finds < rolls * 62 / 100, "about 55 % of the rolls find something");
    int bag = 0; for (int i = 0; i < bt::IT_COUNT; i++) bag += d.items[i];
    CHECK(bag > 0 && d.walk.finds == (uint16_t)(finds & 0xFFFF), "finds go into the bag and are counted"); }
  { Collection d; bt::Rng r(5); int n = 0; for (int i = 0; i < 399; i++) n += walkAdd(d, 1, 20000, r, f, 8);
    CHECK(n == 0 && d.walk.sinceRoll == 399, "no roll before 400 steps"); n += walkAdd(d, 1, 20000, r, f, 8);
    CHECK(d.walk.sinceRoll == 0, "the 400th step rolls (and resets the counter)"); (void)n; }
  { Collection d; bt::Rng r(3); int cnt[bt::IT_COUNT] = {0};
    for (int i = 0; i < 20000; i++) { int n = walkAdd(d, 400, 20000, r, f, 8); for (int k = 0; k < n; k++) cnt[f[k].item] += f[k].qty; }
    CHECK(cnt[bt::IT_POKEBALL] > cnt[bt::IT_GREATBALL] && cnt[bt::IT_GREATBALL] > cnt[bt::IT_ULTRABALL], "balls get rarer as they get better");
    CHECK(cnt[bt::IT_RARECANDY] > 0 && cnt[bt::IT_RARECANDY] < cnt[bt::IT_PROTEIN], "Rare Candy is rarer than a vitamin");
    CHECK(d.items[bt::IT_RARECANDY] <= 99, "the bag stack is capped at 99"); }
  { int w = 0; for (int i = 0; i < walkTableSize(); i++) w += walkTableWeight(i); CHECK(w == 103, "table weights"); }

  // persistence: the walking counters round-trip through the store
  { MemStore ms; Collection a; a.walk.total = 123456; a.walk.day = 20500; a.walk.today = 4321; a.walk.best = 9000; a.walk.finds = 17;
    a.walk.sinceRoll = 222; a.walk.enabled = false; a.walk.hi[0] = 31; a.walk.hi[1] = 17; a.walk.hi[2] = 20; CHECK(a.saveWalk(ms), "saveWalk");
    Collection b; b.load(ms);
    CHECK(b.walk.total == 123456 && b.walk.day == 20500 && b.walk.today == 4321 && b.walk.best == 9000 && b.walk.finds == 17 &&
          b.walk.sinceRoll == 222 && !b.walk.enabled && b.walk.hi[0] == 31 && b.walk.hi[1] == 17 && b.walk.hi[2] == 20, "walk counters survive a reload"); }
  CHECK(walkBondFromSteps(29999) == 99 && walkBondFromSteps(30000) == 100 && walkBondFromSteps(1000000) == 100, "bond from steps");
  CHECK(walkSlowdownPct(0) == 0 && walkSlowdownPct(100) == 30 && walkSlowdownPct(50) == 15, "slowdown percent");
  CHECK(walkToNextBond(10, 650) == 250 && walkToNextBond(100, 0) == 0, "steps to the next bond point");
  // weekly goal: 15,000 steps in a Monday-based week pay out once; a new week starts again
  { Collection c; bool paid = false; int pays = 0;
    uint32_t mon = 20451;                       // a Monday: (20451 + 3) % 7 == 0
    CHECK((mon + 3) % 7 == 0, "test day is a Monday");
    for (int i = 0; i < 160; i++) { if (walkWeekAdd(c, 100, mon + (uint32_t)(i / 30))) { paid = true; pays++; } }   // 16,000 steps over 6 days
    CHECK(paid && pays == 1 && c.walk.weekDone, "goal pays exactly once");
    CHECK(c.walk.weekSteps == 16000, "week steps add up");
    CHECK(!walkWeekAdd(c, 100, mon + 7) && c.walk.weekSteps == 100 && !c.walk.weekDone, "next Monday starts a new week");
    CHECK(!walkWeekAdd(c, 20000, 0), "no clock, no goal"); }
  printf(fails ? "walk: %d FAILED\n" : "walk tests passed\n", fails);
  return fails ? 1 : 0;
}
