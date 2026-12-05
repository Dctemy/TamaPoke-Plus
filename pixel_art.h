// pixel_art.h - tiny helpers to draw sprites written as character maps (like species.h), scaled up with fillRect.
// '.' is transparent; any other character is looked up by the palette callable (char -> RGB565).
// Used by the intro (professor, eggs) and the training minigames (mole, ball).
#pragma once
#include <stdint.h>
#include <string.h>
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace px {

// Draws a w x h map with its top-left corner at (x, y); every map pixel becomes an s x s square.
template <typename Pal>
void draw(Arduino_GFX* g, const char* const* rows, int w, int h, int x, int y, int s, Pal pal) {
  for (int r = 0; r < h; r++) {
    const char* row = rows[r];
    for (int c = 0; c < w;) {
      char ch = row[c];
      if (ch == '.') { c++; continue; }
      int e = c + 1;
      while (e < w && row[e] == ch) e++;
      g->fillRect(x + c * s, y + r * s, (e - c) * s, s, pal(ch));
      c = e;
    }
  }
}

// Same for a symmetric sprite stored as its LEFT half only (hw columns): the right half is the mirror image.
// The full sprite is 2*hw wide and centred on cx.
template <typename Pal>
void drawMirrored(Arduino_GFX* g, const char* const* half, int hw, int h, int cx, int y, int s, Pal pal) {
  char full[64];
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < hw; c++) { full[c] = half[r][c]; full[2 * hw - 1 - c] = half[r][c]; }
    full[2 * hw] = 0;
    const char* one = full;
    draw(g, &one, 2 * hw, 1, cx - hw * s, y + r * s, s, pal);
  }
}

}  // namespace px
