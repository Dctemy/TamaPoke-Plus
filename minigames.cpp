#include "minigames.h"
#include <math.h>

namespace mg {

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ------------------------------------------------------------------------------------------------ SPEED
void WhackGame::holePos(int i, int &x, int &y) {
  if (i <= 0) { x = kCx; y = kCy; return; }
  float a = (float)(i - 1) * 3.14159265f / 3.f - 3.14159265f / 2.f;   // six around the centre, first one at the top
  x = kCx + (int)lroundf(112.f * cosf(a));
  y = kCy + (int)lroundf(112.f * sinf(a));
}

void WhackGame::begin(uint32_t now, uint32_t seed) {
  *this = WhackGame();
  rng_.seed(seed ^ 0x9E3779B9u);
  start_ = now; end_ = now + kDuration;
  nextSpawn_ = now + 500;     // a moment to get ready
}

void WhackGame::spawn(uint32_t now, uint32_t t) {
  int free_[kHoles], n = 0;
  for (int h = 0; h < kHoles; h++) {
    bool used = false;
    for (int k = 0; k < kMaxMoles; k++) if (m_[k].up && m_[k].hole == h) used = true;
    if (!used) free_[n++] = h;
  }
  if (!n) return;
  for (int k = 0; k < kMaxMoles; k++) {
    if (m_[k].up) continue;
    m_[k].up = true; m_[k].whacked = false;
    m_[k].hole = (uint8_t)free_[rng_.range(n)];
    m_[k].bornAt = now; m_[k].until = now + lifeNow(t);
    return;
  }
}

void WhackGame::update(uint32_t now) {
  if (over_) return;
  uint32_t t = now - start_;
  if ((int32_t)(now - end_) >= 0) {
    over_ = true;
    for (auto &m : m_) m.up = false;
    return;
  }
  int active = 0;
  for (auto &m : m_) {
    if (m.up && (int32_t)(now - m.until) >= 0) { m.up = false; m.goneAt = now; combo_ = 0; }   // got away
    if (m.up) active++;
  }
  if (active < maxMolesNow(t) && (int32_t)(now - nextSpawn_) >= 0) {
    spawn(now, t);
    nextSpawn_ = now + gapNow(t) + (uint32_t)rng_.range(180);
  }
}

bool WhackGame::tap(uint32_t now, int x, int y) {
  if (over_) return false;
  for (auto &m : m_) {
    if (!m.up) continue;
    int hx, hy; holePos(m.hole, hx, hy);
    int dx = x - hx, dy = y - hy;
    if (dx * dx + dy * dy <= kRadius * kRadius) {
      m.up = false; m.whacked = true; m.goneAt = now;
      score_ += (combo_ >= 4) ? 2 : 1;
      hits_++; combo_ = combo_ < 255 ? combo_ + 1 : 255;
      lastHit_ = now; lastHole_ = m.hole;
      return true;
    }
  }
  misses_++; combo_ = 0;
  return false;
}

// ------------------------------------------------------------------------------------------------ DEFENSE
void JuggleGame::begin(uint32_t now, uint32_t seed) {
  *this = JuggleGame();
  rng_.seed(seed ^ 0x85EBCA6Bu);
  last_ = now; end_ = now + kMaxTime; launchAt_ = now + 800;
  bx_ = (float)(kCx + rng_.range(120) - 60); by_ = 120.f; vx_ = (float)(rng_.range(100) - 50); vy_ = 0.f;
  px_ = (float)kCx;
}

void JuggleGame::step(float dt, float targetX) {
  // the shield glides toward the finger (limited speed, so a jump across the screen takes a moment)
  float lo = kLeft + kPaddleW / 2, hi = kRight - kPaddleW / 2;
  float want = clampf(targetX, lo, hi), d = want - px_, maxMove = 1100.f * dt;
  px_ += clampf(d, -maxMove, maxMove);
  if (!started_) return;
  const float G = 880.f;
  vy_ += G * dt;
  bx_ += vx_ * dt; by_ += vy_ * dt;
  if (bx_ < kLeft + kBallR) { bx_ = kLeft + kBallR; vx_ = fabsf(vx_); }
  if (bx_ > kRight - kBallR) { bx_ = kRight - kBallR; vx_ = -fabsf(vx_); }
  if (by_ < kTop + kBallR) { by_ = kTop + kBallR; vy_ = fabsf(vy_) * 0.8f; }
  // landing on the shield: only coming down, only near its top surface
  if (vy_ > 0 && by_ + kBallR >= kPaddleY - 6 && by_ + kBallR <= kPaddleY + 22 &&
      fabsf(bx_ - px_) <= kPaddleW / 2 + kBallR * 0.6f) {
    score_++;
    float off = clampf((bx_ - px_) / (kPaddleW / 2), -1.f, 1.f);
    float up = 560.f + 12.f * score_; if (up > 820.f) up = 820.f;
    vy_ = -up;
    float side = 170.f + 5.f * score_; if (side > 330.f) side = 330.f;
    vx_ = clampf(off * side + vx_ * 0.35f, -400.f, 400.f);
    by_ = kPaddleY - 6 - kBallR;
    lastBounce_ = last_;
  }
  if (by_ - kBallR > 450.f) over_ = true;      // hit the ground
}

void JuggleGame::update(uint32_t now, float targetX) {
  if (over_) return;
  if (!started_ && (int32_t)(now - launchAt_) >= 0) started_ = true;
  // fixed 8 ms physics steps (a late frame is simulated in several steps, capped to 100 ms)
  uint32_t dtMs = now - last_;
  if (dtMs > 100) dtMs = 100;
  while (dtMs >= 8 && !over_) { last_ += 8; dtMs -= 8; step(0.008f, targetX); }
  if ((int32_t)(now - end_) >= 0) over_ = true;
}

// ------------------------------------------------------------------------------------------------ TRAIN menu
Rect trainTile(int i) {
  const int w = 150, h = 118, x0 = 80, y0 = 98, gap = 6;
  if (i == 2) return Rect{233 - w / 2, y0 + h + gap, w, h};          // STRENGTH sits centred under the other two
  return Rect{x0 + i * (w + gap), y0, w, h};
}
Rect trainBack() { return Rect{163, 372, 140, 36}; }
Pick trainMenuTap(int x, int y) {
  for (int i = 0; i < 3; i++) {
    Rect r = trainTile(i);
    if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return (Pick)i;
  }
  Rect b = trainBack();
  if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) return PICK_BACK;
  return PICK_NONE;
}

}  // namespace mg
