// train_ui.h - drawing for the TRAIN menu and the training minigames (logic is in minigames.h).
#pragma once
#include "minigames.h"
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace mg {

struct TrainView {            // what the menu shows
  uint8_t spe = 0, def = 0, atk = 0;   // trained values 0..100
  bool hasImu = true;
};

void drawTrainMenu(Arduino_GFX* g, const TrainView& v);
// draws species `dex` centred on (cx, cy) from the sprite packs; false when that sprite is not available
typedef bool (*SpriteFn)(int dex, int cx, int cy);
void drawWhack(Arduino_GFX* g, const WhackGame& w, uint32_t now, SpriteFn sprite = nullptr);
void drawJuggle(Arduino_GFX* g, const JuggleGame& j, uint32_t now, bool hasImu);
// result card shared by the three games: title ("SPEED"), the score line ("SCORE 24"), the gain line ("+9 SPD"),
// an optional record line
void drawTrainResult(Arduino_GFX* g, const char* title, const char* scoreLine, const char* gainLine, bool newRecord, const char* recordLine);

}  // namespace mg
