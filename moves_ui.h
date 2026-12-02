// moves_ui.h - the MOVES page of the pet card (swipe up, then swipe right from the profile page).
// Shows the 4 moves the Pokemon will use and lets the player replace any of them with a move it has
// already learned. It only edits an array of move ids (PokeRec::moves); the glue saves them.
#pragma once
#include "battle_data.h"
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace bt {

class MovesPage {
 public:
  enum Result : uint8_t { R_NONE, R_CHANGED, R_CLOSE };
  void reset() { picking_ = false; slot_ = 0; page_ = 0; }
  bool picking() const { return picking_; }
  uint32_t stateKey() const { return (picking_ ? 1u : 0u) | ((uint32_t)slot_ << 1) | ((uint32_t)page_ << 4); }

  void draw(Arduino_GFX* g, const Species& s, uint8_t level, const char* name, const uint16_t picks[4]);
  // picks[] is edited in place; R_CHANGED means "save it".
  Result tap(int x, int y, const Species& s, uint8_t level, uint16_t picks[4]);
  // swipe inside the picker goes back to the 4 slots instead of leaving the page; true = handled
  bool swipe();

 private:
  bool picking_ = false;
  uint8_t slot_ = 0, page_ = 0;
  static constexpr int kRows = 4;
  int listMoves(const Species& s, uint8_t level, const Move* out[kMaxLearn]) const;   // newest first
};

}  // namespace bt
