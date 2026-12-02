// g++ -std=c++17 -O1 src/party_store.cpp test/test_party.cpp -o test_party && ./test_party
#include "../../party_store.h"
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
static PokeRec mk(int dex, uint32_t age = 0) { PokeRec r; r.dex = dex; r.ageMinutes = age; return r; }

int main() {
  Collection c;
  c.party[0] = mk(4);                                   // active Charmander

  // catches fill party slots 1..5, then spill into the box
  for (int i = 0; i < 5; i++) { Placed p = c.addCaught(mk(10 + i)); CHECK(p.where == W_PARTY && p.idx == 1 + i, "party fills first"); }
  Placed p = c.addCaught(mk(99));
  CHECK(p.where == W_BOX && p.idx == 0, "6th catch goes to the box");
  CHECK(c.partyCount() == 6 && c.boxCount() == 1, "counts");

  // active slot can never be emptied
  CHECK(c.move(W_PARTY, 0, W_BOX, 5) == MV_ACTIVE_EMPTY, "active -> empty box slot refused");
  CHECK(c.party[0].dex == 4, "active unchanged after refused move");

  // swapping with the active makes the other one active
  c.activeDirty = false;
  CHECK(c.makeActive(W_PARTY, 3) == MV_OK && c.party[0].dex == 12 && c.party[3].dex == 4, "swap active <-> slot 3");
  CHECK(c.activeDirty, "activeDirty set");
  c.activeDirty = false;
  CHECK(c.move(W_PARTY, 1, W_PARTY, 2) == MV_OK && c.party[1].dex == 11 && c.party[2].dex == 10, "swap two benched slots");
  CHECK(!c.activeDirty, "benched swap leaves active clean");

  // box <-> party
  CHECK(c.makeActive(W_BOX, 0) == MV_OK && c.party[0].dex == 99 && c.box[0].dex == 12, "pull active straight from the box");
  CHECK(c.sendToBox(2) && c.party[2].empty() && c.boxCount() == 2, "send to box leaves an empty party slot");
  CHECK(c.takeFromBox(1) && c.party[2].dex != 0, "take from box fills first free party slot");
  CHECK(c.move(W_BOX, 20, W_BOX, 21) == MV_EMPTY_SRC, "moving an empty slot is refused");
  CHECK(c.move(W_BOX, 0, W_BOX, 0) == MV_SAME, "same slot refused");
  CHECK(c.move(W_PARTY, 9, W_BOX, 0) == MV_BAD, "bad index refused");

  // full storage
  Collection f; f.party[0] = mk(1);
  for (int i = 0; i < 5 + BOX_SIZE; i++) f.addCaught(mk(2));
  CHECK(f.full() && f.addCaught(mk(3)).where == W_NONE, "full: addCaught returns NONE");

  // items + candy
  c.items[bt::IT_RARECANDY] = 0;
  CHECK(!c.useCandy(W_PARTY, 0, 60), "no candy -> refused");
  c.addItem(bt::IT_RARECANDY, 2); c.activeDirty = false;
  uint32_t a0 = c.party[0].ageMinutes;
  CHECK(c.useCandy(W_PARTY, 0, 60) && c.party[0].ageMinutes == a0 + 60 && c.activeDirty && c.items[bt::IT_RARECANDY] == 1, "candy: +1 level, active dirty");
  c.party[1].ageMinutes = 99 * 60;
  CHECK(!c.useCandy(W_PARTY, 1, 60), "candy refused at level 100");
  c.addItem(bt::IT_POTION, 500); CHECK(c.items[bt::IT_POTION] == 99, "item cap 99");

  // persistence round-trip (party[0] is a mirror and is NOT stored)
  c.party[3].geneAtk = 107; c.party[3].shiny = true; strcpy(c.party[3].nick, "Sparky"); c.party[3].medals = 0x81;
  c.box[30] = mk(150, 123456);
  c.party[3].moves[0] = 1003; c.party[3].moves[3] = 1020; c.party[0].moves[1] = 7; c.box[30].moves[2] = 1005;
  CHECK(c.dexMark(300, false) && !c.dexMark(300, false) && c.dexMark(300, true) && !c.dexMark(10, false) && c.dexMark(649, true), "extra dex marks");
  MemStore st; CHECK(c.save(st), "save");
  Collection d; CHECK(d.load(st), "load");
  CHECK(d.party[3].geneAtk == 107 && d.party[3].shiny && !strcmp(d.party[3].nick, "Sparky") && d.party[3].medals == 0x81, "record fields survive");
  CHECK(d.box[30].dex == 150 && d.box[30].ageMinutes == 123456, "box record survives");
  CHECK(d.party[3].moves[0] == 1003 && d.party[3].moves[3] == 1020 && d.box[30].moves[2] == 1005 && d.party[0].moves[1] == 7, "move picks survive (party, active mirror, box)");
  CHECK(d.dexHas(300) && d.dexHas(300, true) && d.dexHas(649, true) && !d.dexHas(301) && !d.dexHas(151), "extra dex survives");
  CHECK(d.items[bt::IT_POTION] == 99 && d.party[0].empty(), "items survive, mirror not stored");
  Collection e; MemStore empty; CHECK(!e.load(empty) && e.items[bt::IT_POKEBALL] == 8, "empty store keeps default bag");

  // species numbers above 255 survive (Gen 2-5), and vitamins / badges / pool persist
  { Collection g; g.party[1] = mk(649); g.box[3] = mk(300, 600); g.badges[2] = 0xA5; g.poolMask = 0x1E;
    g.items[bt::IT_PROTEIN] = 2; g.party[1].trAtk = 95;
    CHECK(g.useVitamin(W_PARTY, 1, bt::IT_PROTEIN) && g.party[1].trAtk == 100 && g.items[bt::IT_PROTEIN] == 1, "vitamin: +8 capped at 100");
    CHECK(!g.useVitamin(W_PARTY, 1, bt::IT_PROTEIN) && g.items[bt::IT_PROTEIN] == 1, "vitamin refused when maxed (item kept)");
    MemStore ms; g.save(ms); Collection h; h.load(ms);
    CHECK(h.party[1].dex == 649 && h.box[3].dex == 300 && h.box[3].ageMinutes == 600, "16-bit species numbers round-trip");
    CHECK(h.badges[2] == 0xA5 && h.poolMask == 0x1E && h.badgeCount() == 4, "badges and wild pool persist"); }

  // a save from the previous version (8-bit species, 33-byte records, 10 items) is migrated, not lost
  { MemStore ms;
    std::vector<uint8_t> party((PARTY_SIZE - 1) * 33, 0), box(BOX_SIZE * 33, 0), items(10, 0);
    party[0 * 33] = 25; party[0 * 33 + 2] = 0x2C; party[0 * 33 + 3] = 0x01;      // slot 1: Pikachu, age 300
    box[5 * 33] = 150;                                                              // box slot 5: Mewtwo
    items[0] = 7; items[9] = 2;                                                     // 7 Poke Balls, 2 Rare Candy
    ms.write("pk_party", party.data(), party.size()); ms.write("pk_box", box.data(), box.size()); ms.write("pk_items", items.data(), items.size());
    Collection m; CHECK(m.load(ms), "legacy save is found");
    CHECK(m.party[1].dex == 25 && m.party[1].ageMinutes == 300 && m.box[5].dex == 150, "legacy records migrated");
    CHECK(m.items[0] == 7 && m.items[bt::IT_RARECANDY] == 2 && m.items[bt::IT_PROTEIN] == 0, "legacy items migrated, new items start at 0");
    Collection again; CHECK(again.load(ms) && again.party[1].dex == 25, "after migration the v2 save is what loads"); }

  printf(fails ? "\n%d FAILED\n" : "party store: all tests passed\n", fails);
  return fails != 0;
}
