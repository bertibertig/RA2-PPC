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
// Modified for RA2 PPC: EA's LCWSTRAW.CPP, matches game.exe 1.006; block
// header with explicit little-endian bytes.

#include "Lcwstraw.h"
#include "Lcw.h"
#include "Wwendian.h"

#include <string.h>

// game.exe 0x005352D0
LCWStraw::LCWStraw(CompControl control, int blocksize) :
    Control(control),
    Counter(0),
    Buffer(0),
    Buffer2(0),
    BlockSize(blocksize),
    CompCount(0),
    UncompCount(0)
{
    SafetyMargin = BlockSize / 128 + 1;
    Buffer = new char[BlockSize + SafetyMargin];
    if (control == COMPRESS) {
        Buffer2 = new char[BlockSize + SafetyMargin];
    }
}

// game.exe 0x00535340
LCWStraw::~LCWStraw(void)
{
    delete[] Buffer;
    Buffer = 0;
    delete[] Buffer2;
    Buffer2 = 0;
}

// game.exe 0x00535380
int LCWStraw::Get(void *destbuf, int slen)
{
    int total = 0;
    if (destbuf == 0 || slen < 1) {
        return 0;
    }
    while (slen > 0) {
        if (Counter) {
            int len = (slen < Counter) ? slen : Counter;
            if (Control == DECOMPRESS) {
                memmove(destbuf, &Buffer[UncompCount - Counter], len);
            } else {
                memmove(destbuf, &Buffer2[(CompCount + 4) - Counter], len);
            }
            destbuf = (char *)destbuf + len;
            slen -= len;
            Counter -= len;
            total += len;
        }
        if (slen == 0) {
            break;
        }
        if (Control == DECOMPRESS) {
            unsigned char header[4];
            int incount = Straw::Get(header, 4);
            if (incount != 4) {
                break;
            }
            CompCount = WW_Get_LE16(header);
            UncompCount = WW_Get_LE16(header + 2);
            char *ptr = &Buffer[(BlockSize + SafetyMargin) - CompCount];
            incount = Straw::Get(ptr, CompCount);
            if (incount != CompCount) {
                break;
            }
            LCW_Uncomp(ptr, Buffer);
            Counter = UncompCount;
        } else {
            UncompCount = (unsigned short)Straw::Get(Buffer, BlockSize);
            if (UncompCount == 0) {
                break;
            }
            CompCount = (unsigned short)LCW_Comp(Buffer, &Buffer2[4], UncompCount);
            WW_Put_LE16(Buffer2, CompCount);
            WW_Put_LE16(Buffer2 + 2, UncompCount);
            Counter = CompCount + 4;
        }
    }
    return total;
}
