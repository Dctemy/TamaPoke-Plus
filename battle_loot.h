// battle_loot.h - random drops after a wild battle. Nothing is guaranteed, not even a drop.
//
// How it works: first a random NUMBER of draws (often 0 or 1, sometimes up to 5), then each
// draw picks an item from a weighted table, then a random quantity. Rare Pokemon (low catch
// rate) shift the weights toward better items and more draws; catching adds a bonus draw
// chance. A small jackpot chance doubles a stack. Everything comes from the Rng you pass in.
#pragma once
#include "battle_core.h"
namespace bt {

struct Drop { uint8_t item; uint8_t qty; };

// 0 = common, 1 = uncommon, 2 = rare, from a species' catch rate.
int lootTierFromCatchRate(int catchRate);

// Fills out[8] (duplicates merged) and returns how many entries. Can return 0.
int rollLoot(Rng& r, int tier, bool caught, Drop out[8]);

}  // namespace bt
