// battle_glue.h - connects the pet game (Pet, DEX_TBL, PmdMon, NVS) to the battle
// engine and the Hub / Fight / Party screens. The only battle file that knows about Pet.
//
// battleOpen is true while ANY of those screens owns the display, so the existing
// hooks in TamaPoke.ino (render, long-press, frame rate) cover all of them.
#pragma once
#include "battle_ui.h"
class Pet;

extern bool battleOpen;

// Opens the battle hub (call on swipe right from the main screen). playerSprite = &pmd.
// Returns false for eggs / ceremonies, where it makes no sense.
bool battleHubShow(Pet& pet, const PmdMon* playerSprite, uint32_t nowMs);

void battleRender(Arduino_GFX* g, uint32_t nowMs);   // call from render()
void battleTap(int x, int y);                        // call from onTap()
// Horizontal swipe while battleOpen: dir > 0 = right. Hub: right -> Party, left -> main screen.
// Party: left -> Hub. Fights ignore swipes.
void battleSwipe(int dir);

const char* battleLastError();                       // why the last wild battle refused to start

// ---- MOVES page of the pet card (swipe up, then swipe RIGHT from the profile page) ----
// Hooks needed in TamaPoke.ino: see MOVES_PAGE.txt in the bundle.
void movesPageSync(bool cardOpen);                   // call every frame: leaves the page when the card closes
bool movesPageActive();
bool movesPageSwipe(int dir, int cardPage);          // call first inside onSwipe's cardOpen branch; true = handled
bool movesPageTap(Pet& pet, int x, int y);           // true = close the card
void movesPageRender(Arduino_GFX* g, Pet& pet);      // draws the page; the caller then does flushUI()
uint32_t movesPageKey();                             // mix into screenKey() so the page repaints when it changes

// ---- Pokedex helpers (all 649 species): used by the gallery in TamaPoke.ino ----
int  dexRegionCount();                                        // 5
const char* dexRegionName(int r);                             // "KANTO".."UNOVA"
void dexRegionRange(int r, int& first, int& last);            // dex numbers of a region
bool dexIsRegistered(const Pet& p, int dex);
bool dexIsShinyRegistered(const Pet& p, int dex);
int  dexRegisteredIn(const Pet& p, int region);
bool dexInfo(int dex, char* name, int cap, uint16_t& accent); // name + type colour for species above the pet game's 151
// Draws the sprite from the SD card (idle frame, cached). Returns 1 drawn, 0 still loading (call again next frame), 2 no sprite file.
int  dexThumb(Arduino_GFX* g, int dex, bool silhouette, int cx, int cy, int size);

// ---- PLAYER profile (clock menu): swipe down for the clock, then swipe LEFT ----
void petLifecycleTick(Pet& pet);                     // call every loop(): farewell -> box, cycle counters, achievements
const char* profileName();
void profileRename(const char* name);                // trims, ignores empty, saves
int  profilePoll(char* text, int cap);               // newly earned achievement index (text = its name), or -1
void profileSetMedalText(const char* (*fn)(int));    // the game's own medal texts (medalDesc), shown for the pet medals
void profileSync(bool clockOpen);                    // call every frame: leaves the page when the clock closes
bool profileActive();
void profileOpen();
bool profileSwipe(int dir);                          // clock screen swipe: true = handled
int  profileTap(int x, int y);                       // 0 none, 1 = edit the name (open the keyboard), 2 = page closed
void profileRender(Arduino_GFX* g, Pet& pet);        // the caller then does flushUI()
uint32_t profileKey();
void achCheck();

// ---- WALK + TRAIN (Plus 1.1) ----
// The WALK page is the page left of MOVES; movesPageActive() / Swipe / Tap / Render cover it too.
void walkBegin();                                    // setup(): finds the motion sensor
void walkTick(Pet& pet);                             // every loop(): steps, bond, items found (never while drawing)
uint32_t walkSleepCapMs();                           // idleWait(): the longest nap that still follows a walking rhythm
void walkSetMode(int m);                             // 0 steps, 1 shake (punch bag)
uint16_t walkTakeSwings();                           // swings of a hard shake since the last call (strength training)
bool walkImu();                                      // the board has a working motion sensor
bool walkPollFind(char* text, int cap);              // a walking find to announce ("Found Potion x2!")
void trainSetSprite(bool (*fn)(int dex, int cx, int cy));   // species sprite for the whack-a-mole targets
bool trainActive();                                  // the TRAIN menu or a minigame owns the display
void trainOpen(Pet& pet);
void trainClose();
void trainTouch(bool down, int x, int y);            // every touch poll while trainActive()
void trainRender(Arduino_GFX* g, Pet& pet);          // the caller then does flushUI()
bool trainTakeStrength();                            // STRENGTH picked: the caller starts the punch bag
