// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Scenario.CPP of game.exe 1.006: SavegameInformation, the
// summary a save game carries in its "\005SummaryInformation" property
// set (FMTID_SummaryInformation, read by the load dialog's list,
// Loaddlg.cpp), and ScenarioClass with the scenario start and load
// (Start_Scenario, Read_Scenario, Read_Scenario_INI; milestone m4.1).

#ifndef RA2_SCENARIO_H
#define RA2_SCENARIO_H

#include <windows.h>

// 0x3F4 bytes in the exe (constructor 0x00659240); field offsets in the
// comments, the property ID in brackets.
struct SavegameInformation
{
    // game.exe 0x00659240
    SavegameInformation(void);

    // game.exe 0x00657FA0 (__fastcall name): the property set of the
    // compound file `name` read (StgOpenStorage, then Read 0x00659A90);
    // false when it is no save game.
    bool ReadFromFile(char const *name);

    int InternalVersion;          // +0x000 [0x10] (the exe's own: 0x007F1B18)
    int Version;                  // +0x004 [9]
    wchar_t Description[0x80];    // +0x008 [2 title] the scenario's description
    wchar_t PlayerHouse[0x40];    // +0x108 [3 subject]
    int CampaignIndex;            // +0x188 [0x65] (inferred name)
    int ScenarioNumber;           // +0x18C [0x64] (inferred name)
    char PlayerName[0x40];        // +0x294 [4 author]
    char ExecutableName[0x40];    // +0x2D4 [0x12 application name]
    FILETIME StartTime;           // +0x3D8 [0xC create time]
    FILETIME PlayTime;            // +0x3E0 [0xA edit time]
    FILETIME LastSaveTime;        // +0x3E8 [0xD last save time]
    int GameType;                 // +0x3F0 [0x66] (Session.Type of the saved game)
};

// The save game version of this executable (0x007F1B18; Yuri's Revenge
// gamemd.exe 0x0083D560: Red Alert 2 saves are "old" there).
#if RA2_YURI
int const SAVEGAME_VERSION = 0x2B898;
#else
int const SAVEGAME_VERSION = 0x288CC;
#endif

#include "Cell.h"
#include "Random.h"
#include "Typelist.h"

class CCINIClass;

enum {
#if RA2_YURI
    // gamemd.exe 0x0068BD80 (Is_Waypoint_Valid), 0x0068BDC0 (Read): 0x2BE
    // waypoints ("A".."ZZ"; YR's maps use them, ALL01umd up to 700).
    WAYPOINT_COUNT = 702,      // Scen +0x632 CellStruct[702]
#else
    WAYPOINT_COUNT = 101,      // Scen +0x632 CellStruct[101]
#endif
    WAYPOINT_SAVE_COUNT = 101, // game.exe's save image (Scen +0x632..+0x7C6)
    WAYPOINT_HOME = 0x62,      // [Basic] HomeCell default (98)
    VARIABLE_COUNT = 50        // [VariableNames]
};

// m5.4: SpecialClass bits (Scen +0x000 and the global Special 0x00A40920;
// names after the Westwood code base). SpecialClass::Init 0x0068B320
// leaves IsTSpread and bit 15 set (bit 3 from the registry);
// SpecialClass::Read_INI 0x0068B5A0 reads [SpecialFlags], the Tiberium
// bits only in the campaign; every multiplayer start ORs 0xC0 into the
// global Special, which Read_Scenario_Data copies to Scen.
enum {
    SPECIAL_TGROWTH = 0x40,     // IsTGrowth ([SpecialFlags] TiberiumGrows): growth timer * 0.3
    SPECIAL_TSPREAD = 0x80,     // IsTSpread ([SpecialFlags] TiberiumSpreads)
    SPECIAL_INIT = 0x8080       // 0x0068B320 (the registry bit 3 left clear)
};

// One scenario variable ([VariableNames] "name,value"): 0x29 bytes at
// Scen +0x1210.
struct ScenarioVariable
{
    char Name[0x28];
    bool Value;
};

// ScenarioClass of game.exe 1.006 (one object, the pointer at 0x00A3D290).
// Only the fields the scenario load fills; offsets of the exe's object in
// the comments. Names after YRpp where they match.
class ScenarioClass
{
public:
    // game.exe 0x0065B830 (inferred name Init): the defaults (the exe's
    // constructor and the clear before every load call it).
    void Init(void);
    // game.exe 0x00661980 (ScenarioClass::Read_INI, partial): [Basic],
    // [Lighting]; the player house set-up after it is not ported.
    void Read_INI(CCINIClass &ini);
    // game.exe 0x00663280 (inferred name): [Waypoints] "%d=%d" (cell =
    // value % 1000, value / 1000).
    void Read_Waypoints(CCINIClass &ini);
    // game.exe 0x00663240 (inferred name): the waypoint is set.
    bool Is_Waypoint_Valid(int waypoint) const;
    // game.exe 0x00663400 (inferred name): sets a waypoint (the cell gets
    // flag bit 2).
    void Set_Waypoint(int waypoint, CellStruct const &cell);
    CellStruct Get_Waypoint(int waypoint) const { return Waypoints[waypoint]; }

    // m5.4: SpecialClass (+0x000, a 32-bit bit field; SPECIAL_*). Only
    // the Tiberium bits are used so far.
    unsigned Special;               // +0x000
    char NextScenario[0x104];       // +0x004 [Basic] NextScenario
    char AltNextScenario[0x104];    // +0x108 [Basic] AltNextScenario
    int HomeCell;                   // +0x20C [Basic] HomeCell (WAYPOINT_HOME)
    int AltHomeCell;                // +0x210 [Basic] AltHomeCell
    int UniqueID;                   // +0x214 (+10000 per map read)
    RandomClass Random;             // +0x218 the game's generator (Init_Random seeds it)
    int Difficulty;                 // +0x60C the player's (from 0x00A3D2D8)
    int CDifficulty;                // +0x610 the computer's (2 - Difficulty)
    int ElapsedTimeStart;           // +0x614 (-1 until Start_Scenario sets it)
    CellStruct Waypoints[WAYPOINT_COUNT];  // +0x632
    // m6.4: the campaign's mission number (inferred name): 1 from the
    // constructor 0x0065B4F0 and from the restart 0x0065E590, +1 in
    // Do_Win 0x0065D7F0; THEME.INI's Scenario= compares with it.
    int MissionNumber;              // +0x834
    int Theater;                    // +0x838 TheaterType
    char FileName[0x104];           // +0x83C upper-cased scenario name
    int IntroMovie;                 // +0x9BC [Basic] Intro (movie index, -1)
    int BriefMovie;                 // +0x9C0 Brief
    int WinMovie;                   // +0x9C4 Win
    int LoseMovie;                  // +0x9C8 Lose
    int ActionMovie;                // +0x9CC Action
    int PostScoreMovie;             // +0x9D0 PostScore
    int PreMapSelectMovie;          // +0x9D4 PreMapSelect
    int Theme;                      // +0x11F8 [Basic] Theme (theme index, -1)
    double CarryOverMoney;          // +0x1200
    int CarryOverCap;               // +0x1208
    int Percent;                    // +0x120C
    ScenarioVariable Variables[VARIABLE_COUNT];  // +0x1210 (Variables[0].Value, +0x1238, picks AltHomeCell)
    CellStruct ViewCell;            // +0x2214.. the start view (the exe keeps its coordinates)
    bool FreeRadar;                 // +0x2228
    bool TrainCrate;                // +0x2229
    bool TiberiumGrowthEnabled;     // +0x222A
    bool VeinGrowthEnabled;         // +0x222B
    bool IceGrowthEnabled;          // +0x222C
    bool EndOfGame;                 // +0x2230
    bool TimerInherit;              // +0x2231
    bool SkipScore;                 // +0x2232
    bool OneTimeOnly;               // +0x2233
    bool SkipMapSelect;             // +0x2234
    bool TruckCrate;                // +0x2235
    bool FillSilos;                 // +0x2236
    bool TiberiumDeathToVisceroid;  // +0x2237
    bool IgnoreGlobalAITriggers;    // +0x2238
    bool IsAllied;                  // +0x2239 (the player's side is 0)
#if RA2_YURI
    // gamemd.exe +0x34B8: the player's side index (0 Allied, 1 Soviet,
    // 2 Yuri; HouseType +0xBC), set before Init_Side_Art (0x00684620,
    // 0x00686B20). The port keeps IsAllied = (PlayerSide == 0) beside it.
    int PlayerSide;
#endif
    bool MultiplayerOnly;           // +0x223A
    bool IsRandom;                  // +0x223B
    int ScenarioIndex;              // +0x224C (Start_Scenario's argument)
    int StartingDropships;          // +0x2250
    // [Lighting] (+0x22A8..): the INI's doubles times 100 (Ground and
    // Level times 1000), truncated.
    int AmbientOriginal;            // +0x22A8
    int AmbientCurrent;             // +0x22AC
    int AmbientTarget;              // +0x22B0
    int Red;                        // +0x22B4
    int Green;                      // +0x22B8
    int Blue;                       // +0x22BC
    int Ground;                     // +0x22C0
    int Level;                      // +0x22C4
    int IonAmbient;                 // +0x22C8
    int IonRed;                     // +0x22CC
    int IonGreen;                   // +0x22D0
    int IonBlue;                    // +0x22D4
    int IonGround;                  // +0x22D8
    int IonLevel;                   // +0x22DC
    int Unknown22E0[4];             // +0x22E0 (200, 0xAF, 0x96, 0x7D)
    int Unknown22F0[2];             // +0x22F0 (100, 100)
    int NukeAmbientChangeRate;      // +0x22F8
    bool IsLoading;                 // +0x22FC (Read_Scenario sets it while it loads)
    int InitTime;                   // +0x2300 [Basic] InitTime (10000)
    short Stage;                    // +0x2304 the MAPSEL.INI stage (MapSel 0x0058F900; campaign pass 2)
    // ---- campaign pass 3: [Ranking] and the mission time (the score) ----
    // ParTimeEasy/Medium/Hard (INIClass::Get_Time 0x00510460, 1/60 s;
    // default 0xE10) and the score's texts' CSF labels.
    int ParTime[3];                 // +0x2308
    char UnderParTitle[0x1F];       // +0x2314
    char UnderParMessage[0x1F];     // +0x2333
    char OverParTitle[0x1F];        // +0x2352
    char OverParMessage[0x1F];      // +0x2371
    // +0x61C: the mission time (SystemTimer ticks, timeGetTime >> 4) up
    // to ElapsedTimeStart; the exe's Scenario object keeps it from its
    // construction on (no clear sets it back).
    int ElapsedTimeTotal;           // +0x61C
    // ---- end ----
    bool Official;                  // [Basic] Official (read by 0x0065EB40; where it goes is not traced)

    // m5.6: the campaign's MISSION.INI [<FileName>] (0x0065EB40).
    wchar_t UINameText[0x2D];       // +0x940 UIName='s CSF text
    wchar_t Briefing[0x400];        // +0x9D8 Briefing='s CSF text
    char BriefingLabel[0x20];       // +0x11D8 Briefing=
    char UIName[0x20];              // +0x99A UIName=
    char LoadMessage[0x20];         // +0x2390 LSLoadMessage=
    char LoadBriefing[0x20];        // +0x23AF LSLoadBriefing=
    int BriefLoc640[2];             // +0x23D0 LS640BriefLocX/Y
    int BriefLoc800[2];             // +0x23D8 LS800BriefLocX/Y
    char LoadScreen640[0x40];       // +0x23E0 LS640BkgdName= (the loading picture)
    char LoadScreen800[0x40];       // +0x2420 LS800BkgdName=
    // m5.6 end
};

extern ScenarioClass Scen;          // *0x00A3D290
extern int NewINIFormat;            // 0x00A40D24 [Basic] NewINIFormat (inferred name)
// 0x00A40774 (ScenarioInit in YRpp; ScenarioLoading here, as the port's
// ScenarioInit is 0x00A40D13): non-zero while a scenario is read
// (Read_Scenario_Data counts it up); Unlimbo skips Can_Enter_Cell then.
// The start set-up runs with it 0.
extern int ScenarioLoading;

class HouseClass;
class TechnoClass;


// m4.4: the houses and the start of a multiplayer game (Scenario.CPP).
// game.exe 0x0065FBB0 (inferred name Create_Multiplayer_Houses): a house
// per session player (in colour order; the first is the player), one per
// computer player, then Neutral and Special.
void Create_Multiplayer_Houses(void);
// game.exe 0x0065FFF0 (inferred name Start_Waypoints): the start
// waypoints 0.. (consecutive valid ones, at least as many as players).
void Start_Waypoints(TypeList<CellStruct> &cells);
// game.exe 0x00660B60 (inferred name Scatter_Unlimbo): the object onto
// `cell` (when no techno is there, or infantry joins infantry), else onto
// a cell at distance start..31 in one of eight directions (from a random
// one; a second pass jitters each by one cell).
bool Scatter_Unlimbo(TechnoClass *object, CellStruct const &cell, int start);
// game.exe 0x0065E8C0 (inferred name Multiplayer_Start): the start
// positions and units, crates, the alliances with Special.
void Multiplayer_Start(void);
// Port: RA2_START_CHECK=1 logs the houses, the objects and the revealed
// cells after the load (compared with the reference's dump).
void Start_Check_Log(void);

// game.exe 0x0065BC70 (inferred name Start_Scenario, __thiscall name):
// starts the scenario `name` (index for the campaigns, -1 else); the
// map's Intro/Brief movie plays first, its Action movie after the load
// with `play_movies` (DL; false for the replay after a loss and the
// restart). Partial, see Scenario.cpp. True when it was read.
bool Start_Scenario(char const *name, bool play_movies, int index);
// game.exe 0x0065C7D0 (__fastcall name): the loading screen, then
// Read_Scenario_INI, then the fill-in. True when it was read.
bool Read_Scenario(char const *name);
// game.exe 0x0065E760 (__fastcall name): the scenario INI loaded, then
// 0x0065EB40 reads it. True when it was read.
bool Read_Scenario_INI(char const *name);

#endif
