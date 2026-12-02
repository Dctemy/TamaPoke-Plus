// battle_sfx.h - crash-proof sound requests for battles.
//
// The UI may ask for any number of sounds at any time (a menu tap, a hit, a faint...
// all in the same frame). They go through a small fixed queue; the main loop calls
// sfxPump() once per frame and at most ONE sound is handed to the real audio
// backend per call, never more often than kMinGapMs. So the audio engine can never
// be flooded, and nothing here blocks, allocates or touches hardware.
//   - duplicates of the same sound within kDedupMs are dropped (a flurry of taps = one click)
//   - when the queue is full the least important, oldest request is dropped
//   - a more important sound can cut in on a less important one that is still playing
//   - requests that waited too long are dropped instead of playing late
#pragma once
#include <stdint.h>

namespace bt {

enum Sfx : uint8_t {
  SX_NONE,
  SX_TAP, SX_BACK,                       // menus
  SX_MOVE, SX_HIT, SX_HIT_SUPER, SX_HIT_WEAK, SX_MISS,
  SX_FAINT, SX_SENDOUT,
  SX_THROW, SX_SHAKE, SX_CAUGHT, SX_BREAK,
  SX_HEAL, SX_BOOST, SX_ITEM, SX_RUN,
  SX_WIN, SX_LOSE, SX_BADGE,
  SX_COUNT
};

typedef void (*SfxBackend)(Sfx id);      // the firmware's own sound call, set once by the glue

constexpr int      kSfxQueue    = 8;
constexpr uint32_t kSfxMinGapMs = 50;    // never hand sounds to the audio engine faster than this
constexpr uint32_t kSfxDedupMs  = 90;
constexpr uint32_t kSfxStaleMs  = 450;   // low/mid priority requests older than this are discarded
constexpr uint32_t kSfxStaleHighMs = 1500;

void sfxSetBackend(SfxBackend fn);
void sfxQueue(Sfx id, uint32_t nowMs);   // never blocks
void sfxPump(uint32_t nowMs);            // call once per rendered frame
void sfxClear();                         // e.g. when leaving the battle screens

struct SfxStats { uint32_t queued, played, dropped; };
SfxStats sfxStats();

}  // namespace bt
