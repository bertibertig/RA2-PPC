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
// Modified for RA2 PPC: EA's PKSTRAW.CPP, matches game.exe 1.006.

#include "Pkstraw.h"

#include <string.h>

// game.exe 0x0060FE30
PKStraw::PKStraw(CryptControl control, Straw &rnd) :
    IsGettingKey(true),
    Rand(rnd),
    BF((control == ENCRYPT) ? BlowStraw::ENCRYPT : BlowStraw::DECRYPT),
    Control(control),
    CipherKey(0),
    Counter(0),
    BytesLeft(0)
{
    Straw::Get_From(BF);
}

// game.exe 0x0060FEA0
void PKStraw::Get_From(Straw *straw)
{
    if (BF.ChainTo != straw) {
        if (straw != 0 && straw->ChainFrom != 0) {
            straw->ChainFrom->Get_From(0);
            straw->ChainFrom = 0;
        }
        if (BF.ChainTo != 0) {
            BF.ChainTo->ChainFrom = 0;
        }
        BF.ChainTo = straw;
        BF.ChainFrom = this;
        ChainTo = &BF;
        if (BF.ChainTo != 0) {
            BF.ChainTo->ChainFrom = this;
        }
    }
}

// game.exe 0x0060FEF0
void PKStraw::Key(PKey const *key)
{
    CipherKey = key;
    if (key != 0) {
        IsGettingKey = true;
    }
    Counter = 0;
    BytesLeft = 0;
}

// game.exe 0x0060FF10
int PKStraw::Get(void *source, int length)
{
    if (source == 0 || length < 1 || CipherKey == 0) {
        return Straw::Get(source, length);
    }
    int total = 0;
    if (IsGettingKey) {
        if (Control == DECRYPT) {
            char cbuffer[MAX_KEY_BLOCK_SIZE];
            int got = Straw::Get(cbuffer, Encrypted_Key_Length());
            if (got != Encrypted_Key_Length()) {
                return 0;
            }
            CipherKey->Decrypt(cbuffer, got, Buffer);
            BF.Key(Buffer, BLOWFISH_KEY_SIZE);
        } else {
            char buffer[MAX_KEY_BLOCK_SIZE];
            memset(buffer, '\0', sizeof(buffer));
            Rand.Get(buffer, BLOWFISH_KEY_SIZE);
            Counter = BytesLeft = CipherKey->Encrypt(buffer, Plain_Key_Length(), Buffer);
            BF.Key(buffer, BLOWFISH_KEY_SIZE);
        }
        IsGettingKey = false;
    }
    if (BytesLeft > 0) {
        int tocopy = (length < BytesLeft) ? length : BytesLeft;
        memmove(source, &Buffer[Counter - BytesLeft], tocopy);
        source = (char *)source + tocopy;
        BytesLeft -= tocopy;
        length -= tocopy;
        total += tocopy;
    }
    total += Straw::Get(source, length);
    return total;
}

int PKStraw::Encrypted_Key_Length(void) const
{
    if (CipherKey == 0) {
        return 0;
    }
    return CipherKey->Block_Count(BLOWFISH_KEY_SIZE) * CipherKey->Crypt_Block_Size();
}

int PKStraw::Plain_Key_Length(void) const
{
    if (CipherKey == 0) {
        return 0;
    }
    return CipherKey->Block_Count(BLOWFISH_KEY_SIZE) * CipherKey->Plain_Block_Size();
}
