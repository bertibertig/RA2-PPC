// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TS/RA2 SHP shapes (re/formats/shp.md) and CC_Draw_Shape of game.exe
// 1.006. A shape is the loaded file image, used in place as in the exe;
// every field is read little-endian byte by byte (never a struct laid
// over the data), so the same code runs on the big-endian Mac.

#ifndef WWLIB_SHAPE_H
#define WWLIB_SHAPE_H

#include "Surface.h"
#include "Wwendian.h"

class ConvertClass;
class Blitter;

// The file image of a SHP (TS) shape (YRpp's SHPStruct): 8-byte header,
// then 24 bytes per frame. Never instantiated; pointers to it are file data.
struct SHPStruct;

inline unsigned char const *SHP_Bytes(SHPStruct const *shape)
{
    return (unsigned char const *)shape;
}

// The header and frame fields are signed 16-bit values in the exe (movsx).
inline int SHP_Get_Width(SHPStruct const *shape) { return (WWInt16)WW_Get_LE16(SHP_Bytes(shape) + 2); }
inline int SHP_Get_Height(SHPStruct const *shape) { return (WWInt16)WW_Get_LE16(SHP_Bytes(shape) + 4); }
inline int SHP_Get_Frame_Count(SHPStruct const *shape) { return (WWInt16)WW_Get_LE16(SHP_Bytes(shape) + 6); }

// The frame's 24-byte header, or NULL when `frame` is out of range (the
// exe compares the index unsigned).
inline unsigned char const *SHP_Frame_Header(SHPStruct const *shape, int frame)
{
    if ((unsigned)frame >= (unsigned)SHP_Get_Frame_Count(shape))
        return 0;
    return SHP_Bytes(shape) + 8 + frame * 24;
}

// game.exe 0x0045ED50 (SHPStruct::GetFrameBounds, YRpp name): the frame's
// rectangle inside the full image; all zero for a bad index.
Rect SHP_Get_Frame_Bounds(SHPStruct const *shape, int frame);

// The frame's pixel data (format 0/1: width x height bytes; format 3: RLE
// rows), NULL for an empty frame or a bad index.
inline unsigned char const *SHP_Get_Frame_Data(SHPStruct const *shape, int frame)
{
    unsigned char const *header = SHP_Frame_Header(shape, frame);
    if (header == 0)
        return 0;
    WWUInt32 offset = WW_Get_LE32(header + 20);
    if (offset == 0)
        return 0;
    return SHP_Bytes(shape) + offset;
}

// Bit 1 of the frame's compression byte: format 3 (and 2) frames go
// through the RLE blitters.
inline bool SHP_Frame_Is_RLE(SHPStruct const *shape, int frame)
{
    unsigned char const *header = SHP_Frame_Header(shape, frame);
    return header != 0 && ((header[8] >> 1) & 1) != 0;
}

// game.exe 0x0049EEA0: draw `frame` of `shape` at `point` (the frame's
// offset inside the full image added; SHAPE_CENTER: `point` is the full
// image's centre) into `window` of `surface`, through the blitter
// `convert` selects for `flags` (Convert.h ShapeFlagsType). A non-zero
// `remap` is stored as the convert's Z remap and adds SHAPE_ZREMAP.
// `zadjust`/`zgradient` feed the Z-buffer, `brightness` (1000 = normal)
// the alpha level of the ...Alpha blitters; `zshape`/`zshapeframe` with
// `xoffset`/`yoffset` give the Z shape (not ported yet: logged and
// ignored).
void CC_Draw_Shape(Surface *surface, ConvertClass *convert, SHPStruct const *shape, int frame,
                   Point2D const &point, Rect const &window, unsigned flags, int remap = 0,
                   int zadjust = 0, int zgradient = 0, int brightness = 1000,
                   SHPStruct const *zshape = 0, int zshapeframe = 0, int xoffset = 0,
                   int yoffset = 0);

// game.exe 0x0049F3A0 (name inferred): copy `sourcerect` of the 8-bit
// `source` to `point` (the rectangle's size) inside `window` of `surface`
// through `convert`: `blitter`, or when NULL the convert's plain blitter
// (index 0 transparent; with SHAPE_ZREMAP when `remap` is set). The other
// arguments as CC_Draw_Shape's. WWMouseClass draws its cursor with it.
void Blit_With_Convert(Surface *surface, ConvertClass *convert, Surface &source,
                       Rect const &sourcerect, Point2D const &point, Rect const &window,
                       unsigned remap = 0, Blitter *blitter = 0, int zadjust = 0,
                       int zgradient = 0, int brightness = 1000, int warp = 0);

#endif
