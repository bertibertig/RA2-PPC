// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Bit_Blit and RLE_Blit of game.exe 1.006 (Blitter.h, Surface.h): the
// row loops that feed the span blitters. Source file inferred: the exe
// keeps these at 0x00434AE0..0x00435540 (functions.csv "near" guess
// BuildingLight.cpp is an artefact of the link order), the clip-and-lock
// helper at 0x007753B0 follows Blit_Clip (Xsurface.cpp) in the exe.
//
// The Z-buffer (0x00839C6C) and alpha buffer (0x008315B4) are not ported;
// both are null on the shell screens, so the blitters get 0 for the Z
// value and the buffer pointers exactly as the exe passes them then.

#include "Blitter.h"

#include "Wwendian.h"

// game.exe 0x007753B0 (name inferred): reject empty rectangles, Blit_Clip,
// note whether the copy must run backwards (same surface, source above or
// left of the destination and overlapping), then lock both surfaces at the
// clipped rectangles (window origin + rectangle origin).
static bool Blit_Clip_Lock(Surface &dest, Rect const &dwindow, Rect &drect, Surface &source,
                           Rect const &swindow, Rect &srect, bool &backwards, void *&destptr,
                           void *&sourceptr)
{
    backwards = false;
    destptr = 0;
    sourceptr = 0;
    if (drect.Width <= 0 || drect.Height <= 0 || dwindow.Width <= 0 || dwindow.Height <= 0
        || srect.Width <= 0 || srect.Height <= 0 || swindow.Width <= 0 || swindow.Height <= 0) {
        return false;
    }
    if (!Blit_Clip(drect, dwindow, srect, swindow))
        return false;

    backwards = false;
    if (&source == &dest) {
        if (srect.X < drect.X + drect.Width && srect.Y < drect.Y + drect.Height
            && drect.X < srect.X + srect.Width && drect.Y < srect.Y + srect.Height
            && (srect.Y < drect.Y || (srect.Y == drect.Y && srect.X < drect.X))) {
            backwards = true;
        }
    }

    destptr = dest.Lock(dwindow.X + drect.X, dwindow.Y + drect.Y);
    if (destptr == 0)
        return false;
    sourceptr = source.Lock(swindow.X + srect.X, swindow.Y + srect.Y);
    if (sourceptr == 0) {
        dest.Unlock();
        return false;
    }
    return true;
}

// game.exe 0x00434AE0
bool Bit_Blit(Surface &dest, Rect const &destrect, Surface &source, Rect const &sourcerect,
              Blitter &blitter, int zval, int zgradient, int alpha_level, int warp)
{
    Rect swindow = source.Get_Rect();
    Rect dwindow = dest.Get_Rect();
    return Bit_Blit(dest, dwindow, destrect, source, swindow, sourcerect, blitter, zval, zgradient,
                    alpha_level, warp);
}

// game.exe 0x00434B40
bool Bit_Blit(Surface &dest, Rect const &dwindow, Rect const &destrect, Surface &source,
              Rect const &swindow, Rect const &sourcerect, Blitter &blitter, int zval,
              int zgradient, int alpha_level, int warp)
{
    (void)zval;       // TODO(Z-buffer): the exe derives the blitter's Z value from
    (void)zgradient;  // zval and the gradient table when ZBuffer::Instance exists.
    (void)warp;       // not read by the exe either

    Rect srect = sourcerect;
    Rect drect = destrect;
    bool backwards;
    void *destptr;
    void *sourceptr;
    if (!Blit_Clip_Lock(dest, dwindow, drect, source, swindow, srect, backwards, destptr,
                        sourceptr)) {
        return false;
    }

    int bltz = 0;                  // Z value for the blitter (no Z-buffer)
    unsigned short *zbuffer = 0;   // ZBuffer::Get_Buffer (0x00776340)
    unsigned short *abuffer = 0;   // ABuffer::Get_Buffer (0x00411230)

    unsigned char *to = (unsigned char *)destptr;
    unsigned char const *from = (unsigned char const *)sourceptr;

    // Both surfaces' rows contiguous and of the same pitch: one span.
    if (dest.Get_Bytes_Per_Pixel() * drect.Width == dest.Get_Pitch()
        && dest.Get_Pitch() == source.Get_Pitch()) {
        int length = srect.Width * srect.Height;
        if (drect.Width * drect.Height <= length)
            length = drect.Width * drect.Height;
        if (backwards)
            blitter.Blit_Move(to, from, length, 0, 0, 0, 1000);
        else
            blitter.Blit_Copy(to, from, length, 0, 0, 0, 1000, 0);
    } else {
        int spitch = source.Get_Pitch();
        int dpitch = dest.Get_Pitch();
        if (backwards) {
            spitch = -spitch;
            dpitch = -dpitch;
            from += source.Get_Pitch() * (srect.Height - 1);
            to += dest.Get_Pitch() * (drect.Height - 1);
        }
        int rows = srect.Height;
        if (drect.Height <= rows)
            rows = drect.Height;
        for (int y = rows; y > 0; y--) {
            if (backwards)
                blitter.Blit_Move(to, from, srect.Width, bltz, zbuffer, abuffer, alpha_level);
            else
                blitter.Blit_Copy(to, from, srect.Width, bltz, zbuffer, abuffer, alpha_level, 0);
            to += dpitch;
            from += spitch;
        }
    }
    dest.Unlock();
    source.Unlock();
    return true;
}

// game.exe 0x004350C0
bool RLE_Blit(Surface &dest, Rect const &dwindow, Rect const &destrect, Surface &source,
              Rect const &swindow, Rect const &sourcerect, RLEBlitter &blitter, int zval,
              int zgradient, int alpha_level, int warp, Surface *zshape, int zshape_x,
              int zshape_y)
{
    (void)zval;  // TODO(Z-buffer): Z base, Z-shape lock and gradient stepping.
    (void)zgradient;
    (void)warp;  // not read: the exe passes 0 as the blitter's warp
    (void)zshape;
    (void)zshape_x;
    (void)zshape_y;

    Rect srect = sourcerect;
    Rect drect = destrect;
    if (!Blit_Clip(drect, dwindow, srect, swindow))
        return false;

    int leadskip = srect.X - swindow.X;  // pixels clipped off each row's left
    int skiprows = srect.Y - swindow.Y;  // rows clipped off the top

    unsigned char *to = (unsigned char *)dest.Lock(dwindow.X + drect.X, dwindow.Y + drect.Y);
    if (to == 0)
        return false;

    int zbase = 0;
    unsigned short *zbuffer = 0;
    unsigned short *abuffer = 0;
    unsigned char const *zadjust = 0;  // the exe's default Z adjust table 0x0084EA78 with a Z-buffer

    unsigned char const *row = (unsigned char const *)source.Lock(0, 0);
    if (row == 0) {
        dest.Unlock();
        return false;
    }
    // Each row starts with its length in bytes (u16 little-endian,
    // including the length itself).
    for (; skiprows > 0; skiprows--)
        row += WW_Get_LE16(row);

    int dpitch = dest.Get_Pitch();
    int rows = srect.Height;
    if (drect.Height <= rows)
        rows = drect.Height;
    for (; rows > 0; rows--) {
        blitter.Blit_Copy(to, row + 2, srect.Width, leadskip, zbase, zbuffer, abuffer, alpha_level,
                          0, zadjust);
        row += WW_Get_LE16(row);
        to += dpitch;
    }
    dest.Unlock();
    source.Unlock();
    return true;
}
