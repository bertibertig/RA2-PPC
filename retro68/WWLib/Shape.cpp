// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SHP frame access and CC_Draw_Shape of game.exe 1.006 (Shape.h).
// Source file inferred: CC_Draw_Shape (0x0049EEA0) and its file's static
// empty rectangle (initialised at 0x0049EE80) lie between Display.CPP and
// DriveLocomotion.cpp in the exe, with no assert string; Westwood's TS
// kept CC_Draw_Shape in Conquer.cpp. SHP_Get_Frame_Bounds is the inline
// SHPStruct::GetFrameBounds the exe instantiated at 0x0045ED50.

#include "Shape.h"

#include "Blitter.h"
#include "Convert.h"
#include "ra2_platform.h"

// The empty rectangle returned for a bad frame (0x0084ED88; CC_Draw_Shape
// uses its own copy 0x00852950).
static Rect const EmptyRect = {0, 0, 0, 0};

// game.exe 0x0045ED50
Rect SHP_Get_Frame_Bounds(SHPStruct const *shape, int frame)
{
    unsigned char const *header = SHP_Frame_Header(shape, frame);
    if (header == 0)
        return EmptyRect;
    return Make_Rect((WWInt16)WW_Get_LE16(header), (WWInt16)WW_Get_LE16(header + 2),
                     (WWInt16)WW_Get_LE16(header + 4), (WWInt16)WW_Get_LE16(header + 6));
}

// game.exe 0x0049EEA0
void CC_Draw_Shape(Surface *surface, ConvertClass *convert, SHPStruct const *shape, int frame,
                   Point2D const &point, Rect const &window, unsigned flags, int remap,
                   int zadjust, int zgradient, int brightness, SHPStruct const *zshape,
                   int zshapeframe, int xoffset, int yoffset)
{
    if (shape == 0)
        return;
    convert->Set_Z_Remap((unsigned)remap);

    int x = point.X;
    int y = point.Y;
    Rect bounds = SHP_Get_Frame_Bounds(shape, frame);
    unsigned char const *data = SHP_Get_Frame_Data(shape, frame);
    int fullwidth = SHP_Get_Width(shape);
    int fullheight = SHP_Get_Height(shape);

    // The frame's pixels as an 8-bit surface (the exe builds a BSurface on
    // its stack over the file data).
    BSurface pixels(bounds.Width, bounds.Height, 1, (void *)data);

    if (zshape != 0) {
        // TODO(Z-buffer): the exe wraps the Z shape's frame in a second
        // BSurface and narrows the source rectangle to the Z shape's
        // extent at xoffset/yoffset; only the Z-buffer blitters read it.
        (void)zshapeframe;
        (void)xoffset;
        (void)yoffset;
        RA2Log("unported: CC_Draw_Shape Z shape (0x0049EEA0)");
    }

    if (flags & SHAPE_CENTER) {
        x -= fullwidth / 2;
        y -= fullheight / 2;
    }
    y += bounds.Y;
    x += bounds.X;
    Rect srect = Make_Rect(0, 0, bounds.Width, bounds.Height);

    if (remap != 0)
        flags |= SHAPE_ZREMAP;

    Rect drect = Make_Rect(x, y, srect.Width, srect.Height);
    if (SHP_Frame_Is_RLE(shape, frame)) {
        RLEBlitter *blitter = convert->Select_RLE_Blitter(flags);
        if (blitter != 0) {
            RLE_Blit(*surface, window, drect, pixels, srect, srect, *blitter, zadjust, zgradient,
                     brightness, 0, 0, 0, 0);
        }
    } else {
        Blitter *blitter = convert->Select_Plain_Blitter(flags);
        if (blitter != 0) {
            Rect swindow = Make_Rect(0, 0, pixels.Get_Width(), pixels.Get_Height());
            Bit_Blit(*surface, window, drect, pixels, swindow, srect, *blitter, zadjust, zgradient,
                     brightness, 0);
        }
    }
}

// game.exe 0x0049F3A0
void Blit_With_Convert(Surface *surface, ConvertClass *convert, Surface &source,
                       Rect const &sourcerect, Point2D const &point, Rect const &window,
                       unsigned remap, Blitter *blitter, int zadjust, int zgradient, int brightness,
                       int warp)
{
    convert->Set_Z_Remap(remap);
    if (blitter == 0)
        blitter = convert->Select_Plain_Blitter(remap != 0 ? SHAPE_ZREMAP : SHAPE_NORMAL);
    Rect drect = Make_Rect(point.X, point.Y, sourcerect.Width, sourcerect.Height);
    Rect swindow = source.Get_Rect();
    // The exe does not check for a missing blitter.
    if (blitter != 0)
        Bit_Blit(*surface, window, drect, source, swindow, sourcerect, *blitter, zadjust, zgradient,
                 brightness, warp);
}
