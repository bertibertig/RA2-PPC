//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection
//
// Modified for RA2 PPC: EA's LCWSTRAW.H (game.exe 1.006: vtable 0x007A547C,
// ctor 0x005352D0, dtor 0x00535340, Get 0x00535380). The 4-byte block
// header (u16 compressed size, u16 uncompressed size) is little-endian on
// disk and is read and written byte by byte.

#ifndef WWLIB_LCWSTRAW_H
#define WWLIB_LCWSTRAW_H

#include "Straw.h"

class LCWStraw : public Straw
{
public:
    typedef enum CompControl {
        COMPRESS,
        DECOMPRESS
    } CompControl;

    LCWStraw(CompControl control, int blocksize = 1024 * 8);
    virtual ~LCWStraw(void);
    virtual int Get(void *source, int slen);

private:
    CompControl Control;        // +0x0C
    int Counter;                // +0x10
    char *Buffer;               // +0x14
    char *Buffer2;              // +0x18
    int BlockSize;              // +0x1C
    int SafetyMargin;           // +0x20
    unsigned short CompCount;   // +0x24
    unsigned short UncompCount; // +0x26

    LCWStraw(LCWStraw &rvalue);
    LCWStraw &operator=(LCWStraw const &straw);
};

#endif
