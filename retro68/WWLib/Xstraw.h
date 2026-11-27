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
// Modified for RA2 PPC: EA's XSTRAW.H (BufferStraw, FileStraw), as in
// game.exe 1.006.

#ifndef WWLIB_XSTRAW_H
#define WWLIB_XSTRAW_H

#include "Straw.h"
#include "Buff.h"
#include "Wwfile.h"

class BufferStraw : public Straw
{
public:
    BufferStraw(Buffer const &buffer) : BufferPtr(buffer), Index(0) {}
    BufferStraw(void const *buffer, int length) : BufferPtr(buffer, length), Index(0) {}
    virtual int Get(void *source, int slen);

private:
    Buffer BufferPtr;
    int Index;
    bool Is_Valid(void) { return BufferPtr.Is_Valid(); }
    BufferStraw(BufferStraw &rvalue);
    BufferStraw &operator=(BufferStraw const &straw);
};

class FileStraw : public Straw
{
public:
    FileStraw(FileClass *file) : File(file), HasOpened(false) {}
    FileStraw(FileClass &file) : File(&file), HasOpened(false) {}
    virtual ~FileStraw(void);
    virtual int Get(void *source, int slen);

private:
    FileClass *File;    // +0x0C
    bool HasOpened;     // +0x10
    bool Valid_File(void) { return File != 0; }
    FileStraw(FileStraw &rvalue);
    FileStraw &operator=(FileStraw const &straw);
};

#endif
