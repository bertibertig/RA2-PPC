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
// Modified for RA2 PPC: EA's SHASTRAW.H (game.exe 1.006: Get 0x006753C0,
// Result 0x00675400).

#ifndef WWLIB_SHASTRAW_H
#define WWLIB_SHASTRAW_H

#include "Straw.h"
#include "Sha.h"

class SHAStraw : public Straw
{
public:
    SHAStraw(void) {}
    virtual int Get(void *source, int slen);
    int Result(void *result) const;

protected:
    SHAEngine SHA;

private:
    SHAStraw(SHAStraw &rvalue);
    SHAStraw &operator=(SHAStraw const &straw);
};

#endif
