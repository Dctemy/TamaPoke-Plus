// ui_common.h - drawing helpers shared by the party screens (header only).
// Plain Arduino_GFX calls, like the rest of the firmware.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include "battle_core.h"
#include "menu_look.h"
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace uic {
using namespace ml;   // the menu look (menu_look.h) is part of this header's vocabulary (rgb, M_*, mText...)

constexpr uint16_t C_SKY = rgb(112, 164, 226), C_HORIZON = rgb(150, 196, 240), C_G1 = rgb(112, 168, 96),
                   C_G2 = rgb(92, 148, 84), C_G3 = rgb(72, 124, 70), C_PANEL = rgb(22, 26, 40),
                   C_EDGE = rgb(226, 228, 240), C_WHITE = 0xFFFF, C_DIM = rgb(170, 176, 196), C_BLACK = 0,
                   C_GOLD = rgb(255, 214, 90);
static const uint16_t kTypeCol[bt::T_COUNT] = {
  rgb(168,168,120), rgb(240,128,48), rgb(104,144,240), rgb(248,208,48), rgb(120,200,80),
  rgb(152,216,216), rgb(192,48,40), rgb(160,64,160), rgb(224,192,104), rgb(168,144,240),
  rgb(248,88,136), rgb(168,184,32), rgb(184,160,56), rgb(112,88,152), rgb(112,56,248),
  rgb(184,184,208), rgb(112,88,72)};
static const char* const kTypeName[bt::T_COUNT] = {"NORMAL", "FIRE", "WATER", "ELECTRIC", "GRASS", "ICE", "FIGHT",
  "POISON", "GROUND", "FLYING", "PSYCHIC", "BUG", "ROCK", "GHOST", "DRAGON", "STEEL", "DARK"};

struct R { int x, y, w, h; };
// hit test with a 10 px margin around the drawn rectangle: fingers are bigger than the 30 px pills
constexpr int kHitSlop = 10;
inline bool inR(const R& r, int x, int y) { return x >= r.x - kHitSlop && x < r.x + r.w + kHitSlop && y >= r.y - kHitSlop && y < r.y + r.h + kHitSlop; }
// index of the rectangle nearest to the point (0 if inside), or -1 if none is within the margin: for buttons that sit close together
inline int nearestR(const R* rs, int n, int x, int y, int slop = 14) {
  int best = -1; long bd = (long)slop * slop * 2 + 1;
  for (int i = 0; i < n; i++) {
    int dx = x < rs[i].x ? rs[i].x - x : (x >= rs[i].x + rs[i].w ? x - (rs[i].x + rs[i].w - 1) : 0);
    int dy = y < rs[i].y ? rs[i].y - y : (y >= rs[i].y + rs[i].h ? y - (rs[i].y + rs[i].h - 1) : 0);
    long d = (long)dx * dx + (long)dy * dy;
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

inline void backdrop(Arduino_GFX* g) {
  g->fillRect(0, 0, 466, 120, C_SKY);  g->fillRect(0, 120, 466, 40, C_HORIZON);
  g->fillRect(0, 160, 466, 60, C_G1);  g->fillRect(0, 220, 466, 70, C_G2);
  g->fillRect(0, 290, 466, 176, C_G3);
}

inline void text(Arduino_GFX* g, int x, int y, const char* s, uint8_t size, uint16_t col, bool center, bool shadow = true) {
  int w = 6 * size * (int)strlen(s);
  if (center) x -= w / 2;
  g->setTextSize(size);
  if (shadow) { g->setTextColor(C_BLACK); g->setCursor(x + size, y + size); g->print(s); }
  g->setTextColor(col); g->setCursor(x, y); g->print(s);
}

inline void pill(Arduino_GFX* g, const R& r, const char* label, uint16_t col, bool enabled = true) {
  g->fillRoundRect(r.x, r.y, r.w, r.h, r.h / 2, enabled ? col : rgb(70, 74, 90));
  g->drawRoundRect(r.x, r.y, r.w, r.h, r.h / 2, C_EDGE);
  uint8_t sz = (12 * (int)strlen(label) <= r.w - 8) ? 2 : 1;
  text(g, r.x + r.w / 2, r.y + r.h / 2 - 4 * sz, label, sz, C_WHITE, true);
}

inline void typeChip(Arduino_GFX* g, int x, int y, bt::Type t) {
  g->fillRoundRect(x, y, 6 * (int)strlen(kTypeName[t]) + 10, 13, 6, kTypeCol[t]);
  text(g, x + 5, y + 3, kTypeName[t], 1, C_WHITE, false);
}
inline int chipW(bt::Type t) { return 6 * (int)strlen(kTypeName[t]) + 10; }
inline void typeChips(Arduino_GFX* g, int x, int y, const bt::Type t[2], bool center) {
  int n = t[0] == t[1] ? 1 : 2, w = chipW(t[0]) + (n == 2 ? 4 + chipW(t[1]) : 0);
  if (center) x -= w / 2;
  typeChip(g, x, y, t[0]);
  if (n == 2) typeChip(g, x + chipW(t[0]) + 4, y, t[1]);
}

// two-line word wrap (maxc chars per line)
inline int wrap2(const char* s, char out[2][40], int maxc) {
  out[0][0] = out[1][0] = 0;
  int len = (int)strlen(s);
  if (len <= maxc) { strncpy(out[0], s, 39); out[0][39] = 0; return 1; }
  int cut = maxc; while (cut > 0 && s[cut] != ' ') cut--;
  if (cut == 0) cut = maxc;
  strncpy(out[0], s, cut); out[0][cut] = 0;
  strncpy(out[1], s + cut + (s[cut] == ' '), 39); out[1][39] = 0;
  return 2;
}


}  // namespace uic
