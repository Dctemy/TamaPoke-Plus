#include "party_store.h"
#include <string.h>

namespace pk {

void PokeRec::pack(uint8_t o[REC_BYTES]) const {
  int i = 0;
  o[i++] = (uint8_t)(dex & 0xFF); o[i++] = (uint8_t)(dex >> 8);
  o[i++] = (uint8_t)((shiny ? 1 : 0) | (berryKnown ? 2 : 0));
  for (int b = 0; b < 4; b++) o[i++] = (uint8_t)(ageMinutes >> (8 * b));
  o[i++] = geneAtk; o[i++] = geneDef; o[i++] = geneSpe;
  o[i++] = trAtk;   o[i++] = trDef;   o[i++] = trSpe;
  o[i++] = fullness; o[i++] = joy; o[i++] = energy; o[i++] = hygiene;
  o[i++] = weight; o[i++] = bond; o[i++] = careMistakes;
  o[i++] = (uint8_t)(medals & 0xFF); o[i++] = (uint8_t)(medals >> 8);
  for (int c = 0; c < 12; c++) o[i++] = (uint8_t)nick[c];
}

PokeRec PokeRec::unpack(const uint8_t in[REC_BYTES]) {
  PokeRec r; int i = 0;
  r.dex = (uint16_t)(in[i] | (in[i + 1] << 8)); i += 2;
  uint8_t f = in[i++]; r.shiny = f & 1; r.berryKnown = f & 2;
  r.ageMinutes = 0;
  for (int b = 0; b < 4; b++) r.ageMinutes |= (uint32_t)in[i++] << (8 * b);
  r.geneAtk = in[i++]; r.geneDef = in[i++]; r.geneSpe = in[i++];
  r.trAtk = in[i++];   r.trDef = in[i++];   r.trSpe = in[i++];
  r.fullness = in[i++]; r.joy = in[i++]; r.energy = in[i++]; r.hygiene = in[i++];
  r.weight = in[i++]; r.bond = in[i++]; r.careMistakes = in[i++];
  r.medals = (uint16_t)(in[i] | (in[i + 1] << 8)); i += 2;
  for (int c = 0; c < 12; c++) r.nick[c] = (char)in[i++];
  r.nick[11] = 0;
  return r;
}

PokeRec PokeRec::unpackV1(const uint8_t in[33]) {
  uint8_t v2[REC_BYTES];
  v2[0] = in[0]; v2[1] = 0;
  for (int i = 1; i < 33; i++) v2[i + 1] = in[i];
  return unpack(v2);
}

Collection::Collection() { resetItems(); }

void Collection::resetItems() {           // starter bag
  memset(items, 0, sizeof items);
  items[bt::IT_POKEBALL] = 8; items[bt::IT_GREATBALL] = 2; items[bt::IT_ULTRABALL] = 1;
  items[bt::IT_POTION] = 3;
}

int Collection::partyCount() const { int n = 0; for (auto& p : party) n += !p.empty(); return n; }
int Collection::boxCount() const   { int n = 0; for (auto& p : box)   n += !p.empty(); return n; }
int Collection::firstFreeParty() const { for (int i = 1; i < PARTY_SIZE; i++) if (party[i].empty()) return i; return -1; }
int Collection::firstFreeBox() const   { for (int i = 0; i < BOX_SIZE; i++) if (box[i].empty()) return i; return -1; }

PokeRec* Collection::at(Where w, int i) {
  if (w == W_PARTY && i >= 0 && i < PARTY_SIZE) return &party[i];
  if (w == W_BOX && i >= 0 && i < BOX_SIZE) return &box[i];
  return nullptr;
}
const PokeRec* Collection::at(Where w, int i) const { return const_cast<Collection*>(this)->at(w, i); }

Placed Collection::addCaught(const PokeRec& r) {
  Placed p;
  int i = firstFreeParty();
  if (i >= 0) { party[i] = r; p.where = W_PARTY; p.idx = i; return p; }
  i = firstFreeBox();
  if (i >= 0) { box[i] = r; p.where = W_BOX; p.idx = i; }
  return p;
}

MoveResult Collection::move(Where fw, int f, Where tw, int t) {
  PokeRec* a = at(fw, f); PokeRec* b = at(tw, t);
  if (!a || !b) return MV_BAD;
  if (a == b) return MV_SAME;
  if (a->empty()) return MV_EMPTY_SRC;
  if (b->empty()) {
    if (fw == W_PARTY && f == 0) return MV_ACTIVE_EMPTY;
    *b = *a; *a = PokeRec();
  } else {
    PokeRec tmp = *a; *a = *b; *b = tmp;
  }
  if ((fw == W_PARTY && f == 0) || (tw == W_PARTY && t == 0)) activeDirty = true;
  return MV_OK;
}

bool Collection::sendToBox(int pi) {
  if (pi < 1 || pi >= PARTY_SIZE || party[pi].empty()) return false;
  int b = firstFreeBox();
  return b >= 0 && move(W_PARTY, pi, W_BOX, b) == MV_OK;
}

bool Collection::takeFromBox(int bi) {
  int p = firstFreeParty();
  return p >= 0 && move(W_BOX, bi, W_PARTY, p) == MV_OK;
}

void Collection::addItem(uint8_t id, int n) {
  if (id >= bt::IT_COUNT) return;
  int v = items[id] + n; items[id] = (uint8_t)(v > 99 ? 99 : (v < 0 ? 0 : v));
}
bool Collection::useItem(uint8_t id) {
  if (id >= bt::IT_COUNT || items[id] == 0) return false;
  items[id]--; return true;
}

bool Collection::useCandy(Where w, int idx, uint16_t mpl) {
  PokeRec* r = at(w, idx);
  if (!r || r->empty() || items[bt::IT_RARECANDY] == 0 || mpl == 0) return false;
  if (1 + r->ageMinutes / mpl >= 100) return false;
  items[bt::IT_RARECANDY]--;
  r->ageMinutes += mpl;
  if (w == W_PARTY && idx == 0) activeDirty = true;
  return true;
}

bool Collection::useVitamin(Where w, int idx, uint8_t id) {
  PokeRec* r = at(w, idx);
  if (!r || r->empty() || id < bt::IT_PROTEIN || id > bt::IT_CARBOS || items[id] == 0) return false;
  uint8_t* tr = id == bt::IT_PROTEIN ? &r->trAtk : id == bt::IT_IRON ? &r->trDef : &r->trSpe;
  if (*tr >= 100) return false;
  items[id]--;
  *tr = (uint8_t)(*tr + 8 > 100 ? 100 : *tr + 8);
  if (w == W_PARTY && idx == 0) activeDirty = true;
  return true;
}

int Collection::badgeCount() const {
  int n = 0;
  for (int g = 0; g < 5; g++) for (int b = 0; b < 8; b++) n += (badges[g] >> b) & 1;
  return n;
}

bool Collection::save(Store& s) const {
  static uint8_t pbuf[(PARTY_SIZE - 1) * REC_BYTES];
  static uint8_t bbuf[BOX_SIZE * REC_BYTES];
  for (int i = 1; i < PARTY_SIZE; i++) party[i].pack(pbuf + (i - 1) * REC_BYTES);
  for (int i = 0; i < BOX_SIZE; i++) box[i].pack(bbuf + i * REC_BYTES);
  uint8_t misc[6] = {poolMask, badges[0], badges[1], badges[2], badges[3], badges[4]};
  bool ok = s.write("pk2_party", pbuf, sizeof pbuf);
  ok &= s.write("pk2_box", bbuf, sizeof bbuf);
  ok &= s.write("pk2_items", items, sizeof items);
  ok &= s.write("pk2_misc", misc, sizeof misc);
  // move picks live in their own small blob (records 0..5 = party, 6.. = box) so the v2 records stay as they are
  static uint8_t mbuf[(PARTY_SIZE + BOX_SIZE) * 8];
  for (int i = 0; i < PARTY_SIZE + BOX_SIZE; i++) {
    const PokeRec& r = i < PARTY_SIZE ? party[i] : box[i - PARTY_SIZE];
    for (int k = 0; k < 4; k++) { mbuf[i * 8 + k * 2] = (uint8_t)(r.moves[k] & 0xFF); mbuf[i * 8 + k * 2 + 1] = (uint8_t)(r.moves[k] >> 8); }
  }
  ok &= s.write("pk3_mv", mbuf, sizeof mbuf);
  uint8_t dbuf[2 * DEX_EXTRA_BYTES];
  memcpy(dbuf, dexSeen, DEX_EXTRA_BYTES); memcpy(dbuf + DEX_EXTRA_BYTES, dexShiny, DEX_EXTRA_BYTES);
  ok &= s.write("pk3_dex", dbuf, sizeof dbuf);
  uint8_t pf[32] = {0};
  memcpy(pf, prof.name, 12); pf[12] = prof.named; pf[13] = prof.petEver;
  uint16_t v[7] = {prof.wins, prof.losses, prof.catches, prof.shinies, prof.cycles, prof.goodBye, prof.badBye};
  for (int i = 0; i < 7; i++) { pf[14 + i * 2] = (uint8_t)(v[i] & 0xFF); pf[15 + i * 2] = (uint8_t)(v[i] >> 8); }
  for (int i = 0; i < 4; i++) pf[28 + i] = (uint8_t)(prof.ach >> (8 * i));
  ok &= s.write("pk3_prof", pf, sizeof pf);
  ok &= saveWalk(s);
  return ok;
}
bool Collection::saveWalk(Store& s) const {
  uint8_t w[24] = {0};
  for (int i = 0; i < 4; i++) { w[i] = (uint8_t)(walk.total >> (8 * i)); w[4 + i] = (uint8_t)(walk.day >> (8 * i)); }
  w[8] = (uint8_t)(walk.today & 0xFF); w[9] = (uint8_t)(walk.today >> 8);
  w[10] = (uint8_t)(walk.best & 0xFF); w[11] = (uint8_t)(walk.best >> 8);
  w[12] = (uint8_t)(walk.finds & 0xFF); w[13] = (uint8_t)(walk.finds >> 8);
  w[14] = (uint8_t)(walk.sinceRoll & 0xFF); w[15] = (uint8_t)(walk.sinceRoll >> 8);
  w[16] = walk.enabled ? 1 : 0;
  for (int i = 0; i < 3; i++) { w[18 + i * 2] = (uint8_t)(walk.hi[i] & 0xFF); w[19 + i * 2] = (uint8_t)(walk.hi[i] >> 8); }
  uint8_t k[12] = {0};
  for (int i = 0; i < 4; i++) { k[i] = (uint8_t)(walk.weekId >> (8 * i)); k[4 + i] = (uint8_t)(walk.weekSteps >> (8 * i)); }
  k[8] = walk.weekDone ? 1 : 0;
  bool ok = s.write("pk3_walk", w, sizeof w);
  return s.write("pk3_wk", k, sizeof k) && ok;
}

bool Collection::load(Store& s) {
  static uint8_t pbuf[(PARTY_SIZE - 1) * REC_BYTES];
  static uint8_t bbuf[BOX_SIZE * REC_BYTES];
  bool any = false;
  if (s.read("pk2_party", pbuf, sizeof pbuf)) { for (int i = 1; i < PARTY_SIZE; i++) party[i] = PokeRec::unpack(pbuf + (i - 1) * REC_BYTES); any = true; }
  if (s.read("pk2_box", bbuf, sizeof bbuf))   { for (int i = 0; i < BOX_SIZE; i++) box[i] = PokeRec::unpack(bbuf + i * REC_BYTES); any = true; }
  uint8_t it[bt::IT_COUNT];
  if (s.read("pk2_items", it, sizeof it))     { memcpy(items, it, sizeof it); any = true; }
  uint8_t misc[6];
  if (s.read("pk2_misc", misc, sizeof misc))  { poolMask = misc[0] & 0x1F ? misc[0] & 0x1F : 1; for (int g = 0; g < 5; g++) badges[g] = misc[1 + g]; any = true; }
  static uint8_t mbuf[(PARTY_SIZE + BOX_SIZE) * 8];
  if (s.read("pk3_mv", mbuf, sizeof mbuf)) {
    for (int i = 0; i < PARTY_SIZE + BOX_SIZE; i++) {
      PokeRec& r = i < PARTY_SIZE ? party[i] : box[i - PARTY_SIZE];
      for (int k = 0; k < 4; k++) r.moves[k] = (uint16_t)(mbuf[i * 8 + k * 2] | (mbuf[i * 8 + k * 2 + 1] << 8));
    }
  }
  uint8_t dbuf[2 * DEX_EXTRA_BYTES];
  if (s.read("pk3_dex", dbuf, sizeof dbuf)) { memcpy(dexSeen, dbuf, DEX_EXTRA_BYTES); memcpy(dexShiny, dbuf + DEX_EXTRA_BYTES, DEX_EXTRA_BYTES); }
  uint8_t pf[32];
  if (s.read("pk3_prof", pf, sizeof pf)) {
    memcpy(prof.name, pf, 12); prof.name[12] = 0; prof.named = pf[12] != 0; prof.petEver = pf[13];
    uint16_t* v[7] = {&prof.wins, &prof.losses, &prof.catches, &prof.shinies, &prof.cycles, &prof.goodBye, &prof.badBye};
    for (int i = 0; i < 7; i++) *v[i] = (uint16_t)(pf[14 + i * 2] | (pf[15 + i * 2] << 8));
    prof.ach = 0; for (int i = 0; i < 4; i++) prof.ach |= (uint32_t)pf[28 + i] << (8 * i);
    any = true;
  }
  uint8_t wkk[12];
  if (s.read("pk3_wk", wkk, sizeof wkk)) {
    walk.weekId = walk.weekSteps = 0;
    for (int i = 0; i < 4; i++) { walk.weekId |= (uint32_t)wkk[i] << (8 * i); walk.weekSteps |= (uint32_t)wkk[4 + i] << (8 * i); }
    walk.weekDone = wkk[8] != 0;
  }
  uint8_t wk[24];
  if (s.read("pk3_walk", wk, sizeof wk)) {
    walk.total = walk.day = 0;
    for (int i = 0; i < 4; i++) { walk.total |= (uint32_t)wk[i] << (8 * i); walk.day |= (uint32_t)wk[4 + i] << (8 * i); }
    walk.today = (uint16_t)(wk[8] | (wk[9] << 8)); walk.best = (uint16_t)(wk[10] | (wk[11] << 8));
    walk.finds = (uint16_t)(wk[12] | (wk[13] << 8)); walk.sinceRoll = (uint16_t)(wk[14] | (wk[15] << 8));
    walk.enabled = wk[16] != 0;
    for (int i = 0; i < 3; i++) walk.hi[i] = (uint16_t)(wk[18 + i * 2] | (wk[19 + i * 2] << 8));
  }
  if (any) return true;

  // nothing in the v2 format: migrate an older save (8-bit species numbers, 10 items), then rewrite it as v2
  static uint8_t op[(PARTY_SIZE - 1) * 33], ob[BOX_SIZE * 33];
  uint8_t oi[10];
  bool old = false;
  if (s.read("pk_party", op, sizeof op)) { for (int i = 1; i < PARTY_SIZE; i++) party[i] = PokeRec::unpackV1(op + (i - 1) * 33); old = true; }
  if (s.read("pk_box", ob, sizeof ob))   { for (int i = 0; i < BOX_SIZE; i++) box[i] = PokeRec::unpackV1(ob + i * 33); old = true; }
  if (s.read("pk_items", oi, sizeof oi)) { memcpy(items, oi, sizeof oi); old = true; }
  if (old) save(s);
  return old;
}

}  // namespace pk
