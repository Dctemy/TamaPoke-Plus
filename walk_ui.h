// walk_ui.h - the WALK page of the pet card: today's steps, the bond meter and what walking has turned up.
// Page order of the card (swipe left/right): WALK  MOVES  PROFILE  STATS  PROGRESS.
#pragma once
#include <stdint.h>
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace bt {

struct WalkView {
  uint16_t today = 0, best = 0, finds = 0;
  uint32_t total = 0, petSteps = 0;
  uint8_t bond = 0;            // 0..100 (care part + goal part)
  uint8_t careBond = 0, goalBond = 0;
  uint32_t weekSteps = 0, weekGoal = 15000; bool weekDone = false;
  bool enabled = true;         // step counter on
  bool hasImu = true;          // the board has a motion sensor
  bool walking = false;        // steps are being counted right now
  float liveG = 0; uint16_t bumps = 0; bool still = false;   // sensor readout
  char lastFind[24] = "";      // "Potion x2" etc, empty = none yet
};

class WalkPage {
 public:
  enum Result : uint8_t { R_NONE, R_TOGGLE, R_CLOSE };
  void draw(Arduino_GFX* g, const WalkView& v) const;
  Result tap(int x, int y) const;
};

}  // namespace bt
