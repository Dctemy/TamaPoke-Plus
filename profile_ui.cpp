#include "profile_ui.h"
#include "ui_common.h"
#include "profile.h"
#include <stdio.h>
#include <string.h>

namespace bt {
using namespace uic;
using pk::achDefName;
using pk::achDefDesc;

namespace {
constexpr int kCols = 7, kPitch = 46, kTile = 19;              // tile radius 19
constexpr int kGx0 = 233 - 3 * kPitch, kGy0 = 112;
const R kNameCard{73, 54, 320, 46}, kMedalBtn{133, 318, 200, 40}, kPrev{93, 322, 90, 34}, kNext{283, 322, 90, 34};
const R kDetail{73, 232, 320, 76};

const char* const kPetName[8] = {"Level 10", "Level 25", "Level 50", "Berry Fan", "Week Streak", "Best Friends", "Final Form", "Fit & Fast"};
const char* const kPetDesc[8] = {"Pet reached level 10", "Pet reached level 25", "Pet reached level 50",
                                 "Your pet knows its berry", "7 day care streak", "Max bond with your pet",
                                 "Your pet is fully evolved", "A strong, fit pet"};
uint16_t groupCol(int i) {
  if (i >= 30) return M_PURPLE;
  if (i < 4) return M_BAD;          // wins
  if (i < 7) return M_OK;           // catches
  if (i < 11) return M_WARN;        // badges
  if (i < 21) return M_BLUE;        // pokedex
  if (i == 21) return M_WARN;
  if (i < 26) return M_PURPLE;      // cycles
  return M_DARK;
}
bool earned(const ProfileView& v, int i) { return i < 30 ? ((v.ach >> i) & 1) : ((v.petMedals >> (i - 30)) & 1); }
const char* itemName(int i) { return i < 30 ? achDefName(i) : kPetName[i - 30]; }
const char* itemDesc(const ProfileView& v, int i) {
  if (i < 30) return achDefDesc(i);
  const char* d = v.petDesc[i - 30];
  return d && d[0] ? d : kPetDesc[i - 30];
}

void statCard(Arduino_GFX* g, int col, int row, const char* label, const char* val, uint16_t accent) {
  R r{73 + col * 164, 112 + row * 50, 156, 44};
  mCard(g, r, accent, false);
  mText(g, r.x + 14, r.y + 5, label, 2, M_GREY, false);
  mText(g, r.x + 14, r.y + 24, val, 2, M_INK, false);
}
// draws up to two lines of text, wrapped at max chars
void wrapText(Arduino_GFX* g, int x, int y, const char* s, int max, uint16_t col) {
  char l1[40] = {0}, l2[40] = {0};
  int n = (int)strlen(s);
  if (n <= max) { snprintf(l1, sizeof l1, "%s", s); }
  else {
    int cut = max; while (cut > 0 && s[cut] != ' ') cut--;
    if (cut == 0) cut = max;
    snprintf(l1, sizeof l1, "%.*s", cut, s);
    snprintf(l2, sizeof l2, "%.*s", 38, s + cut + (s[cut] == ' ' ? 1 : 0));
  }
  mText(g, x, y, l1, 2, col, false);
  if (l2[0]) mText(g, x, y + 18, l2, 2, col, false);
}
}  // namespace

void ProfilePage::draw(Arduino_GFX* g, const ProfileView& v) {
  mBackdrop(g);
  char b[40];
  if (!medals_) {
    mTitle(g, 22, "PLAYER");
    mCard(g, kNameCard, M_BLUE, false);
    mText(g, kNameCard.x + 16, kNameCard.y + 6, "NAME", 2, M_GREY, false);
    mText(g, kNameCard.x + 16, kNameCard.y + 24, v.name, 2, M_INK, false);
    mText(g, kNameCard.x + kNameCard.w - 16 - 48, kNameCard.y + 15, "EDIT", 2, M_BLUE, false);
    snprintf(b, sizeof b, "%d", v.wins);                      statCard(g, 0, 0, "WINS", b, M_OK);
    snprintf(b, sizeof b, "%d", v.losses);                    statCard(g, 1, 0, "LOSSES", b, M_BAD);
    snprintf(b, sizeof b, "%d", v.catches);                   statCard(g, 0, 1, "CAUGHT", b, M_OK);
    snprintf(b, sizeof b, "%d/%d", v.badges, v.badgesMax);    statCard(g, 1, 1, "BADGES", b, M_WARN);
    snprintf(b, sizeof b, "%d/%d", v.dexOwned, v.dexTotal);   statCard(g, 0, 2, "POKEDEX", b, M_BLUE);
    snprintf(b, sizeof b, "%d", v.cycles);                    statCard(g, 1, 2, "CYCLES", b, M_PURPLE);
    snprintf(b, sizeof b, "%d / %d", v.goodBye, v.badBye);    statCard(g, 0, 3, "FAREWELLS", b, M_PURPLE);
    snprintf(b, sizeof b, "%d days", v.bestStreak);           statCard(g, 1, 3, "BEST STREAK", b, M_WARN);
    int got = 0; for (int i = 0; i < kItems; i++) got += earned(v, i);
    snprintf(b, sizeof b, "MEDALS %d/%d", got, kItems);
    mButton(g, kMedalBtn, b, M_BLUE);
    if (v.fresh != 0) { g->fillCircle(kMedalBtn.x + kMedalBtn.w - 4, kMedalBtn.y + 4, 9, M_BG); g->fillCircle(kMedalBtn.x + kMedalBtn.w - 4, kMedalBtn.y + 4, 7, M_BAD); }   // unseen medals
    mDots(g, 2, 0, 376);
    mHint(g, 398, "TAP HERE: BACK");
  } else {
    int got = 0; for (int i = 0; i < kItems; i++) got += earned(v, i);
    mTitle(g, 22, "MEDALS");
    snprintf(b, sizeof b, "%d / %d", got, kItems);
    mText(g, 233, 56, b, 2, M_BLUE, true);
    int pages = (kItems + kPerPage - 1) / kPerPage;
    if (page_ >= pages) page_ = (uint8_t)(pages - 1);
    for (int k = 0; k < kPerPage; k++) {
      int i = page_ * kPerPage + k;
      if (i >= kItems) break;
      int cx = kGx0 + (k % kCols) * kPitch, cy = kGy0 + (k / kCols) * kPitch;
      bool e = earned(v, i);
      if (i == sel_) g->fillCircle(cx, cy, kTile + 4, M_INK);
      g->fillCircle(cx, cy, kTile, e ? groupCol(i) : M_TRACK);
      if (e) { snprintf(b, sizeof b, "%d", i + 1); mText(g, cx, cy - 7, b, 2, M_BG, true); }
      else mText(g, cx, cy - 7, "?", 2, M_GREY, true);
      if ((v.fresh >> i) & 1) { g->fillCircle(cx + 15, cy - 15, 7, M_BG); g->fillCircle(cx + 15, cy - 15, 5, M_BAD); }
    }
    int s = sel_;
    bool e = earned(v, s);
    mCard(g, kDetail, e ? groupCol(s) : 0, false, e);
    mText(g, kDetail.x + 16, kDetail.y + 8, itemName(s), 2, e ? M_INK : M_GREY, false);
    wrapText(g, kDetail.x + 16, kDetail.y + 30, itemDesc(v, s), 24, M_GREY);
    mButton(g, kPrev, "<", M_BLUE, page_ > 0);
    mButton(g, kNext, ">", M_BLUE, page_ + 1 < pages);
    snprintf(b, sizeof b, "%d/%d", page_ + 1, pages);
    mText(g, 233, kPrev.y + 10, b, 2, M_INK, true);
    mDots(g, 2, 1, 376);
    mHint(g, 398, "TAP HERE: BACK");
  }
}

ProfilePage::Result ProfilePage::tap(int x, int y) {
  if (!medals_) {
    if (inR(kNameCard, x, y)) return R_EDIT_NAME;
    if (inR(kMedalBtn, x, y)) { medals_ = true; page_ = 0; sel_ = 0; return R_NONE; }
    if (y >= 386) return R_CLOSE;
    return R_NONE;
  }
  if (y >= 386) { medals_ = false; return R_NONE; }
  int pages = (kItems + kPerPage - 1) / kPerPage;
  if (inR(kPrev, x, y)) { if (page_ > 0) { page_--; sel_ = (uint8_t)(page_ * kPerPage); } return R_NONE; }
  if (inR(kNext, x, y)) { if (page_ + 1 < pages) { page_++; sel_ = (uint8_t)(page_ * kPerPage); } return R_NONE; }
  for (int k = 0; k < kPerPage; k++) {
    int i = page_ * kPerPage + k;
    if (i >= kItems) break;
    int cx = kGx0 + (k % kCols) * kPitch, cy = kGy0 + (k / kCols) * kPitch;
    int dx = x - cx, dy = y - cy;
    if (dx * dx + dy * dy <= (kPitch / 2) * (kPitch / 2)) { sel_ = (uint8_t)i; break; }
  }
  return R_NONE;
}

bool ProfilePage::swipe() {
  if (medals_) { medals_ = false; return true; }
  return false;
}

}  // namespace bt
