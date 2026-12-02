// profile_ui.h - the PLAYER page of the clock menu (swipe down, then swipe left):
// name (tap to edit), a few lifetime stats and the medals / achievements grid.
// It only draws a ProfileView and reports taps; the glue owns the data.
#pragma once
#include <stdint.h>
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace bt {

struct ProfileView {
  const char* name = "";
  int wins = 0, losses = 0, catches = 0, badges = 0, badgesMax = 40;
  int dexOwned = 0, dexTotal = 649;
  int cycles = 0, goodBye = 0, badBye = 0, bestStreak = 0;
  uint32_t ach = 0;          // achievement mask (see profile.h)
  uint16_t petMedals = 0;    // the pet game's own 8 medals (ever earned)
  const char* petDesc[8] = {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};   // the game's own medal texts (ASCII only), else built-in
  uint64_t fresh = 0;        // bit i = item i earned but not looked at yet (items 30.. = pet medals)
};

class ProfilePage {
 public:
  enum Result : uint8_t { R_NONE, R_EDIT_NAME, R_CLOSE };
  static constexpr int kPetMedals = 8, kItems = 30 + kPetMedals, kPerPage = 21;
  void reset() { medals_ = false; page_ = 0; sel_ = 0; }
  bool inMedals() const { return medals_; }
  uint32_t stateKey() const { return (medals_ ? 1u : 0u) | ((uint32_t)page_ << 1) | ((uint32_t)sel_ << 4); }
  void draw(Arduino_GFX* g, const ProfileView& v);
  Result tap(int x, int y);
  bool swipe();              // true = it only went from MEDALS back to the stats page
  bool looking() const { return medals_; }   // medals page open: the glue clears the "new" marks
 private:
  bool medals_ = false;
  uint8_t page_ = 0, sel_ = 0;
};

}  // namespace bt
