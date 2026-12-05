// minigames.h - the training minigames (pure game logic: no Arduino, no drawing, no Pet; host-testable).
//   WhackGame     SPEED    tap the moles that pop out of the holes
//   JuggleGame    DEFENSE  keep the ball in the air with the shield
// Strength training is the old punch bag; hard shakes of the device count as extra punches (see motion.h).
// Screen coordinates are the 466 x 466 round canvas. Every game is driven by update(now) with a millisecond clock
// and the inputs it needs, and reports a score through score() / over().
#pragma once
#include <stdint.h>

namespace mg {

struct Rng {
  uint32_t s = 2463534242u;
  void seed(uint32_t v) { s = v ? v : 2463534242u; }
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  int range(int n) { return n > 0 ? (int)(next() % (uint32_t)n) : 0; }          // 0..n-1
  float unit() { return (next() & 0xFFFFFF) / 16777216.0f; }                    // 0..1
};

constexpr int kCx = 233, kCy = 233;

// ---------------------------------------------------------------------------------------------- SPEED
class WhackGame {
 public:
  static constexpr int kHoles = 7, kMaxMoles = 3, kRadius = 46;
  static constexpr uint32_t kDuration = 15000;
  struct Mole { bool up = false; uint8_t hole = 0; uint32_t until = 0; uint32_t bornAt = 0; bool whacked = false; uint32_t goneAt = 0; };

  static void holePos(int i, int &x, int &y);        // centre of hole i
  void begin(uint32_t now, uint32_t seed);
  void update(uint32_t now);
  // a finger went down at (x, y): returns true if it hit a mole
  bool tap(uint32_t now, int x, int y);
  bool over() const { return over_; }
  uint16_t score() const { return score_; }
  uint16_t hits() const { return hits_; }
  uint16_t misses() const { return misses_; }
  uint8_t combo() const { return combo_; }
  uint32_t timeLeft(uint32_t now) const { return over_ ? 0 : (now >= end_ ? 0 : end_ - now); }
  const Mole &mole(int i) const { return m_[i]; }
  uint32_t lastHitAt() const { return lastHit_; }
  int lastHitHole() const { return lastHole_; }
 private:
  Mole m_[kMaxMoles];
  Rng rng_;
  uint32_t start_ = 0, end_ = 0, nextSpawn_ = 0, lastHit_ = 0;
  uint16_t score_ = 0, hits_ = 0, misses_ = 0;
  uint8_t combo_ = 0;
  int lastHole_ = -1;
  bool over_ = false;
  int maxMolesNow(uint32_t t) const { return t < 5000 ? 1 : (t < 10000 ? 2 : 3); }
  uint32_t lifeNow(uint32_t t) const { return t >= 12000 ? 560 : 1050 - (uint32_t)(t * 41 / 1000); }   // 1050 -> 560 ms
  uint32_t gapNow(uint32_t t) const { return t >= 12000 ? 280 : 620 - (uint32_t)(t * 28 / 1000); }    // 620 -> 280 ms
  void spawn(uint32_t now, uint32_t t);
};

// ---------------------------------------------------------------------------------------------- DEFENSE
class JuggleGame {
 public:
  static constexpr int kLeft = 76, kRight = 390, kTop = 70, kPaddleY = 392, kPaddleW = 104, kBallR = 14;
  static constexpr uint32_t kMaxTime = 45000;
  void begin(uint32_t now, uint32_t seed);
  // paddle target x (finger / tilt already converted to a screen x); fixed 8 ms physics steps inside
  void update(uint32_t now, float targetX);
  bool over() const { return over_; }
  bool started() const { return started_; }
  uint16_t score() const { return score_; }           // saves
  float ballX() const { return bx_; }
  float ballY() const { return by_; }
  float paddleX() const { return px_; }
  uint32_t lastBounceAt() const { return lastBounce_; }
  uint32_t timeLeft(uint32_t now) const { return over_ ? 0 : (now >= end_ ? 0 : end_ - now); }
 private:
  Rng rng_;
  float bx_ = 233, by_ = 200, vx_ = 0, vy_ = 0, px_ = 233;
  uint32_t last_ = 0, end_ = 0, lastBounce_ = 0, launchAt_ = 0;
  uint16_t score_ = 0;
  bool over_ = false, started_ = false;
  void step(float dt, float targetX);
};

// ---------------------------------------------------------------------------------------------- the TRAIN menu
// 3 tiles (SPEED, DEFENSE on top, STRENGTH centred below) + a BACK button
enum Pick : int8_t { PICK_NONE = -1, PICK_SPEED = 0, PICK_DEFENSE, PICK_STRENGTH, PICK_BACK };
struct Rect { int x, y, w, h; };
Rect trainTile(int i);       // 0..2
Rect trainBack();
Pick trainMenuTap(int x, int y);

}  // namespace mg
