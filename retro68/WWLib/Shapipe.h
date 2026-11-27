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
// Modified for RA2 PPC: EA's SHAPIPE.H (game.exe 1.006: Put 0x00675380,
// Result 0x006753B0).

#ifndef WWLIB_SHAPIPE_H
#define WWLIB_SHAPIPE_H

#include "Pipe.h"
#include "Sha.h"

class SHAPipe : public Pipe
{
public:
    SHAPipe(void) {}
    virtual int Put(void const *source, int slen);
    int Result(void *result) const;

protected:
    SHAEngine SHA;

private:
    SHAPipe(SHAPipe &rvalue);
    SHAPipe &operator=(SHAPipe const &pipe);
};

#endif
