// party_ui.h - Party / Box / Bag pages (the screen to the left of the battle hub).
// It edits a pk::Collection and asks the host for names, levels and moves, so it
// has no dependency on Pet or the Pokedex tables.
#pragma once
#include "party_store.h"
#include "battle_core.h"
#ifdef BATTLE_PREVIEW
#include "mock_gfx.h"
#else
#include <Arduino_GFX_Library.h>
#endif

namespace pk {

struct SlotView {                    // everything the screen needs to draw one Pokemon
  uint16_t dex = 0;
  uint8_t level = 1;
  const char* name = "";
  const bt::Species* species = nullptr;
  bool shiny = false;
  const bt::Move* moves[4] = {nullptr, nullptr, nullptr, nullptr};
};

class PartyHost {
 public:
  virtual ~PartyHost() {}
  virtual void view(const PokeRec& r, SlotView& out) = 0;
  // Called after every change. Persist the collection; if activeDirty, write
  // party[0] into the live Pet as well.
  virtual void changed(bool activeDirty) = 0;
  virtual uint16_t minutesPerLevel() = 0;
  // Can this Pokemon become the active, raised pet? (false for species the pet game has no data/sprites for)
  virtual bool canRaise(const PokeRec&) { return true; }
};

// Optional: draw the real sprite thumbnail (the gallery already has this). Called with the
// slot centre and the side of the square it must fit in. Null = a coloured blob.
typedef void (*ThumbFn)(Arduino_GFX* g, int dex, bool shiny, int cx, int cy, int size);
extern ThumbFn gThumbFn;

class PartyScreen {
 public:
  void open(Collection* c, PartyHost* h, uint32_t nowMs);
  void onTap(int x, int y);
  void draw(Arduino_GFX* g, uint32_t nowMs);
  bool takeBack() { bool b = back_; back_ = false; return b; }   // BACK tab pressed

 private:
  enum Tab : uint8_t { TAB_PARTY, TAB_BOX, TAB_BAG };
  Collection* c_ = nullptr;
  PartyHost*  h_ = nullptr;
  Tab   tab_ = TAB_PARTY;
  int   boxPage_ = 0;
  Where selW_ = W_NONE;
  int   selI_ = -1;
  int   bagTarget_ = 0;          // party slot a Rare Candy is used on
  bool  back_ = false;
  char  toast_[64] = "";
  uint32_t toastT0_ = 0, now_ = 0;

  void say(const char* msg);
  void slotTap(Where w, int i);
  void done();                   // after a successful change
  bool raisable(Where fw, int f, Where tw, int t);
  void tapActions(int x, int y);
  void tapBag(int x, int y);
  void drawTabs(Arduino_GFX* g);
  void drawParty(Arduino_GFX* g);
  void drawBox(Arduino_GFX* g);
  void drawBag(Arduino_GFX* g);
  void drawActions(Arduino_GFX* g);
  void drawThumb(Arduino_GFX* g, const SlotView& v, int cx, int cy, int size);
  void drawToast(Arduino_GFX* g);
};

}  // namespace pk
