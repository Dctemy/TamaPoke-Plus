#pragma once
enum { SFX_TAP, SFX_EAT, SFX_HEART, SFX_MEDAL, SFX_DENY, SFX_LOSE };
enum { MUS_BATTLE, MUS_WIN };
inline void sfxPlay(int) {}
inline void musicPlay(int, bool) {}
inline void musicStop() {}
