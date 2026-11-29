// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LZOStraw of game.exe 1.006 (vtable 0x007A58CC; ctor 0x0053EFB0, dtor
// 0x0053F220 area, Get 0x0053F050): the counterpart of LCWStraw for LZO1X
// blocks, each a 4-byte header (u16 compressed size, u16 uncompressed
// size, little-endian, read byte by byte) and the compressed bytes. Only
// decompression is ported (the exe compresses when writing maps).

#ifndef WWLIB_LZOSTRAW_H
#define WWLIB_LZOSTRAW_H

#include "Straw.h"

class LZOStraw : public Straw
{
public:
    typedef enum CompControl {
        COMPRESS,
        DECOMPRESS
    } CompControl;

    LZOStraw(CompControl control, int blocksize = 1024 * 8);
    virtual ~LZOStraw(void);
    virtual int Get(void *source, int slen);

private:
    CompControl Control;        // +0x0C
    int Counter;                // +0x10
    char *Buffer;               // +0x14 (2 * blocksize)
    char *Buffer2;              // +0x18 (compression only)
    int BlockSize;              // +0x1C
    int SafetyMargin;           // +0x20
    unsigned short CompCount;   // +0x24
    unsigned short UncompCount; // +0x26

    LZOStraw(LZOStraw &rvalue);
    LZOStraw &operator=(LZOStraw const &straw);
};

#endif
