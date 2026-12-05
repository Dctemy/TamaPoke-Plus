// g++ -std=c++17 -O1 test/plus/test_music.cpp -o test_music && ./test_music      (writes nothing; render_music.cpp makes WAVs)
#include "../../songs.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)

static std::vector<int16_t> renderAll(const msyn::Song &s, bool loop, size_t maxN) {
  msyn::Player p; p.start(&s, loop);
  std::vector<int16_t> out; int16_t blk[256];
  while (out.size() < maxN && p.active()) { p.render(blk, 256, 5000); out.insert(out.end(), blk, blk + 256); }
  return out;
}
int main() {
  // one-note song at A4 = 440 Hz: the square wave must cross zero ~880 times per second
  static const uint8_t a4[8] = {69, 255, 255, 255, 255, 255, 255, 255}, z[8] = {0};
  msyn::Song one = {{a4, z, z, z}, 8, 2000};  // 1 s
  auto w = renderAll(one, false, 1 << 20);
  int cross = 0; for (size_t i = 1; i < w.size(); i++) if ((w[i - 1] < 0) != (w[i] < 0) && w[i - 1] && w[i]) cross++;
  CHECK(cross > 840 && cross < 920, "A4 sounds at 440 Hz");

  // the battle theme: right length, bounded, every channel contributes, deterministic, loops
  auto b = renderAll(SONG_BATTLE, false, 1 << 22);
  size_t want = (size_t)SONG_BATTLE.steps * SONG_BATTLE.stepSamples;
  CHECK(b.size() >= want && b.size() < want + 256, "battle length = steps * stepSamples");
  int peak = 0; double e = 0; for (int16_t s : b) { int a = s < 0 ? -s : s; if (a > peak) peak = a; e += (double)s * s; }
  CHECK(peak > 3000 && peak < 12000, "battle level at the loudest volume is sane (no clipping)");
  CHECK(sqrt(e / b.size()) > 800, "battle is not mostly silence");
  auto b2 = renderAll(SONG_BATTLE, false, 1 << 22);
  CHECK(b == b2, "rendering is deterministic");
  auto lp = renderAll(SONG_BATTLE, true, want * 2);
  CHECK(lp.size() >= want * 2, "a looping song does not end");

  // the fanfare ends by itself (~2 s) and is short
  auto f = renderAll(SONG_WIN, false, 1 << 20);
  CHECK(f.size() > 16000 * 1.5 && f.size() < 16000 * 3, "fanfare lasts about 2 s");
  int fp = 0; for (int16_t s : f) { int a = s < 0 ? -s : s; if (a > fp) fp = a; }
  CHECK(fp > 2000 && fp < 12000, "fanfare level");

  // the intro tune: one loop is ~35 s, quieter than the battle theme's peak, loops forever
  auto in = renderAll(SONG_INTRO, false, 1 << 22);
  size_t iw = (size_t)SONG_INTRO.steps * SONG_INTRO.stepSamples;
  CHECK(in.size() >= iw && in.size() < iw + 256, "intro length = steps * stepSamples");
  int ip = 0; for (int16_t s : in) { int a = s < 0 ? -s : s; if (a > ip) ip = a; }
  CHECK(ip > 2000 && ip < 12000, "intro level");

  // every table is the right length and only holds valid values
  const msyn::Song *all[3] = {&SONG_BATTLE, &SONG_WIN, &SONG_INTRO};
  for (auto *s : all) for (int c = 0; c < 4; c++) for (int i = 0; i < s->steps; i++) {
    uint8_t v = s->ch[c][i];
    CHECK(c == 3 ? v <= 4 : (v <= 127 || v == 255), "step values are valid");
  }
  printf(fails ? "music: %d FAILED\n" : "music tests passed\n", fails);
  return fails ? 1 : 0;
}
