// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The theaters of game.exe 1.006: the enum (ScenarioClass::Theater at
// Scenario +0x838 holds one of these; -1 before a map is read) and the
// exe's table of their names (0x0079AB68, 3 entries of 0x68 bytes, read
// at 0x005D7630 and the type classes' Init(theater) functions as
// `0x0079ABAC + theater * 0x68` (Extension) and `0x0079ABB4 + theater *
// 0x68` (Letter)). Kept minimal: the type classes, the map and the theater
// loading share it.

#ifndef RA2_THEATER_H
#define RA2_THEATER_H

enum TheaterType {
    THEATER_NONE = -1,
    THEATER_TEMPERATE = 0,
    THEATER_SNOW = 1,
    THEATER_URBAN = 2,
    THEATER_COUNT = 3
};

// One entry of the table (0x68 bytes in the exe; offsets of the fields).
struct TheaterDataType {
    char const *Name;       // +0x00 [16] "TEMPERATE" (also the map's [Map] Theater= value)
    char const *UIName;     // +0x10 [32] "Name:Temperate" (CSF label)
    char const *Root;       // +0x30 [10] "TEMPERAT" (TEMPERAT.MIX, TEMPERAT.INI)
    char const *IsoRoot;    // +0x3A [10] "ISOTEMP" (ISOTEMP.MIX)
    char const *Extension;  // +0x44 [4] "TEM": tile/object file extension, TEM.MIX
    char const *MMRoot;     // +0x48 [4] "MMT"
    char Letter;            // +0x4C [4] 'T': the second letter of NewTheater images
    float Float50;          // +0x50 (1.0, 0.8, 1.0; meaning not analysed yet)
    float Float54;          // +0x54 (1.6, 1.1, 1.6)
    double Double58;        // +0x58 (1.0, 0.75, 1.0)
    int Int60;              // +0x60 (-1, -1, 0)
};

extern TheaterDataType const Theaters[THEATER_COUNT];  // 0x0079AB68

// The current map's theater (ScenarioClass::Theater, Scenario +0x838,
// until ScenarioClass is ported; the map reader sets it). THEATER_NONE
// until a map is read.
extern TheaterType ScenarioTheater;
// The theater whose images are loaded (0x007D88DC, -1 at start; set by
// DisplayClass::Init_Theater, 0x0049CFD0). The type classes' Init(theater)
// skip reloading when it equals the new theater (unless ScenarioInit).
extern TheaterType LastTheater;
// 0x00A40D13 (inferred name): set while a scenario is being initialised
// (0x00515110 clears it, 0x0058A9C0 sets it around the house set-up);
// forces the Init(theater) reloads.
extern bool ScenarioInit;

// The table entry, or 0 for THEATER_NONE / out of range.
TheaterDataType const *Theater_Data(TheaterType theater);
// A theater name (Name, case-insensitive) as a TheaterType, THEATER_NONE
// when unknown. A port helper; the exe's own lookup is the map reader's.
TheaterType Theater_From_Name(char const *name);

#endif
