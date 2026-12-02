// battle_data.h - moves and level-up learnsets.
//
// A Pokemon knows at most 4 moves: the last 4 it has learned at or below its
// level (what the games do when you let it forget the oldest). Because the move
// set is a pure function of (species, level), nothing about moves is stored.
#pragma once
#include "battle_core.h"
namespace bt {

const Move& moveForType(Type t);   // tier-1 move of a type (kept for older callers)

// Fills out[4] with the moves known at `level` (nullptr = empty slot).
void movesetAt(const Species& s, uint8_t level, const Move* out[4]);
void basicMoveset(const Species& s, uint8_t level, const Move* out[4]);   // alias of movesetAt

// ---- real move data -------------------------------------------------------------------------
// If movedb.h (made by tools/gen_moves.py) sits next to the sketch, every species uses its real
// level-up learnset. Without it the per-type ladders in battle_data.cpp are used as a fallback.
constexpr int kMaxLearn = 48;
bool realMoveData();
uint16_t moveId(const Move* m);               // stable id for saving; 0 = none
const Move* moveById(uint16_t id);            // nullptr if unknown

// Every move the species has learned at or below `level`, oldest first, no duplicates.
int learnable(const Species& s, uint8_t level, const Move* out[kMaxLearn]);

// The 4 moves actually used. `chosen` holds the player's picks (ids, 0 = automatic) and may be null.
// Picks the species cannot know at this level are ignored; automatic slots take the newest moves.
void resolveMoves(const Species& s, uint8_t level, const uint16_t* chosen, const Move* out[4]);

// Moves learned in (fromLevel, toLevel]: for "X learned Y!" messages after a level-up.
// Returns how many were written to out (max 8).
int movesLearnedBetween(const Species& s, uint8_t fromLevel, uint8_t toLevel, const Move* out[8]);

}  // namespace bt
