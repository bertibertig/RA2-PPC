// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// netshare.cpp of game.exe 1.006: what the skirmish, LAN and Westwood
// Online setups share about the chosen map (its player count, the
// session's copy of its name and file, the preview, the labels of mode
// and map) and the map choice, dialog 0x6B ("Karte wählen"). Names are
// inferred (re/symbols/functions.csv).

#ifndef RA2_NETSHARE_H
#define RA2_NETSHARE_H

#include <windows.h>

class MPGameModeClass;

// game.exe 0x005C6600 (__fastcall index): the number of players map
// `index` has room for: its start waypoints 0..7, else [RandomMap]
// NumPlayers; 0 for an index out of range.
int Scenario_Max_Players(int index);
// game.exe 0x005C7C30 (__fastcall index): map `index` becomes the
// session's scenario (description, digest, file, official, the players
// the mode allows, the file size); -1 clears it. False when its file is
// missing.
bool Select_Scenario(int index);
// game.exe 0x005C7570 (__fastcall dialog): the preview of the session's
// scenario, read anew; the dialog is repainted.
void Load_Preview(HWND dialog);
// game.exe 0x005C3450 (__fastcall dialog, mode) / 0x005C34B0 (__fastcall
// dialog): the mode's name into static 0x6EC, the scenario's description
// into static 0x5A8.
void Set_Mode_Label(HWND dialog, MPGameModeClass const *mode);
void Set_Map_Label(HWND dialog);
// game.exe 0x005C6960 (__fastcall parent): the map choice over the
// shell; returns 2 when cancelled, else 1 (the session holds the new
// mode and map).
int Map_Dialog(HWND parent);

#endif
