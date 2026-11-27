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
// Modified for RA2 PPC: EA's XSTRAW.CPP, matches game.exe 1.006.

#include "Xstraw.h"

#include <string.h>

// game.exe 0x00773840
int BufferStraw::Get(void *source, int slen)
{
    int total = 0;
    if (Is_Valid() && source != 0 && slen > 0) {
        int len = slen;
        if (BufferPtr.Get_Size() != 0) {
            int theoretical_max = BufferPtr.Get_Size() - Index;
            len = (slen < theoretical_max) ? slen : theoretical_max;
        }
        if (len > 0) {
            memmove(source, (char *)BufferPtr.Get_Buffer() + Index, len);
        }
        Index += len;
        total += len;
    }
    return total;
}

// game.exe 0x007738A0
int FileStraw::Get(void *source, int slen)
{
    if (Valid_File() && source != 0 && slen > 0) {
        if (!File->Is_Open()) {
            HasOpened = true;
            if (!File->Is_Available()) {
                return 0;
            }
            if (!File->Open(READ)) {
                return 0;
            }
        }
        return File->Read(source, slen);
    }
    return 0;
}

// game.exe 0x00773900
FileStraw::~FileStraw(void)
{
    if (Valid_File() && HasOpened) {
        File->Close();
        HasOpened = false;
        File = 0;
    }
}
