// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GDlgSupp.cpp of game.exe 1.006: the player rows shared by the skirmish,
// LAN and Westwood Online setups. Each of the eight players (0 the local
// player, 1..7 the others) has a country combo box with a flag picture
// beside it and a colour combo box; a colour belongs to one player at a
// time (the colour table 0x008660D8). Names are inferred
// (re/symbols/functions.csv).

#ifndef RA2_GDLGSUPP_H
#define RA2_GDLGSUPP_H

#include <windows.h>

// game.exe 0x004D1350 / 0x004D1CB0 / 0x004D0EE0 (__fastcall player): the
// country combo, colour combo and flag picture of a player.
int Country_Combo(int player);
int Color_Combo(int player);
int Flag_Picture(int player);
// game.exe 0x004D1120 (__fastcall country): the country's flag (the PCX
// Preload_Dialog_Background loaded; -2 random, -3 observer), or NULL.
class BSurface;
BSurface *Flag_Of(int country);
// The colour table's colour of MP colour `color` (0x007E6D94), R | G << 8
// | B << 16; 0 out of range (port accessor).
unsigned Combo_Color(int color);
// game.exe 0x004D13B0 / 0x004D1D10 (__fastcall id): the player of a
// country / colour combo, -1 for another control.
int Country_Combo_Player(int id);
int Color_Combo_Player(int id);

// game.exe 0x004D16D0 (__fastcall dialog): every country combo filled.
void Fill_Country_Combos(HWND dialog);
// game.exe 0x004D1EA0: the colour table's names (CSF) and colours, no
// colour taken.
void Init_Color_Table(void);
// game.exe 0x004D2300 (__fastcall dialog): every colour combo filled.
void Fill_Color_Combos(HWND dialog);
// game.exe 0x004D1820 (__fastcall dialog, player): the session's
// country (Side, or SideEx when random/observer) chosen in the player's
// combo, the flag shown.
void Select_Session_Country(HWND dialog, int player);
// game.exe 0x004D23C0 (__fastcall dialog, player): the session's colour
// (Color, -2 when ColorEx is random) given to the player.
void Select_Session_Color(HWND dialog, int player);
// game.exe 0x004D1A90 (__fastcall dialog, id; stack value): the country
// `value` chosen in combo `id`, the flag shown.
void Select_Country(HWND dialog, int id, int value);
// game.exe 0x004D1230 (__fastcall dialog, player): the flag of the
// player's chosen country.
void Show_Flag(HWND dialog, int player);
// game.exe 0x004D2480 (__fastcall dialog, id; stack value): the colour
// `value` given to the player of combo `id` (its old colour freed), and
// every colour combo refilled.
void Select_Color(HWND dialog, int id, int value);
// game.exe 0x004D2700 (__fastcall dialog, id): the same for the colour
// the player has just chosen in combo `id`.
void Color_Changed(HWND dialog, int id);
// game.exe 0x004D1C70 / 0x004D2900 (__fastcall dialog, id; stack item):
// the item data of `item` (-1: the selection) of a country / colour
// combo.
int Country_Of(HWND dialog, int id, int item = -1);
int Color_Of(HWND dialog, int id, int item = -1);
// game.exe 0x004D1420 / 0x004D1D80 (__fastcall value): the status-line
// text of a country / colour (STT:PlayerSide..., STT:PlayerColor...),
// NULL for other values.
wchar_t const *Country_Tool_Tip(int country);
wchar_t const *Color_Tool_Tip(int color);

#if RA2_YURI
// Yuri's Revenge's start position and team columns (gamemd.exe). The
// start table (0x008B3F30, 9 x 12 bytes: label "1".."8", "0"; the player
// who has the position, -1 free, -2 beyond the map's players) works like
// the colour table; the teams are A..D (LETTER_A..D, data 0..3) with
// "---" (GUI:NoneAsSymbols, -2) unless the mode forces allies.
class MPGameModeClass;
// gamemd.exe 0x004E4E60 / 0x004E5940 (__fastcall player).
int Start_Combo(int player);
int Team_Combo(int player);
// The player of a start / team combo, -1 for another control (inlined).
int Start_Combo_Player(int id);
int Team_Combo_Player(int id);
// gamemd.exe 0x004E4F50: the labels, every position free.
void Init_Start_Table(void);
// gamemd.exe 0x004E4FC0 (__fastcall count): the first `count` positions
// free, the rest unavailable.
void Reset_Start_Table(int count);
// gamemd.exe 0x004E5310 (__fastcall dialog): every start combo filled
// (the skirmish's branch; 0x004E50C0 each).
void Fill_Start_Combos(HWND dialog);
// gamemd.exe 0x004E5480 (__fastcall dialog, id; stack value): position
// `value` (-2 "???") given to the player of combo `id`, every start combo
// refilled.
void Select_Start(HWND dialog, int id, int value);
// gamemd.exe 0x004E5700 (__fastcall dialog, id): the same for the
// position just chosen in combo `id`.
void Start_Changed(HWND dialog, int id);
// gamemd.exe 0x004E5AC0: the team labels LETTER_A..LETTER_D.
void Init_Team_Labels(void);
// gamemd.exe 0x004E5D60 (__fastcall dialog): every team combo filled
// (0x004E5B60 each) for the session's mode (0x005E2F80).
void Fill_Team_Combos(HWND dialog);
// gamemd.exe 0x004E5ED0 (__fastcall dialog, id; stack value): team
// `value` chosen in combo `id` (no change when no item has it).
void Select_Team(HWND dialog, int id, int value);
// gamemd.exe 0x004E5900 / 0x004E6030 (__fastcall dialog, id; stack item):
// the item data of a start / team combo (-1: the selection).
int Start_Of(HWND dialog, int id, int item = -1);
int Team_Of(HWND dialog, int id, int item = -1);
#endif

#endif
