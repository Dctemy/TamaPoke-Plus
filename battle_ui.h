// battle_ui.h - round-display battle screen for TamaPoke (466x466).
// Draws with plain Arduino_GFX calls (fillRect/fillCircle/fillRoundRect/print),
// full redraw every frame, exactly like the rest of the firmware.
// It plays back the EventLog from bt::Battle; it never decides game rules.
#pragma once
#include "battle_core.h"
#include "sdmon.h"        // PmdMon (PMD sprite sets loaded from SD)
#include "battle_sfx.h"    // crash-proof sound requests
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"     // PC preview: same API subset, renders to a BMP
#else
#include <Arduino_GFX_Library.h>
#endif

namespace bt {

// For trainer battles (gyms): supplies the next Pokemon on either side.
class TeamProvider {
 public:
  virtual ~TeamProvider() {}
  // The trainer's next Pokemon. false = they have none left (you win).
  virtual bool nextFoe(Mon& out, const PmdMon*& sprite) = 0;
  // Your next Pokemon after one faints (with its remaining HP). false = your whole party fainted.
  virtual bool nextPlayer(Mon& out, const PmdMon*& sprite) = 0;
};

class BattleScreen {
 public:
  // Trainer battle: call BEFORE begin() with wild = false. Pass (nullptr, nullptr) for wild battles.
  void setTrainer(const char* name, TeamProvider* tp);
  // playerSprite/foeSprite may be null or not loaded: a placeholder is drawn.
  // items: caller-owned bag (bt::IT_COUNT counts); the screen decrements what the player uses.
  void begin(const Mon& player, const Mon& foe, bool wild, uint32_t seed,
             const PmdMon* playerSprite, const PmdMon* foeSprite,
             uint8_t* items, uint32_t nowMs);

  void setFoeSkill(uint8_t pct) { battle_.aiSkill = pct; }   // how often the foe picks its best move
  void onTap(int x, int y);                     // call from the touch handler
  void draw(Arduino_GFX* g, uint32_t nowMs);    // advances + renders one frame

  bool    finished() const { return phase_ == P_DONE; }
  Outcome result() const { return battle_.outcome; }
  const Mon& foe() const { return battle_.mon[1]; }     // the caught mon, on O_CAUGHT
  const Mon& player() const { return battle_.mon[0]; }

 private:
  enum Phase : uint8_t { P_INTRO, P_MENU, P_MOVES, P_BALLS, P_ITEMS, P_SENDOUT, P_PLAY, P_END, P_DONE };
  enum Anim : uint8_t { AN_NONE, AN_ATTACK, AN_HURT, AN_FAINT };
  struct SideVis {
    Anim anim = AN_NONE; uint32_t animT0 = 0;
    uint16_t hpFrom = 0, hpTo = 0; uint32_t hpT0 = 0;
  };

  Battle battle_{Mon{}, Mon{}, false, 1};
  EventLog log_;
  const PmdMon* spr_[2] = {nullptr, nullptr};
  uint8_t* items_ = nullptr;       // caller-owned bag, bt::IT_COUNT entries (balls are 0..2)
  SideVis vis_[2];
  Phase phase_ = P_DONE;
  uint8_t evIdx_ = 0;
  uint32_t now_ = 0, phaseT0_ = 0, evT0_ = 0;
  uint8_t ballKind_ = 0;
  uint8_t ballState_ = 0;          // 0 none, 1 flying, 2 closed on ground
  uint32_t ballT0_ = 0, shakeT0_ = 0, caughtT0_ = 0;
  bool caught_ = false;
  char text_[64] = "";
  TeamProvider* team_ = nullptr;
  char trainer_[24] = "";
  uint32_t sendT0_ = 0;
  int8_t sendSide_ = -1;
  uint8_t lastEff_ = 0;            // effectiveness of the move being played: 0 normal, 1 weak, 2 super, 3 none
  void sfx(Sfx id) { sfxQueue(id, now_); }
  void replaceSide(int side, const Mon& m, const PmdMon* sp);

  void toMenu();
  void submit(Action a);
  void startEvent();
  void finishPlay();
  uint16_t dispHp(int side) const;

  void drawScene(Arduino_GFX* g);
  void drawSprite(Arduino_GFX* g, int side, int cx, int feetY, int targetH, int dx);
  void drawBall(Arduino_GFX* g);
  void drawHud(Arduino_GFX* g);
  void drawMessage(Arduino_GFX* g);
  void drawMenu(Arduino_GFX* g);
  void drawMoves(Arduino_GFX* g);
  void drawBalls(Arduino_GFX* g);
  void drawItems(Arduino_GFX* g);
};

// The screen you reach by swiping right on the main screen.
class BattleHub {
 public:
  enum Choice : uint8_t { H_NONE, H_WILD, H_GYM, H_PARTY, H_BACK };
  void open(const char* petName, int level, uint32_t nowMs);
  void setGymEnabled(bool on) { gymEnabled_ = on; }
  void setMessage(const char* msg, uint32_t nowMs);   // short toast under the buttons
  // Result panel (title + up to 7 lines) shown over the hub until tapped.
  void setPanel(const char* title, const char lines[][40], int n);
  bool panelOpen() const { return panelN_ >= 0; }
  Choice onTap(int x, int y);
  void draw(Arduino_GFX* g, uint32_t nowMs);
 private:
  char name_[24] = "";
  int level_ = 1;
  bool gymEnabled_ = false;
  char msg_[48] = "";
  uint32_t msgT0_ = 0;
  char panelTitle_[32] = "";
  char panel_[7][40];
  int  panelN_ = -1;            // -1 = no panel
};

// "Which regions do wild Pokemon come from?" (multi-select, Gen 1..5)
class PoolPicker {
 public:
  enum Result : uint8_t { PP_NONE, PP_START, PP_BACK };
  void open(uint8_t mask, int availableGens, uint32_t nowMs);   // availableGens: 1 without bdex.h, 5 with it
  Result onTap(int x, int y);
  uint8_t mask() const { return mask_; }
  void draw(Arduino_GFX* g, uint32_t nowMs);
 private:
  uint8_t mask_ = 1;
  int avail_ = 1;
};

// The 8 gyms of one region; tab between regions.
class GymScreen {
 public:
  enum Result : uint8_t { GS_NONE, GS_START, GS_BACK };
  // availableDex: highest species number the build supports (151, or 649 with bdex.h)
  void open(int region, const uint8_t badges[5], int availableDex, uint32_t nowMs);
  Result onTap(int x, int y);
  int  region() const { return region_; }
  int  gymIndex() const { return pick_; }         // valid after GS_START
  void setMessage(const char* msg, uint32_t nowMs);
  void draw(Arduino_GFX* g, uint32_t nowMs);
 private:
  int region_ = 0, pick_ = 0, availDex_ = 151;
  uint8_t badges_[5] = {0, 0, 0, 0, 0};
  char msg_[56] = "";
  uint32_t msgT0_ = 0;
};

}  // namespace bt
