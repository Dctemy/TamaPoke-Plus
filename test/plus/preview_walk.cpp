// Renders the WALK page. PC only:  g++ -std=c++17 -DBATTLE_PREVIEW -Itest/plus/preview -Itest/plus/preview/stubs -I. test/plus/preview_walk.cpp walk_ui.cpp battle_core.cpp -o /tmp/pw && (cd out && /tmp/pw)
#include "mock_gfx.h"
#include "../../walk_ui.h"
#include <stdio.h>
#include <string.h>
using namespace bt;
int main() {
  Arduino_GFX g(466, 466); WalkPage p; WalkView v;
  v.today = 4321; v.best = 9876; v.total = 123456; v.petSteps = 12345; v.bond = 41; v.careBond = 31; v.goalBond = 10; v.weekSteps = 6240; v.finds = 17; v.walking = true; v.liveG = 0.14f; v.bumps = 212;
  strcpy(v.lastFind, "Great Ball x1");
  p.draw(&g, v); g.saveBmp("out/walk_1.bmp");
  v = WalkView(); v.enabled = false; p.draw(&g, v); g.saveBmp("out/walk_2.bmp");
  printf("tap toggle=%d close=%d none=%d\n", p.tap(233, 346), p.tap(233, 400), p.tap(233, 120));
}
