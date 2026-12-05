// Renders the songs to WAV files you can listen to:  g++ -std=c++17 -O1 test/plus/render_music.cpp -o render_music && ./render_music outdir
#include "../../songs.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <string>
#include <vector>
static void wav(const char *path, const std::vector<int16_t> &d) {
  FILE *f = fopen(path, "wb"); if (!f) return;
  uint32_t n = (uint32_t)d.size() * 2, sr = 16000, br = sr * 2, riff = 36 + n, fmt = 16; uint16_t pcm = 1, ch = 1, ba = 2, bits = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f);
  fwrite(&pcm, 2, 1, f); fwrite(&ch, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f); fwrite(d.data(), 2, d.size(), f); fclose(f);
}
static std::vector<int16_t> render(const msyn::Song &s, int loops) {
  msyn::Player p; p.start(&s, loops > 1); std::vector<int16_t> o; int16_t b[256];
  size_t want = (size_t)s.steps * s.stepSamples * loops;
  while (o.size() < want && p.active()) { p.render(b, 256, 5000); o.insert(o.end(), b, b + 256); }
  return o;
}
int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : ".";
  wav((dir + "/battle_theme.wav").c_str(), render(SONG_BATTLE, 2));
  wav((dir + "/victory_fanfare.wav").c_str(), render(SONG_WIN, 1));
  wav((dir + "/intro_tune.wav").c_str(), render(SONG_INTRO, 1));
  puts("wrote battle_theme.wav, victory_fanfare.wav and intro_tune.wav");
}
