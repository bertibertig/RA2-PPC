// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ZBuffer and ABuffer of game.exe 1.006 (Zbuffer.h).

#include "Zbuffer.h"

ZBufferClass *ZBuffer = 0;  // 0x00839C6C
ZBufferClass *ABuffer = 0;  // 0x008315B4

// game.exe 0x00775B80 / 0x00410A60
ZBufferClass::ZBufferClass(Rect const &rect, unsigned short fill) :
    Bounds(rect),
    BufferOffset(0),
    Size(rect.Width * rect.Height),
    MaxValue(0x8000),
    Width(rect.Width),
    Height(rect.Height)
{
    BufferStart = new unsigned short[Size > 0 ? Size : 1];
    BufferEnd = BufferStart + Size;
    Fill(fill);
}

ZBufferClass::~ZBufferClass(void)
{
    delete[] BufferStart;
}

// game.exe 0x00775CF0 / 0x00410BD0
void ZBufferClass::Fill(unsigned short value)
{
    for (int i = 0; i < Size; i++)
        BufferStart[i] = value;
}

void ZBufferClass::Fill_Rows(int row, int count, unsigned short value)
{
    for (int y = row; y < row + count; y++) {
        unsigned short *ptr = Get_Buffer(0, y);
        for (int x = 0; x < Width; x++) {
            *ptr++ = value;
            ptr = Wrap(ptr);
        }
    }
}

void ZBufferClass::Fill_Columns(int column, int count, unsigned short value)
{
    for (int y = 0; y < Height; y++) {
        unsigned short *ptr = Get_Buffer(column, y);
        for (int x = 0; x < count; x++) {
            *ptr++ = value;
            ptr = Wrap(ptr);
        }
    }
}

// game.exe 0x00775D60 / 0x00410C50. The exe fills the exposed parts as
// byte ranges of the ring; the port fills the same elements row by row.
void ZBufferClass::Shift(int dx, int dy, unsigned short value)
{
    if ((dx < 0 ? -dx : dx) > Width || (dy < 0 ? -dy : dy) > Height) {
        Fill(value);
        MaxValue = 0x8000;
        return;
    }
    if (dx != 0) {
        BufferOffset = ((BufferOffset + dx) % Size + Size) % Size;
        if (dx > 0)
            Fill_Columns(Width - dx, dx, value);
        else
            Fill_Columns(0, -dx, value);
    }
    if (dy != 0) {
        MaxValue -= dy;
        BufferOffset = ((BufferOffset + dy * Width) % Size + Size) % Size;
        if (dy > 0)
            Fill_Rows(Height - dy, dy, value);
        else
            Fill_Rows(0, -dy, value);
    }
}
