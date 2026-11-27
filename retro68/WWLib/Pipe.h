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
// Modified for RA2 PPC: EA's PIPE.H (game.exe 1.006: dtor 0x0060EA60,
// Put_To 0x0060EAA0, Put 0x0060EAF0, Flush 0x0060EB10).

#ifndef WWLIB_PIPE_H
#define WWLIB_PIPE_H

class Pipe
{
public:
    Pipe(void) : ChainTo(0), ChainFrom(0) {}
    virtual ~Pipe(void);
    virtual int Flush(void);
    virtual int End(void) { return Flush(); }
    virtual void Put_To(Pipe *pipe);
    void Put_To(Pipe &pipe) { Put_To(&pipe); }
    virtual int Put(void const *source, int slen);

    Pipe *ChainTo;
    Pipe *ChainFrom;

private:
    Pipe(Pipe &rvalue);
    Pipe &operator=(Pipe const &pipe);
};

#endif
