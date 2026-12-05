#include "moves_ui.h"
#include "ui_common.h"
#include <stdio.h>
#include <string.h>

namespace bt {
using namespace uic;

namespace {
constexpr int kSlotX = 73, kSlotW = 320, kSlotY0 = 96, kSlotH = 56, kSlotGap = 6;
constexpr int kRowY0 = 96, kRowH = 50, kRowGap = 5;
const R kBack{173, 378, 120, 34}, kPrev{93, 332, 90, 30}, kNext{283, 332, 90, 30};

R slotRect(int i) { return R{kSlotX, kSlotY0 + i * (kSlotH + kSlotGap), kSlotW, kSlotH}; }
R rowRect(int i) { return R{kSlotX, kRowY0 + i * (kRowH + kRowGap), kSlotW, kRowH}; }

void moveCard(Arduino_GFX* g, const R& r, const Move* m, bool hilite, const char* tag) {
  if (!m) {
    mCard(g, r, 0, false, false);
    mText(g, r.x + r.w / 2, r.y + r.h / 2 - 7, "- EMPTY -", 2, M_GREY, true);
    return;
  }
  mCard(g, r, kTypeCol[m->type], hilite);
  mText(g, r.x + 16, r.y + 6, m->name, 2, M_INK, false);
  typeTag(g, r.x + 16, r.y + r.h - 24, m->type);
  char buf[24];
  snprintf(buf, sizeof buf, "PWR %d  PP %d", m->power, m->pp);
  mText(g, r.x + 68, r.y + r.h - 22, buf, 2, M_GREY, false);
  if (tag) mText(g, r.x + r.w - 10 - 12 * (int)strlen(tag), r.y + 6, tag, 2, M_BLUE, false);
}
}  // namespace

int MovesPage::listMoves(const Species& s, uint8_t level, const Move* out[kMaxLearn]) const {
  const Move* a[kMaxLearn];
  int n = learnable(s, level, a);
  for (int i = 0; i < n; i++) out[i] = a[n - 1 - i];            // newest first
  return n;
}

void MovesPage::draw(Arduino_GFX* g, const Species& s, uint8_t level, const char* name, const uint16_t picks[4]) {
  mBackdrop(g);
  const Move* cur[4];
  resolveMoves(s, level, picks, cur);
  char head[40];
  if (!picking_) {
    mTitle(g, 22, "MOVES");
    snprintf(head, sizeof head, "%.12s Lv%d", name, level);
    mText(g, 233, 56, head, 2, M_BLUE, true);
    mHint(g, 76, "Tap a move to edit");
    for (int i = 0; i < 4; i++) moveCard(g, slotRect(i), cur[i], false, nullptr);
    mDots(g, 5, 1, 374);                       // the page to the LEFT of the profile page
    mHint(g, 398, "BACK");
  } else {
    snprintf(head, sizeof head, "REPLACE MOVE %d", slot_ + 1);
    mText(g, 233, 26, head, 2, M_INK, true);
    mHint(g, 52, "Pick the new move");
    const Move* list[kMaxLearn];
    int n = listMoves(s, level, list);
    int pages = (n + kRows - 1) / kRows;
    if (page_ >= pages) page_ = (uint8_t)(pages ? pages - 1 : 0);
    for (int i = 0; i < kRows; i++) {
      int k = page_ * kRows + i;
      if (k >= n) break;
      int at = -1;
      for (int j = 0; j < 4; j++) if (cur[j] == list[k]) at = j;
      char tag[24] = {0};
      if (at == slot_) snprintf(tag, sizeof tag, "HERE");
      else if (at >= 0) snprintf(tag, sizeof tag, "SLOT %d", at + 1);
      moveCard(g, rowRect(i), list[k], at == slot_, tag[0] ? tag : nullptr);
    }
    if (page_ > 0) mButton(g, kPrev, "PREV", M_BLUE);
    if (page_ + 1 < pages) mButton(g, kNext, "NEXT", M_BLUE);
    snprintf(head, sizeof head, "%d/%d", pages ? page_ + 1 : 0, pages);
    mText(g, 233, 342, head, 2, M_INK, true);
    mButton(g, kBack, "BACK", M_DARK);
  }
}

bool MovesPage::swipe() {
  if (!picking_) return false;
  picking_ = false;
  return true;
}

MovesPage::Result MovesPage::tap(int x, int y, const Species& s, uint8_t level, uint16_t picks[4]) {
  if (!picking_) {
    for (int i = 0; i < 4; i++) if (inR(slotRect(i), x, y)) {
      const Move* list[kMaxLearn];
      if (listMoves(s, level, list) == 0) return R_NONE;
      slot_ = (uint8_t)i; page_ = 0; picking_ = true;
      return R_NONE;
    }
    if (y > 385) return R_CLOSE;                                // the bottom strip closes the card like the other pages
    return R_NONE;
  }
  if (inR(kBack, x, y)) { picking_ = false; return R_NONE; }
  const Move* list[kMaxLearn];
  int n = listMoves(s, level, list), pages = (n + kRows - 1) / kRows;
  if (page_ > 0 && inR(kPrev, x, y)) { page_--; return R_NONE; }
  if (page_ + 1 < pages && inR(kNext, x, y)) { page_++; return R_NONE; }
  for (int i = 0; i < kRows; i++) {
    int k = page_ * kRows + i;
    if (k >= n || !inR(rowRect(i), x, y)) continue;
    const Move* cur[4];
    resolveMoves(s, level, picks, cur);
    const Move* chosen = list[k];
    int at = -1;
    for (int j = 0; j < 4; j++) if (cur[j] == chosen) at = j;
    if (at == slot_) { picking_ = false; return R_NONE; }       // same move: nothing to change
    if (at >= 0) { cur[at] = cur[slot_]; }                      // already in another slot: swap the two
    cur[slot_] = chosen;
    for (int j = 0; j < 4; j++) picks[j] = moveId(cur[j]);      // freeze all four so later level-ups do not shuffle them
    picking_ = false;
    return R_CHANGED;
  }
  return R_NONE;
}

}  // namespace bt
