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
// Modified for RA2 PPC: EA's SHASTRAW.CPP, matches game.exe 1.006.

#include "Shastraw.h"

// game.exe 0x006753C0
int SHAStraw::Get(void *source, int slen)
{
    if (source == 0 || slen < 1) {
        return 0;
    }
    int counter = Straw::Get(source, slen);
    SHA.Hash(source, counter);
    return counter;
}

// game.exe 0x00675400
int SHAStraw::Result(void *result) const
{
    return SHA.Result(result);
}
