// g++ -std=c++17 -O1 src/battle_sfx.cpp test/test_sfx.cpp -o test_sfx && ./test_sfx
#include "../../battle_sfx.h"
#include <stdio.h>
#include <vector>
using namespace bt;
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static std::vector<std::pair<uint32_t, Sfx>> played;
static uint32_t gNow = 0;
static void backend(Sfx id) { played.push_back({gNow, id}); }

static void reset() { played.clear(); sfxClear(); }

int main() {
  sfxSetBackend(backend);

  // 1a. WORST CASE: 100 000 requests in 10 s (10 per ms) of EVERY sound type, pumped every ms.
  //     Only the hard limits matter here: the backend must never be hit faster than the gap.
  uint32_t rng = 12345;
  for (gNow = 1000; gNow < 11000; gNow++) {
    for (int k = 0; k < 10; k++) {
      rng = rng * 1664525u + 1013904223u;
      sfxQueue((Sfx)(1 + (rng >> 16) % (SX_COUNT - 1)), gNow);
    }
    sfxPump(gNow);
  }
  bool gapOk = true;
  for (size_t i = 1; i < played.size(); i++) if (played[i].first - played[i - 1].first < kSfxMinGapMs) gapOk = false;
  CHECK(!played.empty(), "something played during the flood");
  CHECK(gapOk, "backend never called faster than the minimum gap");
  CHECK(played.size() <= 10000 / kSfxMinGapMs + 1, "at most one sound per gap in 10 s");
  SfxStats st = sfxStats();
  printf("worst-case flood: %u requests -> %u played, %u dropped (cap %u)\n", st.queued, st.played, st.dropped, 10000 / kSfxMinGapMs + 1);

  // 1b. REALISTIC: a storm of low/mid sounds plus one faint per second. Faints must always get through.
  reset(); sfxClear();
  int faintsSent = 0, faintsHeard = 0;
  for (gNow = 20000; gNow < 30000; gNow++) {
    for (int k = 0; k < 3; k++) {
      rng = rng * 1664525u + 1013904223u;
      Sfx id = (Sfx)(1 + (rng >> 16) % (SX_COUNT - 1));
      if (id != SX_FAINT && id != SX_CAUGHT && id != SX_WIN && id != SX_LOSE && id != SX_BADGE) sfxQueue(id, gNow);   // no jingles, no faint
    }
    if (gNow % 1000 == 0) { sfxQueue(SX_FAINT, gNow); faintsSent++; }
    sfxPump(gNow);
  }
  for (auto& p : played) faintsHeard += p.second == SX_FAINT;
  CHECK(faintsHeard == faintsSent, "every faint is heard during a storm of smaller sounds");
  printf("storm: %zu sounds played in 10 s (faints heard %d/%d)\n", played.size(), faintsHeard, faintsSent);
  CHECK(played.size() > 30, "ordinary sounds still play during the storm");

  // 2. after the flood stops, the queue drains and nothing plays late
  for (gNow = 30000; gNow < 33000; gNow++) sfxPump(gNow);
  size_t after = played.size();
  for (gNow = 33000; gNow < 34000; gNow++) sfxPump(gNow);
  CHECK(after == played.size(), "queue is empty after draining");

  // 3. duplicates inside the dedup window collapse into one sound
  reset(); gNow = 50000;
  for (int i = 0; i < 20; i++) sfxQueue(SX_TAP, gNow + i);   // 20 taps within 20 ms
  for (gNow = 50000; gNow < 50300; gNow++) sfxPump(gNow);
  CHECK(played.size() == 1, "tap spam in one window plays once");

  // 4. priority: a faint cuts in on a still-playing low-priority sound and plays before queued taps
  reset();
  gNow = 60000; sfxQueue(SX_HIT, gNow); sfxPump(gNow);
  gNow = 60060; sfxQueue(SX_TAP, gNow); sfxQueue(SX_FAINT, gNow); sfxPump(gNow);
  CHECK(played.size() == 2 && played[1].second == SX_FAINT, "faint plays before the tap that was queued with it");

  // 5. stale low-priority requests are dropped, not played late
  reset(); gNow = 70000; sfxQueue(SX_HIT, gNow);            // never pumped for a long time
  gNow = 71000; sfxPump(gNow);
  CHECK(played.empty(), "stale request dropped");

  // 6. millis() wrap-around does not break timing
  reset(); gNow = 0xFFFFFFF0u; sfxQueue(SX_HIT, gNow);
  gNow = 0xFFFFFFF5u; sfxPump(gNow); CHECK(played.size() == 1, "plays right before wrap");
  gNow = 0x00000030u; sfxQueue(SX_MISS, gNow); sfxPump(gNow);
  gNow = 0x00000040u; sfxPump(gNow); CHECK(played.size() == 1, "second sound waits while the first is still playing (across the wrap)");
  gNow = 0x000000A0u; sfxPump(gNow); CHECK(played.size() == 2, "plays right after wrap once the first has finished");

  // 7. no backend = silent no-op (e.g. firmware built without audio)
  reset(); sfxSetBackend(nullptr); sfxQueue(SX_HIT, 1); sfxPump(2);
  CHECK(played.empty(), "no backend: nothing happens");

  printf(fails ? "\n%d FAILED\n" : "sfx: all tests passed\n", fails);
  return fails != 0;
}
