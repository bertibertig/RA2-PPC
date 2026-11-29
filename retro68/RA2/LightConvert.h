// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LightConvertClass of game.exe 1.006 (LightConvert.cpp, vtable from the
// RTTI LightConvertClass, 0x1B4 bytes): a ConvertClass for the theater's
// ISO palette tinted by a red/green/blue light (1000 = 1.0 each). The
// tactical view draws every cell's tiles, overlays and smudges through the
// light convert of its colour; cells of the same colour share one (the
// list 0x0083239C, entry 0 the untinted one). The shade tables (ShadeCount
// 27 or 53) scale the tinted palette from black to twice its brightness;
// the alpha remap (Alpha_Lighting_Remap) picks a shade per pixel from the
// cell's intensity and the shroud/alpha buffer.

#ifndef RA2_LIGHTCONVERT_H
#define RA2_LIGHTCONVERT_H

#include "Convert.h"

class LightConvertClass : public ConvertClass
{
public:
    // game.exe 0x00538860: `palette` the 8-bit palette to tint,
    // `eightbitpalette` the game palette, the light `red`, `green`, `blue`;
    // `skip_blitters` leaves the blitters for the first use;
    // `table` (0: the default 0x007DF768, every colour tinted) marks the
    // colours that are tinted (0 entries only get the brightness ramp).
    LightConvertClass(unsigned char const *palette, unsigned char const *eightbitpalette,
                      Surface *surface, int red, int green, int blue, bool skip_blitters,
                      unsigned char const *table, int shadecount);
    virtual ~LightConvertClass(void) {}

    // game.exe 0x00538AA0 (vtable +0x04, inferred name Update_Colors): the
    // shade tables for the light (-1: keep the stored one). `ion` stores it
    // as the ion storm colour (+0x1A4) instead.
    void Update_Colors(int red, int green, int blue, bool ion);

    unsigned char const *Palette;   // +0x188
    unsigned char const *Table;     // +0x190 (0x007DF768 by default)
    int RefCount;                   // +0x194 the cells that use it
    int Red;                        // +0x198
    int Green;                      // +0x19C
    int Blue;                       // +0x1A0
    int IonRed;                     // +0x1A4
    int IonGreen;                   // +0x1A8
    int IonBlue;                    // +0x1AC
    bool IonActive;                 // +0x1B0
};

// game.exe 0x005385A0 (YRpp ScenarioClass::ScenarioLighting): a light
// colour clamped to 0..1000 and rounded down to the detail level's step
// (Options.DetailLevel 0: 128, 1: 64, 2: 32).
void Scenario_Lighting(int &red, int &green, int &blue);

// game.exe 0x00529590 (inferred name): the light convert of that colour
// (after Scenario_Lighting), made when there is none yet. 1000/1000/1000
// is the default one (entry 0). 0 before the primary surface exists.
LightConvertClass *Get_Light_Convert(int red, int green, int blue);
// game.exe 0x00529720 (inferred name): every light convert deleted, the
// default one (ShadeCount 53, blitters made) created, the work cell's light
// reset and every cell's light convert pointer cleared (the theater
// change 0x00529870, the scenario lighting 0x00661980, the map's
// Init_IO 0x0049E570).
void Reset_Light_Converts(void);
// The light converts (DynamicVectorClass at 0x00832398: items 0x0083239C,
// count 0x008323A8).
extern LightConvertClass **LightConverts;
extern int LightConvertCount;

// game.exe 0x0041E3E0 (inferred name): the alpha lighting remap for
// `shadecount` shades, shared (counted): 256 rows of 256 shade offsets
// (shade << 8), row r column a: min(a * r * (shadecount - 1) / 0x7E02,
// shadecount - 1). Released with 0x0041E510.
unsigned short const *Alpha_Lighting_Remap(int shadecount);

#endif
