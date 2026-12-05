#include "train_ui.h"
#include "pixel_art.h"
#include "menu_look.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace mg {
using namespace ml;

namespace {
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void timeBar(Arduino_GFX* g, int y, uint32_t left, uint32_t total, uint16_t col, uint16_t track) {
  const int w = 220, x = 233 - w / 2;
  g->fillRoundRect(x, y, w, 12, 5, track);
  int fw = (int)((uint64_t)w * (left > total ? total : left) / total);
  if (fw > 3) g->fillRoundRect(x, y, fw, 12, 5, col);
}

void bigNumber(Arduino_GFX* g, int cx, int y, int v, uint8_t size, uint16_t col) {
  char b[12]; snprintf(b, sizeof b, "%d", v);
  g->setTextSize(size); g->setTextColor(col);
  g->setCursor(cx - 3 * size * (int)strlen(b), y); g->print(b);
}
}  // namespace

// ------------------------------------------------------------------------------------------ menu
void drawTrainMenu(Arduino_GFX* g, const TrainView& v) {
  mBackdrop(g);
  mTitle(g, 22, "TRAIN");
  mHint(g, 56, "Pick what to train");
  static const char* const kName[3] = {"SPEED", "DEFENSE", "STRENGTH"};
  static const char* const kGame[3] = {"Whack the moles", "Keep it in play", v.hasImu ? "Shake or punch" : "Punch the bag"};
  const uint16_t kCol[3] = {M_WARN, M_BLUE, M_BAD};
  const int val[3] = {v.spe, v.def, v.atk};
  for (int i = 0; i < 3; i++) {
    Rect r = trainTile(i);
    mCard(g, r, kCol[i], false);
    mText(g, r.x + r.w / 2 + 3, r.y + 10, kName[i], 2, M_INK, true);
    // second line: the minigame, in a smaller footprint (size 2 only: split on a space when it is too wide)
    char a[24], b[24] = "";
    strncpy(a, kGame[i], sizeof a - 1); a[sizeof a - 1] = 0;
    if (strlen(a) > 12) { char* sp = strrchr(a, ' '); if (sp) { strcpy(b, sp + 1); *sp = 0; } }
    mText(g, r.x + r.w / 2 + 3, r.y + 38, a, 2, M_GREY, true);
    if (b[0]) mText(g, r.x + r.w / 2 + 3, r.y + 56, b, 2, M_GREY, true);
    const int bx = r.x + 18, by = r.y + r.h - 24, bw = r.w - 30;
    g->fillRoundRect(bx, by, bw, 12, 5, M_BG);
    int fw = bw * clampi(val[i], 0, 100) / 100;
    if (fw > 3) g->fillRoundRect(bx, by, fw, 12, 5, kCol[i]);
  }
  mButton(g, trainBack(), "BACK", M_GREY);
}

// ------------------------------------------------------------------------------------------ SPEED
static const char* const kMoleHalf[17] = {
  ".....kkk",
  "...kkbbb",
  "..kbbbbb",
  ".kbbbbbb",
  ".kbbwebb",
  ".kbbeebb",
  ".kbbbbbb",
  ".kbbtttt",
  ".kbtttnn",
  ".kbttttn",
  ".kbtttwk",
  ".kbttttt",
  "..kbbbbb",
  "..kbbbbb",
  "..kbbbbb",
  "..kbbbbb",
  "..kbbbbb",
};
static const char* const kBallMap[10] = {
  "..kkkkkk..",
  ".krrrrrrk.",
  "krwwrrrrrk",
  "krwrrrrrrk",
  "kkkkkkkkkk",
  "kkkkwwkkkk",
  "kwwwwwwwwk",
  "kwwwwwwWWk",
  ".kwwwwWWk.",
  "..kkkkkk..",
};

void drawWhack(Arduino_GFX* g, const WhackGame& w, uint32_t now, SpriteFn sprite) {
  const uint16_t kGrass = rgb(112, 168, 96), kGrass2 = rgb(92, 148, 84), kDirt = rgb(70, 46, 30), kRim = rgb(120, 86, 56);
  g->fillScreen(0);
  g->fillCircle(233, 233, 231, kGrass);
  g->fillRect(0, 300, 466, 166, kGrass2); g->fillCircle(233, 233, 231, kGrass);   // (soft banding, cropped by the round glass)
  mText(g, 233, 20, "SPEED", 3, rgb(255, 255, 255), true);
  timeBar(g, 54, w.timeLeft(now), WhackGame::kDuration, rgb(255, 214, 90), rgb(70, 110, 64));

  for (int h = 0; h < WhackGame::kHoles; h++) {
    int x, y; WhackGame::holePos(h, x, y);
    g->fillCircle(x, y + 8, 44, kRim);
    g->fillCircle(x, y + 8, 40, kDirt);
  }
  for (int k = 0; k < WhackGame::kMaxMoles; k++) {
    const WhackGame::Mole& m = w.mole(k);
    int x, y; WhackGame::holePos(m.hole, x, y);
    if (m.up) {
      uint32_t age = now - m.bornAt, left = m.until - now;
      int rise = age < 90 ? (int)(age * 30 / 90) : 30;          // pops up in 90 ms
      if (left < 120) rise = (int)(left * 30 / 120);            // ducks back at the end
      int cy = y + 22 - rise;
      // a bright disc so the target stands out from the dirt, with a Pokemon from the sprite packs on it
      g->fillCircle(x, cy, 40, rgb(40, 36, 52));
      g->fillCircle(x, cy, 37, rgb(255, 214, 60));
      g->fillCircle(x, cy, 29, rgb(255, 240, 150));
      int dex = 1 + (int)((m.bornAt / 7 + (uint32_t)m.hole * 37u) % 151u);       // Kanto: thumbs are always on the board
      if (!(sprite && sprite(dex, x, cy)))
        px::drawMirrored(g, kMoleHalf, 8, 17, x, cy - 34, 4, [](char c) -> uint16_t {   // fallback: the pixel mole
          switch (c) {
            case 'k': return rgb(40, 28, 24);   case 'b': return rgb(150, 98, 60);   case 't': return rgb(200, 150, 104);
            case 'w': return rgb(255, 255, 255); case 'e': return rgb(30, 24, 20);   case 'n': return rgb(230, 110, 140);
            default: return rgb(255, 0, 255);
          }
        });
      g->fillRoundRect(x - 38, y + 26, 76, 14, 6, kRim);           // the hole's front lip covers the mole's feet
    }
  }
  // the hit flash on the last whacked hole
  if (w.lastHitHole() >= 0 && now - w.lastHitAt() < 260) {
    int x, y; WhackGame::holePos(w.lastHitHole(), x, y);
    int r = 18 + (int)((now - w.lastHitAt()) / 8);
    uint16_t c = rgb(255, 230, 90);
    g->fillRect(x - r, y - 4, 2 * r, 8, c); g->fillRect(x - 4, y - r, 8, 2 * r, c);
    g->fillCircle(x, y, 12, rgb(255, 255, 255));
    mText(g, x, y - 52, w.combo() >= 5 ? "+2" : "+1", 3, rgb(255, 255, 255), true);
  }
  bigNumber(g, 233, 404, w.score(), 4, rgb(255, 255, 255));
  if (w.combo() >= 3) { char b[16]; snprintf(b, sizeof b, "COMBO x%d", w.combo()); mText(g, 233, 378, b, 2, rgb(255, 230, 90), true); }
}

// ------------------------------------------------------------------------------------------ DEFENSE
void drawJuggle(Arduino_GFX* g, const JuggleGame& j, uint32_t now, bool hasImu) {
  g->fillScreen(0);
  for (int y = 0; y < 466; y += 8) {                         // sky bands
    int t = y * 255 / 466;
    g->fillRect(0, y, 466, 8, rgb(110 + t / 5, 170 + t / 8, 235));
  }
  g->fillRect(0, 436, 466, 30, rgb(92, 148, 84));
  g->fillRect(0, 432, 466, 4, rgb(60, 104, 60));
  mText(g, 233, 20, "DEFENSE", 3, rgb(255, 255, 255), true);
  bigNumber(g, 233, 62, j.score(), 5, rgb(255, 255, 255));
  // the ball: bounce squash right after a hit
  int bx = (int)j.ballX(), by = (int)j.ballY();
  g->fillRect(bx - 12, by + JuggleGame::kBallR + 2, 24, 4, rgb(60, 90, 140));         // little shadow
  px::draw(g, kBallMap, 10, 10, bx - 15, by - 15, 3, [](char c) -> uint16_t {
    switch (c) { case 'k': return rgb(40, 36, 52); case 'r': return rgb(235, 60, 60); case 'w': return rgb(250, 250, 250); case 'W': return rgb(200, 204, 220); default: return rgb(255, 0, 255); }
  });
  // the shield
  int px = (int)j.paddleX(), hw = JuggleGame::kPaddleW / 2;
  bool hit = j.lastBounceAt() && now - j.lastBounceAt() < 140;
  g->fillRect(px - hw, JuggleGame::kPaddleY - 8, 2 * hw, 16, rgb(40, 36, 52));
  g->fillRect(px - hw + 4, JuggleGame::kPaddleY - 4, 2 * hw - 8, 12, hit ? rgb(255, 230, 90) : rgb(70, 110, 200));
  g->fillRect(px - hw + 8, JuggleGame::kPaddleY - 4, 2 * hw - 16, 4, rgb(150, 190, 250));
  if (!j.started()) mText(g, 233, 150, "GET READY", 3, rgb(255, 255, 255), true);
  if (!j.started() || j.score() == 0) mText(g, 233, 316, "DRAG to move", 2, rgb(255, 255, 255), true);
}

// ------------------------------------------------------------------------------------------ result
void drawTrainResult(Arduino_GFX* g, const char* title, const char* scoreLine, const char* gainLine, bool newRecord, const char* recordLine) {
  mBackdrop(g);
  mTitle(g, 62, title);
  mText(g, 233, 150, scoreLine, 3, M_INK, true);
  mText(g, 233, 210, gainLine, 3, M_OK, true);
  if (newRecord) mText(g, 233, 266, "NEW RECORD!", 2, M_WARN, true);
  else if (recordLine && recordLine[0]) mText(g, 233, 266, recordLine, 2, M_GREY, true);
  mHint(g, 372, "Tap to continue");
}

}  // namespace mg
