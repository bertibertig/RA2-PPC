// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LZOStraw of game.exe 1.006 (see Lzostraw.h).

#include "Lzostraw.h"
#include "Lzo.h"
#include "Wwendian.h"
#include "ra2_platform.h"

#include <string.h>

// game.exe 0x0053EFB0
LZOStraw::LZOStraw(CompControl control, int blocksize) :
    Control(control),
    Counter(0),
    Buffer(0),
    Buffer2(0),
    BlockSize(blocksize),
    SafetyMargin(blocksize),
    CompCount(0),
    UncompCount(0)
{
    Buffer = new char[BlockSize * 2];
    if (control == COMPRESS)
        Buffer2 = new char[BlockSize + SafetyMargin];
}

// game.exe 0x0053F220
LZOStraw::~LZOStraw(void)
{
    delete[] Buffer;
    Buffer = 0;
    delete[] Buffer2;
    Buffer2 = 0;
}

// game.exe 0x0053F050. Decompression: one block at a time into Buffer,
// handed out as asked. Partial: compression (the map writer) is not
// ported.
int LZOStraw::Get(void *destbuf, int slen)
{
    int total = 0;
    if (destbuf == 0 || slen < 1)
        return 0;
    while (slen > 0) {
        if (Counter > 0) {
            int len = slen < Counter ? slen : Counter;
            memmove(destbuf, &Buffer[UncompCount - Counter], len);
            destbuf = (char *)destbuf + len;
            slen -= len;
            Counter -= len;
            total += len;
        }
        if (slen == 0)
            break;
        if (Control != DECOMPRESS) {
            RA2Log("unported: LZOStraw compression (0x0053F050)");
            break;
        }
        unsigned char header[4];
        if (Straw::Get(header, 4) != 4)
            break;
        CompCount = WW_Get_LE16(header);
        UncompCount = WW_Get_LE16(header + 2);
        unsigned char *packed = new unsigned char[CompCount];
        if (Straw::Get(packed, CompCount) != CompCount) {
            delete[] packed;
            break;
        }
        unsigned length = 0;
        LZO1X_Decompress(packed, CompCount, (unsigned char *)Buffer, &length, (unsigned)(BlockSize * 2));
        delete[] packed;
        Counter = UncompCount;
    }
    return total;
}
