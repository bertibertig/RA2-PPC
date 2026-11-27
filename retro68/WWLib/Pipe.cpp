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
// Modified for RA2 PPC: EA's PIPE.CPP, matches game.exe 1.006.

#include "Pipe.h"

// game.exe 0x0060EA60
Pipe::~Pipe(void)
{
    if (ChainTo != 0) {
        ChainTo->ChainFrom = ChainFrom;
    }
    if (ChainFrom != 0) {
        ChainFrom->Put_To(ChainTo);
    }
    ChainFrom = 0;
    ChainTo = 0;
}

// game.exe 0x0060EAA0
void Pipe::Put_To(Pipe *pipe)
{
    if (ChainTo != pipe) {
        if (pipe != 0 && pipe->ChainFrom != 0) {
            pipe->ChainFrom->Put_To(0);
            pipe->ChainFrom = 0;
        }
        if (ChainTo != 0) {
            ChainTo->ChainFrom = 0;
            ChainTo->Flush();
        }
        ChainTo = pipe;
        if (ChainTo != 0) {
            ChainTo->ChainFrom = this;
        }
    }
}

// game.exe 0x0060EAF0
int Pipe::Put(void const *source, int length)
{
    if (ChainTo != 0) {
        return ChainTo->Put(source, length);
    }
    return length;
}

// game.exe 0x0060EB10
int Pipe::Flush(void)
{
    if (ChainTo != 0) {
        return ChainTo->Flush();
    }
    return 0;
}
