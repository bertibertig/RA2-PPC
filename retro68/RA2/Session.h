// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SessionClass of game.exe 1.006 (Session.CPP; the one object
// 0x00A3D298): the multiplayer settings. So far what the network options
// dialog (MainOpt.cpp) and the skirmish setup (Skirmish.cpp) need: the
// two [MultiPlayer] values the options show, the player's handle and the
// skirmish preferences ([Skirmish] of RA2.INI).

#ifndef RA2_SESSION_H
#define RA2_SESSION_H

extern bool SendDelay;           // 0x00A40188 (RA2.INI [MultiPlayer] SendDelay)
extern int PortNumberOverride;   // 0x00A4025C (RA2.INI [MultiPlayer] PortNumberOverride)
extern int SessionType;          // 0x00A3D298 Session.Type: 0 campaign, 3 LAN, 4 WOL, 5 skirmish
extern char PlayerHandle[0x14];  // 0x00A3D3A0 (Session +0x108) [MultiPlayer] Handle (TXT_NONAME), as ANSI

// The game preferences of one kind of game (Session +0x13C.. for the
// skirmish: 0x00A3D3D4; LAN and WOL follow), as RA2.INI keeps them.
struct GamePrefsStruct
{
    int GameMode;                // +0x00 GameMode= (an MPGameModeClass ID)
    int ScenIndex;               // +0x04
    int GameSpeed;               // +0x08 0 fastest .. 6 slowest
    int Credits;                 // +0x0C
    int UnitCount;               // +0x10
    bool ShortGame;              // +0x14
    bool SuperWeaponsAllowed;    // +0x15
    bool BuildOffAlly;           // +0x16
    bool MCVRepacks;             // +0x17
    bool CratesAppear;           // +0x18
    int SlotType[7];             // +0x28 + slot * 0xC: 1 none, 4 hard, 5 normal, 6 easy AI
    int SlotCountry[7];          // +0x2C (-2 random)
    int SlotColor[7];            // +0x30 (-2 random)
};
extern GamePrefsStruct SkirmishPrefs;  // 0x00A3D3D4

// RulesClass [MultiplayerDialogSettings] (Rules +0x10E8.., read by
// 0x0064B690): the ranges and defaults of the skirmish dialog's sliders
// and check boxes. Until RulesClass is ported the port reads them here.
struct MPDialogSettingsStruct
{
    int MinMoney;                // +0x10E8
    int Money;                   // +0x10EC
    int MaxMoney;                // +0x10F0
    int MoneyIncrement;          // +0x10F4
    int MinUnitCount;            // +0x10F8
    int UnitCount;               // +0x10FC
    int MaxUnitCount;            // +0x1100
    int GameSpeed;               // +0x1108
    bool Crates;                 // +0x1119
    bool ShortGame;              // +0x111E
    bool MCVRedeploys;           // +0x1120
    bool SuperWeaponsAllowed;    // +0x1121
    bool BuildOffAlly;           // +0x1122
};
extern MPDialogSettingsStruct MPDialogSettings;

class CCINIClass;
// Part of game.exe 0x0064B690 (RulesClass::MultiplayerDialogSettings, the
// keys above).
void Rules_Read_Multiplayer_Dialog_Settings(CCINIClass &ini);

// game.exe 0x0066F3A0 (inferred name, __thiscall Session): the
// multiplayer settings from RA2.INI. Partial (see Session.cpp).
void Session_Read_MultiPlayer_Settings(void);

// game.exe 0x0066F1F0 (inferred name Read_Game_Prefs, __thiscall prefs):
// one [Skirmish]/[LAN]/[WonlinePref] section; the first slot's type
// defaults to `first`, the others to `other`.
void Read_Game_Prefs(GamePrefsStruct &prefs, CCINIClass &ini, char const *section, int other, int first);

#endif
