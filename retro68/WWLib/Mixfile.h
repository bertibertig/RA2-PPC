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
// Modified for RA2 PPC: MixFileClass of game.exe 1.006 (vtable 0x007A6470,
// not a template any more; list 0x00A70CC0). Tiberian Sun / RA2 header:
// u32 flags (low word 0; 0x00010000 SHA-1 digest of the body follows it,
// 0x00020000 RSA-wrapped Blowfish key and encrypted index), then u16
// count, u32 body size and count x {id, offset, size}, all little-endian;
// IDs are CRCEngine values of the upper-cased name, sorted as signed
// integers.

#ifndef WWLIB_MIXFILE_H
#define WWLIB_MIXFILE_H

#include "Listnode.h"
#include "Buff.h"

class PKey;

class MixFileClass : public Node<MixFileClass>
{
public:
    MixFileClass(char const *filename, PKey const *key);
    virtual ~MixFileClass(void);

    // Archive lookup by its plain file name (name.ext, no path,
    // case-insensitive).
    static MixFileClass *Finder(char const *filename);
    static bool Cache(char const *filename, Buffer const *buffer = 0);
    static bool Free(char const *filename);
    bool Cache(Buffer const *buffer = 0);
    void Free(void);

    // Finds a member in all registered archives, in registration order.
    // As in the exe the name is upper-cased in place (only characters that
    // change are written). realptr: the member in memory if the archive is
    // cached, else 0; offset: from the start of the cached body, or the
    // absolute position in the physical file.
    static bool Offset(char const *filename, void **realptr = 0, MixFileClass **mixfile = 0,
                       long *offset = 0, long *size = 0);
    static void const *Retrieve(char const *filename);

    static List<MixFileClass> &Mix_List(void) { return MixList; }

    struct SubBlock {
        long CRC;
        long Offset;
        long Size;
    };

    char *Filename;         // +0x0C
    bool IsDigest;          // +0x10
    bool IsEncrypted;       // +0x11
    bool IsAllocated;       // +0x12
    int Count;              // +0x14
    long DataSize;          // +0x18
    long DataStart;         // +0x1C
    SubBlock *HeaderBuffer; // +0x20
    void *Data;             // +0x24

private:
    static List<MixFileClass> MixList;  // 0x00A70CC0

    MixFileClass(MixFileClass const &);
    MixFileClass &operator=(MixFileClass const &);
};

#endif
