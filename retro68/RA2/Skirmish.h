// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Skirmish.cpp of game.exe 1.006: the skirmish setup (dialog 0x102).

#ifndef RA2_SKIRMISH_H
#define RA2_SKIRMISH_H

// game.exe 0x00683BF0 (inferred name Skirmish_Dialog): runs the setup;
// true when "Spiel starten" ended it (the game then starts), false for
// "Zurück". The settings go to RA2.INI either way (0x00670380).
bool Skirmish_Dialog(void);

// game.exe 0x00682930 (inferred name, __fastcall players): the open setup
// has a computer player in a row beyond the first `players` (the map
// choice asks before taking a smaller map).
bool Skirmish_AI_Beyond(int players);

#endif
