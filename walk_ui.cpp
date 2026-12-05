#include "walk_ui.h"
#include "menu_look.h"
#include <stdio.h>
#include <string.h>

namespace bt {
using namespace ml;

namespace {
struct R { int x, y, w, h; };
const R kToday{73, 70, 320, 98}, kBond{73, 176, 320, 84}, kStats{73, 268, 320, 54}, kToggle{113, 324, 240, 36};

bool inR(const R& r, int x, int y) { return x >= r.x - 10 && x < r.x + r.w + 10 && y >= r.y - 10 && y < r.y + r.h + 10; }

void number(char* out, size_t cap, uint32_t v) {          // 12345 -> "12,345"
  char t[16]; snprintf(t, sizeof t, "%lu", (unsigned long)v);
  int n = (int)strlen(t), j = 0;
  for (int i = 0; i < n && j + 2 < (int)cap; i++) { out[j++] = t[i]; if ((n - 1 - i) % 3 == 0 && i != n - 1) out[j++] = ','; }
  out[j] = 0;
}
}  // namespace

void WalkPage::draw(Arduino_GFX* g, const WalkView& v) const {
  mBackdrop(g);
  mTitle(g, 22, "WALK");
  char hb[40];
  if (!v.enabled) snprintf(hb, sizeof hb, "Step counter is off");
  else if (!v.hasImu) snprintf(hb, sizeof hb, "No motion sensor here");
  else snprintf(hb, sizeof hb, "%s %.2fg  bumps %u", v.still ? "idle" : "move", (double)v.liveG, (unsigned)v.bumps);
  mHint(g, 50, hb);

  // today
  mCard(g, kToday, M_OK, false);
  mText(g, kToday.x + 18, kToday.y + 10, "TODAY", 2, M_GREY, false);
  char b[24]; number(b, sizeof b, v.today);
  g->setTextSize(5); g->setTextColor(M_INK);
  int w = 30 * (int)strlen(b);
  g->setCursor(kToday.x + kToday.w / 2 - w / 2, kToday.y + 34); g->print(b);
  mText(g, kToday.x + kToday.w - 18 - 12 * 5, kToday.y + 10, v.walking ? "WALK!" : "", 2, M_OK, false);
  mText(g, kToday.x + kToday.w / 2, kToday.y + 76, "steps", 2, M_GREY, true);

  // bond
  mCard(g, kBond, M_PURPLE, false);
  mText(g, kBond.x + 18, kBond.y + 8, "BOND", 2, M_GREY, false);
  snprintf(b, sizeof b, "%d%%", v.bond);
  mText(g, kBond.x + kBond.w - 18 - 12 * (int)strlen(b), kBond.y + 8, b, 2, M_INK, false);
  const int bx = kBond.x + 18, by = kBond.y + 32, bw = kBond.w - 36;
  g->fillRoundRect(bx, by, bw, 16, 6, M_BG);
  int fw = bw * v.bond / 100;
  if (fw > 3) g->fillRoundRect(bx, by, fw, 16, 6, M_PURPLE);
  int slow = v.bond * 30 / 100;
  snprintf(b, sizeof b, "Care %d+Goals %d  -%d%%", v.careBond, v.goalBond, slow);
  mText(g, kBond.x + kBond.w / 2, kBond.y + 58, b, 2, slow ? M_INK : M_GREY, true);

  // totals
  mCard(g, kStats, 0, false);
  char t1[16], t2[16];
  number(t1, sizeof t1, v.total);
  snprintf(b, sizeof b, "TOTAL %s", t1);
  mText(g, kStats.x + 14, kStats.y + 8, b, 2, M_INK, false);
  number(t2, sizeof t2, v.best);
  snprintf(b, sizeof b, "BEST %s", t2);
  mText(g, kStats.x + kStats.w - 14 - 12 * (int)strlen(b), kStats.y + 8, b, 2, M_GREY, false);
  { char w1[16]; number(w1, sizeof w1, v.weekSteps > v.weekGoal ? v.weekGoal : v.weekSteps);
    char w2[16]; number(w2, sizeof w2, v.weekGoal);
    if (v.weekDone) snprintf(b, sizeof b, "WEEK GOAL DONE!");
    else snprintf(b, sizeof b, "WEEK %s/%s", w1, w2);
    mText(g, kStats.x + 14, kStats.y + 30, b, 2, v.weekDone ? M_OK : M_BLUE, false); }

  // toggle
  if (v.hasImu) mButton(g, kToggle, v.enabled ? "STEP COUNTER: ON" : "STEP COUNTER: OFF", v.enabled ? M_OK : M_GREY);
  mDots(g, 5, 0, 374);
  mHint(g, 402, "BACK");
}

WalkPage::Result WalkPage::tap(int x, int y) const {
  if (y >= 388) return R_CLOSE;
  if (inR(kToggle, x, y)) return R_TOGGLE;
  return R_NONE;
}

}  // namespace bt
