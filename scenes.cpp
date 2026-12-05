#include "scenes.h"
#include "Arduino_GFX_Library.h"
#include <math.h>
#include <initializer_list>

namespace scn {
namespace {

constexpr int W = 466, H = 466, HOR = 232, Q = 5;

struct C { int r, g, b; };

Arduino_GFX* G;
int gTint;         // 0..16 night darkening
uint32_t gT;       // animation step (300 ms each, ~3 fps)
float gPh;         // 0..1 over a 16 step loop

uint16_t col(C c) {
  int r = c.r + ((0x0c - c.r) * gTint) / 16;
  int g = c.g + ((0x14 - c.g) * gTint) / 16;
  int b = c.b + ((0x2a - c.b) * gTint) / 16;
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
C mixc(C a, C b, float t) {
  return { a.r + (int)((b.r - a.r) * t), a.g + (int)((b.g - a.g) * t), a.b + (int)((b.b - a.b) * t) };
}
int rnd(int i, int m) {
  uint32_t x = (uint32_t)i * 2654435761u;
  x ^= x >> 15; x *= 2246822519u; x ^= x >> 13;
  return (int)(x % (uint32_t)m);
}

// rectangle snapped to the 5 px grid
void R(int x, int y, int w, int h, C c) {
  int x1 = x + w, y1 = y + h;
  if (x < 0) x = 0;
  if (y < 0) y = 0;
  if (x1 > W + 4) x1 = W + 4;
  if (y1 > H + 4) y1 = H + 4;
  if (x1 <= x || y1 <= y) return;
  int a = x / Q, b = y / Q, c1 = (x1 + 2) / Q, d = (y1 + 2) / Q;
  if (c1 <= a) c1 = a + 1;
  if (d <= b) d = b + 1;
  G->fillRect(a * Q, b * Q, (c1 - a) * Q, (d - b) * Q, col(c));
}
void P(int x, int y, C c, int s = Q) { R(x, y, s, s, c); }

void oval(int cx, int cy, int rx, int ry, C c) {
  if (rx < 1 || ry < 1) return;
  for (int y = ((cy - ry) / Q) * Q; y < cy + ry; y += Q) {
    float dy = (y + 2.5f - cy) / ry;
    if (dy * dy >= 1) continue;
    float dx = rx * sqrtf(1 - dy * dy);
    R((int)(cx - dx), y, (int)(2 * dx), Q, c);
  }
}
void disc(int cx, int cy, int r, C c) { oval(cx, cy, r, r, c); }

void tri3(float x0, float y0, float x1, float y1, float x2, float y2, C c) {
  float ys[3] = { y0, y1, y2 }, xs[3] = { x0, x1, x2 };
  float lo = fminf(y0, fminf(y1, y2)), hi = fmaxf(y0, fmaxf(y1, y2));
  for (int y = ((int)lo / Q) * Q; y < hi; y += Q) {
    float yc = y + 2.5f, mn = 1e9f, mx = -1e9f;
    for (int i = 0; i < 3; i++) {
      int j = (i + 1) % 3;
      float ya = ys[i], yb = ys[j];
      if ((yc < fminf(ya, yb)) || (yc > fmaxf(ya, yb)) || ya == yb) continue;
      float x = xs[i] + (xs[j] - xs[i]) * (yc - ya) / (yb - ya);
      if (x < mn) mn = x;
      if (x > mx) mx = x;
    }
    if (mx >= mn) R((int)mn, y, (int)(mx - mn), Q, c);
  }
}
void tri(int cx, int top, int base, int w, C c) { tri3(cx, top, cx - w, base, cx + w, base, c); }

void line(int x0, int y0, int x1, int y1, C c) {
  int n = (int)fmaxf(fabsf((float)(x1 - x0)), fabsf((float)(y1 - y0))) / Q + 1;
  for (int i = 0; i <= n; i++) P(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, c);
}

void sky(C top, C bot) {
  for (int y = 0; y < HOR; y += 10) R(0, y, W, 10, mixc(top, bot, (float)((y / 40) * 40) / HOR));
}
C skyAt(C top, C bot, int y) { return mixc(top, bot, (float)((y / 40) * 40) / HOR); }
void ground(C c, C hill) { R(0, HOR, W, H - HOR, c); R(0, HOR - 14, W, 60, hill); }
void groundL(C c) { ground(c, mixc(c, { 255, 255, 255 }, 3.0f / 16)); }
void cloud(int cx, int cy, C c = { 255, 255, 255 }) {
  disc(cx, cy, 16, c); disc(cx + 18, cy + 3, 13, c); disc(cx - 15, cy + 4, 12, c);
}
const C SKY_T = { 0x8f, 0xc8, 0xea }, SKY_B = { 0xdc, 0xee, 0xe6 }, SUN = { 0xff, 0xe7, 0x9f };

// ---------------------------------------------------------------- scenes
void forest() {
  sky(SKY_T, SKY_B);
  disc(360, 84, 26, SUN);
  cloud(110, 72);
  groundL({ 0x4f, 0x8a, 0x55 });
  for (int row = 0; row < 2; row++) {
    C dk = row ? C{ 0x3b, 0x7c, 0x4c } : C{ 0x2f, 0x6a, 0x45 };
    int off = row ? 24 : 0, h = row ? 56 : 70;
    for (int tx = -10 + off; tx < W + 30; tx += 48) {
      tri(tx, HOR - h, HOR + 4, 22, dk);
      tri(tx, HOR - h - 26, HOR - h + 22, 16, dk);
    }
  }
  for (int i = 0; i < 8; i++) {  // falling leaves
    int x = (int)(rnd(i, W) + gT * 7 + sinf(gT * 0.5f + i) * 14) % W;
    int y = (rnd(i + 50, 230) + gT * 14) % 230 + 40;
    P(x, y, (i & 1) ? C{ 0xd8, 0xa0, 0x4a } : C{ 0x9a, 0xc8, 0x5a });
  }
}

void volcano() {
  C top = { 0xc7, 0x5a, 0x4a }, bot = { 0xf0, 0xae, 0x64 };
  sky(top, bot);
  disc(85, 95, 25, { 0xff, 0xf1, 0xc8 });
  tri3(233, 70, 78, HOR + 4, 388, HOR + 4, { 0x6e, 0x44, 0x40 });
  tri3(233, 70, 300, HOR + 4, 388, HOR + 4, { 0x5a, 0x38, 0x36 });
  oval(233, 76, 33, 12, { 0xff, 0x8a, 0x3a });
  tri3(233, 92, 226, HOR, 240, HOR, { 0xff, 0x9b, 0x3a });
  groundL({ 0x8a, 0x55, 0x44 });
  C lava = ((gT / 2) & 1) ? C{ 0xff, 0xd0, 0x6a } : C{ 0xff, 0x9b, 0x3a };
  const int cr[5][2] = { { 90, 262 }, { 170, 290 }, { 300, 276 }, { 380, 300 }, { 240, 320 } };
  for (auto& c : cr) R(c[0], c[1], 25, 5, lava);
  for (int i = 0; i < 5; i++) {  // smoke puffs
    float f = fmodf(gPh + i / 5.0f, 1.0f);
    P((int)(233 + sinf(f * 9 + i) * 20), (int)(80 - f * 70), f < .7f ? C{ 0x9a, 0x80, 0x80 } : C{ 0xb8, 0xa0, 0xa0 }, f < .5f ? 10 : 5);
  }
  for (int i = 0; i < 6; i++) {  // embers
    float f = fmodf(gPh * 1.5f + i / 6.0f, 1.0f);
    P((int)(205 + i * 10 + sinf((float)i) * 5), (int)(HOR - f * 150), { 0xff, 0xc0, 0x4a });
  }
}

void lake() {
  sky(SKY_T, SKY_B);
  disc(86, 66, 26, SUN);
  cloud(300, 70);
  cloud(100, 100);
  const int hl[3][3] = { { 80, 90, 40 }, { 360, 110, 50 }, { 220, 70, 28 } };
  for (auto& h : hl) tri(h[0], HOR - h[2], HOR, h[1], { 0x7a, 0xa8, 0xa0 });
  C water = { 0x4f, 0x96, 0xc4 };
  R(0, HOR, W, 68, water);
  const int gl[5][3] = { { 60, 244, 50 }, { 300, 252, 60 }, { 180, 268, 70 }, { 370, 280, 40 }, { 90, 290, 60 } };
  for (int i = 0; i < 5; i++) {
    int xx = gl[i][0] + (int)(sinf(gPh * 6.283f + i) * 10);
    if ((gT + i) % 6 < 3) R(xx, gl[i][1], gl[i][2], 5, { 0xe8, 0xf8, 0xff });
  }
  for (int k = 0; k < 3; k++) {  // ripples
    float rr = fmodf(gPh + k / 3.0f, 1.0f) * 40;
    oval(340, 262, (int)rr, (int)(rr / 3) + 2, { 0xbf, 0xe6, 0xf5 });
    oval(340, 262, (int)rr - 5, (int)(rr / 3) - 3, water);
  }
  R(0, 300, W, H - 300, { 0xdc, 0xca, 0x94 });
  R(0, 292, W, 38, { 0xe6, 0xd6, 0xa6 });
}

void electric() {
  sky({ 0x5a, 0x62, 0x7e }, { 0xc8, 0xc0, 0x8a });
  cloud(120, 64, { 0x8a, 0x90, 0xa8 });
  cloud(330, 50, { 0x8a, 0x90, 0xa8 });
  cloud(230, 86, { 0x9a, 0xa0, 0xb4 });
  static const int dxs[4] = { 0, -35, 30, -15 };
  int dx = dxs[(gT / 4) & 3];
  C bolt = (gT & 1) ? C{ 0xff, 0xf0, 0x80 } : C{ 0xff, 0xe0, 0x4a };
  tri3(250 + dx, 92, 222 + dx, 150, 242 + dx, 150, bolt);
  tri3(250 + dx, 92, 266 + dx, 92, 242 + dx, 150, bolt);
  tri3(242 + dx, 150, 226 + dx, 206, 272 + dx, 134, bolt);
  tri3(242 + dx, 150, 272 + dx, 134, 250 + dx, 134, bolt);
  groundL({ 0x96, 0xaa, 0x5a });
  for (int x : { 70, 380 }) {
    C pole = { 0x4a, 0x4a, 0x5a };
    R(x - 3, HOR - 70, 6, 70, pole);
    R(x - 22, HOR - 58, 44, 6, pole);
    R(x - 16, HOR - 40, 32, 5, pole);
  }
  for (int i = 0; i < 6; i++) {  // rain streaks
    int y = (int)(fmodf(gPh * 2 + i / 6.0f, 1.0f) * HOR);
    P((i * 83 + 40) % W, y, { 0xb8, 0xc8, 0xe8 });
  }
}

void rock() {
  sky({ 0xe8, 0xb0, 0x7a }, { 0xf4, 0xdc, 0xb0 });
  disc(359, 85, 25, { 0xff, 0xf1, 0xc8 });
  const int ms[3][3] = { { 70, 60, 70 }, { 380, 70, 90 }, { 230, 50, 46 } };
  for (auto& m : ms) {
    int x = m[0], w = m[1], h = m[2];
    R(x - w, HOR - h, 2 * w, h, { 0xb0, 0x70, 0x50 });
    R(x - w, HOR - h, 2 * w, 8, { 0xc8, 0x8a, 0x62 });
    R(x - w + 14, HOR - h - 14, 2 * w - 28, 14, { 0xb0, 0x70, 0x50 });
  }
  C g = { 0xc8, 0xa2, 0x6e };
  groundL(g);
  const int st[3][3] = { { 110, 290, 10 }, { 340, 300, 12 }, { 230, 330, 8 } };
  for (auto& s : st) oval(s[0], s[1], s[2], s[2] / 2, { 0x96, 0x78, 0x56 });
  for (int i = 0; i < 5; i++) {  // dust
    float f = fmodf(gPh + i / 5.0f, 1.0f);
    P((int)(f * W), (int)(HOR + 60 + sinf(f * 20 + i) * 6 + i * 14), { 0xe0, 0xc0, 0x90 });
  }
  int x = (int)((gT * 36) % (W + 60)) - 30;  // tumbleweed
  int y = HOR + 40 - (int)(fabsf(sinf(gT * 1.2f)) * 16);
  oval(x, y, 12, 12, { 0x96, 0x6e, 0x46 });
  oval(x, y, 7, 7, g);
}

void ice() {
  sky({ 0xb0, 0xd4, 0xf0 }, { 0xee, 0xf6, 0xfc });
  const int pk[3][3] = { { 110, HOR - 110, 90 }, { 330, HOR - 90, 100 }, { 220, HOR - 60, 70 } };
  for (auto& p : pk) {
    tri(p[0], p[1], HOR, p[2], { 0xc4, 0xdc, 0xf0 });
    tri3(p[0], p[1], p[0] - p[2] / 3, p[1] + p[2] / 2, p[0] + p[2] / 3, p[1] + p[2] / 2, { 255, 255, 255 });
  }
  ground({ 0xe6, 0xee, 0xf5 }, { 0xf6, 0xfa, 0xff });
  for (int i = 0; i < 24; i++) {  // snow
    int x = (int)(rnd(i, W) + sinf(gT * 0.4f + i) * 8 + W) % W;
    int y = (rnd(i + 40, 360) + gT * 20) % 360;
    P(x, y, { 255, 255, 255 });
  }
}

void psychic() {
  sky({ 0x9a, 0x78, 0xc8 }, { 0xf2, 0xc4, 0xe2 });
  disc(233, 83, 33, { 0xff, 0xe8, 0xf8 });
  const int cr[4][3] = { { 90, HOR - 90, 26 }, { 150, HOR - 60, 18 }, { 340, HOR - 100, 28 }, { 400, HOR - 56, 18 } };
  for (auto& c : cr) {
    tri(c[0], c[1], HOR, c[2], { 0xd8, 0xb8, 0xf0 });
    tri3(c[0], c[1], c[0] - c[2] / 2, HOR, c[0], HOR, { 0xf4, 0xe0, 0xff });
  }
  ground({ 0xb4, 0x98, 0xd8 }, { 0xc0, 0xa6, 0xe0 });
  const int sp[6][2] = { { 60, 130 }, { 400, 150 }, { 300, 80 }, { 150, 100 }, { 90, 60 }, { 380, 60 } };
  static const int ss[4] = { 0, 5, 10, 5 };
  for (int i = 0; i < 6; i++) {  // twinkle
    int s = ss[(gT / 2 + i) & 3];
    R(sp[i][0] - s, sp[i][1], 2 * s + 5, 5, { 255, 255, 255 });
    R(sp[i][0], sp[i][1] - s, 5, 2 * s + 5, { 255, 255, 255 });
  }
  for (int i = 0; i < 4; i++) P(100 + i * 90, (int)(300 - fmodf(gPh + i / 4.0f, 1.0f) * 120), { 0xf0, 0xd8, 0xff });
}

void ghost() {
  C top = { 0x14, 0x16, 0x30 }, bot = { 0x38, 0x32, 0x5c };
  sky(top, bot);
  disc(350, 84, 40, { 0xe8, 0xe4, 0xf8 });
  disc(365, 75, 35, skyAt(top, bot, 75));
  const int stars[5][2] = { { 60, 60 }, { 130, 110 }, { 200, 50 }, { 260, 90 }, { 420, 170 } };
  for (int i = 0; i < 5; i++)
    if ((gT + i * 3) % 10 < 5) P(stars[i][0], stars[i][1], { 255, 255, 255 });
  ground({ 0x2c, 0x2c, 0x48 }, { 0x34, 0x34, 0x54 });
  C tree = { 0x12, 0x12, 0x20 };
  for (int x : { 70, 380 }) {
    R(x - 3, HOR - 70, 6, 70, tree);
    line(x, HOR - 40, x - 26, HOR - 64, tree);
    line(x, HOR - 50, x + 24, HOR - 76, tree);
  }
  R(0, HOR - 10, W, 18, { 0x5a, 0x58, 0x80 });
  for (int x : { 150, 300 }) { R(x, HOR + 2, 20, 20, { 0x4a, 0x4a, 0x66 }); disc(x + 10, HOR + 2, 10, { 0x4a, 0x4a, 0x66 }); }
  for (int k = 0; k < 3; k++) {  // drifting mist
    int x = (int)((gT * 10 + k * 170) % (W + 160)) - 80;
    R(x, HOR - 4 + k * 8, 110, 12, { 0x6a, 0x68, 0x90 });
  }
  int wy = 130 + (int)(sinf(gPh * 6.283f) * 16);  // wisp
  disc(370, wy + 12, 12, { 0xb8, 0xf0, 0xd8 });
  P(367, wy + 6, { 0x1c, 0x1e, 0x3a });
}

void poison() {
  sky({ 0x84, 0x72, 0xa0 }, { 0xc4, 0xb4, 0x92 });
  cloud(100, 80, { 0xa0, 0x90, 0xb0 });
  cloud(330, 64, { 0xa0, 0x90, 0xb0 });
  C tr = { 0x3a, 0x30, 0x40 };
  R(87, HOR - 80, 6, 80, tr);
  line(90, HOR - 50, 60, HOR - 76, tr);
  line(90, HOR - 60, 116, HOR - 84, tr);
  groundL({ 0x6a, 0x5a, 0x7a });
  const int pl[3][3] = { { 120, 270, 70 }, { 320, 290, 80 }, { 230, 330, 60 } };
  for (auto& p : pl) { oval(p[0], p[1], p[2] / 2, 9, { 0x9a, 0x4a, 0xb8 }); oval(p[0], p[1], p[2] / 2 - 8, 5, { 0xb4, 0x6a, 0xd0 }); }
  const int bb[4][2] = { { 150, 270 }, { 340, 290 }, { 230, 330 }, { 120, 285 } };
  for (int i = 0; i < 4; i++) disc(bb[i][0], bb[i][1] - (int)(fmodf(gPh + i / 4.0f, 1.0f) * 60), 5, { 0xd8, 0xa8, 0xe8 });
  for (int i = 0; i < 3; i++) R((int)((gT * 6 + i * 160) % W), HOR - 30 + i * 10, 80, 8, { 0x84, 0x78, 0x98 });
}

void flying() {
  sky({ 0x5a, 0x98, 0xd8 }, { 0xd8, 0xec, 0xfa });
  const int cy[5] = { 70, 96, 52, 176, 190 };
  for (int i = 0; i < 5; i++) cloud((int)((gT * (5 + i * 2) + i * 97) % (W + 120)) - 60, cy[i]);
  C cl = { 0x8a, 0x90, 0x98 };
  R(0, HOR - 30, 120, 30, cl);
  tri3(120, HOR - 30, 150, HOR, 120, HOR, cl);
  R(350, HOR - 60, 120, 60, cl);
  tri3(350, HOR - 60, 326, HOR, 350, HOR, cl);
  groundL({ 0x9a, 0xc0, 0x9c });
  int bx = (int)((gT * 28) % (W + 60)) - 30, by = 150 + (int)(sinf(gT * 0.8f) * 6), wing = (gT & 1) ? -8 : 8;
  C bk = { 0x2a, 0x2a, 0x36 };
  line(bx - 20, by + wing, bx, by, bk);
  line(bx, by, bx + 20, by + wing, bk);
}

void fighting() {
  sky({ 0xe6, 0xd8, 0xc8 }, { 0xf4, 0xec, 0xdc });
  for (int x : { 60, 160, 306, 406 }) { R(x - 12, HOR - 100, 24, 100, { 0xb8, 0xb0, 0xa8 }); R(x - 18, HOR - 110, 36, 10, { 0xd0, 0xc8, 0xc0 }); }
  C red = { 0xc8, 0x50, 0x40 };
  R(40, HOR - 130, 386, 18, red);
  for (int k = 0; k < 8; k++) if ((k + gT) % 4 < 2) R(40 + k * 48, HOR - 112, 48, 5, red);  // flutter
  ground({ 0xa8, 0x9c, 0x90 }, { 0xb8, 0xac, 0xa0 });
  R(90, HOR + 70, 286, 5, red);
  for (int i = 0; i < 4; i++) {
    float f = fmodf(gPh + i / 4.0f, 1.0f);
    P(120 + i * 70, (int)(HOR + 100 - f * 30), f < .7f ? C{ 0xd8, 0xcc, 0xc0 } : C{ 0xa8, 0x9c, 0x90 });
  }
}

void normal() {
  sky(SKY_T, SKY_B);
  disc(360, 84, 26, SUN);
  cloud(110, 72);
  cloud(300, 104);
  groundL({ 0x7e, 0xc0, 0x7f });
  const int fl[4][2] = { { 90, 260 }, { 180, 300 }, { 300, 270 }, { 380, 312 } };
  for (int i = 0; i < 4; i++) {
    int sx = (int)(sinf(gPh * 6.283f + i) * 5);
    P(fl[i][0] + sx, fl[i][1], { 255, 255, 255 });
    P(fl[i][0] + sx + 8, fl[i][1] + 2, { 0xff, 0xd9, 0x5e });
  }
  int bx = (int)((gT * 18) % (W + 40)) - 20, by = 130 + (int)(sinf(gT * 0.7f) * 16), w = (gT & 1) ? 5 : 0;
  P(bx, by, { 0xff, 0x8a, 0xb0 });
  P(bx - 8, by - w, { 0xff, 0xc0, 0xd0 });
  P(bx + 8, by - w, { 0xff, 0xc0, 0xd0 });
}

typedef void (*SceneFn)();
const SceneFn SCENES[12] = { forest, volcano, lake, electric, rock, ice, psychic, ghost, poison, flying, fighting, normal };
//                             type: 0 nrm fir wat ele gra ice fig poi gro fly psy bug roc gho dra ste dar
const uint8_t TYPE_SCENE[17] = { 11, 1, 2, 3, 0, 5, 10, 8, 4, 9, 6, 0, 4, 7, 9, 10, 7 };

}  // namespace

uint8_t forType(uint8_t type) { return TYPE_SCENE[type < 17 ? type : 0]; }

const char* name(uint8_t s) {
  static const char* const N[12] = { "FOREST", "VOLCANO", "LAKE", "STORM", "CANYON", "ICE", "CRYSTAL", "GHOST", "SWAMP", "SKY", "ARENA", "MEADOW" };
  return N[s < 12 ? s : 11];
}

void draw(Arduino_GFX* g, uint8_t type, uint32_t now, bool night) { drawScene(g, forType(type), now, night); }

void drawScene(Arduino_GFX* g, uint8_t s, uint32_t now, bool night) {
  G = g;
  gT = now / 300;
  gPh = (gT % 16) / 16.0f;
  if (s >= 12) s = 11;
  gTint = night ? (s == 7 ? 4 : 9) : 0;
  if (s == 7 && !night) gTint = 0;
  SCENES[s]();
  if (night && s != 7)  // a few stars
    for (int i = 0; i < 7; i++) P(rnd(i, W), rnd(i + 9, 170), { 255, 255, 255 });
}

}  // namespace scn
