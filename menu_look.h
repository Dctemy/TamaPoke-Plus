// menu_look.h - the one look shared by every menu screen: the cream card, ink text, two text sizes
// (3 = title, 2 = everything else) and pill buttons of the pet card / clock / Pokedex. Self-contained
// so both the battle screens and the party screens use the same code.
#pragma once
#include <stdint.h>
#include <string.h>
#include "battle_core.h"
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace ml {
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
static const uint16_t kTypeColor[bt::T_COUNT] = {
  rgb(168,168,120), rgb(240,128,48), rgb(104,144,240), rgb(248,208,48), rgb(120,200,80),
  rgb(152,216,216), rgb(192,48,40), rgb(160,64,160), rgb(224,192,104), rgb(168,144,240),
  rgb(248,88,136), rgb(168,184,32), rgb(184,160,56), rgb(112,88,152), rgb(112,56,248),
  rgb(184,184,208), rgb(112,88,72)};

// ---------------------------------------------------------------------------------------------
// MENU LOOK: the same cream card, ink text, two text sizes (3 = title, 2 = everything else) and
// pill buttons as the pet card, clock and Pokedex screens. Every menu screen (battle hub, pools,
// gyms, party, box, bag, moves) draws with these; only the fight screen keeps its battlefield.
// ---------------------------------------------------------------------------------------------
constexpr uint16_t M_BG = 0xF77C, M_INK = 0x2946, M_TRACK = 0xDE97, M_OK = 0x5DCD, M_WARN = 0xED07,
                   M_BAD = 0xEA87, M_BLUE = 0x4C98, M_PURPLE = rgb(120, 90, 190), M_GREY = rgb(150, 144, 128),
                   M_DARK = rgb(88, 84, 96);

inline void mBackdrop(Arduino_GFX* g) { g->fillScreen(0); g->fillCircle(233, 233, 231, M_BG); }

// text: only sizes 2 and 3 exist in the menus; no shadow
inline void mText(Arduino_GFX* g, int x, int y, const char* s, uint8_t size, uint16_t col, bool center) {
  if (size < 2) size = 2;
  if (size > 3) size = 3;
  int w = 6 * size * (int)strlen(s);
  if (center) x -= w / 2;
  g->setTextSize(size); g->setTextColor(col); g->setCursor(x, y); g->print(s);
}
inline void mTitle(Arduino_GFX* g, int y, const char* s) { mText(g, 233, y, s, 3, M_INK, true); }

template <class RT> inline void mButton(Arduino_GFX* g, const RT& r, const char* label, uint16_t col, bool enabled = true) {
  g->fillRoundRect(r.x, r.y, r.w, r.h, 12, enabled ? col : M_TRACK);
  mText(g, r.x + r.w / 2, r.y + r.h / 2 - 7, label, 2, enabled ? M_BG : M_GREY, true);
}
// a row / card: beige, a coloured strip on the left, ink outline when selected
template <class RT> inline void mCard(Arduino_GFX* g, const RT& r, uint16_t accent, bool on, bool enabled = true) {
  g->fillRoundRect(r.x, r.y, r.w, r.h, 10, enabled ? M_TRACK : rgb(232, 228, 214));
  if (accent) g->fillRoundRect(r.x, r.y + 5, 6, r.h - 10, 3, enabled ? accent : M_GREY);
  if (on) { g->drawRoundRect(r.x, r.y, r.w, r.h, 10, M_INK); g->drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 9, M_INK); }
}
// page dots like the pet card: 26 px apart, centred on the screen
inline void mDots(Arduino_GFX* g, int n, int cur, int y, int step = 26) {
  int x0 = g->width() / 2 - (n - 1) * step / 2;
  for (int i = 0; i < n; i++) {
    if (i == cur) g->fillCircle(x0 + i * step, y, 5, M_INK); else { g->fillCircle(x0 + i * step, y, 4, M_INK); g->fillCircle(x0 + i * step, y, 3, M_BG); };
  }
}
inline void mHint(Arduino_GFX* g, int y, const char* s) { mText(g, 233, y, s, 2, M_GREY, true); }
inline void mToast(Arduino_GFX* g, int y, const char* msg) {
  int w = 12 * (int)strlen(msg) + 28;
  if (w > 340) w = 340;
  g->fillRoundRect(233 - w / 2, y, w, 40, 12, M_INK);
  mText(g, 233, y + 13, msg, 2, M_BG, true);
}
// 3-letter type tag, size-2 text
static const char* const kTypeAbbr[bt::T_COUNT] = {"NOR", "FIR", "WAT", "ELE", "GRA", "ICE", "FIG", "POI", "GRO", "FLY", "PSY", "BUG", "ROC", "GHO", "DRA", "STE", "DAR"};
inline int typeTagW() { return 44; }
inline void typeTag(Arduino_GFX* g, int x, int y, bt::Type t) {
  g->fillRoundRect(x, y, 44, 18, 8, kTypeColor[t]);
  mText(g, x + 22, y + 2, kTypeAbbr[t], 2, (uint16_t)0xFFFF, true);
}
inline void typeTags(Arduino_GFX* g, int cx, int y, const bt::Type t[2]) {
  if (t[0] == t[1]) typeTag(g, cx - 22, y, t[0]);
  else { typeTag(g, cx - 48, y, t[0]); typeTag(g, cx + 4, y, t[1]); }
}


}  // namespace ml
