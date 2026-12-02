// gym_data.h - the 40 gyms of Gen 1-5 (Kanto, Johto, Hoenn, Sinnoh, Unova): leader, badge and team.
// Teams are those of the main-series games (RBY, GSC, RSE, Platinum, BW), one leader per gym
// (the Striaton trio is Cilan, Tate & Liza are Emerald's Claydol and Xatu). Pure data.
#pragma once
#include <stdint.h>
namespace gym {

constexpr int kRegions = 5, kGymsPerRegion = 8;

struct Mon { uint16_t dex; uint8_t level; };
struct Gym {
  const char* leader;
  const char* badge;
  uint8_t type;            // the gym's specialty (bt::Type index), for colour only
  uint8_t n;               // team size, 1..6
  Mon team[6];
};

const char* regionName(int region);        // "KANTO" ...
const Gym&  get(int region, int idx);      // clamped to a valid gym
int  maxDex(int region);                   // highest species number the region's gyms need
void levelRange(const Gym& g, int& lo, int& hi);

}  // namespace gym
