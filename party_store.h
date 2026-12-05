// party_store.h - party (6 slots), box (36 slots) and item bag. Pure logic:
// no Arduino, no Pet. Persistence goes through the Store interface (NVS on the
// device, memory in tests).
//
// party[0] is the ACTIVE pet. The live Pet object is the source of truth for it;
// party[0] is only a mirror that the glue refreshes before showing the UI and
// writes back into Pet when activeDirty is set. party[1..5] and the box are
// stored here; stored Pokemon do not age or need care (only the active one does).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "battle_core.h"     // ItemId

namespace pk {

constexpr int PARTY_SIZE = 6;
constexpr int BOX_SIZE   = 36;
constexpr int REC_BYTES  = 34;          // v2 (16-bit species number); v1 was 33

struct PokeRec {
  uint16_t dex = 0;                         // 0 = empty slot (species number up to 649)
  bool     shiny = false, berryKnown = false;
  uint32_t ageMinutes = 0;                  // level = 1 + ageMinutes / MINUTES_PER_LEVEL
  uint8_t  geneAtk = 100, geneDef = 100, geneSpe = 100;   // 90..110
  uint8_t  trAtk = 0, trDef = 0, trSpe = 0;                // 0..100
  uint8_t  fullness = 80, joy = 80, energy = 80, hygiene = 100, weight = 0, bond = 0, careMistakes = 0;
  uint16_t medals = 0;
  char     nick[12] = {0};
  uint16_t moves[4] = {0, 0, 0, 0};        // the player's picks (bt::moveId), 0 = automatic; stored in key pk3_mv
  bool empty() const { return dex == 0; }
  void pack(uint8_t out[REC_BYTES]) const;
  static PokeRec unpack(const uint8_t in[REC_BYTES]);
  static PokeRec unpackV1(const uint8_t in[33]);      // old saves: 8-bit species number
};

class Store {
 public:
  virtual ~Store() {}
  virtual bool read(const char* key, void* buf, size_t len) = 0;         // false if missing / wrong size
  virtual bool write(const char* key, const void* buf, size_t len) = 0;
};

enum Where : uint8_t { W_PARTY, W_BOX, W_NONE };
struct Placed { Where where = W_NONE; int idx = -1; };
enum MoveResult : uint8_t { MV_OK, MV_EMPTY_SRC, MV_SAME, MV_ACTIVE_EMPTY, MV_BAD };

class Collection {
 public:
  PokeRec  party[PARTY_SIZE];
  PokeRec  box[BOX_SIZE];
  uint8_t  items[bt::IT_COUNT];
  uint8_t  badges[5] = {0, 0, 0, 0, 0};   // per region (Kanto..Unova): bit i = gym i beaten
  // Pokedex entries 152..649 (the pet game's own Pokedex only knows the original 151). 1 bit each.
  static constexpr int DEX_EXTRA_FIRST = 152, DEX_EXTRA_LAST = 649, DEX_EXTRA_BYTES = (DEX_EXTRA_LAST - DEX_EXTRA_FIRST) / 8 + 1;
  uint8_t  dexSeen[DEX_EXTRA_BYTES] = {0}, dexShiny[DEX_EXTRA_BYTES] = {0};
  bool dexHas(int dex, bool shiny = false) const {
    if (dex < DEX_EXTRA_FIRST || dex > DEX_EXTRA_LAST) return false;
    int b = dex - DEX_EXTRA_FIRST; return ((shiny ? dexShiny : dexSeen)[b >> 3] >> (b & 7)) & 1;
  }
  bool dexMark(int dex, bool shiny) {                  // true if something new was recorded
    if (dex < DEX_EXTRA_FIRST || dex > DEX_EXTRA_LAST) return false;
    int b = dex - DEX_EXTRA_FIRST; uint8_t m = (uint8_t)(1u << (b & 7)); bool ch = !(dexSeen[b >> 3] & m) || (shiny && !(dexShiny[b >> 3] & m));
    dexSeen[b >> 3] |= m; if (shiny) dexShiny[b >> 3] |= m; return ch;
  }
  // player profile (name, lifetime counters, achievement mask); saved in "pk3_prof"
  struct Profile {
    char     name[13] = "TRAINER";
    bool     named = false;
    uint8_t  petEver = 0;      // the pet game's 8 medals, kept forever once any pet earned them
    uint16_t wins = 0, losses = 0, catches = 0, shinies = 0, cycles = 0, goodBye = 0, badBye = 0;
    uint32_t ach = 0;
  } prof;
  // walking (Plus 1.1): step counts and the walk finds; saved in "pk3_walk" (saveWalk() writes only that key, often)
  struct Walk {
    uint32_t total = 0;        // lifetime steps (all pets)
    uint32_t day = 0;          // day number of 'today' (epoch / 86400), 0 = unknown
    uint16_t today = 0;        // steps counted on that day
    uint16_t best = 0;         // best day
    uint16_t finds = 0;        // items found while walking
    uint16_t sinceRoll = 0;    // steps since the last item roll
    bool     enabled = true;   // the step counter is on
    uint32_t weekId = 0;       // (day + 3) / 7: weeks start on Monday, 0 = unknown
    uint32_t weekSteps = 0;    // steps counted this week
    bool     weekDone = false; // this week's goal has been paid out
    uint16_t hi[3] = {0, 0, 0};  // best scores: speed (moles), defense (saves), weight (seconds)
  } walk;
  uint8_t  poolMask = 0x01;               // wild-encounter regions: bit0 Gen 1 .. bit4 Gen 5
  bool     activeDirty = false;   // party[0] changed: the glue must write it into the live Pet

  Collection();
  void resetItems();

  int  partyCount() const;
  int  boxCount() const;
  int  firstFreeParty() const;    // 1..5, or -1 (slot 0 is the active pet)
  int  firstFreeBox() const;
  bool full() const { return firstFreeParty() < 0 && firstFreeBox() < 0; }

  PokeRec* at(Where w, int idx);
  const PokeRec* at(Where w, int idx) const;

  // A caught Pokemon goes to the party if there is room, else to the box.
  Placed addCaught(const PokeRec& r);

  // Move to an empty slot, or swap with an occupied one. Rules: the active slot
  // (party[0]) can never be left empty; swapping with it makes that Pokemon active.
  MoveResult move(Where fromW, int from, Where toW, int to);
  MoveResult makeActive(Where w, int idx) { return move(w, idx, W_PARTY, 0); }
  bool sendToBox(int partyIdx);          // partyIdx >= 1
  bool takeFromBox(int boxIdx);          // into the first free party slot

  void addItem(uint8_t id, int n);       // caps at 99
  bool useItem(uint8_t id);              // decrements, false if none left
  // Rare Candy: +1 level. Refuses at level 100. Marks activeDirty for slot 0.
  bool useCandy(Where w, int idx, uint16_t minutesPerLevel);
  // Protein / Iron / Carbos: +8 training in ATK / DEF / SPD (max 100). Refuses when already maxed.
  bool useVitamin(Where w, int idx, uint8_t itemId);
  int  badgeCount() const;

  bool load(Store& s);                   // false = nothing stored yet (defaults kept)
  bool save(Store& s) const;
  bool saveWalk(Store& s) const;         // just the walking counters (cheap, used while walking)
};

}  // namespace pk
