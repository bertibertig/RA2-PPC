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
// Modified for RA2 PPC: EA's BLWSTRAW.CPP, matches game.exe 1.006.

#include "Blwstraw.h"

#include <string.h>

BlowStraw::~BlowStraw(void)
{
    delete BF;
    BF = 0;
}

// game.exe 0x00435840
int BlowStraw::Get(void *source, int slen)
{
    if (source == 0 || slen <= 0) {
        return 0;
    }
    if (BF == 0) {
        return Straw::Get(source, slen);
    }
    int total = 0;
    while (slen > 0) {
        if (Counter > 0) {
            int sublen = (slen < Counter) ? slen : Counter;
            memmove(source, &Buffer[sizeof(Buffer) - Counter], sublen);
            Counter -= sublen;
            source = (char *)source + sublen;
            slen -= sublen;
            total += sublen;
        }
        if (slen == 0) {
            break;
        }
        int incount = Straw::Get(Buffer, sizeof(Buffer));
        if (incount == 0) {
            break;
        }
        if (incount == (int)sizeof(Buffer)) {
            if (Control == DECRYPT) {
                BF->Decrypt(Buffer, incount, Buffer);
            } else {
                BF->Encrypt(Buffer, incount, Buffer);
            }
        } else {
            memmove(&Buffer[sizeof(Buffer) - incount], Buffer, incount);
        }
        Counter = incount;
    }
    return total;
}

// game.exe 0x00435930
void BlowStraw::Key(void const *key, int length)
{
    if (BF == 0) {
        BF = new BlowfishEngine;
    }
    BF->Submit_Key(key, length);
}
