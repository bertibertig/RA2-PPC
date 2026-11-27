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
// Modified for RA2 PPC: EA's STRAW.H (same in game.exe 1.006: vtable
// Straw, dtor 0x0069B010, Get_From 0x0069B050, Get 0x0069B0A0).

#ifndef WWLIB_STRAW_H
#define WWLIB_STRAW_H

class Straw
{
public:
    Straw(void) : ChainTo(0), ChainFrom(0) {}
    virtual ~Straw(void);
    virtual void Get_From(Straw *straw);
    void Get_From(Straw &straw) { Get_From(&straw); }
    virtual int Get(void *buffer, int slen);

    Straw *ChainTo;     // +4
    Straw *ChainFrom;   // +8

private:
    Straw(Straw &rvalue);
    Straw &operator=(Straw const &straw);
};

#endif
