// scenes.h - pixel-art main-screen backgrounds, one per Pokemon type (12 scenes), with small
// slow animations. Everything is snapped to a 5 px grid, like the 5x pet sprite.
#pragma once
#include <stdint.h>

class Arduino_GFX;

namespace scn {

// scene index (0..11) for a bt::Type value (0 normal .. 16 dark)
uint8_t forType(uint8_t type);

// paints the whole 466x466 background (sky, scenery, ground, animation).
// type = bt::Type of the pet (0 for eggs), night = darken, now = millis()
void draw(Arduino_GFX* g, uint8_t type, uint32_t now, bool night);

// same, but with an explicit scene index (0..11), for the player's own choice
void drawScene(Arduino_GFX* g, uint8_t scene, uint32_t now, bool night);

constexpr uint8_t COUNT = 12;
const char* name(uint8_t scene);   // short name, e.g. "FOREST"

}  // namespace scn
