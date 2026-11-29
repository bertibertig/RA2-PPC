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
// Modified for RA2 PPC: the file-loading part of CCINIClass in game.exe
// 1.006 (vtable 0x0079AAE4, 0x50 bytes: INIClass, Digested at +0x38, the
// SHA-1 Digest at +0x39). The game-type getters of RA2's CCINIClass
// (Get_TechnoType, Get_Fixed, ...) belong to the game and follow there.

#ifndef RA2_CCINI_H
#define RA2_CCINI_H

#include "Ini.h"

#include <string.h>

class CCINIClass : public INIClass
{
public:
    CCINIClass(void) : Digested(false) { memset(Digest, 0, sizeof(Digest)); }

    // 0 failed, 1 loaded, 2 loaded but the [Digest] is missing or wrong.
    int Load(FileClass &file, bool withdigest, bool keep_comments = false);
    int Load(Straw &file, bool withdigest, bool keep_comments = false);
    // game.exe 0x004698F0 (YRpp WriteCCFile): with `withdigest` a fresh
    // [Digest] (the SHA-1 of the rest) goes in first.
    int Save(FileClass &file, bool withdigest);

    // The typed getters of the rules readers (game.exe Ccini.cpp,
    // 0x00469..-0x0046C..; inferred names). Each returns `defvalue` when
    // the entry is missing or empty; see Ccini.cpp for the name tables.
    int Get_Armor(char const *section, char const *entry, int defvalue);         // 0x0046A8B0
    int Get_SpeedType(char const *section, char const *entry, int defvalue);     // 0x0046C400
    int Get_LandType(char const *section, char const *entry, int defvalue);      // 0x0046A970
    int Get_Layer(char const *section, char const *entry, int defvalue);         // 0x0046C490
    int Get_Foundation(char const *section, char const *entry, int defvalue);    // 0x0046A260
    int Get_MovementZone(char const *section, char const *entry, int defvalue);  // 0x0046A300
    int Get_Lepton(char const *section, char const *entry, int defvalue);        // 0x00469AE0
    unsigned Get_Owners(char const *section, char const *entry, unsigned defvalue);  // 0x0046A590
    // game.exe 0x0046A010: "r,g,b" into three bytes.
    void Get_RGB(char const *section, char const *entry, unsigned char rgb[3],
                 unsigned char const defvalue[3]);

protected:
    bool Digested;              // +0x38
    unsigned char Digest[20];   // +0x39
};

#endif
