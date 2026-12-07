// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Bit_Blit and RLE_Blit of game.exe 1.006 (Blitter.h, Surface.h): the
// row loops that feed the span blitters. Source file inferred: the exe
// keeps these at 0x00434AE0..0x00435540 (functions.csv "near" guess
// BuildingLight.cpp is an artefact of the link order), the clip-and-lock
// helper at 0x007753B0 follows Blit_Clip (Xsurface.cpp) in the exe.
//
// With the tactical view's Z buffer (0x00839C6C) and alpha buffer
// (0x008315B4) the row loops hand each blitter call its row's elements of
// both and a Z value from the Z gradient table; both are null on the
// shell screens, where the blitters get 0 as in the exe.

#include "Blitter.h"

#include "Wwendian.h"
#include "Zbuffer.h"
#include "Dirtyrec.h"  // port (Phase 8 spike): render_dirty

namespace {

// game.exe 0x007CE168 (inferred name ZGradients): the Z gradients a blit's
// `zgradient` selects. Fixed: the rows' Z value is the screen depth of the
// first row (ZBuffer MaxValue + its rect's Y - the row) plus zval, rounded
// down to Round; else it starts from the last row's. Per row Count grows
// by Step and, each time it reaches Period, the Z value by Delta.
struct ZGradient {
    int Unused;  // +0x00
    int Round;   // +0x04
    int Step;    // +0x08
    int Period;  // +0x0C
    int Delta;   // +0x10
    bool Fixed;  // +0x14
};
ZGradient const ZGradients[4] = {
    {1, 1, 1, 1, -1, true},     // one step nearer per row
    {2, 3, 2, 3, -1, true},     // two steps every three rows
    {1, 3, 1, 3, 1, false},
    {1, 1, -1, -1, -1, true},   // as 0
};

// The Z gradient's state over the rows (0x00434C64 / 0x00435223).
struct ZRows {
    int Value;  // the Z value of the current row
    int Count;
    ZGradient const *Gradient;
    void Next(void)
    {
        Count += Gradient->Step;
        if (Count >= Gradient->Period) {
            Value += Gradient->Delta;
            Count -= Gradient->Period;
        }
    }
};

// The non-fixed start: `depth` is the 16-bit screen depth below the rows,
// `rows` the number of rows above it.
void Z_Start_From_Bottom(ZRows &z, int depth, int rows)
{
    ZGradient const &g = *z.Gradient;
    int q = g.Period / g.Step;
    z.Value = depth / q * q - rows / q;
    z.Count = g.Period - rows % q;
    if (z.Count == g.Period) {
        z.Count = 0;
        z.Value += g.Delta;
    }
}

// 0x0084EA78: the Z adjust bytes without a Z shape (never written: zero).
unsigned char const NoZAdjust[4096] = {0};

}  // namespace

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
    Dirty_Note(&dest, dwindow.X + drect.X, dwindow.Y + drect.Y, drect.Width, drect.Height);  // port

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
    (void)warp;  // not read by the exe either

    Rect srect = sourcerect;
    Rect drect = destrect;
    bool backwards;
    void *destptr;
    void *sourceptr;
    if (!Blit_Clip_Lock(dest, dwindow, drect, source, swindow, srect, backwards, destptr,
                        sourceptr)) {
        return false;
    }

    // The rows' first elements of the alpha and Z buffers and the Z value.
    int x = dwindow.X + drect.X;
    int y = dwindow.Y + drect.Y;
    unsigned short *abuffer = 0;
    if (ABuffer != 0)
        abuffer = ABuffer->Get_Buffer(x, y - ABuffer->Bounds.Y);
    unsigned short *zbuffer = 0;
    ZRows z = {0, 0, &ZGradients[zgradient & 3]};
    if (ZBuffer != 0) {
        zbuffer = ZBuffer->Get_Buffer(x, y - ZBuffer->Bounds.Y);
        int top = ZBuffer->MaxValue + ZBuffer->Bounds.Y;
        if (z.Gradient->Fixed) {
            int round = z.Gradient->Round;
            z.Value = ((unsigned short)(top - y) + zval) / round * round;
        } else {
            Z_Start_From_Bottom(z, (unsigned short)(top - drect.Height - y + 1) + zval,
                                drect.Height);
        }
    }
    int zwidth = ZBuffer != 0 ? ZBuffer->Width : 0;
    int awidth = ABuffer != 0 ? ABuffer->Width : 0;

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
        // A backwards copy (the same surface) never has Z or alpha
        // buffers in the game; the exe's bottom-up buffer stepping is left
        // out and the buffers are not passed then.
        if (backwards) {
            zbuffer = 0;
            abuffer = 0;
        }
        for (; rows > 0; rows--) {
            if (backwards)
                blitter.Blit_Move(to, from, srect.Width, z.Value, zbuffer, abuffer, alpha_level);
            else
                blitter.Blit_Copy(to, from, srect.Width, z.Value, zbuffer, abuffer, alpha_level, 0);
            to += dpitch;
            from += spitch;
            if (zbuffer != 0) {
                zbuffer = ZBuffer->Wrap(zbuffer + zwidth);
                z.Next();
            }
            if (abuffer != 0)
                abuffer = ABuffer->Wrap(abuffer + awidth);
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
    (void)warp;  // not read: the exe passes 0 as the blitter's warp
    // TODO(Z shape): with a Z shape the exe locks its surface at the
    // clipped position (zshape_x/zshape_y and the clip offsets) and steps
    // the Z adjust pointer by its pitch per row; the callers that pass one
    // (ramps of overlays and smudges) are not ported yet.
    (void)zshape;
    (void)zshape_x;
    (void)zshape_y;

    Rect srect = sourcerect;
    Rect drect = destrect;
    if (!Blit_Clip(drect, dwindow, srect, swindow))
        return false;

    Dirty_Note(&dest, dwindow.X + drect.X, dwindow.Y + drect.Y, drect.Width, drect.Height);  // port
    int leadskip = srect.X - swindow.X;  // pixels clipped off each row's left
    int skiprows = srect.Y - swindow.Y;  // rows clipped off the top

    unsigned char *to = (unsigned char *)dest.Lock(dwindow.X + drect.X, dwindow.Y + drect.Y);
    if (to == 0)
        return false;

    // The rows' first elements of the Z and alpha buffers, the Z base.
    int x = dwindow.X + drect.X;
    int y = dwindow.Y + drect.Y;
    unsigned short *zbuffer = 0;
    unsigned char const *zadjust = 0;
    ZRows z = {0, 0, &ZGradients[zgradient & 3]};
    int zwidth = 0;
    if (ZBuffer != 0) {
        zbuffer = ZBuffer->Get_Buffer(x, y - ZBuffer->Bounds.Y);
        zwidth = ZBuffer->Width;
        if (z.Gradient->Fixed) {
            int round = z.Gradient->Round;
            z.Value = ((unsigned short)(ZBuffer->MaxValue - (y - ZBuffer->Bounds.Y)) + zval)
                      / round * round;
        } else {
            // From the unclipped rectangle's bottom.
            int depth = (unsigned short)(ZBuffer->MaxValue + ZBuffer->Bounds.Y - dwindow.Y
                                         - destrect.Height - destrect.Y + 1)
                        + zval;
            Z_Start_From_Bottom(z, depth, destrect.Height - drect.Y + destrect.Y);
        }
        zadjust = NoZAdjust;
    }
    unsigned short *abuffer = 0;
    int awidth = 0;
    if (ABuffer != 0) {
        abuffer = ABuffer->Get_Buffer(x, y - ABuffer->Bounds.Y);
        awidth = ABuffer->Width;
    }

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
        blitter.Blit_Copy(to, row + 2, srect.Width, leadskip, z.Value, zbuffer, abuffer,
                          alpha_level, 0, zadjust);
        row += WW_Get_LE16(row);
        to += dpitch;
        // The exe steps the alpha buffer only together with the Z buffer.
        if (zbuffer != 0) {
            zbuffer = ZBuffer->Wrap(zbuffer + zwidth);
            z.Next();
            if (abuffer != 0)
                abuffer = ABuffer->Wrap(abuffer + awidth);
        }
    }
    dest.Unlock();
    source.Unlock();
    return true;
}

// The lit blitters (Blitter.h). Without an alpha buffer (never in the
// game: the exe would read through a null pointer) the pixels are lit as
// by a full-light element (0x7F).

// game.exe 0x00487EC0
void BlitTransXlatAlpha::Blit_Copy(void *dest, void const *source, int length, int,
                                   unsigned short *, unsigned short *abuffer, int alpha_level,
                                   int)
{
    unsigned short const *remap = Alpha_Remap_Row(Remap, alpha_level);
    unsigned short *to = (unsigned short *)dest;
    unsigned char const *from = (unsigned char const *)source;
    if (abuffer == 0) {
        unsigned short shade = remap[0x7F];
        for (; length > 0; length--, to++) {
            unsigned index = *from++;
            if (index != 0)
                *to = Colors[shade | index];
        }
        return;
    }
    ZBufferClass const &a = *ABuffer;
    for (; length > 0; length--, to++) {
        unsigned index = *from++;
        if (index != 0)
            *to = Colors[remap[*abuffer] | index];
        if (++abuffer >= a.BufferEnd)
            abuffer -= a.Size;
    }
}

// game.exe 0x00489220
void BlitTransXlatAlphaZReadWrite::Blit_Copy(void *dest, void const *source, int length, int zval,
                                             unsigned short *zbuffer, unsigned short *abuffer,
                                             int alpha_level, int)
{
    if (zbuffer == 0) {
        // Not in the game (the exe needs both buffers); lit only.
        BlitTransXlatAlpha(Colors, Remap).Blit_Copy(dest, source, length, zval, 0, abuffer,
                                                     alpha_level, 0);
        return;
    }
    unsigned short const *remap = Alpha_Remap_Row(Remap, alpha_level);
    unsigned short *to = (unsigned short *)dest;
    unsigned char const *from = (unsigned char const *)source;
    ZBufferClass const &zb = *ZBuffer;
    ZBufferClass const *ab = abuffer != 0 ? ABuffer : 0;
    unsigned short shade = remap[0x7F];
    for (; length > 0; length--, to++, from++) {
        if (zval < (int)*zbuffer && *from != 0) {
            *to = Colors[(ab != 0 ? remap[*abuffer] : shade) | *from];
            *zbuffer = (unsigned short)zval;
        }
        if (++zbuffer >= zb.BufferEnd)
            zbuffer -= zb.Size;
        if (ab != 0 && ++abuffer >= ab->BufferEnd)
            abuffer -= ab->Size;
    }
}

// game.exe 0x0048AAF0
void RLEBlitTransXlatAlpha::Blit_Copy(void *dest, unsigned char const *source, int length,
                                      int leadskip, int, unsigned short *, unsigned short *abuffer,
                                      int alpha_level, int, unsigned char const *)
{
    unsigned short const *remap = Alpha_Remap_Row(Remap, alpha_level);
    unsigned short *to = (unsigned short *)dest;
    ZBufferClass const *ab = abuffer != 0 ? ABuffer : 0;
    unsigned short shade = remap[0x7F];
    if (leadskip > 0) {
        do {
            if (*source == 0) {
                leadskip -= source[1];
                source += 2;
            } else {
                leadskip--;
                source++;
            }
        } while (leadskip > 0);
        // A transparent run past the skip: on by the overshoot.
        to -= leadskip;
        length += leadskip;
        if (ab != 0) {
            abuffer -= leadskip;
            if (abuffer >= ab->BufferEnd)
                abuffer -= ab->Size;
        }
    }
    while (length > 0) {
        unsigned index = *source;
        if (index == 0) {
            int run = source[1];
            source += 2;
            length -= run;
            to += run;
            abuffer += run;
        } else {
            source++;
            length--;
            *to++ = Colors[(ab != 0 ? remap[*abuffer] : shade) | index];
            abuffer++;
        }
        if (ab != 0 && abuffer >= ab->BufferEnd)
            abuffer -= ab->Size;
    }
}

// The loop of RLEBlitTransXlatAlphaZReadWrite (game.exe 0x0048BE80) and,
// without the Z store, RLEBlitTransXlatAlphaZRead (0x0048B0C0; Phase 7
// m7.4): the same skip, test and buffer wraps.
static void RLE_Alpha_Z(unsigned short const *Colors, unsigned short const *Remap, void *dest,
                        unsigned char const *source, int length, int leadskip, int zbase,
                        unsigned short *zbuffer, unsigned short *abuffer, int alpha_level,
                        unsigned char const *zadjust, bool write)
{
    if (zbuffer == 0 || zadjust == 0) {
        // Not in the game (the exe needs both buffers); lit only.
        RLEBlitTransXlatAlpha(Colors, Remap).Blit_Copy(dest, source, length, leadskip, zbase, 0,
                                                       abuffer, alpha_level, 0, 0);
        return;
    }
    unsigned short const *remap = Alpha_Remap_Row(Remap, alpha_level);
    unsigned short *to = (unsigned short *)dest;
    ZBufferClass const &zb = *ZBuffer;
    ZBufferClass const *ab = abuffer != 0 ? ABuffer : 0;
    unsigned short shade = remap[0x7F];
    signed char const *adjust = (signed char const *)zadjust;
    if (leadskip > 0) {
        do {
            if (*source == 0) {
                leadskip -= source[1];
                source += 2;
            } else {
                leadskip--;
                source++;
            }
        } while (leadskip > 0);
        // The overshoot moves the destination and both buffers (not the
        // Z adjust bytes, as in the exe).
        to -= leadskip;
        length += leadskip;
        zbuffer -= leadskip;
        if (zbuffer >= zb.BufferEnd)
            zbuffer -= zb.Size;
        if (ab != 0) {
            abuffer -= leadskip;
            if (abuffer >= ab->BufferEnd)
                abuffer -= ab->Size;
        }
    }
    while (length > 0) {
        unsigned index = *source;
        if (index == 0) {
            int run = source[1];
            source += 2;
            length -= run;
            adjust += run;
            to += run;
            zbuffer += run;
            abuffer += run;
        } else {
            source++;
            int value = zbase - *adjust;
            if (value < (int)*zbuffer) {
                *to = Colors[(ab != 0 ? remap[*abuffer] : shade) | index];
                if (write)
                    *zbuffer = (unsigned short)value;
            }
            length--;
            to++;
            adjust++;
            zbuffer++;
            abuffer++;
        }
        if (zbuffer >= zb.BufferEnd)
            zbuffer -= zb.Size;
        if (ab != 0 && abuffer >= ab->BufferEnd)
            abuffer -= ab->Size;
    }
}

// game.exe 0x0048BE80
void RLEBlitTransXlatAlphaZReadWrite::Blit_Copy(void *dest, unsigned char const *source,
                                                int length, int leadskip, int zbase,
                                                unsigned short *zbuffer, unsigned short *abuffer,
                                                int alpha_level, int,
                                                unsigned char const *zadjust)
{
    RLE_Alpha_Z(Colors, Remap, dest, source, length, leadskip, zbase, zbuffer, abuffer, alpha_level, zadjust,
                true);
}

// game.exe 0x0048B0C0 (Phase 7 m7.4; RLE slot 26, shape flags 0x2E00 on
// 17 of the skirmish maps)
void RLEBlitTransXlatAlphaZRead::Blit_Copy(void *dest, unsigned char const *source, int length,
                                           int leadskip, int zbase, unsigned short *zbuffer,
                                           unsigned short *abuffer, int alpha_level, int,
                                           unsigned char const *zadjust)
{
    RLE_Alpha_Z(Colors, Remap, dest, source, length, leadskip, zbase, zbuffer, abuffer, alpha_level, zadjust,
                false);
}

// game.exe 0x00487AE0
void BlitTransDarkenZReadWrite::Blit_Copy(void *dest, void const *source, int length, int zval,
                                          unsigned short *zbuffer, unsigned short *abuffer,
                                          int alpha_level, int)
{
    unsigned short *to = (unsigned short *)dest;
    unsigned char const *from = (unsigned char const *)source;
    if (zbuffer == 0) {
        // Not in the game; the plain shadow.
        BlitTransDarken<unsigned short>(Mask).Blit_Copy(dest, source, length, zval, 0, abuffer,
                                                        alpha_level, 0);
        return;
    }
    ZBufferClass const &zb = *ZBuffer;
    for (; length > 0; length--, to++, from++) {
        if (zval < (int)*zbuffer && *from != 0) {
            *to = (unsigned short)((*to >> 1) & Mask);
            *zbuffer = (unsigned short)zval;
        }
        if (++zbuffer >= zb.BufferEnd)
            zbuffer -= zb.Size;
    }
}

// The loop of RLEBlitTransDarkenZReadWrite (game.exe 0x0048A6C0) and,
// without the Z store, RLEBlitTransDarkenZRead (0x00489D90; Phase 7 m7.4).
static void RLE_Darken_Z(unsigned short Mask, void *dest, unsigned char const *source, int length,
                         int leadskip, int zbase, unsigned short *zbuffer, unsigned short *abuffer,
                         int alpha_level, unsigned char const *zadjust, bool write)
{
    if (zbuffer == 0 || zadjust == 0) {
        RLEBlitTransDarken<unsigned short>(Mask).Blit_Copy(dest, source, length, leadskip, zbase,
                                                           0, abuffer, alpha_level, 0, 0);
        return;
    }
    unsigned short *to = (unsigned short *)dest;
    ZBufferClass const &zb = *ZBuffer;
    signed char const *adjust = (signed char const *)zadjust;
    if (leadskip > 0) {
        do {
            if (*source == 0) {
                leadskip -= source[1];
                source += 2;
            } else {
                leadskip--;
                source++;
            }
        } while (leadskip > 0);
        to -= leadskip;
        length += leadskip;
        zbuffer -= leadskip;
        if (zbuffer >= zb.BufferEnd)
            zbuffer -= zb.Size;
    }
    while (length > 0) {
        if (*source == 0) {
            int run = source[1];
            source += 2;
            length -= run;
            adjust += run;
            to += run;
            zbuffer += run;
        } else {
            source++;
            int value = zbase - *adjust;
            if (value < (int)*zbuffer) {
                *to = (unsigned short)((*to >> 1) & Mask);
                if (write)
                    *zbuffer = (unsigned short)value;
            }
            length--;
            to++;
            adjust++;
            zbuffer++;
        }
        if (zbuffer >= zb.BufferEnd)
            zbuffer -= zb.Size;
    }
}

// game.exe 0x0048A6C0
void RLEBlitTransDarkenZReadWrite::Blit_Copy(void *dest, unsigned char const *source, int length,
                                             int leadskip, int zbase, unsigned short *zbuffer,
                                             unsigned short *abuffer, int alpha_level, int,
                                             unsigned char const *zadjust)
{
    RLE_Darken_Z(Mask, dest, source, length, leadskip, zbase, zbuffer, abuffer, alpha_level, zadjust, true);
}

// game.exe 0x00489D90 (Phase 7 m7.4; RLE slot 8, shape flags 0x2E01)
void RLEBlitTransDarkenZRead::Blit_Copy(void *dest, unsigned char const *source, int length,
                                        int leadskip, int zbase, unsigned short *zbuffer,
                                        unsigned short *abuffer, int alpha_level, int,
                                        unsigned char const *zadjust)
{
    RLE_Darken_Z(Mask, dest, source, length, leadskip, zbase, zbuffer, abuffer, alpha_level, zadjust, false);
}
