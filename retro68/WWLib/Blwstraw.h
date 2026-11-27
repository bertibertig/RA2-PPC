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
// Modified for RA2 PPC: EA's BLWSTRAW.H (game.exe 1.006: vtable 0x007A6460,
// Get 0x00435840, Key 0x00435930; the exe's engine is the COM object of
// Blowfish.dll, here BlowfishEngine in-process).

#ifndef WWLIB_BLWSTRAW_H
#define WWLIB_BLWSTRAW_H

#include "Straw.h"
#include "Blowfish.h"

class BlowStraw : public Straw
{
public:
    typedef enum CryptControl {
        ENCRYPT,
        DECRYPT
    } CryptControl;

    BlowStraw(CryptControl control) : BF(0), Counter(0), Control(control) {}
    virtual ~BlowStraw(void);
    virtual int Get(void *source, int slen);
    void Key(void const *key, int length);

protected:
    BlowfishEngine *BF;

private:
    char Buffer[8];
    int Counter;
    CryptControl Control;

    BlowStraw(BlowStraw &rvalue);
    BlowStraw &operator=(BlowStraw const &straw);
};

#endif
