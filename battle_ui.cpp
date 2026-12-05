#include "battle_ui.h"
#include "gym_data.h"
#include "blit.h"
#include "menu_look.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace bt {
using namespace ml;
namespace {

constexpr int CX = 233, CY = 233;
// scene layout (tune here)
constexpr int FOE_X = 312, FOE_FEET = 158, FOE_H = 92;
constexpr int PL_X = 150,  PL_FEET = 240,  PL_H = 118;
constexpr bool kFlipPlayer = false, kFlipFoe = false;   // set if PMD sprites face the wrong way

struct R { int x, y, w, h; };
constexpr int kHitSlop = 10;   // fingers are bigger than the 30 px pills
inline bool inR(const R& r, int x, int y) { return x >= r.x - kHitSlop && x < r.x + r.w + kHitSlop && y >= r.y - kHitSlop && y < r.y + r.h + kHitSlop; }
inline int nearestR(const R* rs, int n, int x, int y, int slop = 14) {
  int best = -1; long bd = (long)slop * slop * 2 + 1;
  for (int i = 0; i < n; i++) {
    int dx = x < rs[i].x ? rs[i].x - x : (x >= rs[i].x + rs[i].w ? x - (rs[i].x + rs[i].w - 1) : 0);
    int dy = y < rs[i].y ? rs[i].y - y : (y >= rs[i].y + rs[i].h ? y - (rs[i].y + rs[i].h - 1) : 0);
    long d = (long)dx * dx + (long)dy * dy;
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}
constexpr R kMsg   {70, 262, 326, 60};
constexpr R kFight {87, 338, 92, 42}, kBall {187, 352, 92, 42}, kRun {287, 338, 92, 42};   // 3-button ball page
constexpr R kMenu[4] = {{104, 326, 122, 30}, {240, 326, 122, 30}, {104, 364, 122, 30}, {240, 364, 122, 30}};  // FIGHT BALL ITEM RUN
constexpr R kItemCard[6] = {{100, 258, 124, 38}, {242, 258, 124, 38}, {100, 302, 124, 38}, {242, 302, 124, 38}, {100, 346, 124, 38}, {242, 346, 124, 38}};
// card i: column 0 = potions (Potion, Super, Hyper), column 1 = X items (Attack, Defend, Speed)
inline uint8_t itemOfCard(int i) { return (uint8_t)((i & 1) ? IT_XATTACK + i / 2 : IT_POTION + i / 2); }
const char* const kItemShort[IT_COUNT] = {"Poke", "Great", "Ultra", "Potion", "S.Potion", "H.Potion", "X Attack", "X Defend", "X Speed", "Candy"};
constexpr R kCard[4] = {{92, 262, 134, 56}, {240, 262, 134, 56}, {92, 326, 134, 56}, {240, 326, 134, 56}};
constexpr R kBack  {203, 392, 60, 28};

inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
const uint16_t C_SKY = rgb(112, 164, 226), C_HORIZON = rgb(150, 196, 240),
               C_G1 = rgb(112, 168, 96), C_G2 = rgb(92, 148, 84), C_G3 = rgb(72, 124, 70),
               C_PLAT = rgb(80, 132, 74), C_PANEL = rgb(22, 26, 40), C_EDGE = rgb(226, 228, 240),
               C_WHITE = rgb(255, 255, 255), C_DIM = rgb(170, 176, 196), C_BLACK = rgb(0, 0, 0),
               C_TRACK = rgb(40, 44, 58);

const uint16_t kTypeCol[T_COUNT] = {
  rgb(168,168,120), rgb(240,128,48), rgb(104,144,240), rgb(248,208,48), rgb(120,200,80),
  rgb(152,216,216), rgb(192,48,40), rgb(160,64,160), rgb(224,192,104), rgb(168,144,240),
  rgb(248,88,136), rgb(168,184,32), rgb(184,160,56), rgb(112,88,152), rgb(112,56,248),
  rgb(184,184,208), rgb(112,88,72)};

float ease(float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3 - 2 * t); }

void fillEllipse(Arduino_GFX* g, int cx, int cy, int rx, int ry, uint16_t c) {
  for (int dy = -ry; dy <= ry; dy++) {
    float f = 1.0f - (float)(dy * dy) / (float)(ry * ry);
    int hw = (int)(rx * sqrtf(f < 0 ? 0 : f));
    g->fillRect(cx - hw, cy + dy, 2 * hw + 1, 1, c);
  }
}

void text(Arduino_GFX* g, int x, int y, const char* s, uint8_t size, uint16_t col, bool center, bool shadow = true) {
  int w = 6 * size * (int)strlen(s);
  if (center) x -= w / 2;
  g->setTextSize(size);
  if (shadow) { g->setTextColor(C_BLACK); g->setCursor(x + size, y + size); g->print(s); }
  g->setTextColor(col); g->setCursor(x, y); g->print(s);
}

// split on spaces into at most 2 lines of <= maxc chars
int wrap2(const char* s, char out[2][40], int maxc) {
  out[0][0] = out[1][0] = 0;
  int len = (int)strlen(s);
  if (len <= maxc) { strncpy(out[0], s, 39); return 1; }
  int cut = maxc;
  while (cut > 0 && s[cut] != ' ') cut--;
  if (cut == 0) cut = maxc;
  strncpy(out[0], s, cut); out[0][cut] = 0;
  strncpy(out[1], s + cut + (s[cut] == ' '), 39); out[1][39] = 0;
  return 2;
}

uint16_t hpColor(uint16_t hp, uint16_t mx) {
  if (hp * 2 > mx) return rgb(72, 208, 96);
  if (hp * 5 > mx) return rgb(248, 200, 40);
  return rgb(232, 64, 56);
}

// HP bar as a thick arc along the screen edge. a0->a1 in degrees (0=right, 90=bottom, 270=top)
void arcBar(Arduino_GFX* g, int r, int thick, float a0, float a1, float frac, uint16_t fill) {
  const int steps = (int)(fabsf(a1 - a0) / 2.0f);
  for (int i = 0; i <= steps; i++) {
    float t = (float)i / steps, a = (a0 + (a1 - a0) * t) * 3.14159265f / 180.0f;
    int x = CX + (int)lroundf(r * cosf(a)), y = CY + (int)lroundf(r * sinf(a));
    g->fillCircle(x, y, thick / 2, t <= frac ? fill : C_TRACK);
  }
}

int frameAt(const PmdAct& a, uint32_t t, bool loop) {
  uint32_t total = 0;
  for (int f = 0; f < a.frames && f < 24; f++) total += a.ms[f] ? a.ms[f] : 100;
  if (!total) return 0;
  if (loop) t %= total; else if (t >= total) return a.frames - 1;
  uint32_t acc = 0;
  for (int f = 0; f < a.frames && f < 24; f++) { acc += a.ms[f] ? a.ms[f] : 100; if (t < acc) return f; }
  return a.frames - 1;
}


void backdrop(Arduino_GFX* g) {
  g->fillRect(0, 0, 466, 120, C_SKY);
  g->fillRect(0, 120, 466, 40, C_HORIZON);
  g->fillRect(0, 160, 466, 60, C_G1);
  g->fillRect(0, 220, 466, 70, C_G2);
  g->fillRect(0, 290, 466, 176, C_G3);
}

void ballIcon(Arduino_GFX* g, int bx, int by, int r, uint16_t topCol) {
  for (int dy = -r; dy <= r; dy++) {
    int hw = (int)sqrtf((float)(r * r - dy * dy));
    g->fillRect(bx - hw, by + dy, 2 * hw + 1, 1, dy < 0 ? topCol : C_WHITE);
  }
  g->fillRect(bx - r, by - 1, 2 * r + 1, 3, C_BLACK);
  g->fillCircle(bx, by, r / 3 + 2, C_WHITE); g->fillCircle(bx, by, r / 6 + 1, C_BLACK);
}

void badgeIcon(Arduino_GFX* g, int bx, int by, int r) {
  g->fillCircle(bx, by, r, rgb(255, 214, 90));
  g->fillCircle(bx, by, r * 2 / 3, rgb(214, 150, 30));
  g->fillCircle(bx, by, r / 3, rgb(255, 238, 170));
}


const char* const kTypeName[T_COUNT] = {"NORMAL", "FIRE", "WATER", "ELECTRIC", "GRASS", "ICE", "FIGHT",
                                        "POISON", "GROUND", "FLYING", "PSYCHIC", "BUG", "ROCK", "GHOST", "DRAGON", "STEEL", "DARK"};

int chipWidth(Type t) { return 6 * (int)strlen(kTypeName[t]) + 10; }

void typeChip(Arduino_GFX* g, int x, int y, Type t) {
  g->fillRoundRect(x, y, chipWidth(t), 13, 6, kTypeCol[t]);
  text(g, x + 5, y + 3, kTypeName[t], 1, C_WHITE, false);
}

// one or two chips (a mono-type species lists its type twice but shows once)
void typeChips(Arduino_GFX* g, int x, int y, const Type t[2], bool center) {
  int n = t[0] == t[1] ? 1 : 2;
  int w = chipWidth(t[0]) + (n == 2 ? 4 + chipWidth(t[1]) : 0);
  if (center) x -= w / 2;
  typeChip(g, x, y, t[0]);
  if (n == 2) typeChip(g, x + chipWidth(t[0]) + 4, y, t[1]);
}

// matchup badge on a move card; eff in tenths (0, 2, 5, 10, 20, 40). Neutral shows nothing.
void effBadge(Arduino_GFX* g, int rightX, int y, int eff) {
  if (eff == 10) return;
  const char* s = eff == 0 ? "x0" : eff >= 40 ? "x4" : eff >= 20 ? "x2" : eff <= 2 ? "x.25" : "x.5";
  uint16_t col = eff == 0 ? rgb(110, 110, 120) : eff >= 20 ? rgb(52, 160, 76) : rgb(190, 66, 60);
  int w = 12 * (int)strlen(s) + 10;
  g->fillRoundRect(rightX - w, y, w, 20, 8, col);
  text(g, rightX - w + 5, y + 3, s, 2, C_WHITE, false, false);
}
}  // namespace

// ---------------------------------------------------------------- flow
void BattleScreen::begin(const Mon& player, const Mon& foeMon, bool wild, uint32_t seed,
                         const PmdMon* ps, const PmdMon* fs, uint8_t* items, uint32_t now) {
  battle_ = Battle(player, foeMon, wild, seed);
  spr_[0] = ps; spr_[1] = fs; items_ = items;
  for (int s = 0; s < 2; s++) {
    vis_[s] = SideVis{};
    vis_[s].hpFrom = vis_[s].hpTo = battle_.mon[s].hp;
  }
  ballState_ = 0; caught_ = false;
  phase_ = P_INTRO; phaseT0_ = now_ = now;
  sendSide_ = -1; lastEff_ = 0;
  if (wild) snprintf(text_, sizeof text_, "A wild %s appeared!", foeMon.species->name);
  else      snprintf(text_, sizeof text_, "%s wants to battle!", trainer_[0] ? trainer_ : foeMon.species->name);
}

void BattleScreen::setTrainer(const char* name, TeamProvider* tp) {
  snprintf(trainer_, sizeof trainer_, "%s", name ? name : "");
  team_ = tp;
}

// The next Pokemon of a trainer (side 1) or of your party (side 0) comes out.
void BattleScreen::replaceSide(int side, const Mon& m, const PmdMon* sp) {
  battle_.mon[side] = m;
  battle_.outcome = O_ONGOING;
  spr_[side] = sp;
  vis_[side] = SideVis{};
  vis_[side].hpFrom = vis_[side].hpTo = m.hp;
  ballState_ = 0;
  phase_ = P_SENDOUT; phaseT0_ = sendT0_ = now_; sendSide_ = (int8_t)side;
  if (side == 1) snprintf(text_, sizeof text_, "%s sent out %s!", trainer_[0] ? trainer_ : "The trainer", m.species->name);
  else           snprintf(text_, sizeof text_, "Go! %s!", m.species->name);
  sfx(SX_SENDOUT);
}

void BattleScreen::toMenu() {
  phase_ = P_MENU; phaseT0_ = now_;
  snprintf(text_, sizeof text_, "What will %s do?", battle_.mon[0].species->name);
}

void BattleScreen::submit(Action pa) {
  log_.n = 0;
  battle_.step(pa, battle_.foeAI(), log_);
  if (log_.n == 0) { toMenu(); return; }
  evIdx_ = 0; phase_ = P_PLAY;
  startEvent();
}

static uint32_t evDur(const Event& e) {
  switch (e.kind) {
    case E_MOVE_USED: return 800;  case E_NO_PP: return 700;  case E_MISS: return 600;
    case E_EFFECT: return 700;     case E_DAMAGE: return 550; case E_FAINT: return 950;
    case E_BALL_THROW: return 750; case E_SHAKE: return 650;  case E_CAUGHT: return 1300;
    case E_BROKE_FREE: return 800; case E_RUN_OK: return 800; case E_HEAL: return 800; case E_BOOST: return 800; default: return 700;
  }
}

void BattleScreen::startEvent() {
  const Event& e = log_.ev[evIdx_];
  evT0_ = now_;
  const Mon& m = battle_.mon[e.side & 1];
  const char* nm = m.species->name;
  const char* pre = (e.side == 1 && battle_.wild) ? "Wild " : "";
  switch (e.kind) {
    case E_MOVE_USED:
      sfx(SX_MOVE);
      snprintf(text_, sizeof text_, "%s%s used %s!", pre, nm, m.moves[e.a]->name);
      vis_[e.side] = SideVis{AN_ATTACK, now_, vis_[e.side].hpFrom, vis_[e.side].hpTo, vis_[e.side].hpT0};
      break;
    case E_NO_PP: sfx(SX_MISS); snprintf(text_, sizeof text_, "%s%s has no PP left!", pre, nm); break;
    case E_MISS:  sfx(SX_MISS); snprintf(text_, sizeof text_, "...but it missed!"); break;
    case E_EFFECT:
      lastEff_ = e.a == 0 ? 3 : (e.a >= 20 ? 2 : 1);
      snprintf(text_, sizeof text_, "%s", e.a == 0 ? "It had no effect..." :
               e.a >= 20 ? "It's super effective!" : "It's not very effective...");
      break;
    case E_DAMAGE: {
      sfx(lastEff_ == 2 ? SX_HIT_SUPER : (lastEff_ == 1 || lastEff_ == 3) ? SX_HIT_WEAK : SX_HIT);
      lastEff_ = 0;
      SideVis& v = vis_[e.side];
      v.hpFrom = dispHp(e.side); v.hpTo = e.b; v.hpT0 = now_;
      v.anim = AN_HURT; v.animT0 = now_;
      break; }
    case E_FAINT:
      sfx(SX_FAINT);
      snprintf(text_, sizeof text_, "%s%s fainted!", pre, nm);
      vis_[e.side].anim = AN_FAINT; vis_[e.side].animT0 = now_;
      break;
    case E_BALL_THROW:
      sfx(SX_THROW);
      ballKind_ = (uint8_t)e.a; ballState_ = 1; ballT0_ = now_;
      snprintf(text_, sizeof text_, "You threw a %s!", e.a == 0 ? "Poke Ball" : e.a == 1 ? "Great Ball" : "Ultra Ball");
      break;
    case E_SHAKE: sfx(SX_SHAKE); ballState_ = 2; shakeT0_ = now_; snprintf(text_, sizeof text_, "..."); break;
    case E_CAUGHT:
      sfx(SX_CAUGHT);
      ballState_ = 2; caught_ = true; caughtT0_ = now_;
      snprintf(text_, sizeof text_, "Gotcha! %s was caught!", battle_.mon[1].species->name);
      break;
    case E_BROKE_FREE: sfx(SX_BREAK); ballState_ = 0; snprintf(text_, sizeof text_, "Oh no! It broke free!"); break;
    case E_RUN_OK:   sfx(SX_RUN); snprintf(text_, sizeof text_, "Got away safely!"); break;
    case E_RUN_FAIL: sfx(SX_RUN); snprintf(text_, sizeof text_, "Can't escape!"); break;
    case E_HEAL: {
      sfx(SX_HEAL);
      SideVis& v = vis_[e.side];
      v.hpFrom = dispHp(e.side); v.hpTo = e.b; v.hpT0 = now_;
      snprintf(text_, sizeof text_, "%s recovered %d HP!", nm, e.a);
      break; }
    case E_BOOST: {
      sfx(e.b ? SX_BOOST : SX_MISS);
      static const char* st[3] = {"attack", "defense", "speed"};
      if (e.b) snprintf(text_, sizeof text_, "%s's %s rose!", nm, st[e.a % 3]);
      else     snprintf(text_, sizeof text_, "It had no effect.");
      break; }
  }
}

void BattleScreen::finishPlay() {
  Mon next; const PmdMon* sp = nullptr;
  switch (battle_.outcome) {
    case O_WON:
      if (team_ && team_->nextFoe(next, sp)) { replaceSide(1, next, sp); return; }
      snprintf(text_, sizeof text_, trainer_[0] ? "You defeated %s!" : "You won the battle!", trainer_);
      phase_ = P_END; phaseT0_ = now_; sfx(SX_WIN); break;
    case O_LOST:
      if (team_ && team_->nextPlayer(next, sp)) { replaceSide(0, next, sp); return; }
      snprintf(text_, sizeof text_, "You blacked out..."); phase_ = P_END; phaseT0_ = now_; sfx(SX_LOSE); break;
    case O_CAUGHT: case O_FLED: phase_ = P_END; phaseT0_ = now_; break;
    default: toMenu();
  }
}

uint16_t BattleScreen::dispHp(int s) const {
  const SideVis& v = vis_[s];
  float t = ease((float)(now_ - v.hpT0) / 450.0f);
  if (v.hpT0 == 0 && v.hpFrom == v.hpTo) return v.hpTo;
  return (uint16_t)lroundf(v.hpFrom + ((float)v.hpTo - (float)v.hpFrom) * t);
}

void BattleScreen::onTap(int x, int y) {
  if (phase_ == P_MENU || phase_ == P_MOVES || phase_ == P_BALLS || phase_ == P_ITEMS) sfx(SX_TAP);
  switch (phase_) {
    case P_INTRO: toMenu(); break;
    case P_SENDOUT: toMenu(); break;
    case P_PLAY:  evT0_ = now_ - evDur(log_.ev[evIdx_]); break;      // tap = skip ahead
    case P_END:   phase_ = P_DONE; break;
    case P_MENU:
      switch (nearestR(kMenu, 4, x, y)) {          // the four pills sit close together: pick the nearest one
        case 0: phase_ = P_MOVES; break;
        case 1:
          if (battle_.wild) phase_ = P_BALLS;
          else snprintf(text_, sizeof text_, "You can't catch a trainer's mon!");
          break;
        case 2: phase_ = P_ITEMS; break;
        case 3: submit({A_RUN, 0}); break;
        default: break;
      }
      break;
    case P_ITEMS:
      if (inR(kBack, x, y)) { toMenu(); break; }
      for (int i = 0; i < 6; i++) {
        if (!inR(kItemCard[i], x, y)) continue;
        uint8_t id = itemOfCard(i);
        const Mon& me = battle_.mon[0];
        bool potion = id >= IT_POTION && id <= IT_HYPERPOTION;
        if (!items_ || items_[id] == 0) { snprintf(text_, sizeof text_, "You have none left!"); toMenu(); break; }
        if (potion && me.hp >= me.maxHp) { snprintf(text_, sizeof text_, "HP is already full!"); toMenu(); break; }
        if (!potion && (me.boostMask & (1u << (id - IT_XATTACK)))) { snprintf(text_, sizeof text_, "Already boosted!"); toMenu(); break; }
        items_[id]--;
        submit({A_ITEM, id});
        break;
      }
      break;
    case P_MOVES:
      if (inR(kBack, x, y)) { toMenu(); break; }
      for (int i = 0; i < 4; i++)
        if (inR(kCard[i], x, y) && battle_.mon[0].moves[i]) {
          if (battle_.mon[0].pp[i] == 0) { snprintf(text_, sizeof text_, "No PP left for that move!"); break; }
          submit({A_FIGHT, (uint8_t)i});
          break;
        }
      break;
    case P_BALLS:
      if (inR(kBack, x, y)) { toMenu(); break; }
      { const R* bt3[3] = {&kFight, &kBall, &kRun};
        for (int i = 0; i < 3; i++)
          if (inR(*bt3[i], x, y) && items_ && items_[i] > 0) { items_[i]--; submit({A_BALL, (uint8_t)i}); break; } }
      break;
    default: break;
  }
}

// ---------------------------------------------------------------- render
void BattleScreen::draw(Arduino_GFX* g, uint32_t now) {
  now_ = now;
  switch (phase_) {
    case P_INTRO: if (now_ - phaseT0_ >= 1500) toMenu(); break;
    case P_PLAY:
      if (now_ - evT0_ >= evDur(log_.ev[evIdx_])) {
        if (++evIdx_ < log_.n) startEvent(); else finishPlay();
      }
      break;
    case P_SENDOUT: if (now_ - phaseT0_ >= 1200) toMenu(); break;
    case P_END: if (now_ - phaseT0_ >= 2400) phase_ = P_DONE; break;
    default: break;
  }
  drawScene(g);
  drawHud(g);
  switch (phase_) {
    case P_MENU:  drawMessage(g); drawMenu(g); break;
    case P_MOVES: drawMoves(g); break;
    case P_BALLS: drawBalls(g); break;
    case P_ITEMS: drawItems(g); break;
    default:      drawMessage(g); break;
  }
}

void BattleScreen::drawScene(Arduino_GFX* g) {
  backdrop(g);
  fillEllipse(g, FOE_X, FOE_FEET + 4, 70, 14, C_PLAT);
  fillEllipse(g, PL_X, PL_FEET + 6, 88, 18, C_PLAT);

  float intro = phase_ == P_INTRO ? 1.0f - ease((float)(now_ - phaseT0_) / 700.0f) : 0.0f;
  bool foeHidden = (ballState_ == 2);
  float send = phase_ == P_SENDOUT ? 1.0f - ease((float)(now_ - sendT0_) / 600.0f) : 0.0f;
  int dxFoe = (int)(intro * 200) + (sendSide_ == 1 ? (int)(send * 200) : 0);
  int dxPl = -(int)(intro * 200) - (sendSide_ == 0 ? (int)(send * 200) : 0);
  if (!foeHidden) drawSprite(g, 1, FOE_X, FOE_FEET, FOE_H, dxFoe);
  drawSprite(g, 0, PL_X, PL_FEET, PL_H, dxPl);
  drawBall(g);
}

void BattleScreen::drawSprite(Arduino_GFX* g, int side, int cx, int feetY, int targetH, int dx) {
  const SideVis& v = vis_[side];
  const Mon& m = battle_.mon[side];
  uint32_t el = now_ - v.animT0;
  float lunge = 0, sink = 0;
  bool blink = false;
  uint8_t act = PMD_IDLE;
  if (v.anim == AN_ATTACK && el < 500) { act = PMD_ATTACK; lunge = sinf(3.14159f * el / 500.0f) * 30.0f * (side == 0 ? 1 : -1); }
  else if (v.anim == AN_HURT && el < 550) { act = PMD_HURT; blink = ((el / 70) & 1) == 0; }
  else if (v.anim == AN_FAINT) { act = PMD_HURT; sink = ease((float)el / 700.0f); }
  int x = cx + dx + (int)lunge;
  if (blink) return;

  const PmdMon* pm = spr_[side];
  if (pm && pm->loaded && !pm->has(act)) act = PMD_IDLE;
  if (!(pm && pm->loaded && pm->has(act))) {            // placeholder blob
    int r = targetH / 2 - 6;
    int bob = (int)(sinf(now_ / 300.0f) * 3);
    int cy = feetY - r + bob + (int)(sink * r * 2);
    g->fillCircle(x, cy, r, kTypeCol[m.species->types[0]]);
    g->fillCircle(x - r / 3, cy - r / 5, 4, C_WHITE); g->fillCircle(x + r / 3, cy - r / 5, 4, C_WHITE);
    return;
  }
  const PmdAct& a = pm->acts[act];
  int ah = a.h ? a.h : 1; int scale = (targetH + ah / 2) / ah; if (scale < 1) scale = 1;
  int f = frameAt(a, v.anim != AN_NONE ? el : now_, v.anim == AN_NONE);
  const uint8_t* fr = a.data + (size_t)f * a.w * a.h;
  bool flip = side == 0 ? kFlipPlayer : kFlipFoe;
  int x0 = x - (a.w * scale) / 2;
  int y0 = feetY - a.base * scale + (int)(sink * a.h * scale);
  for (int r = 0; r < a.h; r++) {
    int yy = y0 + r * scale;
    if (yy + scale > feetY + 2) continue;               // clip at the ground (faint sink)
    const uint8_t* row = fr + (size_t)r * a.w;
    forRuns(a.w, [&](int c) { return indexedKey(row[flip ? a.w - 1 - c : c], false); },
            [&](int c0, int len, int k) { g->fillRect(x0 + c0 * scale, yy, len * scale, scale, pm->pal[k]); });
  }
}

void BattleScreen::drawBall(Arduino_GFX* g) {
  if (ballState_ == 0) return;
  int tx = FOE_X, ty = FOE_FEET - 8, sx = PL_X + 40, sy = PL_FEET - 70;
  int bx, by;
  if (ballState_ == 1) {
    float t = (float)(now_ - ballT0_) / 650.0f; if (t > 1) t = 1;
    bx = sx + (int)((tx - sx) * t);
    by = sy + (int)((ty - sy) * t) - (int)(70 * sinf(3.14159f * t));
  } else {
    float w = 0;
    uint32_t el = now_ - shakeT0_;
    if (!caught_ && el < 600) w = sinf(el / 600.0f * 6.28318f * 1.5f) * 7.0f;
    bx = tx + (int)w; by = ty;
  }
  const int r = 13;
  static const uint16_t top[3] = {rgb(232, 56, 48), rgb(64, 120, 232), rgb(248, 200, 40)};
  for (int dy = -r; dy <= r; dy++) {
    int hw = (int)sqrtf((float)(r * r - dy * dy));
    g->fillRect(bx - hw, by + dy, 2 * hw + 1, 1, dy < 0 ? top[ballKind_ % 3] : C_WHITE);
  }
  g->fillRect(bx - r, by - 1, 2 * r + 1, 3, C_BLACK);
  g->fillCircle(bx, by, 5, C_WHITE); g->fillCircle(bx, by, 2, C_BLACK);
  if (caught_ && now_ - caughtT0_ < 1300) {              // sparkles
    float t = (float)(now_ - caughtT0_) / 1300.0f;
    for (int i = 0; i < 6; i++) {
      float a = i * 1.0472f + t * 2.0f;
      g->fillCircle(bx + (int)(cosf(a) * (20 + 30 * t)), by + (int)(sinf(a) * (20 + 30 * t)), 3, rgb(255, 232, 120));
    }
  }
}

void BattleScreen::drawHud(Arduino_GFX* g) {
  const Mon& p = battle_.mon[0]; const Mon& f = battle_.mon[1];
  uint16_t fh = dispHp(1), ph = dispHp(0);
  char buf[40];
  arcBar(g, 216, 12, 215, 325, f.maxHp ? (float)fh / f.maxHp : 0, hpColor(fh, f.maxHp));
  arcBar(g, 216, 12, 145, 35, p.maxHp ? (float)ph / p.maxHp : 0, hpColor(ph, p.maxHp));
  snprintf(buf, sizeof buf, "%s Lv%d", f.species->name, f.level);
  text(g, CX, 40, buf, 2, C_WHITE, true);
  typeChips(g, CX, 62, f.species->types, true);
  text(g, 262, 212, p.species->name, 2, C_WHITE, false);
  snprintf(buf, sizeof buf, "Lv%d  %d/%d", p.level, ph, p.maxHp);
  text(g, 262, 232, buf, 2, C_WHITE, false);
  if (phase_ != P_MOVES && phase_ != P_ITEMS && phase_ != P_BALLS) typeChips(g, 262, 250, p.species->types, false);
}

static void panel(Arduino_GFX* g, const R& r, uint16_t edge) {
  g->fillRoundRect(r.x, r.y, r.w, r.h, 12, C_PANEL);
  g->drawRoundRect(r.x, r.y, r.w, r.h, 12, edge);
}

void BattleScreen::drawMessage(Arduino_GFX* g) {
  panel(g, kMsg, C_EDGE);
  char ln[2][40];
  int n = wrap2(text_, ln, 25);
  int y = kMsg.y + (n == 1 ? 22 : 10);
  for (int i = 0; i < n; i++) text(g, CX, y + i * 22, ln[i], 2, C_WHITE, true, false);
}

static void pill(Arduino_GFX* g, const R& r, const char* label, uint16_t col, bool enabled = true) {
  g->fillRoundRect(r.x, r.y, r.w, r.h, 16, enabled ? col : rgb(70, 74, 90));
  g->drawRoundRect(r.x, r.y, r.w, r.h, 16, C_EDGE);
  uint8_t sz = (12 * (int)strlen(label) <= r.w - 8) ? 2 : 1;
  text(g, r.x + r.w / 2, r.y + r.h / 2 - 4 * sz, label, sz, C_WHITE, true);
}

void BattleScreen::drawMenu(Arduino_GFX* g) {
  pill(g, kMenu[0], "FIGHT", rgb(214, 70, 60));
  pill(g, kMenu[1], "BALL", rgb(70, 110, 220), battle_.wild);
  pill(g, kMenu[2], "ITEM", rgb(214, 160, 40));
  pill(g, kMenu[3], "RUN", rgb(90, 160, 90));
}

void BattleScreen::drawMoves(Arduino_GFX* g) {
  const Mon& p = battle_.mon[0];
  for (int i = 0; i < 4; i++) {
    const R& c = kCard[i];
    const Move* m = p.moves[i];
    if (!m) { g->fillRoundRect(c.x, c.y, c.w, c.h, 12, rgb(36, 40, 54)); continue; }
    bool ok = p.pp[i] > 0;
    g->fillRoundRect(c.x, c.y, c.w, c.h, 12, ok ? C_PANEL : rgb(48, 48, 56));
    g->fillRoundRect(c.x, c.y, 10, c.h, 5, kTypeCol[m->type]);
    g->drawRoundRect(c.x, c.y, c.w, c.h, 12, ok ? C_EDGE : C_DIM);
    int len = (int)strlen(m->name);
    uint8_t sz = (6 * 2 * len <= c.w - 24) ? 2 : 1;
    text(g, c.x + 18, c.y + 10, m->name, sz, ok ? C_WHITE : C_DIM, false, false);
    char b[24]; snprintf(b, sizeof b, "PP %d/%d", p.pp[i], m->pp);
    text(g, c.x + 18, c.y + 36, b, 1, C_DIM, false, false);
    if (m->power > 0 && ok)
      effBadge(g, c.x + c.w - 8, c.y + 30, effAgainst(m->type, battle_.mon[1].species->types));
  }
  pill(g, kBack, "BACK", rgb(90, 94, 112));
}

void BattleScreen::drawItems(Arduino_GFX* g) {
  const Mon& me = battle_.mon[0];
  for (int i = 0; i < 6; i++) {
    const R& c = kItemCard[i];
    uint8_t id = itemOfCard(i);
    bool potion = id >= IT_POTION && id <= IT_HYPERPOTION;
    int have = items_ ? items_[id] : 0;
    bool ok = have > 0 && (potion ? me.hp < me.maxHp : !(me.boostMask & (1u << (id - IT_XATTACK))));
    uint16_t accent = potion ? rgb(80, 190, 110) : rgb(230, 130, 50);
    g->fillRoundRect(c.x, c.y, c.w, c.h, 12, ok ? C_PANEL : rgb(48, 48, 56));
    g->fillRoundRect(c.x, c.y, 9, c.h, 4, accent);
    g->drawRoundRect(c.x, c.y, c.w, c.h, 12, ok ? C_EDGE : C_DIM);
    text(g, c.x + 16, c.y + 4, kItemShort[id], 2, ok ? C_WHITE : C_DIM, false, false);
    char b[16]; snprintf(b, sizeof b, "x%d", have);
    text(g, c.x + 16, c.y + 25, b, 1, C_DIM, false, false);
    if (potion) { snprintf(b, sizeof b, "+%d HP", potionHeal(id)); text(g, c.x + c.w - 6 - 6 * (int)strlen(b), c.y + 25, b, 1, C_DIM, false, false); }
  }
  pill(g, kBack, "BACK", rgb(90, 94, 112));
}

void BattleScreen::drawBalls(Arduino_GFX* g) {
  static const char* nm[3] = {"POKE", "GREAT", "ULTRA"};
  static const uint16_t col[3] = {rgb(214, 70, 60), rgb(70, 110, 220), rgb(220, 170, 30)};
  const R* rs[3] = {&kFight, &kBall, &kRun};
  g->fillRoundRect(kMsg.x, kMsg.y, kMsg.w, kMsg.h, 12, C_PANEL);
  g->drawRoundRect(kMsg.x, kMsg.y, kMsg.w, kMsg.h, 12, C_EDGE);
  text(g, CX, kMsg.y + 22, "Choose a ball", 2, C_WHITE, true, false);
  for (int i = 0; i < 3; i++) {
    char b[24]; snprintf(b, sizeof b, "%s %d", nm[i], items_ ? items_[i] : 0);
    pill(g, *rs[i], b, col[i], items_ && items_[i] > 0);
  }
  pill(g, kBack, "BACK", rgb(90, 94, 112));
}

// ---------------------------------------------------------------- hub
namespace {
constexpr R kHubWild {83, 108, 300, 70};
constexpr R kHubGym  {83, 188, 300, 70};
constexpr R kHubParty {83, 270, 144, 44};
constexpr R kHubBack {239, 270, 144, 44};

void bigButton(Arduino_GFX* g, const R& r, uint16_t col, const char* title, const char* sub, bool enabled) {
  g->fillRoundRect(r.x, r.y, r.w, r.h, 16, enabled ? col : M_TRACK);
  int tx = r.x + 84;
  mText(g, tx, r.y + 14, title, 2, enabled ? M_BG : M_GREY, false);
  mText(g, tx, r.y + 40, sub, 2, enabled ? M_BG : M_GREY, false);
}
}  // namespace

void BattleHub::open(const char* petName, int level, uint32_t now) {
  snprintf(name_, sizeof name_, "%s", petName);
  level_ = level; msg_[0] = 0; msgT0_ = now;
}

void BattleHub::setMessage(const char* msg, uint32_t now) {
  snprintf(msg_, sizeof msg_, "%s", msg); msgT0_ = now;
}

BattleHub::Choice BattleHub::onTap(int x, int y) {
  if (panelN_ >= 0) { panelN_ = -1; return H_NONE; }       // any tap closes the result panel
  if (inR(kHubWild, x, y)) return H_WILD;
  if (inR(kHubGym, x, y))  return H_GYM;
  if (inR(kHubParty, x, y)) return H_PARTY;
  if (inR(kHubBack, x, y)) return H_BACK;
  return H_NONE;
}

void BattleHub::setPanel(const char* title, const char lines[][40], int n) {
  snprintf(panelTitle_, sizeof panelTitle_, "%s", title);
  if (n > 7) n = 7;
  for (int i = 0; i < n; i++) snprintf(panel_[i], 40, "%s", lines[i]);
  panelN_ = n;
}

void BattleHub::draw(Arduino_GFX* g, uint32_t now) {
  mBackdrop(g);
  mTitle(g, 34, "BATTLE");
  char buf[40];
  snprintf(buf, sizeof buf, "%s Lv%d", name_, level_);
  mText(g, CX, 68, buf, 2, M_GREY, true);

  bigButton(g, kHubWild, M_BAD, "WILD BATTLE", "Catch Pokemon", true);
  ballIcon(g, kHubWild.x + 40, kHubWild.y + kHubWild.h / 2, 20, rgb(255, 150, 140));
  bigButton(g, kHubGym, M_BLUE, "GYM", gymEnabled_ ? "Win badges" : "Coming soon", gymEnabled_);
  badgeIcon(g, kHubGym.x + 40, kHubGym.y + kHubGym.h / 2, 20);
  mButton(g, kHubParty, "PARTY", M_PURPLE);
  mButton(g, kHubBack, "BACK", M_DARK);
  mDots(g, 3, 1, 340);          // PARTY - BATTLE - main screen, the pages you swipe between

  if (msg_[0] && now - msgT0_ < 3000) mToast(g, 366, msg_);

  if (panelN_ >= 0) {                                       // result panel (catch summary)
    int h = 56 + panelN_ * 24 + 28, y = 232 - h / 2 - 6;
    g->fillRoundRect(63, y, 340, h, 18, M_BG);
    g->drawRoundRect(63, y, 340, h, 18, M_INK);
    g->drawRoundRect(64, y + 1, 338, h - 2, 17, M_INK);
    mText(g, CX, y + 14, panelTitle_, 2, M_BLUE, true);
    for (int i = 0; i < panelN_; i++) mText(g, CX, y + 46 + i * 24, panel_[i], 2, M_INK, true);
    mText(g, CX, y + h - 24, "tap to continue", 2, M_GREY, true);
  }
}


// ---------------------------------------------------------------- wild pool picker
namespace {
constexpr R poolRow(int i) { return R{83, 88 + i * 44, 300, 38}; }
constexpr R kPoolStart {83, 322, 144, 38}, kPoolBack {239, 322, 144, 38};
const char* const kGenName[5]  = {"KANTO", "JOHTO", "HOENN", "SINNOH", "UNOVA"};
const char* const kGenRange[5] = {"#1-151", "#152-251", "#252-386", "#387-493", "#494-649"};
}  // namespace

void PoolPicker::open(uint8_t mask, int availableGens, uint32_t) {
  avail_ = availableGens < 1 ? 1 : (availableGens > 5 ? 5 : availableGens);
  mask_ = (uint8_t)(mask & ((1u << avail_) - 1));
  if (!mask_) mask_ = 1;
}

PoolPicker::Result PoolPicker::onTap(int x, int y) {
  for (int i = 0; i < 5; i++) {
    if (!inR(poolRow(i), x, y)) continue;
    if (i < avail_) { uint8_t m = (uint8_t)(mask_ ^ (1u << i)); if (m) mask_ = m; }   // never allow an empty pool
    return PP_NONE;
  }
  if (inR(kPoolStart, x, y)) return PP_START;
  if (inR(kPoolBack, x, y))  return PP_BACK;
  return PP_NONE;
}

void PoolPicker::draw(Arduino_GFX* g, uint32_t) {
  mBackdrop(g);
  mTitle(g, 30, "WILD POOL");
  mHint(g, 62, "Pick the regions");
  for (int i = 0; i < 5; i++) {
    R r = poolRow(i);
    bool ok = i < avail_, on = ok && ((mask_ >> i) & 1);
    mCard(g, r, 0, on, ok);
    g->fillRoundRect(r.x + 12, r.y + 9, 20, 20, 5, ok ? M_INK : M_GREY);
    g->fillRoundRect(r.x + 14, r.y + 11, 16, 16, 4, on ? M_OK : M_BG);
    if (on) { g->fillRect(r.x + 18, r.y + 18, 4, 3, M_BG); g->fillRect(r.x + 21, r.y + 16, 5, 3, M_BG); }
    mText(g, r.x + 44, r.y + 12, kGenName[i], 2, ok ? M_INK : M_GREY, false);
    if (!ok) mText(g, r.x + r.w - 10 - 72, r.y + 12, "LOCKED", 2, M_GREY, false);
  }
  mButton(g, kPoolStart, "START", M_BAD);
  mButton(g, kPoolBack, "BACK", M_DARK);
}

// ---------------------------------------------------------------- gym select
namespace {
constexpr R gymTab(int i) { return R{111 + i * 50, 38, 44, 26}; }
constexpr R gymCard(int i) { return R{(i & 1) ? 234 : 54, 96 + (i / 2) * 56, 164, 50}; }
constexpr R kGymBack {183, 330, 100, 30};
const char* const kRoman[5] = {"I", "II", "III", "IV", "V"};
}  // namespace

void GymScreen::open(int region, const uint8_t badges[5], int availableDex, uint32_t) {
  region_ = region < 0 ? 0 : (region >= gym::kRegions ? gym::kRegions - 1 : region);
  for (int i = 0; i < 5; i++) badges_[i] = badges[i];
  availDex_ = availableDex; msg_[0] = 0; pick_ = 0;
}

void GymScreen::setMessage(const char* m, uint32_t now) { snprintf(msg_, sizeof msg_, "%s", m); msgT0_ = now; }

GymScreen::Result GymScreen::onTap(int x, int y) {
  for (int i = 0; i < gym::kRegions; i++) if (inR(gymTab(i), x, y)) { region_ = i; msg_[0] = 0; return GS_NONE; }
  for (int i = 0; i < gym::kGymsPerRegion; i++) {
    if (!inR(gymCard(i), x, y)) continue;
    if (gym::maxDex(region_) > availDex_) { setMessage("Needs bdex.h", msgT0_); msgT0_ = 0xFFFFFFFFu; return GS_NONE; }
    pick_ = i; return GS_START;
  }
  if (inR(kGymBack, x, y)) return GS_BACK;
  return GS_NONE;
}

void GymScreen::draw(Arduino_GFX* g, uint32_t now) {
  mBackdrop(g);
  for (int i = 0; i < gym::kRegions; i++) mButton(g, gymTab(i), kRoman[i], i == region_ ? M_PURPLE : M_DARK);
  int have = 0; for (int b = 0; b < 8; b++) have += (badges_[region_] >> b) & 1;
  char hdr[32]; snprintf(hdr, sizeof hdr, "%s %d/8", gym::regionName(region_), have);
  mText(g, CX, 72, hdr, 2, M_INK, true);
  bool playable = gym::maxDex(region_) <= availDex_;
  for (int i = 0; i < gym::kGymsPerRegion; i++) {
    R c = gymCard(i);
    const gym::Gym& gm = gym::get(region_, i);
    bool earned = (badges_[region_] >> i) & 1;
    mCard(g, c, kTypeCol[gm.type], earned, playable);
    int bx = c.x + 28, by = c.y + c.h / 2;                      // badge
    g->fillCircle(bx, by, 13, earned ? rgb(255, 214, 90) : M_BG);
    g->fillCircle(bx, by, 8, earned ? rgb(214, 150, 30) : M_TRACK);
    if (earned) g->fillCircle(bx, by, 3, rgb(255, 238, 170));
    mText(g, c.x + 48, c.y + 6, gm.leader, 2, playable ? M_INK : M_GREY, false);
    int lo, hi; gym::levelRange(gm, lo, hi);
    char b[24]; snprintf(b, sizeof b, "Lv%d-%d", lo, hi);
    mText(g, c.x + 48, c.y + 28, b, 2, M_GREY, false);
  }
  mButton(g, kGymBack, "BACK", M_DARK);
  if (msg_[0] && (msgT0_ == 0xFFFFFFFFu || now - msgT0_ < 3500)) {
    if (msgT0_ == 0xFFFFFFFFu) msgT0_ = now;
    mToast(g, 374, msg_);
  }
}

}  // namespace bt
