// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// XSurface and BSurface of game.exe 1.006 (Surface.h), and the rectangle
// helpers the surfaces clip with. Reconstructed from the exe; the drawing
// primitives the port does not use yet (lines, pixels, rectangles,
// ellipses) are logged stand-ins.

#include "Surface.h"

#include "Blitter.h"
#include "ra2_platform.h"

#include <string.h>
#include "Dirtyrec.h"  // port (Phase 8 spike): render_dirty

// game.exe 0x0041FDF0
Rect Intersect(Rect const &window, Rect const &rect, int *dx, int *dy)
{
    Rect result = Make_Rect(0, 0, 0, 0);
    if (!window.Is_Valid() || !rect.Is_Valid())
        return result;

    int x = rect.X;
    int y = rect.Y;
    int w = rect.Width;
    int h = rect.Height;
    if (x < window.X) {
        w += x - window.X;
        x = window.X;
    }
    if (w < 1)
        return result;
    if (y < window.Y) {
        h += y - window.Y;
        y = window.Y;
    }
    if (h < 1)
        return result;
    if (window.X + window.Width < x + w)
        w = window.X + window.Width - x;
    if (w < 1)
        return result;
    if (window.Y + window.Height < y + h)
        h = window.Y + window.Height - y;
    if (h < 1)
        return result;

    if (dx != 0)
        *dx += rect.X - x;
    if (dy != 0)
        *dy += rect.Y - y;
    return Make_Rect(x, y, w, h);
}

// game.exe 0x00775190
bool Blit_Clip(Rect &drect, Rect const &dwindow, Rect &srect, Rect const &swindow)
{
    if (drect.Width == srect.Width && drect.Height == srect.Height) {
        if (drect.X < 0) {
            srect.X -= drect.X;
            srect.Width += drect.X;
            drect.Width += drect.X;
            drect.X = 0;
        }
        if (drect.Y < 0) {
            srect.Y -= drect.Y;
            srect.Height += drect.Y;
            drect.Height += drect.Y;
            drect.Y = 0;
        }
        int over = drect.X - dwindow.Width + drect.Width;
        if (over > 0) {
            srect.Width -= over;
            drect.Width -= over;
        }
        over = drect.Height - dwindow.Height + drect.Y;
        if (over > 0) {
            srect.Height -= over;
            drect.Height -= over;
        }
        if (srect.X < 0) {
            drect.X -= srect.X;
            srect.Width += srect.X;
            drect.Width += srect.X;
            srect.X = 0;
        }
        if (srect.Y < 0) {
            drect.Y -= srect.Y;
            srect.Height += srect.Y;
            drect.Height += srect.Y;
            srect.Y = 0;
        }
        over = srect.Width - swindow.Width + srect.X;
        if (over > 0) {
            srect.Width -= over;
            drect.Width -= over;
        }
        over = srect.Y - swindow.Height + srect.Height;
        if (over > 0) {
            srect.Height -= over;
            drect.Height -= over;
        }
    } else {
        drect = Intersect(dwindow, drect);
        srect = Intersect(swindow, srect);
    }
    return drect.Width >= 1 && drect.Height >= 1 && srect.Width >= 1 && srect.Height >= 1;
}

// game.exe 0x00774E60: the whole source at 0,0 of this surface.
bool XSurface::Copy_From(Surface &source, bool trans, bool blit)
{
    Rect fromrect = source.Get_Rect();
    Rect torect = Make_Rect(0, 0, fromrect.Width, fromrect.Height);
    return Copy_From(Get_Rect(), torect, source, source.Get_Rect(), fromrect, trans, blit);
}

// game.exe 0x00774F00: `fromrect` of the source to the same place here.
bool XSurface::Copy_From(Rect const &torect, Surface &source, Rect const &fromrect, bool trans, bool blit)
{
    return Copy_From(Get_Rect(), torect, source, source.Get_Rect(), fromrect, trans, blit);
}

// game.exe 0x00775060: software copy through the plain or transparent
// blitter of the surface's pixel size. After Blit_Clip against the areas
// the exe calls the whole-surface Bit_Blit (0x00434AE0, Z 0, gradient 3,
// alpha 1000): the areas' origins do not move the copy.
bool XSurface::Copy_From(Rect const &toarea, Rect const &torect, Surface &source, Rect const &fromarea,
                         Rect const &fromrect, bool trans, bool blit)
{
    (void)blit;
    Rect drect = torect;
    Rect srect = fromrect;
    if (!Blit_Clip(drect, toarea, srect, fromarea))
        return false;
    if (Get_Bytes_Per_Pixel() == 1) {
        if (trans) {
            BlitTrans<unsigned char> blitter;
            return Bit_Blit(*this, drect, source, srect, blitter, 0, 3, 1000, 0);
        }
        BlitPlain<unsigned char> blitter;
        return Bit_Blit(*this, drect, source, srect, blitter, 0, 3, 1000, 0);
    }
    if (trans) {
        BlitTrans<unsigned short> blitter;
        return Bit_Blit(*this, drect, source, srect, blitter, 0, 3, 1000, 0);
    }
    BlitPlain<unsigned short> blitter;
    return Bit_Blit(*this, drect, source, srect, blitter, 0, 3, 1000, 0);
}

// game.exe 0x007743C0: fill `fillrect` (relative to `area`) clipped to it.
bool XSurface::Fill_Rect(Rect const &area, Rect const &fillrect, unsigned color)
{
    if (!fillrect.Is_Valid())
        return false;
    Rect window = Intersect(Get_Rect(), area);
    Rect moved = Make_Rect(area.X + fillrect.X, area.Y + fillrect.Y, fillrect.Width, fillrect.Height);
    Rect rect = Intersect(window, moved);
    if (!rect.Is_Valid())
        return false;
    Dirty_Note(this, rect.X, rect.Y, rect.Width, rect.Height);  // port

    int pitch = Get_Pitch();
    unsigned char *row = (unsigned char *)Lock(rect.X, rect.Y);
    if (row == 0)
        return false;
    if (Get_Bytes_Per_Pixel() == 1) {
        for (int y = 0; y < rect.Height; y++) {
            memset(row, (unsigned char)color, rect.Width);
            row += pitch;
        }
    } else {
        unsigned short pixel = (unsigned short)color;
        for (int y = 0; y < rect.Height; y++) {
            unsigned short *to = (unsigned short *)row;
            for (int x = 0; x < rect.Width; x++)
                to[x] = pixel;
            row += pitch;
        }
    }
    Unlock();
    return true;
}

// game.exe 0x00774390
bool XSurface::Fill_Rect(Rect const &fillrect, unsigned color)
{
    return Fill_Rect(Get_Rect(), fillrect, color);
}

// game.exe 0x00774E20
bool XSurface::Fill(unsigned color)
{
    return Fill_Rect(Get_Rect(), color);
}

// game.exe 0x00774220
bool XSurface::Put_Pixel(Point2D const &point, unsigned color)
{
    (void)point;
    (void)color;
    RA2Log("unported: XSurface::Put_Pixel (0x00774220)");
    return false;
}

// game.exe 0x007741D0
unsigned XSurface::Get_Pixel(Point2D const &point)
{
    unsigned short pixel = 0;
    // The exe reads wherever the point lies; the port returns 0 outside
    // the surface (the voxel shadow's mask test asks for points off the
    // staging surface).
    if (point.X < 0 || point.Y < 0 || point.X >= Get_Width() || point.Y >= Get_Height())
        return 0;
    unsigned char const *ptr = (unsigned char const *)Lock(point.X, point.Y);
    if (ptr != 0) {
        if (Get_Bytes_Per_Pixel() == 2)
            pixel = *(unsigned short const *)ptr;
        else
            pixel = *ptr;
        Unlock();
    }
    return pixel;
}

// game.exe 0x00773980 (partial: the exe clips the line to `area` and
// draws it with its own Bresenham; the port plots each point of a
// Bresenham line (relative to `area`) inside the clipped window).
bool XSurface::Draw_Line(Rect const &area, Point2D const &start, Point2D const &end, unsigned color)
{
    Rect window = Intersect(Get_Rect(), area);
    if (!window.Is_Valid())
        return false;
    int x0 = area.X + start.X;
    int y0 = area.Y + start.Y;
    int x1 = area.X + end.X;
    int y1 = area.Y + end.Y;
    int dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int dy = y1 > y0 ? y1 - y0 : y0 - y1;
    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;
    {
        // port (render_dirty): the line's box inside the window
        Rect box = Make_Rect(x0 < x1 ? x0 : x1, y0 < y1 ? y0 : y1, dx + 1, dy + 1);
        box = Intersect(window, box);
        if (box.Is_Valid())
            Dirty_Note(this, box.X, box.Y, box.Width, box.Height);
    }
    int pitch = Get_Pitch();
    int bpp = Get_Bytes_Per_Pixel();
    unsigned char *base = (unsigned char *)Lock(0, 0);
    if (base == 0)
        return false;
    bool drawn = false;
    int error = dx - dy;
    for (;;) {
        if (x0 >= window.X && x0 < window.X + window.Width && y0 >= window.Y &&
            y0 < window.Y + window.Height) {
            unsigned char *at = base + y0 * pitch + x0 * bpp;
            if (bpp == 1)
                *at = (unsigned char)color;
            else
                *(unsigned short *)at = (unsigned short)color;
            drawn = true;
        }
        if (x0 == x1 && y0 == y1)
            break;
        int twice = error * 2;
        if (twice > -dy) {
            error -= dy;
            x0 += sx;
        }
        if (twice < dx) {
            error += dx;
            y0 += sy;
        }
    }
    Unlock();
    return drawn;
}

// game.exe 0x00773950
bool XSurface::Draw_Line(Point2D const &start, Point2D const &end, unsigned color)
{
    return Draw_Line(Get_Rect(), start, end, color);
}

// game.exe 0x00774130: the four edges through Draw_Line (vtable +0x2C).
bool XSurface::Draw_Rect(Rect const &area, Rect const &rect, unsigned color)
{
    int left = rect.X;
    int top = rect.Y;
    int right = rect.X + rect.Width - 1;
    int bottom = rect.Y + rect.Height - 1;
    Point2D topleft = {left, top};
    Point2D topright = {right, top};
    Point2D bottomleft = {left, bottom};
    Point2D bottomright = {right, bottom};
    Draw_Line(area, topleft, topright, color);
    Draw_Line(area, topright, bottomright, color);
    Draw_Line(area, bottomleft, bottomright, color);
    Draw_Line(area, topleft, bottomleft, color);
    return true;
}

// game.exe 0x00774100
bool XSurface::Draw_Rect(Rect const &rect, unsigned color)
{
    return Draw_Rect(Get_Rect(), rect, color);
}

BSurface::BSurface(int width, int height, int bytesperpixel, void *buffer) :
    XSurface(width, height),
    BufferObject(buffer, (long)width * height * bytesperpixel)
{
    BytesPerPixel = bytesperpixel;
}

// game.exe 0x00411370
void *BSurface::Lock(int x, int y)
{
    LockLevel++;
    return (char *)BufferObject.Get_Buffer() + y * Get_Pitch() + x * Get_Bytes_Per_Pixel();
}
