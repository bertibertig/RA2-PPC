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
// Modified for RA2 PPC: CCINIClass::Load of game.exe 1.006. As in Red
// Alert, a [Digest] section holds the SHA-1 of the rest of the file as
// saved by INIClass::Save; RA2 returns 2 (instead of failing) when it is
// missing or wrong.

#include "Ccini.h"

#include "Shapipe.h"
#include "Xstraw.h"

// game.exe 0x004696B0
int CCINIClass::Load(FileClass &file, bool withdigest, bool keep_comments)
{
    FileStraw straw(file);
    return Load(straw, withdigest, keep_comments);
}

// game.exe 0x004697E0
int CCINIClass::Load(Straw &file, bool withdigest, bool keep_comments)
{
    int result = INIClass::Load(file, keep_comments);
    Digested = false;
    if (result != 0 && withdigest) {
        unsigned char digest[20];
        int length = Get_UUBlock("Digest", digest, sizeof(digest));
        if (length == 0) {
            return 2;
        }
        if (length > 0) {
            Clear("Digest");
            SHAPipe sha;
            INIClass::Save(sha);
            sha.Result(Digest);
            Digested = true;
            if (memcmp(digest, Digest, sizeof(Digest)) != 0) {
                return 2;
            }
        }
    }
    return result;
}

// game.exe 0x004698F0: as Red Alert's CCINIClass::Save. Without the
// digest the INI goes to the file through a FilePipe as it is; with it,
// the old [Digest] goes, the SHA-1 of the INI's text is taken through a
// SHAPipe and stored as a new [Digest] block before the INI is written.
int CCINIClass::Save(FileClass &file, bool withdigest)
{
    if (!withdigest) {
        return INIClass::Save(file);
    }
    Clear("Digest");
    SHAPipe sha;
    INIClass::Save(sha);
    unsigned char digest[20];
    sha.Result(digest);
    Put_UUBlock("Digest", digest, sizeof(digest));
    return INIClass::Save(file);
}
