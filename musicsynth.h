#pragma once
// Tiny 4-channel chiptune player (3 square voices + noise/kick drums), mono, header-only and free of
// Arduino calls, so the host tests can render it too. Songs are 16th-note step tables made by
// tools/compose_music.py (songs.h). Real-time cost is a few hundred cycles per sample.
#include <stddef.h>
#include <stdint.h>
#include <math.h>

namespace msyn {

enum { SAMPLE_RATE = 16000 };

struct Song {
  const uint8_t *ch[4];  // lead, harmony, bass, drums
  uint16_t steps;
  uint16_t stepSamples;  // samples per 16th note
};

class Player {
 public:
  void start(const Song *s, bool loop) {
    *this = Player();
    song_ = s;
    loop_ = loop;
    static const uint16_t kDuty[3] = {16384, 8192, 32768};  // 25 %, 12.5 %, 50 %
    static const float kDecay[3] = {0.99994f, 0.99985f, 1.0f};
    for (int i = 0; i < 3; i++) { v_[i].duty = kDuty[i]; v_[i].decay = kDecay[i]; }
  }
  void stop() { song_ = nullptr; }
  bool active() const { return song_ != nullptr; }

  // Fills n mono samples (peak about amp * 1.2). After a non-looping song ends the rest is silence.
  void render(int16_t *out, size_t n, int16_t amp) {
    for (size_t k = 0; k < n; k++) {
      if (!song_) { out[k] = 0; continue; }
      if (pos_ == 0) trigger();
      float mix = 0.f;
      static const float kGain[3] = {1.0f, 0.45f, 0.85f};
      for (int i = 0; i < 3; i++) {
        Voice &v = v_[i];
        float target = v.gate ? v.env : 0.f;
        float d = target - v.cur;
        v.cur += d > kSlew ? kSlew : (d < -kSlew ? -kSlew : d);
        v.env *= v.decay;
        mix += ((v.phase >> 16) < v.duty ? 1.f : -1.f) * v.cur * kGain[i];
        v.phase += v.inc;
      }
      mix += drum() * 0.7f;
      float s = mix * 0.4f * (float)amp;
      out[k] = s > 32000.f ? 32000 : (s < -32000.f ? -32000 : (int16_t)s);
      if (++pos_ >= song_->stepSamples) {
        pos_ = 0;
        if (++step_ >= song_->steps) {
          if (loop_) step_ = 0; else song_ = nullptr;
        }
      }
    }
  }

 private:
  static constexpr float kSlew = 0.02f;  // 50 samples (3 ms) to open or close a voice: no clicks
  struct Voice { uint32_t phase = 0, inc = 0; uint16_t duty = 0; float cur = 0, env = 0, decay = 1; bool gate = false; };
  const Song *song_ = nullptr;
  bool loop_ = false;
  uint16_t step_ = 0;
  uint32_t pos_ = 0;
  Voice v_[3];
  uint8_t dtype_ = 0;
  uint32_t dt_ = 0, dlen_ = 1, dphase_ = 0;
  uint16_t lfsr_ = 0xACE1;

  static uint32_t incFor(uint8_t note) {
    float hz = 440.f * powf(2.f, ((float)note - 69.f) / 12.f);
    return (uint32_t)(hz * 4294967296.0f / (float)SAMPLE_RATE);
  }
  void trigger() {
    for (int i = 0; i < 3; i++) {
      uint8_t n = song_->ch[i][step_];
      if (n == 0) v_[i].gate = false;
      else if (n != 255) { v_[i].inc = incFor(n); v_[i].env = 1.f; v_[i].gate = true; }
    }
    uint8_t d = song_->ch[3][step_];
    if (d) {
      static const uint16_t kLen[5] = {0, 1700, 2400, 500, 9000};
      dtype_ = d; dt_ = 0; dlen_ = kLen[d > 4 ? 4 : d]; dphase_ = 0;
    }
  }
  float drum() {
    if (!dtype_) return 0.f;
    if (dt_ >= dlen_) { dtype_ = 0; return 0.f; }
    float life = 1.f - (float)dt_ / (float)dlen_;
    float s;
    if (dtype_ == 1) {  // kick: square with a falling pitch
      dphase_ += incFor(24 + (uint8_t)(life * 30.f));
      s = ((dphase_ >> 31) ? 1.f : -1.f) * life;
    } else {  // snare / hat / crash: noise
      if (dtype_ == 2 || (dt_ & 1) == 0 || dtype_ == 3) {
        lfsr_ = (uint16_t)((lfsr_ >> 1) ^ (-(int)(lfsr_ & 1) & 0xB400));
      }
      s = ((lfsr_ & 1) ? 1.f : -1.f) * life * life * (dtype_ == 3 ? 0.5f : 0.8f);
    }
    dt_++;
    return s;
  }
};

}  // namespace msyn
