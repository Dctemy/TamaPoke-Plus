// g++ -std=c++17 -O1 src/gym_data.cpp test/test_gyms.cpp -o test_gyms && ./test_gyms
#include "../../gym_data.h"
#include <stdio.h>
#include <string.h>
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)
int main() {
  int total = 0;
  for (int r = 0; r < gym::kRegions; r++) {
    for (int i = 0; i < gym::kGymsPerRegion; i++) {
      const gym::Gym& g = gym::get(r, i);
      total++;
      char b[96]; snprintf(b, sizeof b, "%s/%s: team size 1..6", gym::regionName(r), g.leader);
      CHECK(g.n >= 1 && g.n <= 6, b);
      for (int k = 0; k < g.n; k++) {
        CHECK(g.team[k].dex >= 1 && g.team[k].dex <= 649, "species number in 1..649");
        CHECK(g.team[k].level >= 1 && g.team[k].level <= 100, "level in 1..100");
      }
      CHECK(g.type <= 16, "type index valid");
      for (int j = 0; j < i; j++) CHECK(strcmp(g.badge, gym::get(r, j).badge) != 0, "badge names unique within a region");
      // gyms get harder: the leader's strongest Pokemon never drops below the previous gym's by much
      if (i > 0) { int lo, hi, plo, phi; gym::levelRange(g, lo, hi); gym::levelRange(gym::get(r, i - 1), plo, phi); CHECK(hi >= phi - 5, "difficulty rises through the region (GSC Pryce is a few levels under Jasmine, as in the games)"); }
    }
    printf("%-7s needs species up to #%d; gym levels %d..%d\n", gym::regionName(r), gym::maxDex(r),
           [&]{ int lo, hi; gym::levelRange(gym::get(r, 0), lo, hi); return lo; }(),
           [&]{ int lo, hi; gym::levelRange(gym::get(r, 7), lo, hi); return hi; }());
  }
  CHECK(total == 40, "40 gyms");
  CHECK(gym::maxDex(0) <= 151, "Kanto works with the original 151 species");
  CHECK(gym::maxDex(1) > 151 && gym::maxDex(1) <= 251, "Johto needs Gen 2");
  CHECK(gym::maxDex(4) > 493, "Unova needs Gen 5");
  printf(fails ? "\n%d FAILED\n" : "gyms: all tests passed\n", fails);
  return fails != 0;
}
