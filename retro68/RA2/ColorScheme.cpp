// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The house colour schemes (ColorScheme.h).

#include "ColorScheme.h"

#include "Dsurface.h"
#include "Externs.h"
#include "House.h"
#include "LightConvert.h"
#include "Matrix3d.h"
#include "Rules.h"
#include "Theater.h"
#include "ra2_platform.h"
#include "win32.h"

#include <string.h>

TypeList<ColorScheme *> ColorSchemes;

// game.exe 0x004FF050 (LdPrgMgr.cpp): H, S, V to R | G << 8 | B << 16.
unsigned HSV_To_RGB(int h, int s, int v);

// The light convert's tint table of the schemes (0x007F264C: every colour
// tinted, the same as LightConvertClass's default).
static unsigned char const *const SchemeTintTable = 0;

// game.exe 0x00663690 (fastcall hsv, palette; eightbitpalette, dest,
// surface, shades, red, green, blue, table): `palette` copied to `dest`,
// entries 16..31 the colour's ramp, a new light convert over `dest`.
// Entry 16 + i gets S * sin(0.8727 + 0.04654 i) and V * cos(0.3491 +
// 0.08145 i) (V * cos(pi/16) for i = 0), the hue unchanged; the products
// are truncated (_ftol) to bytes.
static LightConvertClass *Make_Scheme_Convert(unsigned char const hsv[3],
                                              unsigned char const *palette,
                                              unsigned char const *eightbitpalette,
                                              unsigned char *dest, int shades)
{
    memcpy(dest, palette, 768);
    double s = (double)hsv[1];
    double v = (double)hsv[2];
    for (int i = 0; i < 16; i++) {
        double a = (double)i * 0.08144869842640204 + 0.3490658503988659;  // 0x007A9248, 0x007A9240
        double b = (double)i * 0.046542113386515455 + 0.8726646259971648; // 0x007A9238, 0x007A9230
        if (i == 0)
            a = 0.19634954084936207;
        int sat = (int)((double)Fast_Sin(b) * s) & 0xFF;
        int val = (int)((double)Fast_Cos(a) * v) & 0xFF;
        unsigned rgb = HSV_To_RGB(hsv[0], sat, val);
        unsigned char *entry = dest + ((i + 16) & 0xFF) * 3;
        entry[0] = (unsigned char)(rgb & 0xFF);
        entry[1] = (unsigned char)((rgb >> 8) & 0xFF);
        entry[2] = (unsigned char)((rgb >> 16) & 0xFF);
    }
    if (PrimarySurface == 0)
        return 0;
    return new LightConvertClass(dest, eightbitpalette, PrimarySurface, 1000, 1000, 1000, false,
                                 SchemeTintTable, shades);
}

// game.exe 0x006639F0 (the list's add when the last argument is set; the
// port's callers always add)
ColorScheme::ColorScheme(char const *name, unsigned char const hsv[3],
                         unsigned char const *palette, unsigned char const *eightbitpalette,
                         int shades)
    : ID(0), LightConvert(0), ShadeCount(shades)
{
    memset(Palette, 0, sizeof(Palette));
    memset(Name, 0, sizeof(Name));
    strncpy(Name, name, sizeof(Name) - 1);
    HSV[0] = hsv[0];
    HSV[1] = hsv[1];
    HSV[2] = hsv[2];
    // +0x314..+0x338: ten ints 0x10, 0xF, 0x19, 0x18, 0x16, 0x10, 0x13,
    // 0x10, 0x10, 0x15 (no reader found yet; not kept).
    LightConvert = Make_Scheme_Convert(HSV, palette, eightbitpalette, Palette, ShadeCount);
    ColorSchemes.Add(this);
    ID = ColorSchemes.Count();  // the count after the add (1-based)
}

ColorScheme::~ColorScheme(void)
{
    delete LightConvert;
}

// game.exe 0x00663B40
void ColorScheme::Init_Convert(unsigned char const *palette, unsigned char const *eightbitpalette)
{
    delete LightConvert;
    LightConvert = 0;
    LightConvert = Make_Scheme_Convert(HSV, palette, eightbitpalette, Palette, ShadeCount);
}

// game.exe 0x00663CA0
int Color_Scheme_Find_Or_Make(char const *name, unsigned char const hsv[3], int shades)
{
    if (name == 0)
        return -1;
    for (;;) {
        for (int i = 0; i < ColorSchemes.Count(); i++) {
            ColorScheme const *scheme = ColorSchemes[i];
            if (_stricmp(scheme->Name, name) == 0 && scheme->ShadeCount == shades)
                return i;
        }
        new ColorScheme(name, hsv, UnitPalette, TheaterPalette, shades);
    }
}

// Init_Theater's part of game.exe 0x00519E70 (with Read_Colors' scheme
// part 0x00647E60 on the first call)
void Color_Schemes_Init_Theater(void)
{
    if (ColorSchemes.Count() == 0) {
        for (int i = 0; i < Rule.Colors.Count(); i++) {
            Color_Scheme_Find_Or_Make(Rule.Colors[i].Name, Rule.Colors[i].HSV, 1);
            Color_Scheme_Find_Or_Make(Rule.Colors[i].Name, Rule.Colors[i].HSV, 53);
        }
        RA2Log("ColorSchemes: %d schemes from %d [Colors] entries", ColorSchemes.Count(),
               Rule.Colors.Count());
    } else {
        for (int i = 0; i < ColorSchemes.Count(); i++)
            ColorSchemes[i]->Init_Convert(UnitPalette, TheaterPalette);
    }
}

LightConvertClass *House_Light_Convert(HouseClass const *house)
{
    if (house == 0)
        return 0;
    int index = house->ColorSchemeIndex;
    if (index < 0 || index >= ColorSchemes.Count())
        return 0;
    return ColorSchemes[index]->LightConvert;
}
