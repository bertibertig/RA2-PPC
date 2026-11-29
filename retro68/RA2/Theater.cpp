// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The theater table of game.exe 1.006 (0x0079AB68) and its name lookup.
// Init_Theater itself is in Init.cpp (Init.CPP of the exe).

#include "Theater.h"

#include "Scenario.h"

#include <string.h>

#include <windows.h>

// game.exe 0x0079AB68 (three entries, stride 0x68).
TheaterDataType const Theaters[THEATER_COUNT] = {
    {"TEMPERATE", "Name:Temperate", "TEMPERAT", "ISOTEMP", "TEM", "MMT", "T", 1.0f, 1.6f, 1.0, -1, 0},
    {"SNOW", "Name:Snow", "SNOW", "ISOSNOW", "SNO", "MMS", "A", 0.8f, 1.1f, 0.75, -1, 0},
    {"URBAN", "Name:Urban", "URBAN", "ISOURB", "URB", "MMU", "U", 1.0f, 1.6f, 1.0, 0, 0},
};

// game.exe 0x007D88DC
int LastTheater = THEATER_NONE;  // 0x007D88DC
bool ScenarioInit = false;       // 0x00A40D13

TheaterDataType const *Theater_Data(TheaterType theater)
{
    if (theater < THEATER_TEMPERATE || theater >= THEATER_COUNT)
        return 0;
    return &Theaters[theater];
}

TheaterType Scenario_Theater(void)
{
    return (TheaterType)Scen.Theater;
}

// game.exe 0x00837E10, 0x00838A10
unsigned char TheaterPalette[768];
unsigned char UnitPalette[768];

// game.exe 0x00482B10
TheaterType Theater_From_Name(char const *name)
{
    if (name == 0)
        return THEATER_NONE;
    for (int i = 0; i < THEATER_COUNT; i++)
        if (_stricmp(name, Theaters[i].Name) == 0)
            return (TheaterType)i;
    return THEATER_NONE;
}
