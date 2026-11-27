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
// Modified for RA2 PPC: EA's CSTRAW.CPP, matches game.exe 1.006.

#include "Cstraw.h"

#include <string.h>

// game.exe 0x00494760
int CacheStraw::Get(void *source, int slen)
{
    int total = 0;
    if (Is_Valid() && source != 0 && slen > 0) {
        while (slen > 0) {
            if (Length > 0) {
                int tocopy = (Length < slen) ? Length : slen;
                memmove(source, (char *)BufferPtr.Get_Buffer() + Index, tocopy);
                slen -= tocopy;
                Index += tocopy;
                total += tocopy;
                Length -= tocopy;
                source = (char *)source + tocopy;
            }
            if (slen == 0) {
                break;
            }
            Length = Straw::Get(BufferPtr, BufferPtr.Get_Size());
            Index = 0;
            if (Length == 0) {
                break;
            }
        }
    }
    return total;
}
