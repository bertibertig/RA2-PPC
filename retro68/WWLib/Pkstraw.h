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
// Modified for RA2 PPC: EA's PKSTRAW.H (game.exe 1.006: vtable 0x007A81B8,
// ctor 0x0060FE30, Get_From 0x0060FEA0, Key 0x0060FEF0, Get 0x0060FF10).
// The random source is any Straw (RandomStraw in the exe); it is only
// drawn from when encrypting.

#ifndef WWLIB_PKSTRAW_H
#define WWLIB_PKSTRAW_H

#include "Pk.h"
#include "Blwstraw.h"

class PKStraw : public Straw
{
public:
    typedef enum CryptControl {
        ENCRYPT,
        DECRYPT
    } CryptControl;

    PKStraw(CryptControl control, Straw &rnd);
    virtual void Get_From(Straw *straw);
    void Get_From(Straw &straw) { Get_From(&straw); }
    virtual int Get(void *source, int slen);
    void Key(PKey const *key);

private:
    enum {
        BLOWFISH_KEY_SIZE = BlowfishEngine::MAX_KEY_LENGTH,
        MAX_KEY_BLOCK_SIZE = 256
    };

    bool IsGettingKey;          // +0x0C
    Straw &Rand;                // +0x10
    BlowStraw BF;               // +0x14
    CryptControl Control;
    PKey const *CipherKey;      // +0x38
    char Buffer[256];           // +0x3C
    int Counter;                // +0x13C
    int BytesLeft;              // +0x140

    int Encrypted_Key_Length(void) const;
    int Plain_Key_Length(void) const;

    PKStraw(PKStraw &rvalue);
    PKStraw &operator=(PKStraw const &straw);
};

#endif
