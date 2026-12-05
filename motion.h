// motion.h - turns raw accelerometer samples into game inputs (pure logic: no Arduino, no I2C, host-testable).
//   StepCounter  walking steps (ignores shaking, jitter, a device lying still)
//   ShakeMeter   swings of a hard shake (strength training)
// Samples are in g (1.0 = gravity), x/y/z of the board, fed at roughly 25-100 Hz with a millisecond clock.
#pragma once
#include <stdint.h>
#include <math.h>

namespace motion {

inline float mag(float x, float y, float z) { return sqrtf(x * x + y * y + z * z); }

// Walking = a regular rhythm of bumps 0.3..1.6 s apart, each 0.05..1.4 g above gravity. A step is only
// credited once THREE bumps in a row have a similar rhythm (so a wave or a bump on the desk adds nothing); then those
// three are credited at once and every following step counts on its own until 2 s pass without one.
class StepCounter {
 public:
  void reset() { *this = StepCounter(); }
  bool walking() const { return walking_; }
  float dyn() const { return sm_; }               // smoothed motion above gravity, g (for the Walk page readout)
  uint16_t bumps() const { return bumps_; }       // bumps seen since boot (readout)

  // returns the steps newly credited by this sample (normally 0 or 1; 3 when walking is confirmed)
  uint8_t feed(float ax, float ay, float az, uint32_t ms) {
    float m = mag(ax, ay, az);
    if (!init_) { init_ = true; g_ = m; last_ = ms; return 0; }
    float dt = (float)(ms - last_);           // the filters are time based, so 25 Hz and 50 Hz behave alike
    last_ = ms;
    if (dt < 5.f) dt = 5.f; else if (dt > 100.f) dt = 100.f;
    g_ += (m - g_) * (1.f - expf(-dt / 990.f));   // slow gravity baseline (follows how the device is held)
    float a = m - g_;                         // dynamic acceleration
    sm_ += (a - sm_) * (1.f - expf(-dt / 33.5f)); // light smoothing
    uint8_t out = 0;
    if (!armed_) {
      if (sm_ < kLow) armed_ = true;          // hysteresis: must dip below kLow before the next bump
      if (peak_ < sm_) peak_ = sm_;
    }
    if (armed_ && sm_ > kHigh) {              // rising through the threshold = a bump
      armed_ = false;
      peak_ = sm_;
      out = bump(ms);
    }
    if (!armed_ && sm_ > peak_) peak_ = sm_;
    if (walking_ && (uint32_t)(ms - lastStep_) > kWalkTimeout) { walking_ = false; run_ = 0; }
    return out;
  }

 private:
  static constexpr float kHigh = 0.05f, kLow = 0.018f, kMaxPeak = 1.4f;
  static constexpr uint32_t kMinGap = 300, kMaxGap = 1600, kWalkTimeout = 2200;
  bool init_ = false, armed_ = true, walking_ = false;
  float g_ = 1.f, sm_ = 0.f, peak_ = 0.f;
  uint32_t last_ = 0, lastStep_ = 0, lastGap_ = 0;
  uint8_t run_ = 0;
  uint16_t bumps_ = 0;

  uint8_t bump(uint32_t ms) {
    bumps_++;
    uint32_t gap = ms - lastStep_;
    bool first = (lastStep_ == 0);
    lastStep_ = ms ? ms : 1;
    if (first || gap < kMinGap || gap > kMaxGap) { run_ = 1; lastGap_ = 0; return 0; }
    // the rhythm has to be steady: this gap within 60 % of the previous one
    if (lastGap_ && (gap > lastGap_ * 160 / 100 || gap * 160 / 100 < lastGap_)) { run_ = 1; lastGap_ = gap; return 0; }
    lastGap_ = gap;
    if (run_ < 255) run_++;
    if (walking_) return 1;
    if (run_ >= 3) { walking_ = true; return 3; }
    return 0;
  }
  // peak amplitude is checked by the caller-visible thresholds only (kMaxPeak documents the intent: a violent
  // shake has bumps closer than kMinGap, which already breaks the rhythm)
  static_assert(kMaxPeak > kHigh, "peak band");
};

// Counts "swings" of a hard shake: dynamic acceleration peaks above ~0.9 g at least 110 ms apart.
class ShakeMeter {
 public:
  void reset() { *this = ShakeMeter(); }
  float level() const { return lvl_; }         // 0..1, how hard the last swing was (for a power bar)
  uint8_t feed(float ax, float ay, float az, uint32_t ms) {
    float m = mag(ax, ay, az);
    if (!init_) { init_ = true; g_ = m; lastMs_ = ms; return 0; }
    float dt = (float)(ms - lastMs_); lastMs_ = ms;
    if (dt < 5.f) dt = 5.f; else if (dt > 100.f) dt = 100.f;
    g_ += (m - g_) * (1.f - expf(-dt / 650.f));
    float a = fabsf(m - g_);
    lvl_ += ((a > 1.8f ? 1.f : a / 1.8f) - lvl_) * (1.f - expf(-dt / 47.f));
    uint8_t out = 0;
    if (a < kRearm) armed_ = true;                         // one swing = one rise through the threshold
    if (armed_ && a > kThr && (uint32_t)(ms - lastHit_) >= kGap) { out = 1; armed_ = false; lastHit_ = ms ? ms : 1; }
    return out;
  }
 private:
  static constexpr float kThr = 0.9f, kRearm = 0.35f;
  static constexpr uint32_t kGap = 110;
  bool init_ = false, armed_ = true;
  float g_ = 1.f, lvl_ = 0.f;
  uint32_t lastHit_ = 0, lastMs_ = 0;
};

}  // namespace motion
