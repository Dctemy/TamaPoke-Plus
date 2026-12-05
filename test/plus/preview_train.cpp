// Renders the TRAIN screens. PC only (see preview_walk.cpp for the build line, add minigames.cpp train_ui.cpp)
#include "mock_gfx.h"
#include "../../train_ui.h"
#include <stdio.h>
using namespace mg;
int main() {
  Arduino_GFX g(466, 466);
  TrainView tv; tv.spe = 34; tv.def = 12; tv.atk = 56;
  drawTrainMenu(&g, tv); g.saveBmp("out/train_menu.bmp");
  WhackGame w; w.begin(1000, 5); uint32_t t = 1000;
  for (; t < 7000; t += 10) { w.update(t); for (int k = 0; k < 3; k++) if (w.mole(k).up && t - w.mole(k).bornAt > 280) { int x, y; WhackGame::holePos(w.mole(k).hole, x, y); w.tap(t, x, y); } }
  // advance to a moment with a mole up and a fresh hit
  for (int i = 0; i < 400; i++) { t += 10; w.update(t); bool up = false; for (int k = 0; k < 3; k++) up |= w.mole(k).up; if (up && w.lastHitAt() + 120 > t) break; }
  drawWhack(&g, w, t); g.saveBmp("out/train_whack.bmp");
  JuggleGame j; j.begin(0, 3); uint32_t jt = 0; for (; jt < 9000 && !j.over(); jt += 8) j.update(jt, j.ballX());
  drawJuggle(&g, j, jt, true); g.saveBmp("out/train_juggle.bmp");
  drawTrainResult(&g, "SPEED", "SCORE 24", "+12 SPD", true, ""); g.saveBmp("out/train_result.bmp");
  printf("whack=%d juggle=%d\n", w.score(), j.score());
}
