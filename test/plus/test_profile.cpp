// g++ -std=c++17 -O1 -Isrc src/party_store.cpp src/profile.cpp test/test_profile.cpp -o test_profile && ./test_profile
#include "../../profile.h"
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
static AchInput none() { AchInput i; memset(&i, 0, sizeof i); int t[5] = {151, 100, 135, 107, 156}; for (int r = 0; r < 5; r++) i.dexTotal[r] = t[r]; return i; }
int main() {
  Collection c;
  CHECK(strcmp(c.prof.name, "TRAINER") == 0 && c.prof.ach == 0, "defaults");
  CHECK(achEvaluate(c, none()) == 0, "nothing earned at the start");
  c.prof.wins = 1; c.prof.catches = 10;
  uint32_t f = achEvaluate(c, none());
  CHECK((f & 1) && (f & (1u << 4)) && (f & (1u << 5)) && !(f & 2), "first win + catches 1/10");
  CHECK(achEvaluate(c, none()) == 0, "an award is only reported once");
  AchInput in = none(); in.dexOwned[1] = 100; in.dexOwned[0] = 50;
  f = achEvaluate(c, in);
  CHECK((f & (1u << 17)) && !(f & (1u << 16)), "Johto complete, Kanto not");
  CHECK((f & (1u << 12)) && (f & (1u << 13)) && !(f & (1u << 14)), "dex 150 -> 10/50/100 but not 300");
  in.badges = 8; in.badgesMaxRegion = 8; f = achEvaluate(c, in);
  CHECK((f & (1u << 7)) && (f & (1u << 8)) && !(f & (1u << 9)), "badges 1 + region sweep");
  c.prof.cycles = 1; c.prof.goodBye = 1; c.prof.badBye = 1; c.prof.named = true; c.prof.losses = 1;
  f = achEvaluate(c, in);
  CHECK((f & (1u << 22)) && (f & (1u << 23)) && (f & (1u << 24)) && (f & (1u << 28)) && (f & (1u << 29)), "cycle, farewells, loss, name");
  for (int r = 0; r < 5; r++) in.dexOwned[r] = in.dexTotal[r];
  f = achEvaluate(c, in);
  CHECK(achCount(c) >= 20 && (c.prof.ach & (1u << 16)) && (c.prof.ach & (1u << 20)), "every region complete");
  CHECK(c.prof.ach & (1u << 15), "Pokedex Master once the five regions add up to 649");
  for (int i = 0; i < ACH_COUNT; i++) CHECK(achDef(i).name[0] && strlen(achDef(i).name) <= 14 && strlen(achDef(i).desc) <= 36, "achievement text fits");

  // persistence
  MemStore s; c.prof.shinies = 2; strcpy(c.prof.name, "ASH"); c.prof.petEver = 0x45;
  CHECK(c.save(s), "save");
  Collection d; CHECK(d.load(s), "load");
  CHECK(strcmp(d.prof.name, "ASH") == 0 && d.prof.named && d.prof.wins == 1 && d.prof.catches == 10 && d.prof.shinies == 2 &&
        d.prof.cycles == 1 && d.prof.goodBye == 1 && d.prof.badBye == 1 && d.prof.losses == 1 && d.prof.ach == c.prof.ach && d.prof.petEver == 0x45, "profile round-trips");

  // a farewell snapshot goes to the first empty box slot
  Collection e; e.party[0].dex = 6; e.party[0].ageMinutes = 5000;
  PokeRec* dst = e.at(W_BOX, e.firstFreeBox()); *dst = e.party[0];
  CHECK(e.boxCount() == 1 && e.box[0].dex == 6, "farewell record lands in the box");
  printf(fails ? "FAILED %d\n" : "profile tests passed\n", fails);
  return fails != 0;
}
