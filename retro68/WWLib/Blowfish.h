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
// Modified for RA2 PPC: EA's BLOWFISH.H with fixed 32-bit words.

#ifndef WWLIB_BLOWFISH_H
#define WWLIB_BLOWFISH_H

#include "Wwendian.h"

class BlowfishEngine
{
public:
    BlowfishEngine(void) : IsKeyed(false) {}
    ~BlowfishEngine(void);

    void Submit_Key(void const *key, int length);
    int Encrypt(void const *plaintext, int length, void *cyphertext);
    int Decrypt(void const *cyphertext, int length, void *plaintext);

    enum {
        MAX_KEY_LENGTH = 56,
        BYTES_PER_BLOCK = 8,
        ROUNDS = 16
    };

private:
    bool IsKeyed;

    void Sub_Key_Encrypt(WWUInt32 &left, WWUInt32 &right);
    void Process_Block(void const *plaintext, void *cyphertext, WWUInt32 const *ptable);
    WWUInt32 F(WWUInt32 x) const;

    WWUInt32 P_Encrypt[ROUNDS + 2];
    WWUInt32 P_Decrypt[ROUNDS + 2];
    WWUInt32 bf_S[4][256];

    static WWUInt32 const P_Init[ROUNDS + 2];
    static WWUInt32 const S_Init[4][256];

    BlowfishEngine(BlowfishEngine const &);
    BlowfishEngine &operator=(BlowfishEngine const &);
};

#endif
