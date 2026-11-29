// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The surface classes of game.exe 1.006: Surface (vtable 0x0079B020),
// XSurface (0x0079AF8C), BSurface (0x0079AEF8) and DSurface (0x007A0BE4,
// Dsurface.h). The virtual functions keep the exe's order; the comments
// give the vtable slot offset. Slots the port does not use yet (0x1C
// translucent fill, 0x20 ellipse, 0x34..0x50 Z/alpha lines, dashed lines)
// are left out until they are reconstructed. Member offsets are the exe's.
//
// Rectangles are Westwood's {X, Y, Width, Height}.

#ifndef WWLIB_SURFACE_H
#define WWLIB_SURFACE_H

#include "Buff.h"

struct Point2D
{
    int X;
    int Y;
};

struct Rect
{
    int X;
    int Y;
    int Width;
    int Height;

    bool Is_Valid(void) const { return Width > 0 && Height > 0; }
};

inline Rect Make_Rect(int x, int y, int w, int h)
{
    Rect r;
    r.X = x;
    r.Y = y;
    r.Width = w;
    r.Height = h;
    return r;
}

// game.exe 0x0041FDF0: the part of `rect` inside `window`; an empty
// rectangle (all zero) when they do not overlap. `dx`/`dy` (optional):
// *dx += rect.X - result.X, *dy += rect.Y - result.Y.
Rect Intersect(Rect const &window, Rect const &rect, int *dx = 0, int *dy = 0);

// game.exe 0x00775190: clip a destination and a source rectangle against
// their surfaces' rectangles for a 1:1 blit (same size), or intersect
// each with its window when the sizes differ. False when nothing is left.
bool Blit_Clip(Rect &drect, Rect const &dwindow, Rect &srect, Rect const &swindow);

class Blitter;
class RLEBlitter;

class Surface
{
public:
    Surface(int width = 0, int height = 0) : Width(width), Height(height) {}
    virtual ~Surface(void) {}                                                     // 0x00

    // 0x04: copy the whole of `source` to 0,0.
    virtual bool Copy_From(Surface &source, bool trans = false, bool blit = false) = 0;
    // 0x08: copy `sourcerect` of `source` to `toclip`'s origin...
    virtual bool Copy_From(Rect const &toarea, Surface &source, Rect const &fromarea,
                           bool trans = false, bool blit = false) = 0;
    // 0x0C
    virtual bool Copy_From(Rect const &toarea, Rect const &torect, Surface &source,
                           Rect const &fromarea, Rect const &fromrect, bool trans = false,
                           bool blit = false) = 0;
    virtual bool Fill_Rect(Rect const &area, Rect const &fillrect, unsigned color) = 0;  // 0x10
    virtual bool Fill_Rect(Rect const &fillrect, unsigned color) = 0;                  // 0x14
    virtual bool Fill(unsigned color) = 0;                                              // 0x18
    // 0x1C..0x58: the drawing primitives (translucent fill, ellipse, pixels,
    // lines, rectangles); see XSurface.
    virtual bool Put_Pixel(Point2D const &point, unsigned color) = 0;                   // 0x24
    virtual unsigned Get_Pixel(Point2D const &point) = 0;                               // 0x28
    virtual bool Draw_Line(Rect const &area, Point2D const &start, Point2D const &end,
                           unsigned color) = 0;                                         // 0x2C
    virtual bool Draw_Line(Point2D const &start, Point2D const &end, unsigned color) = 0; // 0x30
    virtual bool Draw_Rect(Rect const &area, Rect const &rect, unsigned color) = 0;     // 0x54
    virtual bool Draw_Rect(Rect const &rect, unsigned color) = 0;                       // 0x58
    virtual void *Lock(int x = 0, int y = 0) = 0;                                       // 0x5C
    virtual bool Unlock(void) = 0;                                                      // 0x60
    virtual bool Can_Lock(int x = 0, int y = 0) const { (void)x; (void)y; return true; } // 0x64 (0x00411270)
    virtual bool Can_Blit(void) const { return true; }                                  // 0x68 (0x00411280)
    virtual bool Is_Locked(void) const = 0;                                             // 0x6C
    virtual int Get_Bytes_Per_Pixel(void) const = 0;                                    // 0x70
    virtual int Get_Pitch(void) const = 0;                                              // 0x74
    // 0x78 (0x00411290)
    virtual Rect Get_Rect(void) const { return Make_Rect(0, 0, Width, Height); }
    virtual int Get_Width(void) const { return Width; }                                 // 0x7C (0x004112C0)
    virtual int Get_Height(void) const { return Height; }                               // 0x80 (0x004112D0)
    virtual bool Is_Direct_Draw(void) const { return false; }                          // 0x84

protected:
    int Width;   // +0x04
    int Height;  // +0x08
};

class XSurface : public Surface
{
public:
    XSurface(int width = 640, int height = 400) : Surface(width, height), LockLevel(0), BytesPerPixel(2) {}

    virtual bool Copy_From(Surface &source, bool trans = false, bool blit = false);                 // 0x00774E60
    virtual bool Copy_From(Rect const &toarea, Surface &source, Rect const &fromarea,
                           bool trans = false, bool blit = false);                                  // 0x00774F00
    virtual bool Copy_From(Rect const &toarea, Rect const &torect, Surface &source,
                           Rect const &fromarea, Rect const &fromrect, bool trans = false,
                           bool blit = false);                                                      // 0x00775060
    virtual bool Fill_Rect(Rect const &area, Rect const &fillrect, unsigned color);                 // 0x007743C0
    virtual bool Fill_Rect(Rect const &fillrect, unsigned color);                                   // 0x00774390
    virtual bool Fill(unsigned color);                                                              // 0x00774E20
    virtual bool Put_Pixel(Point2D const &point, unsigned color);                                   // 0x00774220
    virtual unsigned Get_Pixel(Point2D const &point);                                               // 0x007741D0
    virtual bool Draw_Line(Rect const &area, Point2D const &start, Point2D const &end, unsigned color); // 0x00773980
    virtual bool Draw_Line(Point2D const &start, Point2D const &end, unsigned color);              // 0x00773950
    virtual bool Draw_Rect(Rect const &area, Rect const &rect, unsigned color);                     // 0x00774130
    virtual bool Draw_Rect(Rect const &rect, unsigned color);                                       // 0x00774100
    virtual void *Lock(int x = 0, int y = 0) { (void)x; (void)y; LockLevel++; return 0; }           // 0x004112E0
    virtual bool Unlock(void) { LockLevel--; return true; }                                         // 0x004112F0
    virtual bool Is_Locked(void) const { return LockLevel != 0; }                                   // 0x00411300
    virtual int Get_Bytes_Per_Pixel(void) const { return BytesPerPixel; }
    virtual int Get_Pitch(void) const { return 0; }

protected:
    int LockLevel;      // +0x0C
    int BytesPerPixel;  // +0x10
};

// A surface in memory (the exe's BSurface: XSurface plus a Buffer).
class BSurface : public XSurface
{
public:
    // The buffer is allocated when `buffer` is NULL.
    BSurface(int width, int height, int bytesperpixel, void *buffer = 0);
    virtual ~BSurface(void) {}

    virtual void *Lock(int x = 0, int y = 0);                                    // 0x00411370
    virtual int Get_Bytes_Per_Pixel(void) const { return BytesPerPixel; }       // 0x004113B0
    virtual int Get_Pitch(void) const { return Width * BytesPerPixel; }         // 0x004113C0

protected:
    Buffer BufferObject;  // +0x14
};

// Bit_Blit (game.exe 0x00434AE0 -> 0x00434B40): copy `sourcerect` of
// `source` to `destrect` of `dest` through `blitter`, row by row (one call
// when both surfaces' rows are contiguous). The rectangles are relative to
// the windows (the first form uses the whole surfaces); Blit_Clip clips
// them against the windows' sizes only, the windows' origins move the
// locked addresses. `zval`, `zgradient` (0..3, an index into the exe's Z
// gradient table 0x007CE168), `alpha_level` (1000 = normal) and `warp` go
// to the blitter, with the rows' elements of the Z and alpha buffers when
// they exist (the tactical view; null in the shell).
// Defined with the blitters (Blitters.cpp).
bool Bit_Blit(Surface &dest, Rect const &destrect, Surface &source, Rect const &sourcerect,
              Blitter &blitter, int zval, int zgradient, int alpha_level, int warp);
bool Bit_Blit(Surface &dest, Rect const &dwindow, Rect const &destrect, Surface &source,
              Rect const &swindow, Rect const &sourcerect, Blitter &blitter, int zval,
              int zgradient, int alpha_level, int warp);

#endif
