// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The depth and alpha buffers of the tactical view in game.exe 1.006
// (class names ZBuffer and ABuffer from YRpp's layout facts; the exe's
// assert file is unknown, the code sits near WWMouse.cpp and
// Abstract.cpp). Both are 16-bit buffers the size of the tactical rect
// (0x30 bytes each; the global pointers ZBuffer 0x00839C6C, ABuffer
// 0x008315B4), kept as ring buffers: scrolling the view moves the start
// offset instead of the memory, and only the rows and columns that come
// into view are cleared. Every pointer a blitter steps through the buffer
// wraps at the end (ptr >= BufferEnd: ptr -= Size), as in the exe.
//
// The Z buffer holds depth values: a pixel is drawn when its value is at
// most the buffer's ("nearer"). Values are relative to MaxValue + the
// rect's Y minus the screen row, so a vertical scroll by dy only moves
// MaxValue by -dy. The alpha buffer holds the shroud/light level 0..0x7F
// per pixel that the lit blitters turn into a shade (0x7F: full light).
//
// The exe keeps the memory in a BSurface (+0x14); the port allocates it
// directly. Offsets of the exe's object in the comments.

#ifndef WWLIB_ZBUFFER_H
#define WWLIB_ZBUFFER_H

#include "Surface.h"

class ZBufferClass
{
public:
    // game.exe 0x00775B80 (ZBuffer) / 0x00410A60 (ABuffer): a buffer for
    // `rect`, filled with `fill` (0xFFFF / 0x7F), MaxValue 0x8000.
    ZBufferClass(Rect const &rect, unsigned short fill);
    ~ZBufferClass(void);

    // game.exe 0x00776340 / 0x00411230 (GetBuffer): the element for
    // buffer column `x`, row `y` (both relative to the rect), wrapped.
    unsigned short *Get_Buffer(int x, int y) const
    {
        unsigned short *ptr = BufferStart + BufferOffset + y * Width + x;
        if (ptr >= BufferEnd)
            ptr -= Size;
        return ptr;
    }
    unsigned short *Wrap(unsigned short *ptr) const { return ptr >= BufferEnd ? ptr - Size : ptr; }

    // game.exe 0x00775CF0 / 0x00410BD0 (inferred name Fill): everything to
    // `value` (the offset is kept).
    void Fill(unsigned short value);
    // game.exe 0x00775D60 / 0x00410C50 (inferred name Shift): the view
    // moved by (dx, dy) pixels: the start moves on, the columns and rows
    // that come into view get `value`, MaxValue drops by dy. A move of a
    // whole width or height clears everything and resets MaxValue.
    void Shift(int dx, int dy, unsigned short value);

    Rect Bounds;                  // +0x00 the tactical rect
    int BufferOffset;             // +0x10 the start, in elements (the exe: bytes)
    unsigned short *BufferStart;  // +0x18
    unsigned short *BufferEnd;    // +0x1C
    int Size;                     // +0x20 in elements (the exe: bytes)
    int MaxValue;                 // +0x24
    int Width;                    // +0x28
    int Height;                   // +0x2C

private:
    void Fill_Rows(int row, int count, unsigned short value);
    void Fill_Columns(int column, int count, unsigned short value);
};

extern ZBufferClass *ZBuffer;  // 0x00839C6C
extern ZBufferClass *ABuffer;  // 0x008315B4

#endif
