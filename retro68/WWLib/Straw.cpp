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
// Modified for RA2 PPC: EA's STRAW.CPP, matches game.exe 1.006.

#include "Straw.h"

// game.exe 0x0069B010
Straw::~Straw(void)
{
    if (ChainTo != 0) {
        ChainTo->ChainFrom = ChainFrom;
    }
    if (ChainFrom != 0) {
        ChainFrom->Get_From(ChainTo);
    }
    ChainFrom = 0;
    ChainTo = 0;
}

// game.exe 0x0069B050
void Straw::Get_From(Straw *straw)
{
    if (ChainTo != straw) {
        if (straw != 0 && straw->ChainFrom != 0) {
            straw->ChainFrom->Get_From(0);
            straw->ChainFrom = 0;
        }
        if (ChainTo != 0) {
            ChainTo->ChainFrom = 0;
        }
        ChainTo = straw;
        if (ChainTo != 0) {
            ChainTo->ChainFrom = this;
        }
    }
}

// game.exe 0x0069B0A0
int Straw::Get(void *source, int slen)
{
    if (ChainTo != 0) {
        return ChainTo->Get(source, slen);
    }
    return 0;
}
