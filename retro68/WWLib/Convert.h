// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ConvertClass of game.exe 1.006 (vtable 0x0079DF70, 0x188 bytes): a
// palette prepared for one surface's pixel format, with the blitters that
// draw 8-bit shapes through it. Layout and slot meaning from the exe
// (constructor 0x00483650, blitter creation 0x00483B00, selection
// 0x00485AA0/0x00485D60); member names from YRpp's layout facts.
//
// 16-bit surfaces: `FullColorData` holds `ShadeCount` tables of 256
// pixels, shade s scaled by 2*s/(ShadeCount-1) (ShadeCount 1: the plain
// palette); `PaletteData` points at the middle one (scale 1.0), the table
// the Xlat blitters use.

#ifndef WWLIB_CONVERT_H
#define WWLIB_CONVERT_H

class Surface;
class Blitter;
class RLEBlitter;

// The blitter selection flags of CC_Draw_Shape / SelectPlainBlitter
// (values from the exe's tests; names from YRpp's BlitterFlags facts).
enum ShapeFlagsType {
    SHAPE_NORMAL = 0x00000,
    SHAPE_DARKEN = 0x00001,         // shadow: halve the destination
    SHAPE_TRANSLUCENT25 = 0x00002,  // (flags & 6) == 2
    SHAPE_TRANSLUCENT50 = 0x00004,  // (flags & 6) == 4
    SHAPE_TRANSLUCENT75 = 0x00006,  // (flags & 6) == 6
    SHAPE_WARP = 0x00008,           // with a Z read: the ...ZReadWarp blitters
    SHAPE_ZREMAP = 0x00010,         // CC_Draw_Shape sets it when a remap is given
    SHAPE_PLAIN = 0x00020,          // opaque: index 0 drawn too (plain frames only)
    SHAPE_WRITE_ALPHA = 0x00040,    // BlitTranslucentWriteAlpha
    SHAPE_0x80 = 0x00080,
    SHAPE_MULTIPASS = 0x00100,      // BlitTransXlatMultWriteAlpha
    SHAPE_CENTER = 0x00200,         // CC_Draw_Shape: point is the image centre
    SHAPE_0x400 = 0x00400,          // set by the shell screens; no blitter test
    SHAPE_ALPHA = 0x00800,          // the ...Alpha blitters
    SHAPE_ZREAD = 0x03000,          // either bit: the ...ZRead blitters (mask 0x007D3A74)
    SHAPE_ZREADWRITE = 0x04000,     // the ...ZReadWrite blitters
    SHAPE_ALPHA_WRITE = 0x08000,    // BlitTransXlatWriteAlpha
    SHAPE_ZERO_ALPHA = 0x10000,     // with 50 %: BlitTranslucent50ZeroAlpha
    SHAPE_NONZERO_ALPHA = 0x20000   // with 50 %: BlitTranslucent50NonzeroAlpha
};

class ConvertClass
{
public:
    enum {
        BLITTER_COUNT = 50,      // plain blitters (+0x08)
        RLE_BLITTER_COUNT = 39   // RLE blitters (+0xD0)
    };

    // game.exe 0x00483650. `palette`: 256 RGB triples, 8 bits per
    // component (the 6-bit PAL values << 2). `eightbitpalette`: the game
    // palette the 8-bit path matches against. `surface`: only its pixel
    // size is used. `skip_blitters`: create the blitters on first use; the
    // 16-bit tables are then not built either (the exe's quirk).
    ConvertClass(unsigned char const *palette, unsigned char const *eightbitpalette,
                 Surface *surface, int shadecount, bool skip_blitters);
    virtual ~ConvertClass(void);  // 0x00485310 (deleting wrapper 0x00486120)

    // game.exe 0x00485AA0 / 0x00485D60: the blitter for `flags`
    // (ShapeFlagsType); NULL for a combination whose blitter is not
    // reconstructed yet.
    Blitter *Select_Plain_Blitter(unsigned flags);
    RLEBlitter *Select_RLE_Blitter(unsigned flags);

    int Get_Bytes_Per_Pixel(void) const { return BytesPerPixel; }
    void const *Get_Palette_Data(void) const { return PaletteData; }
    void const *Get_Full_Color_Data(void) const { return FullColorData; }
    int Get_Shade_Count(void) const { return ShadeCount; }
    void Set_Z_Remap(unsigned remap) { CurrentZRemap = remap; }

protected:  // LightConvertClass (RA2/LightConvert.h) fills the tables itself
    void Create_Blitters(void);  // 0x00483B00 (name inferred)
    void Delete_Blitters(void);  // 0x004853A0 (name inferred)

    int BytesPerPixel;                              // +0x04
    Blitter *BlitterTable[BLITTER_COUNT];           // +0x08
    RLEBlitter *RLEBlitterTable[RLE_BLITTER_COUNT]; // +0xD0
    int ShadeCount;                                 // +0x16C
    void *FullColorData;                            // +0x170
    void *PaletteData;                              // +0x174
    unsigned char *ByteColorData;                   // +0x178 (8-bit surfaces)
    unsigned CurrentZRemap;                         // +0x17C
    unsigned HalfMask;                              // +0x180 (DSurface_ColorMask7F)
    unsigned QuarterMask;                           // +0x184 (DSurface_ColorMask3F)
};

// game.exe 0x00432D90 (name from YRpp's Drawing::RGB_To_Int; source file
// unknown): 8-bit components to the primary's pixel format. No clamping.
int RGB_To_Pixel(int red, int green, int blue);

#endif
