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
// Modified for RA2 PPC: EA's XPIPE.H (BufferPipe, FilePipe), as in
// game.exe 1.006.

#ifndef WWLIB_XPIPE_H
#define WWLIB_XPIPE_H

#include "Pipe.h"
#include "Buff.h"
#include "Wwfile.h"

class BufferPipe : public Pipe
{
public:
    BufferPipe(Buffer const &buffer) : BufferPtr(buffer), Index(0) {}
    BufferPipe(void *buffer, int length) : BufferPtr(buffer, length), Index(0) {}
    virtual int Put(void const *source, int slen);

private:
    Buffer BufferPtr;
    int Index;
    bool Is_Valid(void) { return BufferPtr.Is_Valid(); }
    BufferPipe(BufferPipe &rvalue);
    BufferPipe &operator=(BufferPipe const &pipe);
};

class FilePipe : public Pipe
{
public:
    FilePipe(FileClass *file) : File(file), HasOpened(false) {}
    FilePipe(FileClass &file) : File(&file), HasOpened(false) {}
    virtual ~FilePipe(void);
    virtual int Put(void const *source, int slen);
    virtual int End(void);

private:
    FileClass *File;
    bool HasOpened;
    bool Valid_File(void) { return File != 0; }
    FilePipe(FilePipe &rvalue);
    FilePipe &operator=(FilePipe const &pipe);
};

#endif
