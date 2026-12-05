#include <math.h>
#include "battle_glue.h"
#include "moves_ui.h"
#include "ui_common.h"
#include "battle_data.h"
#include "battle_loot.h"
#include "battle_sfx.h"
#include "gym_data.h"
#include "party_ui.h"
#include "profile.h"
#include "profile_ui.h"
#include "walk.h"
#include "walk_ui.h"
#include "motion.h"
#include "imu.h"
#include "minigames.h"
#include "train_ui.h"
#include "rtcbat.h"
#include "species_db.h"
#include "pet.h"
#include "dex.h"
#include <Preferences.h>
#include <string.h>
#if __has_include("audio.h")
#include "audio.h"
#define HAVE_AUDIO 1
#else
#define HAVE_AUDIO 0
#endif

#if defined(ESP_PLATFORM) || defined(ARDUINO_ARCH_ESP32)
extern "C" uint32_t esp_random(void);
static uint32_t hwRandom() { return esp_random(); }       // hardware RNG: drops and encounters can't be predicted
#else
static uint32_t hwRandom() { static uint32_t s = 2463534242u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
#endif

bool battleOpen = false;

namespace {

// ---- difficulty knobs (tuned with test/balance_sim.cpp) ----
constexpr int   kLevelSpread   = 2;      // wild level = pet level -2..+2
constexpr float kMatchLo       = 0.80f;  // wild stats scale by (pet base total / wild base total),
constexpr float kMatchHi       = 1.20f;  //   clamped to this range
constexpr float kWildHandicap  = 0.85f;  // wilds are a bit weaker than a matched pet (1.0 = even fight)
constexpr int   kWildAiSkill   = 40;     // % of turns a wild picks its best move (else random)
constexpr int   kGymAiSkill    = 85;     // gym leaders play (almost) perfectly
constexpr int   kLegendMinLvl  = 40;     // legendaries never appear in the wild below this pet level
constexpr int   kShinyOdds     = 64;     // wild shiny = 1 in N
constexpr int   kTrainerDv     = 10;     // gym Pokemon: fixed "trainer" genes, no handicap

enum Mode : uint8_t { M_NONE, M_HUB, M_POOL, M_GYMS, M_FIGHT, M_PARTY };
Mode mode = M_NONE;

bt::BattleScreen scr;
bt::BattleHub hub;
bt::PoolPicker pool;
bt::GymScreen gymUi;
pk::PartyScreen partyUi;
pk::Collection coll;
bool collLoaded = false;
PmdMon foePmd, swapPmd;
Pet* gPet = nullptr;
const PmdMon* hubSprite = nullptr;
const char* lastErr = "";
bool foeShiny = false;
int lastRegion = 0;
uint32_t fightSeed = 0;

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
void adj(uint8_t& v, int delta) { v = (uint8_t)clampi((int)v + delta, 0, 100); }

// battle theme on / off (the win jingle and the lose sound are triggered from sfxBackend)
void musicCue(bool on) {
#if HAVE_AUDIO
  if (on) ::musicPlay(MUS_BATTLE, true); else ::musicStop();
#else
  (void)on;
#endif
}

// ---- sounds: the firmware's own effects for now; the queue in battle_sfx.cpp is what keeps them safe ----
void sfxBackend(bt::Sfx id) {
#if HAVE_AUDIO
  switch (id) {
    case bt::SX_WIN: case bt::SX_CAUGHT: ::musicPlay(MUS_WIN, false); break;          // victory jingle replaces the battle theme
    case bt::SX_LOSE: ::musicStop(); ::sfxPlay(SFX_LOSE); break;                      // "womp womp" (synthesised, no file needed)
    case bt::SX_HIT_SUPER: case bt::SX_BADGE: ::sfxPlay(SFX_MEDAL); break;
    case bt::SX_HEAL: ::sfxPlay(SFX_HEART); break;
    case bt::SX_BOOST: case bt::SX_ITEM: ::sfxPlay(SFX_EAT); break;
    case bt::SX_MISS: case bt::SX_FAINT: case bt::SX_BREAK: ::sfxPlay(SFX_DENY); break;
    default: ::sfxPlay(SFX_TAP); break;
  }
#else
  (void)id;
#endif
}

// ---- species: bt::Mon holds pointers, so every species gets one permanent record ----
constexpr int kMaxDex = 649;
bt::Species spCache[kMaxDex + 1];
bool spInit[kMaxDex + 1];
const bt::Species& speciesOf(int dex) {
  sdb::Info in;
  if (dex < 1 || dex > kMaxDex || !sdb::get(dex, in)) { dex = 1; sdb::get(1, in); }
  if (!spInit[dex]) {
    bt::Species& s = spCache[dex];
    s.id = (uint16_t)dex; s.name = in.name;
    s.types[0] = (bt::Type)in.type1; s.types[1] = (bt::Type)in.type2;
    s.baseHp = in.hp; s.baseAtk = in.atk; s.baseDef = in.def; s.baseSpd = in.spd; s.catchRate = in.catchRate;
    spInit[dex] = true;
  }
  return spCache[dex];
}
int baseTotal(const bt::Species& s) { return (int)s.baseHp + s.baseAtk + s.baseDef + s.baseSpd; }

uint8_t dvFromGene(uint8_t gene) { return (uint8_t)clampi(((int)gene - 90) * 15 / 20, 0, 15); }   // 90..110 -> 0..15
uint8_t bonusFromTraining(uint8_t tr) { return (uint8_t)clampi((int)tr * 63 / 100, 0, 63); }       // 0..100 -> 0..63

void scaleMon(bt::Mon& m, float k) {
  auto f = [&](uint16_t v) { int r = (int)(v * k + 0.5f); return (uint16_t)(r < 1 ? 1 : r); };
  m.maxHp = f(m.maxHp); m.hp = m.maxHp; m.atk = f(m.atk); m.def = f(m.def); m.spd = f(m.spd);
}

// a stored / active Pokemon -> a fighter (Gen-1 formula, genes -> DVs, training -> stat bonus)
bt::Mon buildPartyMon(const pk::PokeRec& r) {
  int lvl = clampi(1 + (int)(r.ageMinutes / MINUTES_PER_LEVEL), 1, 100);
  const bt::Species& sp = speciesOf(r.dex);
  const bt::Move* mv[4];
  bt::resolveMoves(sp, (uint8_t)lvl, r.moves, mv);          // the player's picks, automatic where none
  uint8_t dA = dvFromGene(r.geneAtk), dD = dvFromGene(r.geneDef), dS = dvFromGene(r.geneSpe);
  uint8_t bA = bonusFromTraining(r.trAtk), bD = bonusFromTraining(r.trDef), bS = bonusFromTraining(r.trSpe);
  const uint8_t dv[4]    = {(uint8_t)((dA + dD + dS) / 3), dA, dD, dS};
  const uint8_t bonus[4] = {(uint8_t)((bA + bD + bS) / 3), bA, bD, bS};
  return bt::makeMonGen1(sp, (uint8_t)lvl, dv, bonus, mv);
}

// ---- persistence of party[1..5], box, bag, badges and pool in their own NVS namespace ----
struct NvsStore : pk::Store {
  Preferences p; bool open = false;
  bool ensure() { if (!open) open = p.begin("tpkbox", false); return open; }
  bool read(const char* k, void* b, size_t n) override {
    if (!ensure() || p.getBytesLength(k) != n) return false;
    return p.getBytes(k, b, n) == n;
  }
  bool write(const char* k, const void* b, size_t n) override { return ensure() && p.putBytes(k, b, n) == n; }
} store;

void ensureColl() { if (!collLoaded) { coll.load(store); collLoaded = true; } }
void saveColl() { coll.save(store); }

// ---- the live Pet <-> a stored record ----
pk::PokeRec capture(const Pet& p) {
  pk::PokeRec r;
  r.dex = p.isEgg() ? 0 : (uint16_t)p.speciesId;
  r.shiny = p.shiny; r.berryKnown = p.berryKnown; r.ageMinutes = p.ageMinutes;
  r.geneAtk = p.geneAtk; r.geneDef = p.geneDef; r.geneSpe = p.geneSpe;
  r.trAtk = p.trAtk; r.trDef = p.trDef; r.trSpe = p.trSpe;
  r.fullness = p.fullness; r.joy = p.joy; r.energy = p.energy; r.hygiene = p.hygiene;
  r.weight = p.weight; r.bond = p.totalBond(); r.careMistakes = p.careMistakes; r.medals = p.medals;
  strncpy(r.nick, p.nick, 11); r.nick[11] = 0;
  memcpy(r.moves, coll.party[0].moves, sizeof r.moves);     // the move picks belong to the mirror, not to Pet
  return r;
}

void apply(Pet& p, const pk::PokeRec& r) {
  if (r.empty() || r.dex > DEX_COUNT) return;               // the pet game only knows the original table
  p.speciesId = (int16_t)r.dex; p.prevSpeciesId = -1;
  p.shiny = r.shiny; p.berryKnown = r.berryKnown; p.ageMinutes = r.ageMinutes;
  p.geneAtk = r.geneAtk; p.geneDef = r.geneDef; p.geneSpe = r.geneSpe;
  p.trAtk = r.trAtk; p.trDef = r.trDef; p.trSpe = r.trSpe;
  p.fullness = r.fullness; p.joy = r.joy; p.energy = r.energy; p.hygiene = r.hygiene;
  p.weight = r.weight; p.bond = r.bond > Pet::CARE_BOND_MAX ? Pet::CARE_BOND_MAX : r.bond; p.goalBond = (uint8_t)(r.bond - p.bond); p.careMistakes = r.careMistakes; p.medals = r.medals;
  p.poops = 0;
  strncpy(p.nick, r.nick, 11); p.nick[11] = 0;
  p.saveNow();                       // needs the one-line public wrapper added to pet.h
}

bool asciiOnly(const char* s) { for (; *s; s++) if ((uint8_t)*s >= 128) return false; return true; }

struct Host : pk::PartyHost {
  void view(const pk::PokeRec& r, pk::SlotView& v) override {
    v = pk::SlotView();
    if (r.empty()) return;
    v.dex = r.dex;
    v.species = &speciesOf(r.dex);
    v.level = (uint8_t)clampi(1 + (int)(r.ageMinutes / MINUTES_PER_LEVEL), 1, 100);
    v.name = (r.nick[0] && asciiOnly(r.nick)) ? r.nick : v.species->name;
    v.shiny = r.shiny;
    bt::resolveMoves(*v.species, v.level, r.moves, v.moves);
  }
  void changed(bool activeDirty) override {
    saveColl();                                       // collection first: a crash in between duplicates a Pokemon rather than losing one
    if (activeDirty && gPet) apply(*gPet, coll.party[0]);
  }
  uint16_t minutesPerLevel() override { return MINUTES_PER_LEVEL; }
  bool canRaise(const pk::PokeRec& r) override { return r.dex >= 1 && r.dex <= DEX_COUNT; }
} host;

// ---- sprites: pNNN.bin on the SD card; a species without a file shows a coloured blob ----
void loadSprite(PmdMon& m, int dex, bool shiny) {
  m.unload();
  if (dex >= 1 && dex <= 649) m.load((int16_t)dex, shiny);   // PmdMon::load takes int16_t (pNNN.bin on the SD card)
}

// ---- party / box thumbnails: the idle frame of the PMD sprite, shrunk and cached ----
// One sprite file is read per frame at most, so opening a box page never freezes the screen;
// slots whose sprite is not ready yet (or has no file) show the coloured blob.
constexpr int kTW = 44, kTN = 24;
struct ThumbEnt { int16_t dex = 0; bool shiny = false; uint8_t state = 0; uint32_t used = 0; uint16_t* px = nullptr; };   // state 1 = ready, 2 = no sprite
ThumbEnt tcache[kTN];
uint32_t tTick = 0;
int tBudget = 1;
uint32_t tLastBuild = 0;
bool tCanBuild() { uint32_t n = millis(); if (tBudget > 0 || (uint32_t)(n - tLastBuild) >= 30) { tBudget = 0; tLastBuild = n; return true; } return false; }
PmdMon tTmp;

void buildThumb(ThumbEnt& e) {
  tTmp.unload();
  loadSprite(tTmp, e.dex, e.shiny);
  e.state = 2;
  if (tTmp.has(PMD_IDLE)) {
    const PmdAct& a = tTmp.acts[PMD_IDLE];
    int minx = a.w, maxx = -1, miny = a.h, maxy = -1;
    for (int y = 0; y < a.h; y++) for (int x = 0; x < a.w; x++)
      if (a.data[y * a.w + x] != 0xFF) { if (x < minx) minx = x; if (x > maxx) maxx = x; if (y < miny) miny = y; if (y > maxy) maxy = y; }
    if (maxx >= minx) {
      if (!e.px) e.px = (uint16_t*)malloc(sizeof(uint16_t) * kTW * kTW);
      if (e.px) {
        memset(e.px, 0, sizeof(uint16_t) * kTW * kTW);
        int bw = maxx - minx + 1, bh = maxy - miny + 1, m = bw > bh ? bw : bh;
        int ow = bw * kTW / m, oh = bh * kTW / m;
        if (ow < 1) ow = 1;
        if (oh < 1) oh = 1;
        int x0 = (kTW - ow) / 2, y0 = (kTW - oh) / 2;
        for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) {
          uint8_t idx = a.data[(miny + y * bh / oh) * a.w + minx + x * bw / ow];
          if (idx == 0xFF || idx >= tTmp.palCount) continue;
          uint16_t col = tTmp.pal[idx];
          e.px[(y0 + y) * kTW + x0 + x] = col ? col : 1;      // 0 means transparent in the cache
        }
        e.state = 1;
      }
    }
  }
  tTmp.unload();
}

void thumbDraw(Arduino_GFX* g, int dex, bool shiny, int cx, int cy, int size) {
  ThumbEnt* e = nullptr;
  for (auto& t : tcache) if (t.state && t.dex == dex && t.shiny == shiny) { e = &t; break; }
  if (!e && tCanBuild()) {                                   // not cached: read it now (one per ~frame), evicting the oldest
    ThumbEnt* v = &tcache[0];
    for (auto& t : tcache) { if (!t.state) { v = &t; break; } if (t.used < v->used) v = &t; }
    v->dex = (int16_t)dex; v->shiny = shiny; v->state = 0;
    buildThumb(*v);
    e = v;
  }
  if (e) e->used = ++tTick;
  if (e && e->state == 1) {
    int x0 = cx - size / 2, y0 = cy - size / 2;
    for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
      uint16_t p = e->px[(y * kTW / size) * kTW + x * kTW / size];
      if (p) g->drawPixel(x0 + x, y0 + y, p);
    }
    return;
  }
  int r = size / 3 + 2;                                      // placeholder blob
  uint16_t col = uic::kTypeCol[speciesOf(dex).types[0]];
  g->fillCircle(cx, cy + 2, r, col);
  g->fillCircle(cx - r / 3, cy - 1, 2, uic::C_WHITE); g->fillCircle(cx + r / 3, cy - 1, 2, uic::C_WHITE);
}

// ---- wild encounters ----
int pickWild(bt::Rng& r, int level, uint8_t mask) {
  const int n = sdb::count();
  sdb::Info in;
  for (int tries = 0; tries < 400; tries++) {
    int d = 1 + (int)r.range((uint32_t)n);
    if (!sdb::get(d, in) || !((mask >> (in.gen - 1)) & 1) || in.mythical) continue;
    if (in.minLevel > level) continue;
    if (in.legendary && level < kLegendMinLvl) continue;
    if ((int)r.range(255) >= in.catchRate) continue;      // common species show up far more often than rare ones
    return d;
  }
  for (int d = 1; d <= n; d++)                            // fallback: anything allowed, lowest level first
    if (sdb::get(d, in) && ((mask >> (in.gen - 1)) & 1) && !in.mythical && !in.legendary && in.minLevel <= level) return d;
  return 1;
}

void registerInPokedex(Pet& p, int dex, bool shiny) {
  if (dex >= 152 && dex <= 649) {                         // Gen 2-5 live in our own bitmap (the pet game's one holds 151)
    ensureColl();
    if (coll.dexMark(dex, shiny)) saveColl();
    return;
  }
  if (dex < 1 || dex > 151) return;
  p.dexReg[(dex - 1) >> 3] |= (uint8_t)(1 << ((dex - 1) & 7));
  if (shiny) p.dexShinyReg[(dex - 1) >> 3] |= (uint8_t)(1 << ((dex - 1) & 7));
}

// drops -> panel lines; returns how many lines were added
int lootLines(const bt::Drop* d, int n, char lines[][40]) {
  for (int i = 0; i < n; i++) { coll.addItem(d[i].item, d[i].qty); snprintf(lines[i], 40, "+%d %s", d[i].qty, bt::itemName(d[i].item)); }
  return n;
}

// ---- gym runs: your party fights the leader's team, one after another ----
struct GymRun : bt::TeamProvider {
  bool active = false;
  bool wild = false;                                    // wild fight: your party still swaps in, the foe is a single Pokemon
  int region = 0, idx = 0, foeIdx = 0, plIdx = 0, plCount = 0;
  bt::Mon pl[6];

  bt::Mon trainerMon(const gym::Mon& g) {
    const bt::Species& sp = speciesOf(g.dex);
    const bt::Move* mv[4];
    bt::movesetAt(sp, g.level, mv);
    const uint8_t dv[4] = {kTrainerDv, kTrainerDv, kTrainerDv, kTrainerDv}, bonus[4] = {0, 0, 0, 0};
    return bt::makeMonGen1(sp, g.level, dv, bonus, mv);
  }
  const PmdMon* playerSprite(int i) {
    if (i == 0) return hubSprite;                        // the active pet's sprite is already loaded
    const pk::PokeRec* r = nullptr; int seen = 0;
    for (int s = 0; s < pk::PARTY_SIZE; s++) if (!coll.party[s].empty()) { if (seen++ == i) { r = &coll.party[s]; break; } }
    if (!r) return nullptr;
    loadSprite(swapPmd, r->dex, r->shiny);
    return swapPmd.loaded ? &swapPmd : nullptr;
  }
  bool nextFoe(bt::Mon& out, const PmdMon*& spr) override {
    pl[plIdx].hp = scr.player().hp;                      // your Pokemon keeps its HP between the leader's Pokemon
    if (wild) return false;
    const gym::Gym& g = gym::get(region, idx);
    if (++foeIdx >= g.n) return false;
    out = trainerMon(g.team[foeIdx]);
    loadSprite(foePmd, g.team[foeIdx].dex, false);
    spr = foePmd.loaded ? &foePmd : nullptr;
    return true;
  }
  bool nextPlayer(bt::Mon& out, const PmdMon*& spr) override {
    pl[plIdx].hp = 0;
    for (int i = plIdx + 1; i < plCount; i++) {
      if (pl[i].hp == 0) continue;
      plIdx = i; out = pl[i]; spr = playerSprite(i);
      return true;
    }
    return false;
  }
} run;

// ---- player profile: counters and achievements ----
namespace { uint64_t itemFresh = 0; uint32_t achAnnounce = 0; const char* (*petMedalText)(int) = nullptr; }
void achRun() {
  ensureColl();
  pk::AchInput in;
  int totalBadges = 0, bestRegion = 0;
  for (int r = 0; r < 5; r++) {
    int f, l; dexRegionRange(r, f, l);
    in.dexTotal[r] = l - f + 1;
    in.dexOwned[r] = gPet ? dexRegisteredIn(*gPet, r) : 0;
    int n = 0; for (int b = 0; b < 8; b++) n += (coll.badges[r] >> b) & 1;
    totalBadges += n; if (n > bestRegion) bestRegion = n;
  }
  in.badges = totalBadges; in.badgesMaxRegion = bestRegion;
  in.partyCount = coll.partyCount(); in.boxCount = coll.boxCount();
  uint32_t fresh = pk::achEvaluate(coll, in);
  bool changed = fresh != 0;
  if (fresh) { itemFresh |= fresh; achAnnounce |= fresh; }
  if (gPet) {                                            // the pet game's own medals count the same way, and are kept after the cycle ends
    uint8_t nw = (uint8_t)((gPet->medals & 0xFF) & ~coll.prof.petEver);
    if (nw) { coll.prof.petEver |= nw; itemFresh |= (uint64_t)nw << 30; changed = true; }
  }
  if (changed) saveColl();
}

void finishGym() {
  bt::Outcome o = scr.result();
  const gym::Gym& g = gym::get(run.region, run.idx);
  const uint32_t now = millis();
  if (o == bt::O_WON) {
    adj(gPet->joy, +10);
    coll.prof.wins++;
    bool first = !((coll.badges[run.region] >> run.idx) & 1);
    coll.badges[run.region] |= (uint8_t)(1u << run.idx);
    bt::Rng lr(hwRandom() ^ now);
    bt::Drop d[8]; char lines[7][40]; int n = 0;
    snprintf(lines[n++], 40, first ? "First time! Badge earned" : "Badge already yours");
    int nd = bt::rollLoot(lr, 2, true, d);
    if (first) { bt::Drop d2[8]; int n2 = bt::rollLoot(lr, 2, true, d2); for (int i = 0; i < n2 && nd < 8; i++) d[nd++] = d2[i]; }   // a second roll for a first win
    n += lootLines(d, nd > 5 ? 5 : nd, lines + n);
    char title[32]; snprintf(title, sizeof title, "%s Badge!", g.badge);
    hub.setPanel(title, lines, n);
    bt::sfxQueue(bt::SX_BADGE, now);
  } else {
    adj(gPet->joy, -10);
    coll.prof.losses++;
    hub.setMessage("You lost. Train and try again!", now);
  }
  run.active = false;
  scr.setTrainer(nullptr, nullptr);
}

// ---- the fight flow ----
void finish() {
  if (run.active) finishGym();
  else {
    const bt::Outcome o = scr.result();
    const uint32_t now = millis();
    bt::Rng lr(hwRandom() ^ now);
    bt::Drop d[8]; int nd = 0;
    char lines[7][40]; int n = 0;
    const bt::Mon& f = scr.foe();
    if (o == bt::O_WON || o == bt::O_CAUGHT) nd = bt::rollLoot(lr, bt::lootTierFromCatchRate(f.species->catchRate), o == bt::O_CAUGHT, d);

    if (o == bt::O_CAUGHT) {
      adj(gPet->joy, +5);
      pk::PokeRec rec;
      rec.dex = f.species->id; rec.shiny = foeShiny;
      rec.ageMinutes = (uint32_t)(f.level - 1) * MINUTES_PER_LEVEL + lr.range(MINUTES_PER_LEVEL);
      rec.geneAtk = (uint8_t)(90 + lr.range(21)); rec.geneDef = (uint8_t)(90 + lr.range(21)); rec.geneSpe = (uint8_t)(90 + lr.range(21));
      rec.fullness = 70; rec.joy = 70; rec.energy = 70;
      coll.prof.catches++; if (rec.shiny) coll.prof.shinies++;
      pk::Placed pl = coll.addCaught(rec);
      if (pl.where == pk::W_PARTY) snprintf(lines[n++], 40, "Added to your party");
      else if (pl.where == pk::W_BOX) snprintf(lines[n++], 40, "Sent to the box (#%d)", pl.idx + 1);
      else snprintf(lines[n++], 40, "No room - it went free");
      n += lootLines(d, nd > 6 ? 6 : nd, lines + n);
      registerInPokedex(*gPet, rec.dex, rec.shiny);
      char title[32]; snprintf(title, sizeof title, "Caught %s%s!", f.species->name, rec.shiny ? " *" : "");
      hub.setPanel(title, lines, n);
    } else if (o == bt::O_WON) {
      coll.prof.wins++;
      adj(gPet->joy, +8);
      if (nd > 0) { n += lootLines(d, nd > 7 ? 7 : nd, lines); hub.setPanel("You won!", lines, n); }
      else hub.setMessage("You won! No drops this time.", now);
    } else if (o == bt::O_LOST) { adj(gPet->joy, -10); coll.prof.losses++; hub.setMessage("You blacked out...", now); }
    else if (o == bt::O_FLED)   { hub.setMessage("Got away safely.", now); musicCue(false); }
    gPet->saveNow();
  }
  foePmd.unload(); swapPmd.unload();
  achRun();
  saveColl();                                           // bag counts and badges changed
  mode = M_HUB;
}

bool beginWild(Pet& pet, const PmdMon* playerSprite, uint32_t nowMs) {
  if (pet.isEgg())  { lastErr = "An egg can't battle"; return false; }
  if (pet.ceremony) { lastErr = "Not right now";       return false; }
  if (coll.full())  { lastErr = "Box is full! Make room"; return false; }

  coll.party[0] = capture(pet);
  bt::Mon me = buildPartyMon(coll.party[0]);
  uint32_t seed = hwRandom() ^ (nowMs * 2654435761u);
  fightSeed = seed;
  bt::Rng r(seed);

  int foeLvl = clampi((int)me.level + (int)r.range(2 * kLevelSpread + 1) - kLevelSpread, 1, 100);
  int foeDex = pickWild(r, foeLvl, coll.poolMask);
  const bt::Species& fsp = speciesOf(foeDex);
  const bt::Move* fm[4];
  bt::movesetAt(fsp, (uint8_t)foeLvl, fm);
  bt::Mon foe = bt::makeMon(fsp, (uint8_t)foeLvl, (uint8_t)r.range(32), fm[0], fm[1], fm[2], fm[3]);
  float match = (float)baseTotal(*me.species) / (float)baseTotal(fsp);
  match = match < kMatchLo ? kMatchLo : (match > kMatchHi ? kMatchHi : match);
  scaleMon(foe, match * kWildHandicap);

  foeShiny = r.range(kShinyOdds) == 0;
  loadSprite(foePmd, foeDex, foeShiny);                  // if it fails the screen draws a placeholder blob
  run.active = false;
  run.wild = true;                                       // next healthy party member comes in automatically when one faints
  run.plCount = 0;
  for (int s = 0; s < pk::PARTY_SIZE; s++) if (!coll.party[s].empty()) run.pl[run.plCount++] = buildPartyMon(coll.party[s]);
  run.pl[0] = me; run.plIdx = 0;
  scr.setTrainer(nullptr, &run);
  scr.begin(me, foe, true, seed ^ 0x9E3779B9u, playerSprite, foePmd.loaded ? &foePmd : nullptr, coll.items, nowMs);
  scr.setFoeSkill(kWildAiSkill);
  mode = M_FIGHT;
  musicCue(true);
  return true;
}

bool beginGym(Pet& pet, const PmdMon* playerSprite, int region, int idx, uint32_t nowMs) {
  if (pet.isEgg())  { lastErr = "An egg can't battle"; return false; }
  if (pet.ceremony) { lastErr = "Not right now";       return false; }
  const gym::Gym& g = gym::get(region, idx);
  coll.party[0] = capture(pet);
  run.plCount = 0;
  for (int s = 0; s < pk::PARTY_SIZE; s++) if (!coll.party[s].empty()) run.pl[run.plCount++] = buildPartyMon(coll.party[s]);
  run.region = region; run.idx = idx; run.foeIdx = 0; run.plIdx = 0; run.active = true; run.wild = false;

  loadSprite(foePmd, g.team[0].dex, false);
  uint32_t seed = hwRandom() ^ (nowMs * 2654435761u);
  scr.setTrainer(g.leader, &run);
  scr.begin(run.pl[0], run.trainerMon(g.team[0]), false, seed, playerSprite, foePmd.loaded ? &foePmd : nullptr, coll.items, nowMs);
  scr.setFoeSkill(kGymAiSkill);
  mode = M_FIGHT;
  musicCue(true);
  return true;
}

void refreshHub(uint32_t now) {
  hub.open(DEX_TBL[gPet->speciesId].name, clampi(gPet->level(), 1, 100), now);
  hub.setGymEnabled(true);
}

void openParty() {
  if (!gPet || gPet->isEgg()) return;
  coll.party[0] = capture(*gPet);    // refresh the mirror of the live pet
  pk::gThumbFn = thumbDraw;
  partyUi.open(&coll, &host, millis());
  mode = M_PARTY;
}

void leaveAll() { mode = M_NONE; bt::sfxClear(); musicCue(false); }

}  // namespace

// ---------------------------------------------------------------- public API
bool battleHubShow(Pet& pet, const PmdMon* playerSprite, uint32_t nowMs) {
  if (pet.isEgg() || pet.ceremony || pet.awaitingStarter()) return false;
  ensureColl();
  bt::sfxSetBackend(sfxBackend);
  gPet = &pet;
  hubSprite = playerSprite;
  refreshHub(nowMs);
  mode = M_HUB;
  battleOpen = true;
  return true;
}

void battleRender(Arduino_GFX* g, uint32_t nowMs) {
  tBudget = 1;                              // one thumbnail file per frame
  switch (mode) {
    case M_HUB:   hub.draw(g, nowMs); break;
    case M_POOL:  pool.draw(g, nowMs); break;
    case M_GYMS:  gymUi.draw(g, nowMs); break;
    case M_FIGHT: scr.draw(g, nowMs); if (scr.finished()) finish(); break;
    case M_PARTY: partyUi.draw(g, nowMs); if (partyUi.takeBack()) { refreshHub(nowMs); mode = M_HUB; } break;
    default: break;
  }
  bt::sfxPump(nowMs);                       // at most one sound per frame reaches the audio engine
  battleOpen = mode != M_NONE;
}

void battleTap(int x, int y) {
  const uint32_t now = millis();
  if (mode != M_FIGHT && mode != M_NONE) bt::sfxQueue(bt::SX_TAP, now);
  switch (mode) {
    case M_FIGHT: scr.onTap(x, y); break;
    case M_PARTY: partyUi.onTap(x, y); break;
    case M_POOL:
      switch (pool.onTap(x, y)) {
        case bt::PoolPicker::PP_START:
          coll.poolMask = pool.mask(); saveColl();
          if (!beginWild(*gPet, hubSprite, now)) { mode = M_HUB; hub.setMessage(lastErr, now); }
          break;
        case bt::PoolPicker::PP_BACK: mode = M_HUB; break;
        default: break;
      }
      break;
    case M_GYMS:
      switch (gymUi.onTap(x, y)) {
        case bt::GymScreen::GS_START:
          lastRegion = gymUi.region();
          if (!beginGym(*gPet, hubSprite, gymUi.region(), gymUi.gymIndex(), now)) gymUi.setMessage(lastErr, now);
          break;
        case bt::GymScreen::GS_BACK: mode = M_HUB; break;
        default: break;
      }
      break;
    case M_HUB:
      switch (hub.onTap(x, y)) {
        case bt::BattleHub::H_WILD:  pool.open(coll.poolMask, sdb::full() ? 5 : 1, now); mode = M_POOL; break;
        case bt::BattleHub::H_GYM:   gymUi.open(lastRegion, coll.badges, sdb::count(), now); mode = M_GYMS; break;
        case bt::BattleHub::H_PARTY: openParty(); break;
        case bt::BattleHub::H_BACK:  leaveAll(); break;
        default: break;
      }
      break;
    default: break;
  }
  battleOpen = mode != M_NONE;
}

void battleSwipe(int dir) {
  if (mode == M_HUB && !hub.panelOpen()) { if (dir > 0) openParty(); else leaveAll(); }
  else if (mode == M_PARTY && dir < 0) { refreshHub(millis()); mode = M_HUB; }
  else if ((mode == M_POOL || mode == M_GYMS) && dir < 0) mode = M_HUB;
  battleOpen = mode != M_NONE;
}

const char* battleLastError() { return lastErr; }


// ---- MOVES page of the pet card ----------------------------------------------------------------
namespace {
bt::MovesPage movesPage;
bool movesOn = false;
bool walkOn = false;                       // the WALK page (left of MOVES); movesPageActive() covers both
bt::WalkPage walkPage;
uint32_t movesRev = 0;
uint32_t walkRev = 0;

// make coll.party[0] mirror the live pet (keeping its move picks); false if there is nothing to edit
bool movesTarget(Pet& pet, const bt::Species*& sp, uint8_t& lvl, const char*& name) {
  if (pet.isEgg()) return false;
  ensureColl();
  coll.party[0] = capture(pet);
  sp = &speciesOf(coll.party[0].dex);
  lvl = (uint8_t)clampi(1 + (int)(coll.party[0].ageMinutes / MINUTES_PER_LEVEL), 1, 100);
  name = (pet.nick[0] && asciiOnly(pet.nick)) ? pet.nick : sp->name;
  return true;
}
}  // namespace

void movesPageSync(bool cardOpen) {
  if (!cardOpen && (movesOn || walkOn)) { movesOn = false; walkOn = false; movesPage.reset(); }
}
bool movesPageActive() { return movesOn || walkOn; }
uint32_t movesPageKey() { return movesPage.stateKey() ^ (movesRev << 12) ^ (walkOn ? 0x20000000u : 0) ^ (walkRev << 4); }

bool movesPageSwipe(int dir, int cardPage) {
  if (walkOn) {
    if (dir < 0) { walkOn = false; movesOn = true; movesPage.reset(); }    // swipe left = back to MOVES
    return true;                                                           // nothing further to the right
  }
  if (movesOn) {
    if (movesPage.swipe()) return true;      // inside the picker a swipe goes back to the 4 slots
    if (dir < 0) { movesOn = false; return true; }   // swipe left = back to the profile page
    movesOn = false; walkOn = true;                   // swipe right = the WALK page
    return true;
  }
  if (cardPage == 0 && dir > 0) { movesOn = true; movesPage.reset(); return true; }
  return false;
}

void walkPageRender(Arduino_GFX* g, Pet& pet);
bool walkPageTap(Pet& pet, int x, int y);

void movesPageRender(Arduino_GFX* g, Pet& pet) {
  if (walkOn) { walkPageRender(g, pet); return; }
  const bt::Species* sp; uint8_t lvl; const char* name;
  if (!movesTarget(pet, sp, lvl, name)) { movesOn = false; return; }
  movesPage.draw(g, *sp, lvl, name, coll.party[0].moves);
}

bool movesPageTap(Pet& pet, int x, int y) {
  if (walkOn) return walkPageTap(pet, x, y);
  const bt::Species* sp; uint8_t lvl; const char* name;
  if (!movesTarget(pet, sp, lvl, name)) { movesOn = false; return true; }
  bt::MovesPage::Result r = movesPage.tap(x, y, *sp, lvl, coll.party[0].moves);
  if (r == bt::MovesPage::R_CHANGED) { movesRev++; saveColl(); }
  return r == bt::MovesPage::R_CLOSE;
}


// ---- Pokedex helpers: the gallery in TamaPoke.ino asks these for anything above #151 ----------
namespace {
constexpr int kDexFirst[5] = {1, 152, 252, 387, 494}, kDexLast[5] = {151, 251, 386, 493, 649};
const char* const kDexRegionName[5] = {"KANTO", "JOHTO", "HOENN", "SINNOH", "UNOVA"};
}
int dexRegionCount() { return 5; }
const char* dexRegionName(int r) { return kDexRegionName[clampi(r, 0, 4)]; }
void dexRegionRange(int r, int& first, int& last) { r = clampi(r, 0, 4); first = kDexFirst[r]; last = kDexLast[r]; }
bool dexIsRegistered(const Pet& p, int dex) {
  if (dex <= 151) return p.isRegistered((int16_t)dex);
  ensureColl(); return coll.dexHas(dex, false);
}
bool dexIsShinyRegistered(const Pet& p, int dex) {
  if (dex <= 151) return p.isShinyRegistered((int16_t)dex);
  ensureColl(); return coll.dexHas(dex, true);
}
int dexRegisteredIn(const Pet& p, int region) {
  int f, l, n = 0; dexRegionRange(region, f, l);
  for (int d = f; d <= l; d++) if (dexIsRegistered(p, d)) n++;
  return n;
}
bool dexInfo(int dex, char* name, int cap, uint16_t& accent) {
  sdb::Info in;
  if (!sdb::get(dex, in)) return false;
  snprintf(name, (size_t)cap, "%s", in.name);
  for (char* c = name; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);     // the pet game's names are upper case
  accent = ml::kTypeColor[in.type1 < bt::T_COUNT ? in.type1 : 0];
  return true;
}
int dexThumb(Arduino_GFX* g, int dex, bool silhouette, int cx, int cy, int size) {
  ThumbEnt* e = nullptr;
  for (auto& t : tcache) if (t.state && t.dex == dex && !t.shiny) { e = &t; break; }
  if (!e && tCanBuild()) {
    ThumbEnt* v = &tcache[0];
    for (auto& t : tcache) { if (!t.state) { v = &t; break; } if (t.used < v->used) v = &t; }
    v->dex = (int16_t)dex; v->shiny = false; v->state = 0;
    buildThumb(*v);
    e = v;
  }
  if (!e) return 0;                                           // not loaded yet: draw again next frame
  e->used = ++tTick;
  if (e->state != 1) return 2;                                // no sprite file on the card
  int x0 = cx - size / 2, y0 = cy - size / 2;
  for (int y = 0; y < size; y++) for (int x = 0; x < size; x++) {
    uint16_t p = e->px[(y * kTW / size) * kTW + x * kTW / size];
    if (p) g->drawPixel(x0 + x, y0 + y, silhouette ? ml::M_INK : p);
  }
  return 1;
}


// ---- PLAYER page of the clock menu + pet lifecycle -----------------------------------------------
namespace {
bt::ProfilePage profPage;
bool profOn = false;
}

// A finished pet cycle: the farewell sends the Pokemon to the box (not lost); a runaway does not.
void petLifecycleTick(Pet& pet) {
  static bool first = true;
  static uint8_t prev = 0;
  static uint32_t lastCheck = 0;
  gPet = &pet;
  if (first) { prev = pet.ceremony; first = false; }
  ensureColl();
  const uint8_t cer = pet.ceremony;
  if (cer != prev) {
    if (cer == CER_FAREWELL) {
      pk::PokeRec rec = capture(pet);
      coll.prof.cycles++; coll.prof.goodBye++;
      if (!rec.empty()) {
        int b = coll.firstFreeBox(), p = coll.firstFreeParty();
        pk::PokeRec* dst = b >= 0 ? coll.at(pk::W_BOX, b) : (p >= 0 ? coll.at(pk::W_PARTY, p) : nullptr);
        if (dst) *dst = rec;
      }
      memset(coll.party[0].moves, 0, sizeof coll.party[0].moves);     // the next egg starts with no move picks
      achCheck(); saveColl();
    } else if (cer == CER_RUNAWAY) {
      coll.prof.cycles++; coll.prof.badBye++;
      memset(coll.party[0].moves, 0, sizeof coll.party[0].moves);
      achCheck(); saveColl();
    } else if (cer == CER_RELEASE) {
      coll.prof.cycles++;
      memset(coll.party[0].moves, 0, sizeof coll.party[0].moves);
      achCheck(); saveColl();
    }
    prev = cer;
  }
  const uint32_t now = millis();
  if (now - lastCheck > 2000) { lastCheck = now; achCheck(); }      // pokedex / party changes
}

void achCheck() { achRun(); }
const char* profileName() { ensureColl(); return coll.prof.name; }
void profileRename(const char* n) {
  ensureColl();
  char t[13]; int k = 0;
  for (; n && *n && k < 12; n++) if ((uint8_t)*n >= 32 && (uint8_t)*n < 127) t[k++] = *n;
  while (k > 0 && t[k - 1] == ' ') k--;
  t[k] = 0;
  if (!k) return;                                      // an empty name keeps the old one
  memcpy(coll.prof.name, t, (size_t)k + 1);
  if (strcmp(t, "TRAINER") != 0) coll.prof.named = true;
  achCheck(); saveColl();
}
int profilePoll(char* text, int cap) {
  if (!achAnnounce) return -1;
  int i = 0; while (!((achAnnounce >> i) & 1)) i++;
  achAnnounce &= ~(1u << i);
  snprintf(text, (size_t)cap, "%s", pk::achDefName(i));
  return i;
}

void profileSetMedalText(const char* (*fn)(int)) { petMedalText = fn; }
void profileSync(bool clockOpen) { if (!clockOpen && profOn) { profOn = false; profPage.reset(); } }
bool profileActive() { return profOn; }
void profileOpen() { profOn = true; profPage.reset(); }
uint32_t profileKey() { return profPage.stateKey() ^ (itemFresh ? 0x40000000u : 0) ^ (uint32_t)coll.prof.wins * 2654435761u ^ (uint32_t)coll.prof.ach; }
bool profileSwipe(int dir) {
  if (profOn) {
    if (profPage.swipe()) return true;
    if (dir > 0) profOn = false;                       // swipe right = back to the clock
    return true;
  }
  if (dir < 0) { profileOpen(); return true; }
  return false;
}
int profileTap(int x, int y) {
  bt::ProfilePage::Result r = profPage.tap(x, y);
  if (r == bt::ProfilePage::R_EDIT_NAME) return 1;
  if (r == bt::ProfilePage::R_CLOSE) { profOn = false; return 2; }
  return 0;
}
void profileRender(Arduino_GFX* g, Pet& pet) {
  ensureColl();
  achCheck();
  bt::ProfileView v;
  v.name = coll.prof.name; v.wins = coll.prof.wins; v.losses = coll.prof.losses; v.catches = coll.prof.catches;
  v.badges = coll.badgeCount(); v.badgesMax = 40;
  for (int r = 0; r < 5; r++) v.dexOwned += dexRegisteredIn(pet, r);
  v.dexTotal = 649;
  v.cycles = coll.prof.cycles; v.goodBye = coll.prof.goodBye; v.badBye = coll.prof.badBye; v.bestStreak = pet.bestStreak;
  v.ach = coll.prof.ach; v.petMedals = (uint16_t)(coll.prof.petEver | (pet.medals & 0xFF)); v.fresh = itemFresh;
  for (int i = 0; i < 8; i++) { const char* d = petMedalText ? petMedalText(i) : nullptr; v.petDesc[i] = (d && asciiOnly(d)) ? d : nullptr; }
  profPage.draw(g, v);
  if (profPage.looking()) itemFresh = 0;                // the player has seen them now
}


// =================================================================================================
// WALK + TRAIN (Plus 1.1): the step counter, the WALK page, and the TRAIN menu with its minigames.
// Everything that touches the motion sensor runs from loop() (walkTick), never from a draw: the 1.75C
// draws minigames while a worker thread polls the touch chip on the same I2C bus.
// =================================================================================================
namespace {
enum WalkMode : uint8_t { WM_STEPS, WM_SHAKE };
motion::StepCounter stepper;
motion::ShakeMeter shaker;
WalkMode wmode = WM_STEPS;
const uint32_t WALK_STILL_MS = 150;               // poll period while the device is lying still
const uint32_t WALK_STILL_AFTER_MS = 12000;        // this long without motion = still
const float WALK_WAKE_G = 0.04f;                  // change in the reading (g) beyond this counts as motion
float lastX = 0, lastY = 0, lastZ = 1; bool haveLast = false;
bool stillNow = false; uint32_t lastMotionMs = 0;
inline bool stillMode() { return wmode == WM_STEPS && stillNow; }
uint32_t wPoll = 0, lastWalkSave = 0;
uint16_t swingsPending = 0, stepsUnsaved = 0;
bt::Rng walkRng(12345);
bool walkBooted = false;
char findText[24] = "";            // last find, shown on the WALK page
char findToast[40] = "";           // pending toast
bool findToastPending = false;
uint32_t lastStepMs = 0;

uint32_t walkDay() { uint32_t e = rtcEpoch(); return e ? e / 86400u : 0; }

void onSteps(Pet& pet, uint8_t n) {
  ensureColl();
  pk::WalkFind f[4];
  int found = pk::walkAdd(coll, n, walkDay(), walkRng, f, 4);
  pet.addSteps(n);
  if (pk::walkWeekAdd(coll, n, walkDay())) {      // the weekly goal is reached: bond +10
    pet.addGoalBond(pk::WEEKLY_GOAL_BOND);
    snprintf(findToast, sizeof findToast, "Weekly goal! Bond +%d", pk::WEEKLY_GOAL_BOND);
    findToastPending = true;
    saveColl();
    stepsUnsaved = 0; lastWalkSave = millis();
  }
  lastStepMs = millis();
  stepsUnsaved = (uint16_t)(stepsUnsaved + n);
  if (found > 0) {
    const char* nm = bt::itemName(f[found - 1].item);
    if (f[found - 1].qty > 1) snprintf(findText, sizeof findText, "%.14s x%d", nm, f[found - 1].qty);
    else snprintf(findText, sizeof findText, "%.20s", nm);
    snprintf(findToast, sizeof findToast, "Found %s!", findText);
    findToastPending = true;
    saveColl();                                   // the bag changed
    stepsUnsaved = 0; lastWalkSave = millis();
  } else if (stepsUnsaved >= 150 || (stepsUnsaved && millis() - lastWalkSave > 120000)) {
    coll.saveWalk(store);                         // the counters, not the whole collection
    stepsUnsaved = 0; lastWalkSave = millis();
  }
}
}  // namespace

void walkBegin() {
  ensureColl();
  walkRng = bt::Rng(hwRandom());
  walkBooted = imuBegin();
}

void walkSetMode(int m) {
  WalkMode nm = m == 1 ? WM_SHAKE : WM_STEPS;
  if (nm == wmode) return;
  wmode = nm;
  shaker.reset(); stepper.reset(); swingsPending = 0; stillNow = false; lastMotionMs = millis();
}
uint16_t walkTakeSwings() { uint16_t s = swingsPending; swingsPending = 0; return s; }
bool walkImu() { return imuPresent(); }

void walkTick(Pet& pet) {
  if (!imuPresent()) return;
  uint32_t now = millis();
  if (now - wPoll < (stillMode() ? WALK_STILL_MS : 20u)) return;   // 50 Hz while moving, ~7 Hz while still
  if (wmode == WM_STEPS && (!coll.walk.enabled || pet.isEgg() || pet.sleeping || pet.ceremony || pet.awaitingStarter())) {
    stepper.reset();                              // nothing to count: leave the bus alone
    wPoll = now;
    return;
  }
  wPoll = now;
  float x, y, z;
  if (!imuRead(x, y, z)) return;
  if (wmode == WM_STEPS) {                        // battery: sample slowly until the device actually moves
    float dev = sqrtf(x * x + y * y + z * z) - 1.0f; if (dev < 0) dev = -dev;
    if (haveLast) {                               // slow polls miss the peak itself, so also look at how much the reading moved
      float dx = x - lastX, dy = y - lastY, dz = z - lastZ, d = sqrtf(dx * dx + dy * dy + dz * dz);
      if (d > dev) dev = d;
    }
    lastX = x; lastY = y; lastZ = z; haveLast = true;
    if (dev > WALK_WAKE_G) {
      if (stillNow) stepper.reset();              // start clean from the first bump
      stillNow = false; lastMotionMs = now;
    } else if (!stillNow && now - lastMotionMs > WALK_STILL_AFTER_MS) stillNow = true;
    if (stillNow) return;                         // nothing to count yet
  } else { stillNow = false; lastMotionMs = now; }
  switch (wmode) {
    case WM_SHAKE: swingsPending = (uint16_t)(swingsPending + shaker.feed(x, y, z, now)); break;
    default: { uint8_t n = stepper.feed(x, y, z, now); if (n) onSteps(pet, n); }
  }
}

uint32_t walkSleepCapMs() {                      // the CPU may nap this long between passes
  if (!gPet || !imuPresent() || !coll.walk.enabled || gPet->sleeping || gPet->isEgg()) return 0xFFFFFFFFu;
  return (wmode == WM_STEPS && stillNow) ? WALK_STILL_MS : 40;   // 25 Hz while moving, ~7 Hz while still
}

bool walkPollFind(char* text, int cap) {
  if (!findToastPending) return false;
  findToastPending = false;
  snprintf(text, (size_t)cap, "%s", findToast);
  return true;
}

void walkPageRender(Arduino_GFX* g, Pet& pet) {
  ensureColl();
  bt::WalkView v;
  uint32_t d = walkDay();
  v.today = (d && coll.walk.day == d) ? coll.walk.today : 0;
  v.best = coll.walk.best; v.finds = coll.walk.finds; v.total = coll.walk.total; v.petSteps = pet.walkSteps;
  v.bond = pet.totalBond(); v.careBond = pet.bond; v.goalBond = pet.goalBond;
  v.weekSteps = coll.walk.weekSteps; v.weekGoal = pk::WEEKLY_GOAL_STEPS; v.weekDone = coll.walk.weekDone; v.enabled = coll.walk.enabled; v.hasImu = imuPresent();
  v.walking = stepper.walking() && millis() - lastStepMs < 2500;
  v.liveG = stepper.dyn(); v.bumps = stepper.bumps(); v.still = stillNow;
  snprintf(v.lastFind, sizeof v.lastFind, "%s", findText);
  walkPage.draw(g, v);
}
bool walkPageTap(Pet& pet, int x, int y) {
  (void)pet;
  bt::WalkPage::Result r = walkPage.tap(x, y);
  if (r == bt::WalkPage::R_TOGGLE) { coll.walk.enabled = !coll.walk.enabled; coll.saveWalk(store); walkRev++; }
  return r == bt::WalkPage::R_CLOSE;
}

// ---- TRAIN ----------------------------------------------------------------------------------------
namespace {
enum TrainState : uint8_t { TS_OFF, TS_MENU, TS_WHACK, TS_JUGGLE, TS_RESULT };
TrainState tstate = TS_OFF;
mg::WhackGame whack;
mg::JuggleGame juggle;
bool tDown = false, tWasDown = false, strengthAsked = false;
int tX = 233, tY = 233;
float juggleTarget = 233.f;
uint16_t lastJuggleScore = 0;
uint32_t resultAt = 0;
char resScore[24], resGain[24], resRecord[24];
bool resNewRecord = false;
const char* resTitle = "";

void trainFinish(Pet& pet, uint8_t kind, uint16_t score) {
  ensureColl();
  uint8_t gain = 0;
  const char* title = "";
  if (kind == 0) { gain = pet.trainSpeed(score);   title = "SPEED";   snprintf(resScore, sizeof resScore, "SCORE %u", score); snprintf(resGain, sizeof resGain, "+%u SPD", gain); }
  if (kind == 1) { gain = pet.trainDefense(score); title = "DEFENSE"; snprintf(resScore, sizeof resScore, "SAVES %u", score); snprintf(resGain, sizeof resGain, "+%u DEF", gain); }
  resTitle = title;
  resNewRecord = score > coll.walk.hi[kind] && score > 0;
  if (resNewRecord) coll.walk.hi[kind] = score;
  snprintf(resRecord, sizeof resRecord, "BEST %u", coll.walk.hi[kind]);
  if (resNewRecord) { sfxPlay(SFX_MEDAL); coll.saveWalk(store); } else sfxPlay(SFX_LEVEL);
  walkSetMode(0);
  tstate = TS_RESULT;
  resultAt = millis();
}
}  // namespace

bool trainActive() { return tstate != TS_OFF; }
void trainOpen(Pet& pet) {
  if (pet.isEgg() || pet.ceremony) return;
  ensureColl();
  tstate = TS_MENU; tDown = tWasDown = false;
}
void trainClose() { tstate = TS_OFF; walkSetMode(0); }
bool trainTakeStrength() { bool s = strengthAsked; strengthAsked = false; return s; }

void trainTouch(bool down, int x, int y) {
  if (tstate == TS_OFF) return;
  tDown = down; tX = x; tY = y;
  bool press = down && !tWasDown;
  tWasDown = down;
  if (!press) return;
  uint32_t now = millis();
  switch (tstate) {
    case TS_MENU: {
      mg::Pick p = mg::trainMenuTap(x, y);
      if (p == mg::PICK_BACK) { trainClose(); }
      else if (p == mg::PICK_STRENGTH) { strengthAsked = true; trainClose(); }
      else if (p == mg::PICK_SPEED) { whack.begin(now, hwRandom()); tstate = TS_WHACK; sfxPlay(SFX_TAP); }
      else if (p == mg::PICK_DEFENSE) { juggle.begin(now, hwRandom()); lastJuggleScore = 0; juggleTarget = 233.f; tstate = TS_JUGGLE; sfxPlay(SFX_TAP); }
      break;
    }
    case TS_WHACK:
      if (whack.tap(now, x, y)) sfxPlay(SFX_PLAY);
      break;
    case TS_RESULT:
      if (now - resultAt > 700) { tstate = TS_MENU; sfxPlay(SFX_TAP); }
      break;
    default: break;
  }
}

static bool (*trainSprite)(int, int, int) = nullptr;
void trainSetSprite(bool (*fn)(int, int, int)) { trainSprite = fn; }

void trainRender(Arduino_GFX* g, Pet& pet) {
  uint32_t now = millis();
  switch (tstate) {
    case TS_MENU: {
      mg::TrainView v; v.spe = pet.trSpe; v.def = pet.trDef; v.atk = pet.trAtk; v.hasImu = imuPresent();
      mg::drawTrainMenu(g, v);
      break;
    }
    case TS_WHACK:
      whack.update(now);
      mg::drawWhack(g, whack, now, trainSprite);
      if (whack.over()) trainFinish(pet, 0, whack.score());
      break;
    case TS_JUGGLE: {
      if (tDown) juggleTarget = (float)tX;
      juggle.update(now, juggleTarget);
      if (juggle.score() != lastJuggleScore) { lastJuggleScore = juggle.score(); sfxPlay(SFX_TAP); }
      mg::drawJuggle(g, juggle, now, imuPresent());
      if (juggle.over()) trainFinish(pet, 1, juggle.score());
      break;
    }
    case TS_RESULT:
      mg::drawTrainResult(g, resTitle, resScore, resGain, resNewRecord, resRecord);
      break;
    default: break;
  }
}
