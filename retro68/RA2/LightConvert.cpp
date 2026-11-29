// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LightConvertClass of game.exe 1.006 (LightConvert.h) and the light
// convert list of IsometricTileType.cpp (0x00529590, 0x00529720).

#include "LightConvert.h"

#include "Cell.h"
#include "Dsurface.h"
#include "Externs.h"
#include "IsometricTileType.h"
#include "Map.h"
#include "Mouse.h"
#include "Options.h"
#include "Theater.h"

LightConvertClass **LightConverts = 0;  // 0x0083239C
int LightConvertCount = 0;              // 0x008323A8
static int LightConvertMax = 0;

// 0x007DF768: 256 ones (every colour of the palette is tinted).
static unsigned char DefaultTable[256];

static void Add_Light_Convert(LightConvertClass *convert)
{
    if (LightConvertCount == LightConvertMax) {
        int max = LightConvertMax + 16;
        LightConvertClass **list = new LightConvertClass *[max];
        for (int i = 0; i < LightConvertCount; i++)
            list[i] = LightConverts[i];
        delete[] LightConverts;
        LightConverts = list;
        LightConvertMax = max;
    }
    LightConverts[LightConvertCount++] = convert;
}

// game.exe 0x00538860. The ion storm colour (0x0051FC50/0x0051FC60, the
// scenario's ion storm state) is off until the ion storm is ported.
LightConvertClass::LightConvertClass(unsigned char const *palette,
                                     unsigned char const *eightbitpalette, Surface *surface,
                                     int red, int green, int blue, bool skip_blitters,
                                     unsigned char const *table, int shadecount) :
    ConvertClass(palette, eightbitpalette, surface, shadecount, true),
    Palette(palette),
    Table(table),
    RefCount(0),
    Red(red),
    Green(green),
    Blue(blue),
    IonRed(red),
    IonGreen(green),
    IonBlue(blue),
    IonActive(false)
{
    if (ShadeCount > 0) {
        if (DefaultTable[0] == 0) {
            for (int i = 0; i < 256; i++)
                DefaultTable[i] = 1;
        }
        if (Table == 0)
            Table = DefaultTable;
        // 0x004ABB90: the exe picks an MMX table builder (0x007DF868); the
        // C path below is the one it uses without MMX, same results.
        Update_Colors(red, green, blue, false);
        if (!skip_blitters)
            Create_Blitters();
    }
}

// game.exe 0x00538AA0
void LightConvertClass::Update_Colors(int red, int green, int blue, bool ion)
{
    int shades = ShadeCount;
    if (shades <= 0)
        return;
    if (Table == 0)
        Table = DefaultTable;
    if (red != -1) {
        if (red > 1999)
            red = 2000;
        if (red < 0)
            red = 0;
        if (green > 1999)
            green = 2000;
        if (green < 0)
            green = 0;
        if (blue > 1999)
            blue = 2000;
        if (blue < 0)
            blue = 0;
    }
    if (!ion) {
        if (red != -1) {
            Red = red;
            Green = green;
            Blue = blue;
        }
        IonActive = false;
    } else if (red == -1) {
        IonActive = true;
    } else {
        IonRed = red;
        IonGreen = green;
        IonBlue = blue;
        IonActive = true;
    }
    // The stored colour (the ion one is not drawn yet), as 16.16 factors:
    // c * 1000 * 0.065536 (x87 with 53-bit precision, truncated).
    int r16 = (int)((double)(Red * 1000) * 0.065536);
    int g16 = (int)((double)(Green * 1000) * 0.065536);
    int b16 = (int)((double)(Blue * 1000) * 0.065536);

    int last = shades - 1;
    int ramp = shades * 30 / 200 - 1;
    if (ramp < 0)
        ramp = 0;
    if (ramp >= last >> 1)
        ramp = last >> 1;
    unsigned short *out = (unsigned short *)FullColorData;
    int rsum = 0, gsum = 0, bsum = 0, rampsum = 0;
    for (int s = 0; s <= last; s++) {
        int rs, gs, bs, flat;
        if (shades < 2) {
            flat = 0x10000;
            rs = r16;
            gs = g16;
            bs = b16;
        } else {
            rs = rsum / last;
            gs = gsum / last;
            bs = bsum / last;
            flat = s > ramp ? 0x10000 : rampsum / ramp;
        }
        out[0] = 0;
        for (int i = 1; i < 256; i++) {
            unsigned char const *rgb = Palette + i * 3;
            int cr, cg, cb;
            if (Table[i] == 0) {
                cr = rgb[0] * flat;
                cg = rgb[1] * flat;
                cb = rgb[2] * flat;
            } else {
                cr = rgb[0] * rs;
                cg = rgb[1] * gs;
                cb = rgb[2] * bs;
            }
            cr >>= 16;
            cg >>= 16;
            cb >>= 16;
            if (cr > 254)
                cr = 255;
            if (cg > 254)
                cg = 255;
            if (cb > 254)
                cb = 255;
            out[i] = (unsigned short)(((cb >> DSurface_BlueRight) << DSurface_BlueLeft)
                                      | ((cg >> DSurface_GreenRight) << DSurface_GreenLeft)
                                      | ((cr >> DSurface_RedRight) << DSurface_RedLeft));
        }
        out += 256;
        rsum += r16 * 2;
        gsum += g16 * 2;
        bsum += b16 * 2;
        rampsum += 0x10000;
    }
}

// game.exe 0x005385A0
void Scenario_Lighting(int &red, int &green, int &blue)
{
    if (red > 999)
        red = 1000;
    if (green > 999)
        green = 1000;
    if (blue > 999)
        blue = 1000;
    if (red < 0)
        red = 0;
    if (green < 0)
        green = 0;
    if (blue < 0)
        blue = 0;
    int mask;
    switch (Options.DetailLevel) {
    case 0: mask = ~0x7F; break;
    case 1: mask = ~0x3F; break;
    case 2: mask = ~0x1F; break;
    default: return;
    }
    red &= mask;
    green &= mask;
    blue &= mask;
}

// game.exe 0x00529590
LightConvertClass *Get_Light_Convert(int red, int green, int blue)
{
    if (PrimarySurface == 0)
        return 0;
    if (red == 1000 && green == 1000 && blue == 1000 && LightConvertCount != 0)
        return LightConverts[0];
    Scenario_Lighting(red, green, blue);
    for (int i = 1; i < LightConvertCount; i++) {
        LightConvertClass *convert = LightConverts[i];
        if (convert->Red == red && convert->Green == green && convert->Blue == blue)
            return convert;
    }
    int shades = red + green + blue < 2000 ? 0x1B : 0x35;
    LightConvertClass *convert = new LightConvertClass(IsoPalette, TheaterPalette, PrimarySurface,
                                                       red, green, blue, LightConvertCount != 0,
                                                       0, shades);
    Add_Light_Convert(convert);
    return convert;
}

// game.exe 0x00529720
void Reset_Light_Converts(void)
{
    while (LightConvertCount > 0) {
        delete LightConverts[0];
        LightConvertCount--;
        for (int i = 0; i < LightConvertCount; i++)
            LightConverts[i] = LightConverts[i + 1];
    }
    if (PrimarySurface != 0) {
        Add_Light_Convert(new LightConvertClass(IsoPalette, TheaterPalette, PrimarySurface, 1000,
                                                1000, 1000, false, 0, 0x35));
    }
    // 0x00A6FA2C (the work cell's light convert) and the work cell's light.
    WorkCell.LightConvert = 0;
    WorkCell.Init_Light_Convert(0, 0x10000, 0, 1000, 1000, 1000);
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next())
        cell->LightConvert = 0;
}

// game.exe 0x0041E3E0 (the list 0x0083C5D8). The exe releases a table with
// 0x0041E510 after each use; the port keeps the tables (at most two shade
// counts exist: 27 and 53).
unsigned short const *Alpha_Lighting_Remap(int shadecount)
{
    struct Remap {
        int ShadeCount;
        unsigned short *Table;
    };
    static Remap remaps[8];
    static int count = 0;
    for (int i = 0; i < count; i++) {
        if (remaps[i].ShadeCount == shadecount)
            return remaps[i].Table;
    }
    unsigned short *table = new unsigned short[0x10000];
    int last = shadecount - 1;
    for (int i = 0; i < 0x10000; i++) {
        int shade = (i & 0xFF) * (i >> 8) * last / 0x7E02;
        if (shade > last)
            shade = last;
        table[i] = (unsigned short)((shade & 0xFF) << 8);
    }
    if (count < 8) {
        remaps[count].ShadeCount = shadecount;
        remaps[count].Table = table;
        count++;
    }
    return table;
}
