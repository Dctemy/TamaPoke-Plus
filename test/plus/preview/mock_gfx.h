// mock_gfx.h - PC stand-in for the subset of Arduino_GFX used by battle_ui.
// Same method names/signatures, backed by an RGB565 framebuffer you can save as BMP.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <vector>

class Arduino_GFX {
 public:
  Arduino_GFX(int w, int h) : w_(w), h_(h), fb_(w * h, 0) {}
  int16_t width() const { return w_; }
  int16_t height() const { return h_; }
  void fillScreen(uint16_t c) { for (auto& p : fb_) p = c; }
  void drawPixel(int16_t x, int16_t y, uint16_t c) { if (x >= 0 && y >= 0 && x < w_ && y < h_) fb_[y * w_ + x] = c; }
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) drawPixel(i, j, c);
  }
  void fillCircle(int16_t cx, int16_t cy, int16_t r, uint16_t c) {
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r) drawPixel(cx + i, cy + j, c);
  }
  void fillRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (inRound(i, j, w, h, r)) drawPixel(x + i, y + j, c);
  }
  void drawRoundRect(int16_t x, int16_t y, int16_t w, int16_t h, int16_t r, uint16_t c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
      if (inRound(i, j, w, h, r) && !(inRound(i - 1, j, w - 2, h, r) && inRound(i, j - 1, w, h - 2, r) &&
                                      inRound(i + 1, j, w + 2, h, r + 1) ) ) drawPixel(x + i, y + j, c);
  }
  void setCursor(int16_t x, int16_t y) { cx_ = x; cy_ = y; }
  void setTextColor(uint16_t c) { tc_ = c; }
  void setTextSize(uint8_t s) { ts_ = s; }
  size_t print(const char* s) {
    for (; *s; s++) { glyph(*s); cx_ += 6 * ts_; }
    return strlen(s);
  }
  // Writes a 24-bit BMP; pixels outside the round panel are blacked out like the real glass.
  void saveBmp(const char* path) const {
    FILE* f = fopen(path, "wb"); if (!f) return;
    uint32_t sz = 54 + w_ * h_ * 3; uint8_t hd[54] = {'B', 'M'};
    memcpy(hd + 2, &sz, 4); uint32_t off = 54; memcpy(hd + 10, &off, 4);
    uint32_t dib = 40; memcpy(hd + 14, &dib, 4); int32_t w = w_, h = h_; memcpy(hd + 18, &w, 4); memcpy(hd + 22, &h, 4);
    uint16_t pl = 1, bp = 24; memcpy(hd + 26, &pl, 2); memcpy(hd + 28, &bp, 2);
    fwrite(hd, 1, 54, f);
    std::vector<uint8_t> row(w_ * 3);   // 466*3 = 1398, pad to 4
    int pad = (4 - (w_ * 3) % 4) % 4;
    for (int y = h_ - 1; y >= 0; y--) {
      for (int x = 0; x < w_; x++) {
        uint16_t p = fb_[y * w_ + x]; float dx = x - (w_ - 1) / 2.0f, dy = y - (h_ - 1) / 2.0f;
        bool in = dx * dx + dy * dy <= (w_ / 2.0f) * (w_ / 2.0f);
        row[x * 3 + 2] = in ? ((p >> 11) & 31) * 255 / 31 : 0;
        row[x * 3 + 1] = in ? ((p >> 5) & 63) * 255 / 63 : 0;
        row[x * 3 + 0] = in ? (p & 31) * 255 / 31 : 0;
      }
      fwrite(row.data(), 1, w_ * 3, f); for (int i = 0; i < pad; i++) fputc(0, f);
    }
    fclose(f);
  }
 private:
  int w_, h_; std::vector<uint16_t> fb_;
  int cx_ = 0, cy_ = 0; uint16_t tc_ = 0xFFFF; uint8_t ts_ = 1;
  static bool inRound(int i, int j, int w, int h, int r) {
    if (i < 0 || j < 0 || i >= w || j >= h) return false;
    int ox = i < r ? r - i : (i >= w - r ? i - (w - r - 1) : 0);
    int oy = j < r ? r - j : (j >= h - r ? j - (h - r - 1) : 0);
    return ox * ox + oy * oy <= r * r;
  }
  void glyph(char ch) {
    // classic 5x7 font, columns, bit0 = top row (preview only)
    static const char* chars = " !'(),-./0123456789:?+%ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz<>*&";
    static const uint8_t g[][5] = {
      {0,0,0,0,0},{0,0,0x5F,0,0},{0,5,3,0,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{0,0x50,0x30,0,0},
      {8,8,8,8,8},{0,0x60,0x60,0,0},{0x20,0x10,8,4,2},
      {0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},{0x72,0x49,0x49,0x49,0x46},{0x21,0x41,0x49,0x4D,0x33},
      {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x31},{0x41,0x21,0x11,9,7},
      {0x36,0x49,0x49,0x49,0x36},{0x46,0x49,0x49,0x29,0x1E},{0,0x36,0x36,0,0},{2,1,0x51,9,6},{8,8,0x3E,8,8},
      {0x23,0x13,8,0x64,0x62},
      {0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x41,0x3E},
      {0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},{0x3E,0x41,0x41,0x51,0x73},{0x7F,8,8,8,0x7F},{0,0x41,0x7F,0x41,0},
      {0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,2,0x1C,2,0x7F},
      {0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},
      {0x26,0x49,0x49,0x49,0x32},{3,1,0x7F,1,3},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},
      {0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},{3,4,0x78,4,3},{0x61,0x59,0x49,0x4D,0x43},
      {0x20,0x54,0x54,0x54,0x78},{0x7F,0x48,0x44,0x44,0x38},{0x38,0x44,0x44,0x44,0x28},{0x38,0x44,0x44,0x48,0x7F},
      {0x38,0x54,0x54,0x54,0x18},{8,0x7E,9,1,2},{8,0x14,0x54,0x54,0x3C},{0x7F,8,4,4,0x78},{0,0x44,0x7D,0x40,0},
      {0x20,0x40,0x44,0x3D,0},{0x7F,0x10,0x28,0x44,0},{0,0x41,0x7F,0x40,0},{0x7C,4,0x18,4,0x78},{0x7C,8,4,4,0x78},
      {0x38,0x44,0x44,0x44,0x38},{0x7C,0x14,0x14,0x14,8},{8,0x14,0x14,0x18,0x7C},{0x7C,8,4,4,8},{0x48,0x54,0x54,0x54,0x20},
      {4,0x3F,0x44,0x40,0x20},{0x3C,0x40,0x40,0x20,0x7C},{0x1C,0x20,0x40,0x20,0x1C},{0x3C,0x40,0x30,0x40,0x3C},
      {0x44,0x28,0x10,0x28,0x44},{0x0C,0x50,0x50,0x50,0x3C},{0x44,0x64,0x54,0x4C,0x44},
      {8,0x14,0x22,0x41,0},{0x41,0x22,0x14,8,0},{0x14,8,0x3E,8,0x14},{0x36,0x49,0x55,0x22,0x50}};
    const char* p = strchr(chars, ch);
    int idx = (p && ch) ? (int)(p - chars) : 0;
    for (int c = 0; c < 5; c++) for (int r = 0; r < 7; r++)
      if ((g[idx][c] >> r) & 1) fillRect(cx_ + c * ts_, cy_ + r * ts_, ts_, ts_, tc_);
  }
};
