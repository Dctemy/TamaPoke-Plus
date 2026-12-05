// g++ -std=c++17 -O1 test/plus/test_motion.cpp -o test_motion && ./test_motion
#include "../../motion.h"
#include <stdio.h>
#include <stdlib.h>
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)
static const float PI_ = 3.14159265f;
static float noise(float amp) { return amp * ((rand() % 2001) / 1000.f - 1.f); }

// walking at `hz` steps/s: each step is a vertical bump of `amp` g on top of gravity
static int gPeriod = 20;   // ms between samples (20 = 50 Hz, 40 = 25 Hz)
static int walk(motion::StepCounter &c, float hz, float amp, int seconds, uint32_t t0 = 1000, float jitter = 0.02f) {
  int steps = 0;
  for (int i = 0; i < seconds * 1000 / gPeriod; i++) {
    uint32_t ms = t0 + i * gPeriod; float t = i * gPeriod / 1000.f;
    float z = 1.f + amp * sinf(2 * PI_ * hz * t) + noise(jitter);
    steps += c.feed(noise(0.03f), noise(0.03f), z, ms);
  }
  return steps;
}
int main() {
  srand(7);
  { motion::StepCounter c; int s = walk(c, 1.9f, 0.35f, 30);
    printf("walk 1.9 Hz x 30 s -> %d steps (expect ~57)\n", s);
    CHECK(s >= 50 && s <= 60, "steady walking is counted"); }
  { motion::StepCounter c; int s = walk(c, 1.2f, 0.2f, 30);
    CHECK(s >= 31 && s <= 38, "slow gentle walking is counted"); }
  { motion::StepCounter c; int s = walk(c, 2.6f, 0.9f, 30);
    CHECK(s >= 70 && s <= 82, "brisk walking / jogging is counted"); }
  { motion::StepCounter c; int s = walk(c, 4.5f, 1.5f, 20);
    CHECK(s == 0, "a hard fast shake (4.5 Hz) is NOT steps"); }
  { motion::StepCounter c; int s = 0;
    for (int i = 0; i < 3000; i++) s += c.feed(noise(0.02f), noise(0.02f), 1.f + noise(0.03f), 1000 + i * 20);
    CHECK(s == 0, "a device resting on a desk counts nothing"); }
  { motion::StepCounter c; int s = 0;      // three random bumps: no rhythm, no steps
    for (int i = 0; i < 1500; i++) { float b = (i == 100 || i == 410 || i == 520) ? 0.8f : 0.f; s += c.feed(0, 0, 1.f + b, 1000 + i * 20); }
    CHECK(s == 0, "isolated bumps are not walking"); }
  { motion::StepCounter c; int s1 = walk(c, 1.9f, 0.35f, 10, 1000); int s2 = walk(c, 1.9f, 0.35f, 10, 1000 + 20 * 1000 + 6000);
    CHECK(s1 >= 14 && s2 >= 16, "walking resumes after a pause"); }
  { motion::StepCounter c; int s = 0;      // phone tilted: constant gravity on another axis changes nothing
    for (int i = 0; i < 1500; i++) { float t = i * 0.02f; float b = 0.35f * sinf(2 * PI_ * 1.9f * t); s += c.feed(0.7f * (1 + b), 0.7f * (1 + b), 0.f + 0.1f, 1000 + i * 20); }
    CHECK(s >= 45 && s <= 60, "walking is counted whatever the orientation"); }

  // the same results at 25 Hz (the rate the firmware really samples at while the CPU naps between reads)
  gPeriod = 40;
  { motion::StepCounter c; int s = walk(c, 1.9f, 0.35f, 30); printf("25 Hz walk 1.9 Hz x 30 s -> %d\n", s);
    CHECK(s >= 50 && s <= 60, "steady walking at 25 Hz"); }
  { motion::StepCounter c; int s = walk(c, 1.2f, 0.2f, 30); CHECK(s >= 30 && s <= 38, "slow gentle walking at 25 Hz"); }
  { motion::StepCounter c; int s = walk(c, 4.5f, 1.5f, 20); CHECK(s == 0, "a fast shake is not steps at 25 Hz"); }
  gPeriod = 20;

  // a soft walk (device in a bag or a pocket, only ~0.12 g bumps): the first build missed this entirely
  gPeriod = 40;
  { motion::StepCounter c; int s = walk(c, 1.8f, 0.12f, 30); printf("soft walk 0.12 g x 30 s -> %d\n", s);
    CHECK(s >= 40 && s <= 58, "a soft walk is counted"); }
  { motion::StepCounter c; int s = walk(c, 1.8f, 0.02f, 30); CHECK(s == 0, "a barely moving device is not walking"); }
  gPeriod = 20;

  // shake: 5 swings/s hard
  { motion::ShakeMeter m; int n = 0;
    for (int i = 0; i < 250; i++) { float t = i * 0.02f; n += m.feed(0, 0, 1.f + 2.5f * sinf(2 * PI_ * 3.f * t), 1000 + i * 20); }
    printf("shake 3 Hz x 5 s -> %d swings\n", n);
    CHECK(n >= 26 && n <= 36, "3 Hz hard shake = ~2 swings per cycle"); }
  { motion::ShakeMeter m; int n = 0; for (int i = 0; i < 250; i++) n += m.feed(0.02f, 0.f, 1.f + noise(0.05f), 1000 + i * 20);
    CHECK(n == 0, "no shake while resting"); }
  { motion::ShakeMeter m; int n = 0; for (int i = 0; i < 400; i++) n += m.feed(0.f, 0.f, 1.f + 0.4f * sinf(i * 0.1f), 1000 + i * 20);
    CHECK(n == 0, "a gentle sway is not a shake"); }

  printf(fails ? "motion: %d FAILED\n" : "motion tests passed\n", fails);
  return fails ? 1 : 0;
}
