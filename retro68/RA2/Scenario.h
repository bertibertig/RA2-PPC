// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Scenario.CPP of game.exe 1.006. So far only SavegameInformation, the
// summary a save game carries in its "\005SummaryInformation" property
// set (FMTID_SummaryInformation, read by the load dialog's list,
// Loaddlg.cpp). ScenarioClass follows with the game logic.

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

// The save game version of this executable (0x007F1B18).
int const SAVEGAME_VERSION = 0x288CC;

#endif
