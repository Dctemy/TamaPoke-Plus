// intro.h - the first-start cutscene: Professor Tamapoke welcomes the player, asks for a name and lets them pick a
// starter from three Poke Balls (Gen 1: Bulbasaur, Charmander, Squirtle). Replaces the plain starter list.
// Pure state machine + drawing with the shared menu primitives, so the host can render and test it.
// The firmware owns the keyboard (name) and the thumbnails (sprites): see the hooks in TamaPoke.ino.
#pragma once
#include <stdint.h>
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace intro {

enum Step : uint8_t { ST_TALK, ST_NAME, ST_NAMED, ST_CHOOSE, ST_CONFIRM, ST_FAREWELL, ST_DONE };
typedef void (*ThumbFn)(int dex, int cx, int cy);     // draws the sprite of a species centred on (cx, cy)

class Intro {
 public:
  static constexpr int kStarters = 3;
  // dex numbers and display names of the three starters (the firmware's STARTER_DEX / dexName)
  void begin(uint32_t now, const int16_t dex[kStarters], const char* const names[kStarters]);
  void update(uint32_t now);
  void tap(uint32_t now, int x, int y);
  void draw(Arduino_GFX* g, uint32_t now, ThumbFn thumb) const;

  Step step() const { return step_; }
  bool done() const { return step_ == ST_DONE; }
  int chosenDex() const { return choice_ >= 0 ? dex_[choice_] : -1; }
  // name handshake with the keyboard
  bool wantsName() const { return step_ == ST_NAME && !asked_; }
  void nameAsked() { asked_ = true; }
  bool waitingName() const { return step_ == ST_NAME && asked_; }
  void nameDone(uint32_t now, const char* name);
  // sound cues the firmware should play (read once)
  enum Cue : uint8_t { CUE_NONE, CUE_TAP, CUE_PICK, CUE_CONFIRM };
  Cue takeCue() { Cue c = cue_; cue_ = CUE_NONE; return c; }

  // text of the current dialogue line (with {NAME} / {MON} filled in) and how much of it is revealed
  const char* line() const { return text_; }
  int revealed(uint32_t now) const;

  static int lineCount(Step s);
  static const char* lineText(Step s, int i);

 private:
  Step step_ = ST_DONE;
  int idx_ = 0;                  // line within the step
  int choice_ = -1;              // picked ball (while confirming, and at the end)
  int16_t dex_[kStarters] = {1, 4, 7};
  char mon_[kStarters][16] = {"", "", ""};
  char name_[14] = "TRAINER";
  char text_[96] = "";
  uint32_t lineAt_ = 0, stepAt_ = 0, startedAt_ = 0;
  bool asked_ = false;
  Cue cue_ = CUE_NONE;
  void setLine(uint32_t now);
  void enter(uint32_t now, Step s);
  void advance(uint32_t now);
};

}  // namespace intro
