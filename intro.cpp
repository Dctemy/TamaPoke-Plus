#include "intro.h"
#include "pixel_art.h"
#include "menu_look.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace intro {
using namespace ml;

namespace {
// dialogue: at most ~60 characters per line so it fits the 3-line box. {NAME} = player, {MON} = chosen starter
const char* const kTalk[] = {
  "Hello there! Welcome to the world of TAMAPOKE!",
  "My name is TAMAPOKE. Everyone calls me the Professor!",
  "This world is full of creatures called POKEMON.",
  "They grow best when people care for them.",
  "Walk with them, train them and battle side by side.",
  "That is how true friendships are made!",
  "Now tell me about you. What is your name?",
};
const char* const kNamed[] = {
  "So your name is {NAME}!",
  "What a fine name for a trainer!",
  "Now choose your very first partner.",
  "Pick an EGG from the table!",
};
const char* const kChoose[] = {"Pick an EGG from the table!"};
const char* const kConfirm[] = {"Take {MON}?"};
const char* const kFarewell[] = {
  "{MON} it is! Great choice!",
  "Take good care of it, {NAME}.",
  "Your adventure starts NOW!",
};
struct Rect { int x, y, w, h; };
const Rect kBox{84, 308, 298, 90};
const Rect kYes{108, 312, 110, 46}, kNo{248, 312, 110, 46};
int ballX(int i) { return 233 + (i - 1) * 100; }
constexpr int kBallY = 212, kBallR = 42, kTableY = 268;

void upper(char* s) { for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 32); }
}  // namespace

int Intro::lineCount(Step s) {
  switch (s) {
    case ST_TALK: return (int)(sizeof kTalk / sizeof *kTalk);
    case ST_NAMED: return (int)(sizeof kNamed / sizeof *kNamed);
    case ST_CHOOSE: return 1;
    case ST_CONFIRM: return 1;
    case ST_FAREWELL: return (int)(sizeof kFarewell / sizeof *kFarewell);
    default: return 0;
  }
}
const char* Intro::lineText(Step s, int i) {
  switch (s) {
    case ST_TALK: return kTalk[i];
    case ST_NAMED: return kNamed[i];
    case ST_CHOOSE: return kChoose[0];
    case ST_CONFIRM: return kConfirm[0];
    case ST_FAREWELL: return kFarewell[i];
    default: return "";
  }
}

void Intro::begin(uint32_t now, const int16_t dex[kStarters], const char* const names[kStarters]) {
  for (int i = 0; i < kStarters; i++) {
    dex_[i] = dex[i];
    snprintf(mon_[i], sizeof mon_[i], "%s", names[i]);
    upper(mon_[i]);
  }
  choice_ = -1; asked_ = false; cue_ = CUE_NONE;
  startedAt_ = now;
  snprintf(name_, sizeof name_, "TRAINER");
  enter(now, ST_TALK);
}

void Intro::setLine(uint32_t now) {
  const char* src = lineText(step_, idx_);
  char out[96]; size_t o = 0;
  for (const char* p = src; *p && o + 20 < sizeof out;) {
    if (!strncmp(p, "{NAME}", 6)) { o += (size_t)snprintf(out + o, sizeof out - o, "%s", name_); p += 6; }
    else if (!strncmp(p, "{MON}", 5)) { o += (size_t)snprintf(out + o, sizeof out - o, "%s", choice_ >= 0 ? mon_[choice_] : "it"); p += 5; }
    else out[o++] = *p++;
  }
  out[o] = 0;
  snprintf(text_, sizeof text_, "%s", out);
  lineAt_ = now;
}

void Intro::enter(uint32_t now, Step s) {
  step_ = s; idx_ = 0; stepAt_ = now;
  if (s == ST_NAME) { asked_ = false; text_[0] = 0; return; }
  if (s == ST_DONE) { text_[0] = 0; return; }
  setLine(now);
}

int Intro::revealed(uint32_t now) const {
  int n = (int)((now - lineAt_) / 32);        // ~31 characters per second
  int len = (int)strlen(text_);
  return n > len ? len : n;
}

void Intro::advance(uint32_t now) {
  idx_++;
  if (idx_ < lineCount(step_)) { setLine(now); return; }
  switch (step_) {
    case ST_TALK: enter(now, ST_NAME); break;
    case ST_NAMED: enter(now, ST_CHOOSE); break;
    case ST_FAREWELL: enter(now, ST_DONE); break;
    default: break;
  }
}

void Intro::nameDone(uint32_t now, const char* name) {
  if (step_ != ST_NAME) return;
  snprintf(name_, sizeof name_, "%.12s", (name && name[0]) ? name : "TRAINER");
  upper(name_);
  enter(now, ST_NAMED);
}

void Intro::update(uint32_t) {}

void Intro::tap(uint32_t now, int x, int y) {
  switch (step_) {
    case ST_TALK: case ST_NAMED: case ST_FAREWELL: {
      int len = (int)strlen(text_);
      if (revealed(now) < len) { lineAt_ = now - (uint32_t)len * 32u; }      // first tap shows the whole line
      else { advance(now); cue_ = CUE_TAP; }
      break;
    }
    case ST_CHOOSE:
      for (int i = 0; i < kStarters; i++) {
        int dx = x - ballX(i), dy = y - kBallY;
        if (dx * dx + dy * dy <= (kBallR + 10) * (kBallR + 10)) { choice_ = i; enter(now, ST_CONFIRM); cue_ = CUE_PICK; return; }
      }
      break;
    case ST_CONFIRM:
      if (x >= kYes.x && x < kYes.x + kYes.w && y >= kYes.y && y < kYes.y + kYes.h) { enter(now, ST_FAREWELL); cue_ = CUE_CONFIRM; }
      else if (x >= kNo.x && x < kNo.x + kNo.w && y >= kNo.y && y < kNo.y + kNo.h) { choice_ = -1; enter(now, ST_CHOOSE); cue_ = CUE_TAP; }
      break;
    default: break;
  }
}

// pixel art, drawn with px:: like the species sprites
static const char* const kProf[24] = {
  "......ii.ii......",
  "....aacdcdcaa....",
  "...aidcdddcdia...",
  "..acdcdddddcdca..",
  "..addgddcddgdda..",
  ".acdbbcdbdcbbdca.",
  ".acgbbbbbbbbbgca.",
  ".acbbbbbbbbbbbca.",
  "agcbbddbbbddbbcga",
  "agcgbbbbbbbbbgcga",
  ".aigiiibbbiiigia.",
  "..aihehiiihehia..",
  "..acghabbbahgca..",
  "...lbbbbbbbbbl...",
  "...algbbgbbgla...",
  "..akjalggglajka..",
  ".jeejekjfjkejeej.",
  "abjeahejfjehaejba",
  "abbaajefffejaabba",
  ".aaakejfffjekaaa.",
  "...ameennneema...",
  "...anmmmmmmmna...",
  "...alla...alla...",
  "....aa.....aa....",
};
constexpr int kProfW = 17, kProfH = 24;
static const char* const kEgg[32] = {
  "................................",
  "................................",
  "................................",
  "................................",
  "................................",
  "................................",
  "................k...............",
  ".............kkkykkk............",
  "............kyyyyyyyk...........",
  "...........kyyyyyyyyyk..........",
  "..........kyyyyyyyyyyyk.........",
  ".........kyyggyyyyyyyyyk........",
  ".........kyyggyyyyyyyyyk........",
  "........kyyygyyyyyyyyyyYk.......",
  "........kyyyyyyyyyyyyyYYk.......",
  "........kyyyyyyyyyyyyyYYk.......",
  "........kyyyyyyyyyyggyYYk.......",
  "........kyyyyyyyyyyggyYYk.......",
  "........kyyyyyyyyyyygyYYk.......",
  "........kyyyyyyyyyyyyyYYk.......",
  "........kyyyyyyyyyyyyyYYk.......",
  "........kyyyyyyyyyyyyYYYk.......",
  ".........kyyyggyyyyyyYYk........",
  ".........kyyyggyyyyyYYYk........",
  "..........kyyyyyyyYYYYk.........",
  "...........kyyYYYYYYYk..........",
  "............kYYYYYYYk...........",
  ".............kkkYkkk............",
  "................k...............",
  "................................",
  "................................",
  "................................",
};

// ---------------------------------------------------------------------------------------------- drawing
namespace {
// Professor Tamapoke: the 17x24 pixel sprite supplied by the project owner. sc = pixel size, bob = pixels
void professor(Arduino_GFX* g, int cx, int y0, int sc, int bob) {
  auto pal = [](char c) -> uint16_t {
    switch (c) {
      case 'a': return rgb(0, 0, 0);       case 'b': return rgb(246, 205, 150);  case 'c': return rgb(122, 89, 53);
      case 'd': return rgb(180, 136, 56);  case 'e': return rgb(231, 222, 223);  case 'f': return rgb(15, 149, 119);
      case 'g': return rgb(221, 157, 83);  case 'h': return rgb(155, 145, 131);  case 'i': return rgb(68, 48, 29);
      case 'j': return rgb(113, 99, 100);  case 'k': return rgb(196, 177, 195);  case 'l': return rgb(126, 50, 42);
      case 'm': return rgb(90, 102, 40);   case 'n': return rgb(133, 152, 34);   default: return rgb(255, 0, 255);
    }
  };
  px::draw(g, kProf, kProfW, kProfH, cx - (kProfW * sc) / 2, y0 + bob, sc, pal);
}

// A starter egg (the same sprite as the pet's egg) in the colour of its type. dy lifts it for a little hop.
void egg(Arduino_GFX* g, int cx, int baseY, int sc, int i, int dy) {
  static const uint16_t main_[3] = {rgb(104, 200, 92), rgb(238, 84, 72), rgb(88, 156, 240)};
  static const uint16_t shade_[3] = {rgb(58, 146, 62), rgb(170, 42, 52), rgb(48, 100, 190)};
  uint16_t m = main_[i], d = shade_[i];
  auto pal = [&](char c) -> uint16_t {
    switch (c) { case 'k': return rgb(40, 36, 52); case 'y': return m; case 'Y': return d; case 'g': return rgb(250, 250, 240); default: return m; }
  };
  g->fillRoundRect(cx - 44, baseY - 8, 88, 12, 6, rgb(90, 58, 36));                  // shadow on the table
  px::draw(g, kEgg, 32, 32, cx - 16 * sc, baseY - 29 * sc - dy, sc, pal);
}

// wraps text to 22 characters per line; returns the number of lines (max 3)
int wrap(const char* s, char out[3][26]) {
  int n = 0, len = (int)strlen(s), pos = 0;
  while (pos < len && n < 3) {
    int take = len - pos > 22 ? 22 : len - pos;
    if (pos + take < len) { int c = take; while (c > 0 && s[pos + c] != ' ') c--; if (c > 0) take = c; }
    memcpy(out[n], s + pos, (size_t)take); out[n][take] = 0; n++;
    pos += take; while (s[pos] == ' ') pos++;
  }
  return n;
}
}  // namespace

void Intro::draw(Arduino_GFX* g, uint32_t now, ThumbFn thumb) const {
  // night-blue sky with soft hills: the same cream cards on top as every menu
  g->fillScreen(0);
  for (int y = 0; y < 466; y += 6) { int t = y * 255 / 466; g->fillRect(0, y, 466, 6, rgb(40 + t / 4, 56 + t / 3, 120 + t / 4)); }
  uint32_t age = now - startedAt_;
  for (int i = 0; i < 18; i++) {                                                     // twinkling stars
    int sx = (i * 97 + 31) % 440 + 12, sy = (i * 53 + 17) % 150 + 14;
    if (((age / 300) + i) % 5) g->fillRect(sx, sy, 4, 4, rgb(255, 250, 220));
  }
  g->fillCircle(120, 520, 260, rgb(70, 130, 90));
  g->fillCircle(380, 540, 270, rgb(58, 112, 80));

  int bob = (int)(3.f * sinf((float)age * 0.004f));
  bool choosing = step_ == ST_CHOOSE || step_ == ST_CONFIRM;
  if (step_ != ST_DONE) {
    if (choosing) professor(g, 233, 14, 4, bob);
    else professor(g, 233, 118, 7, bob);
  }
  if (step_ == ST_CHOOSE || step_ == ST_FAREWELL) {                                  // the table with three eggs
    g->fillRoundRect(80, kTableY, 306, 30, 10, rgb(120, 82, 52));
    g->fillRoundRect(80, kTableY, 306, 8, 6, rgb(150, 106, 70));
    for (int i = 0; i < kStarters; i++) {
      if (step_ == ST_FAREWELL && i != choice_) continue;
      int hop = ((age / 350 + (uint32_t)i) % 4 == 0) ? 6 : 0;                         // eggs take turns hopping
      egg(g, ballX(i), kTableY + 4, 5, i, step_ == ST_FAREWELL ? ((age / 120) % 2 ? 6 : 0) : hop);
    }
  }

  if (step_ == ST_CONFIRM) {                                                         // the chosen Pokemon + YES / NO
    g->fillRoundRect(113, 118, 240, 168, 14, M_BG);
    g->drawRoundRect(113, 118, 240, 168, 14, M_INK);
    if (thumb && choice_ >= 0) thumb(dex_[choice_], 233, 178);
    mText(g, 233, 238, mon_[choice_ >= 0 ? choice_ : 0], 3, M_INK, true);
    mText(g, 233, 266, "Take it?", 2, M_GREY, true);
    g->fillRoundRect(kYes.x, kYes.y, kYes.w, kYes.h, 12, M_OK);   mText(g, kYes.x + kYes.w / 2, kYes.y + 15, "YES", 2, M_BG, true);
    g->fillRoundRect(kNo.x, kNo.y, kNo.w, kNo.h, 12, M_BAD);      mText(g, kNo.x + kNo.w / 2, kNo.y + 15, "NO", 2, M_BG, true);
    mHint(g, 372, "");
    return;
  }

  if (step_ == ST_NAME) {                                                            // waiting for the keyboard
    g->fillRoundRect(kBox.x, kBox.y, kBox.w, kBox.h - 20, 14, M_BG);
    mText(g, 233, kBox.y + 24, "...", 3, M_INK, true);
    return;
  }
  if (step_ == ST_DONE) return;
  // dialogue box with the typewriter text
  g->fillRoundRect(kBox.x - 2, kBox.y - 2, kBox.w + 4, kBox.h + 4, 16, M_INK);
  g->fillRoundRect(kBox.x, kBox.y, kBox.w, kBox.h, 14, M_BG);
  char lines[3][26];
  int n = wrap(text_, lines);
  int shown = revealed(now);
  for (int i = 0; i < n; i++) {
    int len = (int)strlen(lines[i]);
    char buf[26];
    int take = shown > len ? len : (shown < 0 ? 0 : shown);
    memcpy(buf, lines[i], (size_t)take); buf[take] = 0;
    mText(g, kBox.x + 17, kBox.y + 10 + i * 24, buf, 2, M_INK, false);
    shown -= len + 1;
  }
  if (revealed(now) >= (int)strlen(text_) && step_ != ST_CHOOSE && ((now / 400) & 1))
    g->fillRoundRect(kBox.x + kBox.w - 38, kBox.y + kBox.h - 22, 18, 10, 3, M_INK);   // "tap" marker
}

}  // namespace intro
