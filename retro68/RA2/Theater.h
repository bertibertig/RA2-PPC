// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The theaters of game.exe 1.006: the static table at 0x0079AB68 (three
// entries of 0x68 bytes, TheaterTypeClass in YRpp terms) and Init_Theater
// (Init.CPP 0x00519E70, Init.cpp of the port). File name of the table
// inferred (it sits in .rdata between Init.CPP's and Display.CPP's data).

#ifndef RA2_THEATER_H
#define RA2_THEATER_H

typedef enum TheaterType {
    THEATER_NONE = -1,
    THEATER_TEMPERATE = 0,
    THEATER_SNOW = 1,
    THEATER_URBAN = 2,
    THEATER_COUNT = 3
} TheaterType;

// One entry of 0x0079AB68 (stride 0x68).
struct TheaterDataType
{
    char Name[16];        // +0x00 "TEMPERATE" ([Map] Theater=)
    char UIName[32];      // +0x10 "Name:Temperate" (CSF label)
    char Root[10];        // +0x30 "TEMPERAT": <Root>.MIX, <Root>.PAL, <Root>.INI
    char IsoRoot[10];     // +0x3A "ISOTEMP": <IsoRoot>.MIX
    char Suffix[4];       // +0x44 "TEM": <Suffix>.MIX, UNIT<Suffix>.PAL, ISO<Suffix>.PAL, tile extension
    char MMSuffix[4];     // +0x48 "MMT": marble madness tile extension
    char Letter[2];       // +0x4C "T": the theater letter of shape names
    float RadarTerrainBrightness;  // +0x50 (1.0, 0.8, 1.0; meaning inferred)
    float Unknown54;      // +0x54 (1.6, 1.1, 1.6)
    double Unknown58;     // +0x58 (1.0, 0.75, 1.0)
    int Unknown60;        // +0x60 (-1, -1, 0)
    int Unknown64;        // +0x64 (0)
};

extern TheaterDataType const Theaters[THEATER_COUNT];  // 0x0079AB68

// game.exe 0x00482B10 (inferred name): [Map] Theater= name to index
// (strcmpi over the table), THEATER_NONE if unknown.
TheaterType Theater_From_Name(char const *name);

// game.exe 0x00519E70 (Init.cpp): the theater's archives and palettes.
void Init_Theater(TheaterType theater);

// The theater whose archives are mounted (0x007D88DC, -1 before the
// first scenario).
// The type classes' Init(theater) functions (0x005DC960 and the others)
// skip reloading their images when the new theater equals it, unless
// ScenarioInit is set.
extern int LastTheater;

// 0x00A40D13 (inferred name): set while a scenario is being initialised
// (0x00515110 clears it, 0x0058A9C0 sets it around the house set-up);
// forces the Init(theater) reloads.
extern bool ScenarioInit;

// The table entry, or 0 for THEATER_NONE / out of range.
TheaterDataType const *Theater_Data(TheaterType theater);

// ScenarioClass::Theater (Scenario +0x838) as a TheaterType.
TheaterType Scenario_Theater(void);

// The theater palettes Init_Theater loads (8-bit components after the
// 6-bit file values were shifted by two).
extern unsigned char TheaterPalette[768];  // 0x00837E10 <Root>.PAL
extern unsigned char UnitPalette[768];     // 0x00838A10 UNIT<Suffix>.PAL

#endif
