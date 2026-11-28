// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The span blitters of game.exe 1.006 (Blitter vtable 0x0079E52C,
// RLEBlitter 0x0079E53C) and the blits that drive them: Bit_Blit (plain
// spans, Surface.h) and RLE_Blit (TS/RA2 SHP format 3 rows).
//
// A Blitter copies one row of `length` source pixels to `dest`. In
// game.exe the class has three virtual functions (destructor, Blit_Copy,
// Blit_Move); Yuri's Revenge added tinted variants, RA2 has none. Every
// concrete blitter is a template on the destination pixel type (MSVC's
// `E` = unsigned char, `G` = unsigned short in the RTTI names). Only the
// ones the shell screens need are reconstructed; ConvertClass leaves the
// other slots empty (Convert.cpp lists them).
//
// The Z-buffer, alpha-buffer and warp arguments are passed on unchanged;
// none of the reconstructed blitters reads them.
//
// Class names are the exe's RTTI names; argument names follow YRpp's
// layout facts (inferred).

#ifndef WWLIB_BLITTER_H
#define WWLIB_BLITTER_H

#include "Surface.h"

#include <string.h>

// game.exe Blitter (vtable 0x0079E52C).
class Blitter
{
public:
    virtual ~Blitter(void) {}  // 0x0048C7B0
    // 0x04: copy `length` pixels from `source` to `dest` (front to back).
    virtual void Blit_Copy(void *dest, void const *source, int length, int zval,
                           unsigned short *zbuffer, unsigned short *abuffer, int alpha_level,
                           int warp) = 0;
    // 0x08: the same for overlapping memory (Bit_Blit uses it when the
    // destination lies after the source on the same surface).
    virtual void Blit_Move(void *dest, void const *source, int length, int zval,
                           unsigned short *zbuffer, unsigned short *abuffer, int alpha_level) = 0;
};

// game.exe RLEBlitter (vtable 0x0079E53C): one row of a TS/RA2 SHP
// format 3 frame (`00 n` = n transparent pixels, any other byte = one
// pixel). `leadskip` source pixels are skipped first (left clipping), then
// `length` destination pixels are drawn at most.
class RLEBlitter
{
public:
    virtual ~RLEBlitter(void) {}  // 0x0048C890
    // 0x04
    virtual void Blit_Copy(void *dest, unsigned char const *source, int length, int leadskip,
                           int zbase, unsigned short *zbuffer, unsigned short *abuffer,
                           int alpha_level, int warp, unsigned char const *zadjust) = 0;
};

// The left clipping all RLE blitters start with: skip `leadskip` pixels of
// the row; a transparent run that reaches past the skip moves `dest` on by
// the overshoot and shortens the row by it.
template<class T>
inline void RLE_Skip_Lead(T *&dest, unsigned char const *&source, int &length, int leadskip)
{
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
        dest -= leadskip;
        length += leadskip;
    }
}

// BlitPlain<T>: straight copy (G 0x007AFC84, E 0x007AFC94).
// Blit_Copy: G 0x00775AB0, E 0x00775A60; Blit_Move: G 0x00775AE0, E 0x00775A90.
template<class T>
class BlitPlain : public Blitter
{
public:
    virtual void Blit_Copy(void *dest, void const *source, int length, int, unsigned short *,
                           unsigned short *, int, int)
    {
        // The exe copies dwords, then the remaining bytes, front to back
        // (safe for an overlapping destination before the source).
        T *to = (T *)dest;
        T const *from = (T const *)source;
        for (; length > 0; length--)
            *to++ = *from++;
    }
    virtual void Blit_Move(void *dest, void const *source, int length, int, unsigned short *,
                           unsigned short *, int)
    {
        memmove(dest, source, (size_t)length * sizeof(T));
    }
};

// BlitTrans<T>: copy, skipping zero pixels (G 0x007AFCA4, E 0x007AFCB4).
// Blit_Copy: G 0x00775B00, E 0x00775980; Blit_Move (forwards with warp 0):
// G 0x00775B30, E 0x00775A30.
template<class T>
class BlitTrans : public Blitter
{
public:
    virtual void Blit_Copy(void *dest, void const *source, int length, int, unsigned short *,
                           unsigned short *, int, int)
    {
        T *to = (T *)dest;
        T const *from = (T const *)source;
        for (; length > 0; length--) {
            T pixel = *from++;
            if (pixel != 0)
                *to = pixel;
            to++;
        }
    }
    virtual void Blit_Move(void *dest, void const *source, int length, int zval,
                           unsigned short *zbuffer, unsigned short *abuffer, int alpha_level)
    {
        Blit_Copy(dest, source, length, zval, zbuffer, abuffer, alpha_level, 0);
    }
};

// BlitPlainXlat<T>: every 8-bit source pixel through the palette table
// (G 0x0079E43C, E 0x0079E51C). Blit_Copy: G 0x00486E90, E 0x004862A0;
// Blit_Move (forwards with warp 0): G 0x00486ED0, E 0x004862E0.
template<class T>
class BlitPlainXlat : public Blitter
{
public:
    explicit BlitPlainXlat(T const *table) : Table(table) {}
    virtual void Blit_Copy(void *dest, void const *source, int length, int, unsigned short *,
                           unsigned short *, int, int)
    {
        T *to = (T *)dest;
        unsigned char const *from = (unsigned char const *)source;
        for (; length > 0; length--)
            *to++ = Table[*from++];
    }
    virtual void Blit_Move(void *dest, void const *source, int length, int zval,
                           unsigned short *zbuffer, unsigned short *abuffer, int alpha_level)
    {
        Blit_Copy(dest, source, length, zval, zbuffer, abuffer, alpha_level, 0);
    }

private:
    T const *Table;  // +0x04
};

// BlitTransXlat<T>: as BlitPlainXlat, index 0 transparent (G 0x0079E42C,
// E 0x0079E50C). Blit_Copy: G 0x004861C0, E 0x00486310; Blit_Move: G
// 0x00486210, E 0x00486350.
template<class T>
class BlitTransXlat : public Blitter
{
public:
    explicit BlitTransXlat(T const *table) : Table(table) {}
    virtual void Blit_Copy(void *dest, void const *source, int length, int, unsigned short *,
                           unsigned short *, int, int)
    {
        T *to = (T *)dest;
        unsigned char const *from = (unsigned char const *)source;
        for (; length > 0; length--) {
            unsigned char index = *from++;
            if (index != 0)
                *to = Table[index];
            to++;
        }
    }
    virtual void Blit_Move(void *dest, void const *source, int length, int zval,
                           unsigned short *zbuffer, unsigned short *abuffer, int alpha_level)
    {
        Blit_Copy(dest, source, length, zval, zbuffer, abuffer, alpha_level, 0);
    }

private:
    T const *Table;  // +0x04
};

// BlitTransDarken<unsigned short> (0x0079E40C): the shadow blitter; every
// non-zero source pixel halves the destination pixel (`mask` clears the
// bits shifted in from the next colour: ConvertClass::HalfMask).
// Blit_Copy 0x00486F80, Blit_Move 0x00486FC0.
template<class T>
class BlitTransDarken : public Blitter
{
public:
    explicit BlitTransDarken(T mask) : Mask(mask) {}
    virtual void Blit_Copy(void *dest, void const *source, int length, int, unsigned short *,
                           unsigned short *, int, int)
    {
        T *to = (T *)dest;
        unsigned char const *from = (unsigned char const *)source;
        for (; length > 0; length--) {
            if (*from++ != 0)
                *to = (T)((*to >> 1) & Mask);
            to++;
        }
    }
    virtual void Blit_Move(void *dest, void const *source, int length, int zval,
                           unsigned short *zbuffer, unsigned short *abuffer, int alpha_level)
    {
        Blit_Copy(dest, source, length, zval, zbuffer, abuffer, alpha_level, 0);
    }

private:
    T Mask;  // +0x04
};

// RLEBlitTransXlat<T> (G 0x0079E140, E 0x0079E4D0). Blit_Copy: G
// 0x00489810, E 0x004864F0.
template<class T>
class RLEBlitTransXlat : public RLEBlitter
{
public:
    explicit RLEBlitTransXlat(T const *table) : Table(table) {}
    virtual void Blit_Copy(void *dest, unsigned char const *source, int length, int leadskip, int,
                           unsigned short *, unsigned short *, int, int, unsigned char const *)
    {
        T *to = (T *)dest;
        RLE_Skip_Lead(to, source, length, leadskip);
        while (length > 0) {
            unsigned char index = *source;
            if (index == 0) {
                int run = source[1];
                length -= run;
                to += run;
                source += 2;
            } else {
                length--;
                *to++ = Table[index];
                source++;
            }
        }
    }

private:
    T const *Table;  // +0x04
};

// RLEBlitTransDarken<unsigned short> (0x0079E128). Blit_Copy 0x00489940.
template<class T>
class RLEBlitTransDarken : public RLEBlitter
{
public:
    explicit RLEBlitTransDarken(T mask) : Mask(mask) {}
    virtual void Blit_Copy(void *dest, unsigned char const *source, int length, int leadskip, int,
                           unsigned short *, unsigned short *, int, int, unsigned char const *)
    {
        T *to = (T *)dest;
        RLE_Skip_Lead(to, source, length, leadskip);
        while (length > 0) {
            if (*source == 0) {
                int run = source[1];
                length -= run;
                to += run;
                source += 2;
            } else {
                length--;
                *to = (T)((*to >> 1) & Mask);
                to++;
                source++;
            }
        }
    }

private:
    T Mask;  // +0x04
};

// game.exe 0x004350C0 (name inferred): draw the format 3 rows of `source`
// (a surface over the raw SHP frame data; Lock(0, 0) gives the first row)
// clipped like Bit_Blit (without the overlap check): `sourcerect` selects
// the part of the frame, relative to `swindow`; `warp` is not read. The
// Z-shape arguments are only used with the Z-buffer, which the port does
// not have yet.
bool RLE_Blit(Surface &dest, Rect const &dwindow, Rect const &destrect, Surface &source,
              Rect const &swindow, Rect const &sourcerect, RLEBlitter &blitter, int zval,
              int zgradient, int alpha_level, int warp, Surface *zshape, int zshape_x,
              int zshape_y);

#endif
