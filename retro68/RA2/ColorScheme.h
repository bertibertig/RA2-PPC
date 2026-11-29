// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The house colour schemes of game.exe 1.006 (ColorScheme, 0x33C bytes;
// the list 0x00AB6EFC, count 0x00AB6F08). Class name from YRpp's layout
// facts; the file name is inferred (the functions lie at 0x00663690 ..
// 0x00663D90, between Scenario.cpp and the session code).
//
// A scheme is a copy of the unit palette (UNIT<theater>.PAL) whose remap
// range 16..31 holds sixteen shades of the [Colors] entry's HSV colour,
// and a LightConvertClass over that palette: units, infantry and
// buildings of a house draw through it (TechnoClass vtable +0x1CC,
// 0x006D1480). RulesClass::Read_Colors (0x00647E60) makes two schemes per
// [Colors] entry, one with 1 shade and one with 53 (indices 2k and 2k+1,
// see House.cpp Color_Scheme_Index); Init_Theater (0x00519E70) rebuilds
// every scheme's palette and convert from the new theater's palettes.
//
// The port builds the list on the first Init_Theater after the rules were
// read (the exe builds it in Read_Colors from whatever 0x00838A10 holds
// then and rebuilds it in Init_Theater; only the second state is ever
// drawn with).

#ifndef RA2_COLORSCHEME_H
#define RA2_COLORSCHEME_H

#include "Typelist.h"

class LightConvertClass;
class HouseClass;

class ColorScheme
{
public:
    // game.exe 0x006639F0: the scheme `name` (`hsv` H, S, V 0..255) over
    // `palette` (the unit palette, 8-bit components) with `shades`
    // shades, added to ColorSchemes.
    ColorScheme(char const *name, unsigned char const hsv[3], unsigned char const *palette,
                unsigned char const *eightbitpalette, int shades);
    // game.exe 0x00663B10 (inferred): the convert is deleted.
    ~ColorScheme(void);

    // game.exe 0x00663B40 (inferred name Init_Convert): the palette and the
    // light convert rebuilt from `palette` (0x00663690; the light colour
    // 1000, 1000, 1000).
    void Init_Convert(unsigned char const *palette, unsigned char const *eightbitpalette);

    int ID;                           // +0x000 the index in ColorSchemes
    unsigned char Palette[768];       // +0x004 the unit palette with the remap range
    char Name[0x20];                  // +0x304 (a strdup in the exe)
    unsigned char HSV[3];             // +0x308
    LightConvertClass *LightConvert;  // +0x30C
    int ShadeCount;                   // +0x310
};

extern TypeList<ColorScheme *> ColorSchemes;  // 0x00AB6EFC

// game.exe 0x00663CA0 (YRpp ColorScheme::FindOrAllocate): the index of the
// scheme `name` with `shades`, made over the unit palette when missing.
int Color_Scheme_Find_Or_Make(char const *name, unsigned char const hsv[3], int shades);

// Init_Theater's part (0x00519E70, after UNIT<theater>.PAL): the schemes of
// the rules' [Colors] (made on the first call, as Read_Colors would) and
// every scheme's palette and convert rebuilt from TheaterPalette and
// UnitPalette.
void Color_Schemes_Init_Theater(void);

// TechnoClass vtable +0x1CC (0x006D1480) without the custom palettes and
// the disguise: the light convert of the house's colour scheme; 0 when the
// schemes are not built.
LightConvertClass *House_Light_Convert(HouseClass const *house);

#endif
