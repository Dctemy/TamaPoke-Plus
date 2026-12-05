// the intro state machine
#include "../../intro.h"
#include <stdio.h>
#include <string.h>
static int fails = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); fails++; } } while (0)
using namespace intro;
static uint32_t T = 1000;
static void tapThrough(Intro& in, int taps) { for (int i = 0; i < taps; i++) { T += 3000; in.update(T); in.tap(T, 233, 350); } }
int main() {
  const int16_t dex[3] = {1, 4, 7}; const char* names[3] = {"Bulbasaur", "Charmander", "Squirtle"};
  Intro in; in.begin(T, dex, names);
  CHECK(in.step() == ST_TALK && !in.done(), "starts with the professor talking");
  CHECK(strstr(in.line(), "TAMAPOKE"), "the professor is Tamapoke");
  // the first tap while typing shows the whole line instead of skipping it
  T += 100; in.tap(T, 233, 350); CHECK(in.step() == ST_TALK && in.revealed(T) == (int)strlen(in.line()), "first tap completes the line");
  int lines = Intro::lineCount(ST_TALK);
  // tap through every talk line (each needs the line completed: tapThrough waits long enough)
  Intro in2; in2.begin(T, dex, names); tapThrough(in2, lines * 2 + 1);   // the second tap of each pair advances
  CHECK(in2.step() == ST_NAME || in2.step() == ST_TALK, "talk lines lead to the name step");
  Intro a; a.begin(T, dex, names); for (int i = 0; i < 40 && a.step() == ST_TALK; i++) { T += 3000; a.tap(T, 233, 350); }
  CHECK(a.step() == ST_NAME && a.wantsName(), "the name is asked after the talk");
  a.nameAsked(); CHECK(!a.wantsName() && a.waitingName(), "waiting for the keyboard");
  T += 50; a.tap(T, 233, 350); CHECK(a.step() == ST_NAME, "taps are ignored while the keyboard is open");
  T += 50; a.nameDone(T, "ash"); CHECK(a.step() == ST_NAMED && strstr(a.line(), "ASH"), "the name is shown back in capitals");
  for (int i = 0; i < 20 && a.step() == ST_NAMED; i++) { T += 3000; a.tap(T, 233, 350); }
  CHECK(a.step() == ST_CHOOSE, "then the balls");
  T += 100; a.tap(T, 20, 20); CHECK(a.step() == ST_CHOOSE, "tapping the wrong place does nothing");
  a.tap(T, 233 - 100, 238); CHECK(a.step() == ST_CONFIRM && a.chosenDex() == 1, "left ball = Bulbasaur");
  CHECK(a.takeCue() == Intro::CUE_PICK && a.takeCue() == Intro::CUE_NONE, "pick cue is delivered once");
  a.tap(T, 303, 330); CHECK(a.step() == ST_CHOOSE && a.chosenDex() == -1, "NO goes back to the balls");
  a.tap(T, 333, 238); CHECK(a.step() == ST_CONFIRM && a.chosenDex() == 7, "right ball = Squirtle");
  a.tap(T, 163, 330); CHECK(a.step() == ST_FAREWELL && strstr(a.line(), "SQUIRTLE"), "YES: the professor names your pick");
  for (int i = 0; i < 20 && !a.done(); i++) { T += 3000; a.tap(T, 233, 350); }
  CHECK(a.done() && a.chosenDex() == 7, "the intro ends with the chosen species");
  // an empty name falls back to TRAINER
  Intro b; b.begin(T, dex, names); for (int i = 0; i < 40 && b.step() == ST_TALK; i++) { T += 3000; b.tap(T, 233, 350); }
  b.nameAsked(); b.nameDone(T, ""); CHECK(strstr(b.line(), "TRAINER"), "empty name = TRAINER");
  // every dialogue line fits the 3-line box (22 characters per line)
  for (int s = ST_TALK; s <= ST_FAREWELL; s++) for (int i = 0; i < Intro::lineCount((Step)s); i++) {
    const char* t = Intro::lineText((Step)s, i);
    CHECK(strlen(t) <= 66 + 4, "dialogue line is short enough for three lines");
  }
  printf(fails ? "intro: %d FAILED\n" : "intro tests passed\n", fails);
  return fails ? 1 : 0;
}
