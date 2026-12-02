#include "party_ui.h"
#include "ui_common.h"
#include "battle_data.h"
using namespace uic;

namespace pk {

ThumbFn gThumbFn = nullptr;

namespace {
constexpr int CX = 233;
constexpr R kTab[4] = {{104, 44, 68, 28}, {176, 44, 56, 28}, {236, 44, 56, 28}, {296, 44, 62, 28}};   // PARTY BOX BAG BACK
constexpr int SX[6] = {233, 323, 323, 233, 143, 143}, SY[6] = {146, 198, 302, 354, 302, 198};         // hex ring
constexpr int SR = 33;
constexpr R kBtnA {108, 398, 118, 28}, kBtnB {240, 398, 118, 28};
constexpr R kPrev {118, 312, 72, 26}, kNext {276, 312, 72, 26};
constexpr int BOX_PAGES = BOX_SIZE / 12;

inline R boxCell(int k) { return R{96 + (k % 4) * 70, 104 + (k / 4) * 70, 62, 62}; }
inline R bagCell(int i) { return R{58 + (i / 7) * 180, 92 + (i % 7) * 34, 170, 30}; }   // 2 columns x 7 rows
const char* const kBagName[bt::IT_COUNT] = {"POKEBALL", "GREATBALL", "ULTRABALL", "POTION", "SUPER POT", "HYPER POT", "X ATTACK", "X DEFEND", "X SPEED", "CANDY", "PROTEIN", "IRON", "CARBOS"};
const char* const kTabName[4] = {"PARTY", "BOX", "BAG", "BACK"};
}  // namespace

void PartyScreen::open(Collection* c, PartyHost* h, uint32_t now) {
  c_ = c; h_ = h; now_ = now; tab_ = TAB_PARTY; boxPage_ = 0;
  selW_ = W_NONE; selI_ = -1; bagTarget_ = 0; back_ = false; toast_[0] = 0;
}

void PartyScreen::say(const char* m) { snprintf(toast_, sizeof toast_, "%s", m); toastT0_ = now_; }

void PartyScreen::done() {
  bool dirty = c_->activeDirty;
  c_->activeDirty = false;
  selW_ = W_NONE; selI_ = -1;
  if (c_->party[bagTarget_].empty()) bagTarget_ = 0;
  h_->changed(dirty);
}

bool PartyScreen::raisable(Where fw, int f, Where tw, int t) {
  const PokeRec* a = c_->at(fw, f); const PokeRec* b = c_->at(tw, t);
  if (tw == W_PARTY && t == 0 && a && !a->empty() && !h_->canRaise(*a)) return false;   // a would become active
  if (fw == W_PARTY && f == 0 && b && !b->empty() && !h_->canRaise(*b)) return false;   // b would become active
  return true;
}

void PartyScreen::slotTap(Where w, int i) {
  const PokeRec* r = c_->at(w, i);
  if (!r) return;
  if (selW_ == W_NONE) {
    if (r->empty()) { say("Empty slot"); return; }
    selW_ = w; selI_ = i;
    if (w == W_PARTY) bagTarget_ = i;
    return;
  }
  if (selW_ == w && selI_ == i) { selW_ = W_NONE; selI_ = -1; return; }       // tap again = deselect
  if (!raisable(selW_, selI_, w, i)) { say("It can't be raised yet (Gen 2-5 need their sprites)"); return; }
  MoveResult m = c_->move(selW_, selI_, w, i);
  if (m == MV_OK) done();
  else if (m == MV_ACTIVE_EMPTY) say("Your active Pokemon must stay in the party");
}

void PartyScreen::tapActions(int x, int y) {
  const PokeRec* r = selW_ == W_NONE ? nullptr : c_->at(selW_, selI_);
  if (!r || r->empty() || (selW_ == W_PARTY && selI_ == 0)) return;
  if (inR(kBtnA, x, y)) {
    if (!raisable(selW_, selI_, W_PARTY, 0)) { say("It can't be raised yet (Gen 2-5 need their sprites)"); return; }
    if (c_->makeActive(selW_, selI_) == MV_OK) done();
  } else if (inR(kBtnB, x, y)) {
    if (selW_ == W_PARTY) { if (c_->sendToBox(selI_)) done(); else say("The box is full"); }
    else                  { if (c_->takeFromBox(selI_)) done(); else say("Your party is full"); }
  }
}

void PartyScreen::tapBag(int x, int y) {
  for (int i = 0; i < bt::IT_COUNT; i++) {
    if (!inR(bagCell(i), x, y)) continue;
    bool candy = i == bt::IT_RARECANDY, vitamin = i >= bt::IT_PROTEIN && i <= bt::IT_CARBOS;
    if (!candy && !vitamin) { say("Use it during a battle"); return; }
    if (c_->items[i] == 0) { say("You have none left"); return; }
    PokeRec* r = c_->at(W_PARTY, bagTarget_);
    if (!r || r->empty()) return;
    SlotView before, after;
    h_->view(*r, before);
    char b[64];
    if (candy) {
      if (!c_->useCandy(W_PARTY, bagTarget_, h_->minutesPerLevel())) { say("It can't level up any more"); return; }
      h_->view(*r, after);
      const bt::Move* nm[8];
      int n = after.species ? bt::movesLearnedBetween(*after.species, before.level, after.level, nm) : 0;
      if (n) snprintf(b, sizeof b, "%s learned %s!", after.name, nm[n - 1]->name);
      else   snprintf(b, sizeof b, "%s is now Lv%d", after.name, after.level);
    } else {
      if (!c_->useVitamin(W_PARTY, bagTarget_, (uint8_t)i)) { say("Its training can't go any higher"); return; }
      static const char* st[3] = {"ATTACK", "DEFENSE", "SPEED"};
      snprintf(b, sizeof b, "%s's %s training rose!", before.name, st[i - bt::IT_PROTEIN]);
    }
    say(b);
    bool dirty = c_->activeDirty; c_->activeDirty = false;
    h_->changed(dirty);
    return;
  }
}

void PartyScreen::onTap(int x, int y) {
  if (!c_) return;
  for (int t = 0; t < 4; t++) if (inR(kTab[t], x, y)) {
    if (t == 3) { back_ = true; return; }
    tab_ = (Tab)t; selW_ = W_NONE; selI_ = -1; return;
  }
  if (tab_ == TAB_PARTY) {
    for (int i = 0; i < PARTY_SIZE; i++) {
      int dx = x - SX[i], dy = y - SY[i];
      if (dx * dx + dy * dy <= (SR + 5) * (SR + 5)) { slotTap(W_PARTY, i); return; }
    }
    tapActions(x, y);
  } else if (tab_ == TAB_BOX) {
    for (int k = 0; k < 12; k++) if (inR(boxCell(k), x, y)) { slotTap(W_BOX, boxPage_ * 12 + k); return; }
    if (inR(kPrev, x, y)) { boxPage_ = (boxPage_ + BOX_PAGES - 1) % BOX_PAGES; selW_ = W_NONE; return; }
    if (inR(kNext, x, y)) { boxPage_ = (boxPage_ + 1) % BOX_PAGES; selW_ = W_NONE; return; }
    tapActions(x, y);
  } else {
    tapBag(x, y);
  }
}

// ---------------------------------------------------------------- drawing
void PartyScreen::drawThumb(Arduino_GFX* g, const SlotView& v, int cx, int cy, int size) {
  if (gThumbFn) { gThumbFn(g, v.dex, v.shiny, cx, cy, size); return; }
  int r = size / 3 + 2;                                                    // placeholder blob
  uint16_t col = v.species ? kTypeCol[v.species->types[0]] : M_GREY;
  g->fillCircle(cx, cy + 2, r, col);
  g->fillCircle(cx - r / 3, cy - 1, 2, C_WHITE); g->fillCircle(cx + r / 3, cy - 1, 2, C_WHITE);
}

void PartyScreen::drawTabs(Arduino_GFX* g) {
  for (int t = 0; t < 4; t++) {
    bool on = t < 3 && (int)tab_ == t;
    mButton(g, kTab[t], kTabName[t], t == 3 ? M_DARK : (on ? M_PURPLE : M_BLUE));
  }
}

void PartyScreen::drawToast(Arduino_GFX* g) {
  if (!toast_[0] || now_ - toastT0_ > 2800) return;
  char ln[2][40]; int n = wrap2(toast_, ln, 24);
  int h = 18 + n * 22;
  g->fillRoundRect(73, 330, 320, h, 14, M_INK);
  for (int i = 0; i < n; i++) mText(g, CX, 339 + i * 22, ln[i], 2, M_BG, true);
}

void PartyScreen::drawActions(Arduino_GFX* g) {
  const PokeRec* r = selW_ == W_NONE ? nullptr : c_->at(selW_, selI_);
  if (!r || r->empty()) mHint(g, 410, "Tap a Pokemon");
  else if (selW_ == W_PARTY && selI_ == 0) mHint(g, 410, "Tap a slot to swap");
  else {
    mButton(g, kBtnA, "ACTIVE", M_WARN);
    mButton(g, kBtnB, selW_ == W_PARTY ? "TO BOX" : "TO PARTY", M_BLUE);
  }
}

void PartyScreen::drawParty(Arduino_GFX* g) {
  for (int i = 0; i < PARTY_SIZE; i++) {
    const PokeRec& r = c_->party[i];
    bool sel = selW_ == W_PARTY && selI_ == i;
    SlotView v; h_->view(r, v);
    uint16_t edge = (!r.empty() && v.species) ? kTypeCol[v.species->types[0]] : M_TRACK;
    if (sel) g->fillCircle(SX[i], SY[i], SR + 5, M_INK);
    g->fillCircle(SX[i], SY[i], SR + 2, edge);
    g->fillCircle(SX[i], SY[i], SR, r.empty() ? M_BG : M_TRACK);
    if (r.empty()) { mText(g, SX[i], SY[i] - 7, "+", 2, M_GREY, true); continue; }
    drawThumb(g, v, SX[i], SY[i] - 12, 36);
    char b[8]; snprintf(b, sizeof b, "Lv%d", v.level);
    mText(g, SX[i], SY[i] + 9, b, 2, M_INK, true);
    if (i == 0) { g->fillCircle(SX[i] + SR - 4, SY[i] - SR + 4, 7, C_GOLD); g->fillCircle(SX[i] + SR - 4, SY[i] - SR + 4, 3, rgb(214, 150, 30)); }
  }
  // centre: details of the selected Pokemon, or a summary (114 px wide corridor = 9 characters)
  const PokeRec* sr = selW_ == W_PARTY ? &c_->party[selI_] : nullptr;
  if (sr && !sr->empty()) {
    SlotView v; h_->view(*sr, v);
    char nm[10]; snprintf(nm, sizeof nm, "%.9s", v.name);
    mText(g, CX, 202, nm, 2, M_INK, true);
    char b[16]; snprintf(b, sizeof b, "Lv%d%s", v.level, v.shiny ? "*" : "");
    mText(g, CX, 224, b, 2, M_BLUE, true);
    if (v.species) typeTags(g, CX, 250, v.species->types);
  } else {
    char b[16]; snprintf(b, sizeof b, "%d/%d", c_->partyCount(), PARTY_SIZE);
    mText(g, CX, 218, "PARTY", 2, M_INK, true);
    mText(g, CX, 242, b, 2, M_BLUE, true);
  }
  drawActions(g);
}

void PartyScreen::drawBox(Arduino_GFX* g) {
  for (int k = 0; k < 12; k++) {
    int idx = boxPage_ * 12 + k;
    const PokeRec& r = c_->box[idx];
    R c = boxCell(k);
    bool sel = selW_ == W_BOX && selI_ == idx;
    SlotView v; h_->view(r, v);
    uint16_t edge = (!r.empty() && v.species) ? kTypeCol[v.species->types[0]] : 0;
    mCard(g, c, 0, sel, true);
    if (!r.empty()) g->fillRoundRect(c.x + 3, c.y + c.h - 5, c.w - 6, 3, 1, edge);
    if (r.empty()) continue;
    drawThumb(g, v, c.x + c.w / 2, c.y + 20, 36);
    char b[8]; snprintf(b, sizeof b, "Lv%d", v.level);
    mText(g, c.x + c.w / 2, c.y + 40, b, 2, M_INK, true);
  }
  mButton(g, kPrev, "<", M_BLUE);
  mButton(g, kNext, ">", M_BLUE);
  char b[24]; snprintf(b, sizeof b, "%d/%d", boxPage_ + 1, BOX_PAGES);
  mText(g, CX, 318, b, 2, M_INK, true);
  const PokeRec* sr = selW_ == W_BOX ? &c_->box[selI_] : nullptr;
  if (sr && !sr->empty()) {
    SlotView v; h_->view(*sr, v);
    char t[32]; snprintf(t, sizeof t, "%.10s Lv%d", v.name, v.level);
    mText(g, CX, 346, t, 2, M_INK, true);
    if (v.species) typeTags(g, CX, 368, v.species->types);
  } else {
    char t[24]; snprintf(t, sizeof t, "BOX %d/%d", c_->boxCount(), BOX_SIZE);
    mText(g, CX, 346, t, 2, M_INK, true);
  }
  drawActions(g);
}

void PartyScreen::drawBag(Arduino_GFX* g) {
  for (int i = 0; i < bt::IT_COUNT; i++) {
    R c = bagCell(i);
    bool candy = i == bt::IT_RARECANDY, have = c_->items[i] > 0;
    uint16_t accent = i <= 2 ? M_BAD : i <= 5 ? M_OK : i <= 8 ? M_WARN : i == 9 ? rgb(248, 88, 136) : M_BLUE;
    mCard(g, c, accent, candy, have);
    mText(g, c.x + 14, c.y + 8, kBagName[i], 2, have ? M_INK : M_GREY, false);
    char b[8]; snprintf(b, sizeof b, "x%d", c_->items[i]);
    mText(g, c.x + c.w - 8 - 12 * (int)strlen(b), c.y + 8, b, 2, have ? M_INK : M_GREY, false);
  }
  const PokeRec* t = c_->at(W_PARTY, bagTarget_);
  if (t && !t->empty()) {
    SlotView v; h_->view(*t, v);
    char b[48]; snprintf(b, sizeof b, "Use on %.10s Lv%d", v.name, v.level);
    mText(g, CX, 342, b, 2, M_BLUE, true);
  }
  mHint(g, 400, "Tap CANDY or a vitamin");
}

void PartyScreen::draw(Arduino_GFX* g, uint32_t now) {
  now_ = now;
  if (!c_ || !h_) return;
  mBackdrop(g);
  drawTabs(g);
  if (tab_ == TAB_PARTY) drawParty(g);
  else if (tab_ == TAB_BOX) drawBox(g);
  else drawBag(g);
  mDots(g, 3, 0, 444);                         // PARTY - BATTLE - main screen
  drawToast(g);
}

}  // namespace pk
