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
// Modified for RA2 PPC: EA's CSTRAW.H, as in game.exe 1.006.

#ifndef WWLIB_CSTRAW_H
#define WWLIB_CSTRAW_H

#include "Straw.h"
#include "Buff.h"

class CacheStraw : public Straw
{
public:
    CacheStraw(Buffer const &buffer) : BufferPtr(buffer), Index(0), Length(0) {}
    CacheStraw(int length = 4096) : BufferPtr((long)length), Index(0), Length(0) {}
    virtual int Get(void *source, int slen);

private:
    Buffer BufferPtr;   // +0x0C
    int Index;          // +0x18
    int Length;         // +0x1C
    bool Is_Valid(void) { return BufferPtr.Is_Valid(); }
    CacheStraw(CacheStraw &rvalue);
    CacheStraw &operator=(CacheStraw const &straw);
};

#endif
