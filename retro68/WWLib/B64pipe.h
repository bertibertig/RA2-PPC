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
// Modified for RA2 PPC: EA's B64PIPE.H (Base64Pipe in game.exe 1.006, used
// by INIClass::Get_UUBlock 0x0050D0F0 and Put_UUBlock 0x0050CFC0).

#ifndef WWLIB_B64PIPE_H
#define WWLIB_B64PIPE_H

#include "Pipe.h"

class Base64Pipe : public Pipe
{
public:
    typedef enum CodeControl {
        ENCODE,
        DECODE
    } CodeControl;

    Base64Pipe(CodeControl control) : Control(control), Counter(0) {}
    virtual int Flush(void);
    virtual int Put(void const *source, int slen);

private:
    CodeControl Control;
    int Counter;
    char CBuffer[4];
    char PBuffer[3];

    Base64Pipe(Base64Pipe &rvalue);
    Base64Pipe &operator=(Base64Pipe const &pipe);
};

#endif
