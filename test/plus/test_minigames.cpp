// g++ -std=c++17 -O1 test/plus/test_minigames.cpp minigames.cpp -o t && ./t
#include "../../minigames.h"
#include <math.h>
#include <stdio.h>
#include <algorithm>
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)
using namespace mg;

// ---- whack: a bot that reacts after `react` ms and aims perfectly
static int whackBot(uint32_t seed, int react, int missEvery, int *missesOut = nullptr) {
  WhackGame g; uint32_t t0 = 5000; g.begin(t0, seed);
  uint32_t seen[WhackGame::kMaxMoles]; for (auto &s : seen) s = 0;
  int n = 0;
  for (uint32_t now = t0; now < t0 + 16000 && !g.over(); now += 10) {
    g.update(now);
    for (int k = 0; k < WhackGame::kMaxMoles; k++) {
      const auto &m = g.mole(k);
      if (m.up && now - m.bornAt >= (uint32_t)react) {
        n++;
        if (missEvery && n % missEvery == 0) { g.tap(now, 20, 20); continue; }   // a stray tap
        int x, y; WhackGame::holePos(m.hole, x, y); g.tap(now, x, y);
      }
    }
  }
  if (missesOut) *missesOut = g.misses();
  return g.score();
}
int main() {
  // ---- hole layout fits the round screen
  for (int i = 0; i < WhackGame::kHoles; i++) { int x, y; WhackGame::holePos(i, x, y);
    float dx = x - 233, dy = y - 233; CHECK(sqrtf(dx * dx + dy * dy) + WhackGame::kRadius < 233 - 20, "hole + radius inside the circle"); }
  { int fast = 0, slow = 0, vslow = 0; for (uint32_t s = 1; s <= 10; s++) { fast += whackBot(s, 250, 0); slow += whackBot(s, 520, 0); vslow += whackBot(s, 900, 0); }
    printf("whack bot score: 250ms=%d 520ms=%d 900ms=%d (avg of 10)\n", fast / 10, slow / 10, vslow / 10);
    CHECK(fast / 10 >= 22 && fast / 10 <= 60, "a quick player scores ~25-45");
    CHECK(slow / 10 < fast / 10 && slow / 10 >= 5, "a slower player scores less");
    CHECK(vslow / 10 <= 4, "a too slow player (900 ms) mostly misses: moles are gone by then"); }
  { WhackGame g; g.begin(0, 3); for (uint32_t t = 0; t < 20000; t += 10) g.update(t);
    CHECK(g.over() && g.score() == 0, "doing nothing scores 0 and the round ends after 15 s");
    CHECK(g.timeLeft(20000) == 0, "time left is 0 at the end"); }
  { WhackGame g; g.begin(0, 4); int m = 0; for (uint32_t t = 0; t < 9000; t += 10) { g.update(t); if (t % 130 == 0) { g.tap(t, 233, 233); m++; } }
    CHECK(g.score() < 12, "mashing the middle hole does not win"); }
  { WhackGame g; g.begin(0, 5); g.update(600); int ups = 0; for (int k = 0; k < 3; k++) ups += g.mole(k).up;
    CHECK(ups == 1, "one mole at the start"); }
  { int mi = 0; int s = whackBot(11, 300, 3, &mi); CHECK(mi > 3 && s > 5, "stray taps are counted as misses"); }
  { WhackGame g; g.begin(0, 6); uint32_t t = 0; while (!g.mole(0).up && t < 3000) g.update(t += 10);
    int x, y; WhackGame::holePos(g.mole(0).hole, x, y);
    CHECK(g.tap(t, x, y) && g.hits() == 1, "hitting a mole counts");
    CHECK(!g.tap(t, x, y) && g.misses() == 1, "the same spot a moment later is a miss (the mole is down)"); }

  // ---- juggle: the bot tracks the ball's x (perfect), with lag, or does nothing
  auto juggle = [](uint32_t seed, float lagMs, bool still) {
    JuggleGame g; uint32_t t0 = 1000; g.begin(t0, seed);
    float tx = 233; float prevBx[600]; int hist = (int)(lagMs / 8); int h = 0;
    for (int i = 0; i < 600; i++) prevBx[i] = 233;
    for (uint32_t now = t0; now < t0 + 50000 && !g.over(); now += 8) {
      g.update(now, still ? 233 : tx);
      prevBx[h % 600] = g.ballX(); h++;
      tx = prevBx[(h - 1 - hist + 6000) % 600];   // the bot sees the ball `lag` late
      // aim a little ahead of the ball: when it is falling it lands at ~ bx + vx * t; keep it simple: follow x
    }
    return g.score();
  };
  { int perfect = 0, laggy = 0, still = 0; for (uint32_t s = 1; s <= 8; s++) { perfect += juggle(s, 0, false); laggy += juggle(s, 180, false); still += juggle(s, 0, true); }
    printf("juggle bot: instant=%d lag180ms=%d no-input=%d (avg of 8)\n", perfect / 8, laggy / 8, still / 8);
    CHECK(perfect / 8 >= 25, "a player who follows the ball keeps it up for a long time");
    CHECK(still / 8 <= 4, "doing nothing drops the ball soon");
    CHECK(laggy / 8 >= 8 && laggy / 8 <= perfect / 8, "a laggy player gets a few bounces but less"); }
  { JuggleGame g; g.begin(0, 2); for (uint32_t t = 0; t < 400; t += 8) g.update(t, 233); CHECK(!g.started() && g.ballY() == 120.f, "the ball waits a moment before dropping"); }
  { JuggleGame g; g.begin(0, 2); for (uint32_t t = 0; t < 60000 && !g.over(); t += 8) g.update(t, 233 + 90 * sinf(t * 0.004f));
    CHECK(g.over() && g.timeLeft(60000) == 0, "it always ends (ground or 45 s limit)"); }

  // ---- menu
  { for (int i = 0; i < 3; i++) { Rect r = trainTile(i); CHECK(trainMenuTap(r.x + r.w / 2, r.y + r.h / 2) == i, "tile centre picks that tile");
      float cx = r.x + r.w / 2 - 233, cy = r.y + r.h / 2 - 233; CHECK(sqrtf(cx * cx + cy * cy) < 190, "tile inside the round screen");
      for (int c = 0; c < 4; c++) { float dx = r.x + (c & 1) * r.w - 233, dy = r.y + (c >> 1) * r.h - 233; CHECK(sqrtf(dx * dx + dy * dy) < 233 - 8, "tile corners inside the circle"); } }
    Rect b = trainBack(); CHECK(trainMenuTap(b.x + 5, b.y + 5) == PICK_BACK, "back area"); CHECK(trainMenuTap(5, 5) == PICK_NONE, "nothing in the corner"); }
  printf(fails ? "minigames: %d FAILED\n" : "minigames tests passed\n", fails);
  return fails ? 1 : 0;
}
