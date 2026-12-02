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

// The multiplayer maps (Session +0x640, a DynamicVectorClass<MultiMission
// *>: 0x00A3D8DC items, 0x00A3D8E8 count), in the order of the scan
// (0x00670C50).
struct MultiMission
{
    // game.exe 0x00671670 (__thiscall map, ini, section): one [MultiMaps]
    // entry of a .PKT file, read from the section of the same name.
    MultiMission(class CCINIClass &ini, char const *section);

    wchar_t Description[0x2C];   // +0x000 (Description CSF label or DescriptionText)
    char ScenarioFile[0x104];    // +0x058 section + ".MAP"
    char Digest[0x20];           // +0x15C ("No Digest", else [Digest] of the map's last 100 bytes)
    bool Official;               // +0x17C
    int MinPlayers;              // +0x180 (2)
    int MaxPlayers;              // +0x184 (4)
    int GameModeCount;           // +0x1B4 (the list +0x1A4, from GameMode=)
    char GameModes[8][0x20];

    // game.exe 0x006720C0: the scenario file is "RandMap.Sed".
    bool Is_Random_Map(void) const;
    // game.exe 0x006720E0 (__fastcall map, filter): the map's GameMode
    // list holds `filter` (an empty list counts as "standard").
    bool Allows_Mode(char const *filter) const;
};
int MultiMissionCount(void);
MultiMission *MultiMissionAt(int index);
MultiMission *const *MultiMissionList(void);

class MPGameModeClass;
extern MPGameModeClass *SessionGameMode;   // 0x00A3D29C (Session +0x04)
extern int SessionGameModeID;              // 0x00A3D2B0 (Session +0x18)
extern int SessionScenarioIndex;           // 0x00A3D2B4 (Session +0x1C)
extern int SessionAICount;                 // 0x00A3D2D4 (Session +0x3C)
extern int SessionAIType[8];               // 0x00A3D2DC (Session +0x44; index 1..7)
extern int SessionAICountry[8];            // 0x00A3D2FC (Session +0x64)
extern int SessionAIColor[8];              // 0x00A3D31C (Session +0x84)
extern wchar_t ScenarioDescription[0x2C];  // 0x00A3D342 (Session +0xAA)
extern char ScenarioFile[0x202];           // 0x00A3D8F0 (Session +0x658)
extern char ScenarioDigest[0x22];          // 0x00A3DAF2 (Session +0x85A)
extern int ScenarioFileSize;               // 0x00A3DB14 (Session +0x87C)
extern bool ScenarioOfficial;              // 0x00A3DB18 (Session +0x880)
extern int ScenarioMaxPlayers;             // 0x00A3DB1C (Session +0x884)
// The player's colour and country ([MultiPlayer] Color, ColorEx, Side,
// SideEx; -2 random): Session +0x12C.. (0x00A3D3C4..0x00A3D3D0) and the
// copies the game takes (+0x11C.., 0x00A3D3B4..0x00A3D3C0).
extern int SessionColor, SessionColorEx, SessionSide, SessionSideEx;
extern int SessionColorCopy, SessionColorExCopy, SessionSideCopy, SessionSideExCopy;

// game.exe 0x0066EDB0 (inferred name, __fastcall Session): the session's
// one-time set-up from Init_Bulk_Data. Partial: the map scan (0x00670C50)
// and the unique ID (timeGetTime); the IPX/network managers (0x00482C80,
// 0x0062A340) are not ported.
void Session_One_Time_Init(void);

// game.exe 0x00672160 (inferred name, __thiscall Session): the loading
// progress to `percent` (halved for a random map) when it grows; the
// network games' progress messages (Session.Type 1..4) are not ported.
void Session_Loading_Progress(int percent);

// game.exe 0x00670C50 (inferred name, __fastcall Session): the map list
// from MISSIONS.PKT, the other *.PKT files and the *.MMX map packs. The
// random map templates (*.MPR) are not ported (1.006 ships none).
void Session_Read_Scenario_Descriptions(void);

// game.exe 0x00672810 (inferred name, __fastcall 0x00A3D2B0): no computer
// players, their countries and colours unset.
void Session_Reset_AI_Players(void);

// game.exe 0x00672A30 / 0x00672AE0 (inferred names, __thiscall Session,
// value, pick): the player's country / colour; -2 is random, picked now
// with `pick` (a Multiplay country that is not passive / a colour no
// computer player has) or kept as 0 with Ex -2.
void Session_Set_Side(int side, bool pick);
void Session_Set_Color(int color, bool pick);

// m4.4: the game settings the scenario start reads (Session +0x20..,
// copied from the skirmish dialog).
extern bool SessionBases;       // 0x00A3D2B8 bases (always on in a skirmish)
extern int SessionCredits;      // 0x00A3D2BC the start money
extern bool SessionCrates;      // 0x00A3D2C1
extern int SessionUnitCount;    // 0x00A3D2D0 the start units (UnitCount)
extern int SessionTechLevel;    // 0x007D88D8 (10)
// Phase 7 (m7.4): the set-up's "build off ally" (0x00A3D2C4, read by the
// placement check 0x004991D0) and "MCV repacks" (0x00A3D340, the
// construction yard's undeploy 0x0043FFE0 / 0x00440140 / 0x0044A930).
extern bool SessionBuildOffAlly;
extern bool SessionMCVRepacks;

// One player of the session (the exe's NodeNameType list 0x00A3FA80,
// count 0x00A3FA8C; in a skirmish only the human).
struct PlayerNodeStruct
{
    wchar_t Name[0x15];         // +0x00 the handle
    int Country;                // +0x4B HouseTypeClass index (-3 observer)
    int CountryEx;              // +0x4F (-2 random)
    int Color;                  // +0x53 session colour 0..7
    int ColorEx;                // +0x57 (-2 random)
    int Team;                   // +0x5B (-1 for an observer)
    int House;                  // +0x5F the house's ArrayIndex once made
};
enum { MAX_PLAYER_NODES = 8 };
extern PlayerNodeStruct SessionPlayers[MAX_PLAYER_NODES];
extern int SessionPlayerCount;

// Part of game.exe 0x006829F0 (the skirmish dialog's start): the human's
// node from the handle, SessionSide and SessionColor.
void Session_Make_Skirmish_Player(void);
// game.exe 0x00672BB0 (inferred name): the random countries (a Multiplay,
// not passive country) and colours (one no other player has) of the
// players and computer players, through Scen.Random (before the game's
// seed, so these draws are not part of the game's stream).
void Session_Resolve_Random_Players(void);

#endif
