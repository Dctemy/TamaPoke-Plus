// Renders the intro. PC only (build like preview_walk.cpp with intro.cpp)
#include "mock_gfx.h"
#include "../../intro.h"
#include <stdio.h>
using namespace intro;
static void thumb(int dex, int cx, int cy) { (void)dex; Arduino_GFX* g = nullptr; (void)g; (void)cx; (void)cy; }
static Arduino_GFX* G;
static void thumbDraw(int, int cx, int cy) { G->fillCircle(cx, cy, 36, 0x5DCD); G->fillCircle(cx - 12, cy - 8, 6, 0); G->fillCircle(cx + 12, cy - 8, 6, 0); }
int main() {
  (void)thumb;
  Arduino_GFX g(466, 466); G = &g;
  const int16_t dex[3] = {1, 4, 7}; const char* names[3] = {"Bulbasaur", "Charmander", "Squirtle"};
  Intro in; uint32_t t = 1000; in.begin(t, dex, names);
  in.draw(&g, t + 3000, thumbDraw); g.saveBmp("out/intro_1.bmp");
  for (int i = 0; i < 40 && in.step() == Step::ST_TALK; i++) { t += 3000; in.tap(t, 233, 350); }
  in.nameAsked(); in.nameDone(t, "Ash");
  in.draw(&g, t + 3000, thumbDraw); g.saveBmp("out/intro_2.bmp");
  for (int i = 0; i < 20 && in.step() == Step::ST_NAMED; i++) { t += 3000; in.tap(t, 233, 350); }
  in.draw(&g, t + 3000, thumbDraw); g.saveBmp("out/intro_3.bmp");
  in.tap(t, 233, 238);
  in.draw(&g, t + 3000, thumbDraw); g.saveBmp("out/intro_4.bmp");
}
