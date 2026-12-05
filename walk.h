// walk.h - what walking earns (pure logic; no Pet, no Arduino): daily step counts, the chance to find an item
// every few hundred steps, and the achievements/bond arithmetic helpers the UI shows.
// The pet's bond itself lives in Pet::addSteps (300 steps = 1 bond, 30,000 = full, up to 30 % slower needs).
#pragma once
#include "party_store.h"
#include "battle_core.h"

namespace pk {

constexpr int WALK_ROLL_STEPS = 400;      // one item roll every this many steps
struct WalkFind { uint8_t item = 0, qty = 0; };

// Adds n steps taken on 'day' (epoch / 86400; 0 = clock unknown: counts toward the total only).
// Rolls items every WALK_ROLL_STEPS steps and puts them in the bag. Returns how many items were found
// this call (written to out[0..max-1]).
int walkAdd(Collection& c, uint32_t n, uint32_t day, bt::Rng& rng, WalkFind* out, int max);

// weekly goal: WEEKLY_GOAL_STEPS steps in a (Monday-based) week pay WEEKLY_GOAL_BOND bond points once
constexpr uint32_t WEEKLY_GOAL_STEPS = 15000;
constexpr uint8_t  WEEKLY_GOAL_BOND  = 10;
// counts n steps into this week; true exactly once per week, when the goal is reached (day 0 = clock unknown: no goal)
bool walkWeekAdd(Collection& c, uint32_t n, uint32_t day);

// 0..100, the bond a pet would have from this many steps alone (kept for reference; the pet's bond now comes from care + weekly goals)
inline int walkBondFromSteps(uint32_t steps) { uint32_t b = steps / 300; return b > 100 ? 100 : (int)b; }
// percent slower the needs fall at this bond (0..30)
inline int walkSlowdownPct(int bond) { if (bond < 0) bond = 0; if (bond > 100) bond = 100; return bond * 30 / 100; }
// steps still missing to the next bond point (0 when full)
inline int walkToNextBond(int bond, uint32_t petSteps) { return bond >= 100 ? 0 : (int)(300 - petSteps % 300); }

// the item table, for tests / display
int walkTableSize();
uint8_t walkTableItem(int i);
int walkTableWeight(int i);

}  // namespace pk
