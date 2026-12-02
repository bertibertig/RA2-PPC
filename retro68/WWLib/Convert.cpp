// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ConvertClass of game.exe 1.006 (Convert.h), reconstructed from the exe.
// The exe's assert-less code sits between Control.cpp and Convert.cpp
// (0x00483650..0x004862A0); the file name is the Westwood one.
//
// Reconstructed blitter slots (Convert.h): plain 0 BlitPlainXlat, 1
// BlitTransXlat, 2 BlitTransDarken, 19 BlitTransDarkenZReadWrite, 25
// BlitTransXlatAlpha, 45 BlitTransXlatAlphaZReadWrite (16-bit only but 0
// and 1); RLE 0 RLEBlitTransXlat, 1 RLEBlitTransDarken, 17
// RLEBlitTransDarkenZReadWrite, 21 RLEBlitTransXlatAlpha, 34
// RLEBlitTransXlatAlphaZReadWrite, 8 RLEBlitTransDarkenZRead, 26
// RLEBlitTransXlatAlphaZRead (16-bit only but 0). The other slots
// stay NULL until their blitters are reconstructed:
//   16-bit plain 3 TransZRemapXlat, 4/5/6 TransLucent75/50/25, 7..10
//   PlainXlat/TransXlat/TransDarken/TransZRemapXlat ZRead, 11..16 Lucent
//   ZRead and ZReadWarp, 17..23 the ZReadWrite set (but 19), 24..29 the
//   Alpha set (but 25), 30 TransXlatWriteAlpha, 31 TransXlatMultWriteAlpha, 32
//   TranslucentWriteAlpha, 33/34 Translucent50Nonzero/ZeroAlpha, 35..43
//   Alpha ZRead/ZReadWarp, 44..49 Alpha ZReadWrite (but 45);
//   16-bit RLE 2 TransZRemapXlat, 3..5 Lucent, 6..14 ZRead/ZReadWarp
//   (but 8), 15..20 ZReadWrite (but 17), 21..38 the Alpha sets (but 21,
//   26 and 34);
//   8-bit plain 2 TransRemapDest, 3 TransZRemapXlat, 4..6 TransRemapXlat;
//   8-bit RLE 1 TransRemapDest, 2 TransZRemapXlat, 3..5 TransRemapXlat,
//   6..11 ZRead, 15..20 ZReadWrite.

#include "Convert.h"

#include "Blitter.h"
#include "Dsurface.h"
#include "Surface.h"
#include "ra2_platform.h"

#include <stdlib.h>

// game.exe 0x0041E3E0 (RA2/LightConvert.cpp, linked into the same exe):
// the alpha lighting remap the lit blitters share.
unsigned short const *Alpha_Lighting_Remap(int shadecount);
#include <string.h>

// The exe's DynamicVectorClass<ConvertClass *> (0x00851150) of every live
// ConvertClass, used when the pixel format changes (0x00486010).
static ConvertClass **ConvertArray = 0;
static int ConvertCount = 0;
static int ConvertLength = 0;

static void Add_Convert(ConvertClass *convert)
{
    if (ConvertCount >= ConvertLength) {
        int length = ConvertLength + 10;
        ConvertClass **array = (ConvertClass **)realloc(ConvertArray, sizeof(ConvertClass *) * length);
        if (array == 0)
            return;
        ConvertArray = array;
        ConvertLength = length;
    }
    ConvertArray[ConvertCount++] = convert;
}

static void Remove_Convert(ConvertClass *convert)
{
    for (int i = 0; i < ConvertCount; i++) {
        if (ConvertArray[i] == convert) {
            ConvertCount--;
            for (; i < ConvertCount; i++)
                ConvertArray[i] = ConvertArray[i + 1];
            return;
        }
    }
}

// game.exe 0x004ABA00 (name inferred; by address it belongs with the
// DSurface code): `shadecount` tables of 256 pixels in the primary's
// format, shade s scaled by s * 2/(shadecount-1) in 16.16 fixed point
// (1.0 for a single shade), components clamped to 255.
static void Build_Shade_Tables(unsigned short *table, int shadecount, unsigned char const *palette)
{
    if (shadecount <= 0)
        return;
    int step = 0;
    for (int shade = shadecount; shade != 0; shade--) {
        int scale = shadecount < 2 ? 0x10000 : step / (shadecount - 1);
        for (int i = 0; i < 256; i++) {
            unsigned char const *rgb = palette + (i % 256) * 3;
            int red = (int)(rgb[0] * scale) >> 16;
            int green = (int)(rgb[1] * scale) >> 16;
            int blue = (int)(rgb[2] * scale) >> 16;
            if (red > 254)
                red = 255;
            if (green > 254)
                green = 255;
            if (blue > 254)
                blue = 255;
            *table++ = (unsigned short)(((blue >> DSurface_BlueRight) << DSurface_BlueLeft)
                                        | ((green >> DSurface_GreenRight) << DSurface_GreenLeft)
                                        | ((red >> DSurface_RedRight) << DSurface_RedLeft));
        }
        step += 0x20000;
    }
}

// game.exe 0x00483650
ConvertClass::ConvertClass(unsigned char const *palette, unsigned char const *eightbitpalette,
                           Surface *surface, int shadecount, bool skip_blitters) :
    BytesPerPixel(surface->Get_Bytes_Per_Pixel()),
    ShadeCount(shadecount),
    FullColorData(0),
    PaletteData(0),
    ByteColorData(0),
    CurrentZRemap(0),
    HalfMask(0),
    QuarterMask(0)
{
    for (int i = 0; i < BLITTER_COUNT; i++)
        BlitterTable[i] = 0;
    for (int i = 0; i < RLE_BLITTER_COUNT; i++)
        RLEBlitterTable[i] = 0;
    if (shadecount < 1)
        ShadeCount = 1;

    if (BytesPerPixel == 1) {
        // TODO(8-bit): the exe maps every colour to the closest entry of
        // `eightbitpalette` (0x0063D000/0x004FF050/0x006031B0), shaded like
        // the 16-bit tables. The port only runs on 16-bit surfaces.
        (void)eightbitpalette;
        RA2Log("unported: ConvertClass 8-bit tables (0x00483650), identity used");
        ByteColorData = new unsigned char[256];
        for (int i = 0; i < 256; i++)
            ByteColorData[i] = (unsigned char)i;
        unsigned char *full = new unsigned char[ShadeCount << 8];
        FullColorData = full;
        PaletteData = full + ((ShadeCount - 1) >> 1) * 0x100;
        for (int i = 0; i < (ShadeCount << 8); i++)
            full[i] = (unsigned char)i;
    } else {
        unsigned char *full = new unsigned char[ShadeCount << 9];
        FullColorData = full;
        PaletteData = full + ((ShadeCount - 1) >> 1) * 0x200;
        if (!skip_blitters)
            Build_Shade_Tables((unsigned short *)full, ShadeCount, palette);
        HalfMask = DSurface_ColorMask7F;
        QuarterMask = DSurface_ColorMask3F;
    }
    if (!skip_blitters)
        Create_Blitters();
    Add_Convert(this);
}

// game.exe 0x00485310
ConvertClass::~ConvertClass(void)
{
    Delete_Blitters();
    delete[] (unsigned char *)FullColorData;
    FullColorData = 0;
    delete[] ByteColorData;
    ByteColorData = 0;
    Remove_Convert(this);
}

// game.exe 0x00483B00
void ConvertClass::Create_Blitters(void)
{
    if (BytesPerPixel == 1) {
        unsigned char const *table = (unsigned char const *)PaletteData;
        BlitterTable[0] = new BlitPlainXlat<unsigned char>(table);
        BlitterTable[1] = new BlitTransXlat<unsigned char>(table);
        RLEBlitterTable[0] = new RLEBlitTransXlat<unsigned char>(table);
        return;
    }
    unsigned short const *table = (unsigned short const *)PaletteData;
    BlitterTable[0] = new BlitPlainXlat<unsigned short>(table);
    BlitterTable[1] = new BlitTransXlat<unsigned short>(table);
    BlitterTable[2] = new BlitTransDarken<unsigned short>((unsigned short)HalfMask);
    RLEBlitterTable[0] = new RLEBlitTransXlat<unsigned short>(table);
    RLEBlitterTable[1] = new RLEBlitTransDarken<unsigned short>((unsigned short)HalfMask);
    // m5.4: the 50 % translucent pair (the sidebar's build clock).
    BlitterTable[5] = new BlitTransLucent50<unsigned short>(table, (unsigned short)HalfMask);
    RLEBlitterTable[4] = new RLEBlitTransLucent50<unsigned short>(table, (unsigned short)HalfMask);
    // The lit set: the full colour table and the alpha lighting remap of
    // the shade count (the exe takes a reference on the shared remap).
    unsigned short const *colors = (unsigned short const *)FullColorData;
    unsigned short const *remap = Alpha_Lighting_Remap(ShadeCount);
    BlitterTable[19] = new BlitTransDarkenZReadWrite((unsigned short)HalfMask);
    RLEBlitterTable[17] = new RLEBlitTransDarkenZReadWrite((unsigned short)HalfMask);
    BlitterTable[25] = new BlitTransXlatAlpha(colors, remap);
    BlitterTable[45] = new BlitTransXlatAlphaZReadWrite(colors, remap);
    RLEBlitterTable[21] = new RLEBlitTransXlatAlpha(colors, remap);
    RLEBlitterTable[34] = new RLEBlitTransXlatAlphaZReadWrite(colors, remap);
    // Phase 7 m7.4: the RLE Z read pair (shape flags 0x2E00 / 0x2E01).
    RLEBlitterTable[8] = new RLEBlitTransDarkenZRead((unsigned short)HalfMask);
    RLEBlitterTable[26] = new RLEBlitTransXlatAlphaZRead(colors, remap);
}

// game.exe 0x004853A0
void ConvertClass::Delete_Blitters(void)
{
    for (int i = 0; i < BLITTER_COUNT; i++) {
        delete BlitterTable[i];
        BlitterTable[i] = 0;
    }
    for (int i = 0; i < RLE_BLITTER_COUNT; i++) {
        delete RLEBlitterTable[i];
        RLEBlitterTable[i] = 0;
    }
}

// Port: say once per flag combination that its blitter is missing.
static void Log_Missing_Blitter(char const *kind, unsigned flags, int slot)
{
    static unsigned logged[32];
    static int count = 0;
    for (int i = 0; i < count; i++) {
        if (logged[i] == (flags ^ (kind[0] == 'R' ? 0x80000000U : 0)))
            return;
    }
    if (count < 32)
        logged[count++] = flags ^ (kind[0] == 'R' ? 0x80000000U : 0);
    RA2Log("unported: %s blitter slot %d for shape flags 0x%X", kind, slot, flags);
}

// game.exe 0x00485AA0
Blitter *ConvertClass::Select_Plain_Blitter(unsigned flags)
{
    if (BlitterTable[0] == 0)
        Create_Blitters();

    bool alpha = (flags & SHAPE_ALPHA) != 0;
    bool zreadwrite = (flags & SHAPE_ZREADWRITE) != 0;
    bool zread = (flags & SHAPE_ZREAD) != 0;
    bool warp = (flags & SHAPE_WARP) != 0;
    int slot;
    if (flags & SHAPE_ZREMAP) {
        if (zreadwrite)
            slot = alpha ? 46 : 20;
        else if (!zread)
            slot = alpha ? 26 : 3;
        else
            slot = alpha ? 37 : 10;
    } else if ((flags & 6) == SHAPE_TRANSLUCENT25) {
        if (zreadwrite)
            slot = alpha ? 49 : 23;
        else if (!zread)
            slot = alpha ? 29 : 6;
        else if (!warp)
            slot = alpha ? 40 : 13;
        else
            slot = alpha ? 43 : 16;
    } else if ((flags & 6) == SHAPE_TRANSLUCENT50) {
        if (zreadwrite)
            slot = alpha ? 48 : 22;
        else if (!zread) {
            if (alpha)
                slot = 28;
            else if (flags & SHAPE_ZERO_ALPHA)
                slot = 34;
            else if (flags & SHAPE_NONZERO_ALPHA)
                slot = 33;
            else
                slot = 5;
        } else if (!warp)
            slot = alpha ? 39 : 12;
        else
            slot = alpha ? 42 : 15;
    } else if ((flags & 6) == SHAPE_TRANSLUCENT75) {
        if (zreadwrite)
            slot = alpha ? 47 : 21;
        else if (!zread)
            slot = alpha ? 27 : 4;
        else if (!warp)
            slot = alpha ? 38 : 11;
        else
            slot = alpha ? 41 : 14;
    } else if (flags & SHAPE_DARKEN) {
        // No alpha variants of the shadow.
        if (zreadwrite)
            slot = 19;
        else if (!zread)
            slot = 2;
        else
            slot = 9;
    } else if (zreadwrite) {
        slot = alpha ? 45 : 18;
    } else if (zread) {
        // SHAPE_PLAIN makes no difference with a Z read (the exe's choice).
        slot = alpha ? 36 : 8;
    } else if (flags & SHAPE_PLAIN) {
        slot = alpha ? 24 : 0;
    } else if (flags & SHAPE_ALPHA_WRITE) {
        slot = 30;
    } else if (flags & SHAPE_MULTIPASS) {
        slot = 31;
    } else if (flags & SHAPE_WRITE_ALPHA) {
        slot = 32;
    } else {
        slot = alpha ? 25 : 1;
    }
    if (BlitterTable[slot] == 0)
        Log_Missing_Blitter("plain", flags, slot);
    return BlitterTable[slot];
}

// game.exe 0x00485D60
RLEBlitter *ConvertClass::Select_RLE_Blitter(unsigned flags)
{
    if (BlitterTable[0] == 0)
        Create_Blitters();

    bool alpha = (flags & SHAPE_ALPHA) != 0;
    bool zreadwrite = (flags & SHAPE_ZREADWRITE) != 0;
    bool zread = (flags & SHAPE_ZREAD) != 0;
    bool warp = (flags & SHAPE_WARP) != 0;
    int slot;
    if (flags & SHAPE_ZREMAP) {
        if (zreadwrite)
            slot = alpha ? 35 : 16;
        else if (!zread)
            slot = alpha ? 22 : 2;
        else
            slot = alpha ? 27 : 7;
    } else if ((flags & 6) == SHAPE_TRANSLUCENT25) {
        if (zreadwrite)
            slot = alpha ? 38 : 20;
        else if (!zread)
            slot = alpha ? 25 : 5;
        else if (!warp)
            slot = alpha ? 30 : 11;
        else
            slot = alpha ? 33 : 14;
    } else if ((flags & 6) == SHAPE_TRANSLUCENT50) {
        if (zreadwrite)
            slot = alpha ? 37 : 19;
        else if (!zread)
            slot = alpha ? 24 : 4;
        else if (!warp)
            slot = alpha ? 29 : 10;
        else
            slot = alpha ? 32 : 13;
    } else if ((flags & 6) == SHAPE_TRANSLUCENT75) {
        if (zreadwrite)
            slot = alpha ? 36 : 18;
        else if (!zread)
            slot = alpha ? 23 : 3;
        else if (!warp)
            slot = alpha ? 28 : 9;
        else
            slot = alpha ? 31 : 12;
    } else if (flags & SHAPE_DARKEN) {
        if (zreadwrite)
            slot = 17;
        else if (!zread)
            slot = 1;
        else
            slot = 8;
    } else if (zreadwrite) {
        // RLE frames are always transparent: SHAPE_PLAIN is ignored.
        slot = alpha ? 34 : 15;
    } else if (zread) {
        slot = alpha ? 26 : 6;
    } else {
        slot = alpha ? 21 : 0;
    }
    if (RLEBlitterTable[slot] == 0)
        Log_Missing_Blitter("RLE", flags, slot);
    return RLEBlitterTable[slot];
}

// game.exe 0x00432D90
int RGB_To_Pixel(int red, int green, int blue)
{
    return ((blue >> DSurface_BlueRight) << DSurface_BlueLeft)
           | ((green >> DSurface_GreenRight) << DSurface_GreenLeft)
           | ((red >> DSurface_RedRight) << DSurface_RedLeft);
}
