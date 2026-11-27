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
// Modified for RA2 PPC: BufferIOFileClass of game.exe 1.006 (vtable
// 0x0079C73C), byte flags at +0x20..+0x25 instead of bit fields, bool
// returns.

#ifndef WWLIB_BFIOFILE_H
#define WWLIB_BFIOFILE_H

#include "Rawfile.h"

class BufferIOFileClass : public RawFileClass
{
public:
    BufferIOFileClass(char const *filename);
    BufferIOFileClass(void);
    virtual ~BufferIOFileClass(void);

    bool Cache(long size = 0, void *ptr = 0);
    void Free(void);
    bool Commit(void);

    virtual char const *Set_Name(char const *filename);
    virtual bool Is_Available(bool forced = false);
    virtual bool Is_Open(void) const;
    virtual int Open(int rights = READ);
    virtual int Open(char const *filename, int rights = READ);
    virtual long Read(void *buffer, long size);
    virtual long Seek(long pos, int dir = SEEK_CUR);
    virtual long Size(void);
    virtual long Write(void const *buffer, long size);
    virtual void Close(void);

    enum { MINIMUM_BUFFER_SIZE = 1024 };

private:
    bool IsAllocated;       // +0x20
    bool IsOpen;            // +0x21
    bool IsDiskOpen;        // +0x22
    bool IsCached;          // +0x23
    bool IsChanged;         // +0x24
    bool UseBuffer;         // +0x25
    int BufferRights;       // +0x28
    void *Buffer;           // +0x2C
    long BufferSize;        // +0x30
    long BufferPos;         // +0x34
    long BufferFilePos;     // +0x38
    long BufferChangeBeg;   // +0x3C
    long BufferChangeEnd;   // +0x40
    long FileSize;          // +0x44
    long FilePos;           // +0x48
    long TrueFileStart;     // +0x4C
};

#endif
