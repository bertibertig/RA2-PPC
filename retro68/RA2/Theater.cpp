// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The theater table of game.exe 1.006 (0x0079AB68; see Theater.h) and the
// theater globals.

#include "Theater.h"

#include <windows.h>

// game.exe 0x0079AB68 (data): three entries of 0x68 bytes.
TheaterDataType const Theaters[THEATER_COUNT] = {
    {"TEMPERATE", "Name:Temperate", "TEMPERAT", "ISOTEMP", "TEM", "MMT", 'T', 1.0f, 1.6f, 1.0, -1},
    {"SNOW", "Name:Snow", "SNOW", "ISOSNOW", "SNO", "MMS", 'A', 0.8f, 1.1f, 0.75, -1},
    {"URBAN", "Name:Urban", "URBAN", "ISOURB", "URB", "MMU", 'U', 1.0f, 1.6f, 1.0, 0},
};

TheaterType ScenarioTheater = THEATER_NONE;  // Scenario +0x838
TheaterType LastTheater = THEATER_NONE;      // 0x007D88DC
bool ScenarioInit = false;                   // 0x00A40D13

TheaterDataType const *Theater_Data(TheaterType theater)
{
    if (theater < THEATER_TEMPERATE || theater >= THEATER_COUNT)
        return 0;
    return &Theaters[theater];
}

TheaterType Theater_From_Name(char const *name)
{
    if (name == 0)
        return THEATER_NONE;
    for (int i = 0; i < THEATER_COUNT; i++)
        if (_stricmp(Theaters[i].Name, name) == 0)
            return (TheaterType)i;
    return THEATER_NONE;
}
