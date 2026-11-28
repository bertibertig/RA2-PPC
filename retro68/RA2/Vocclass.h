// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The sound calls of the front end, as logged stand-ins until VocClass and
// the audio thread exist (Phase 3 m3.3). This is the one place m3.3 fills
// in; the reconstructed callers already call it where the exe plays.

#ifndef RA2_VOCCLASS_H
#define RA2_VOCCLASS_H

// game.exe 0x00713DB0 (VocClass::PlayGlobal, __fastcall index, priority;
// stack volume, ...) with the sound index the exe reads from the Rules
// object (0x00839848) at `rules_offset`: the callers pass the offset
// because the Rules object is not ported. Priority and volume are what
// every front-end caller passes (0x2000, 1.0f).
void Play_Rules_Sound(int rules_offset, int priority, float volume);

// game.exe 0x00406EA0 (inferred name Audio_Service): services the audio
// object (0x00831438) at most every 0x21 ms (0x004041B0, 0x00714330,
// 0x00715BA0, the theme 0x006E7CD0, 0x007717C0). A no-op without audio.
void Audio_Service(void);

#endif
