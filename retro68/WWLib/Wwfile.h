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
// Modified for RA2 PPC: the FileClass interface of game.exe 1.006 (vtable
// slot order of RawFileClass 0x007A8CC4: 0 dtor, 1 File_Name, 2 Set_Name,
// 3 Create, 4 Delete, 5 Is_Available, 6 Is_Open, 7 Open(rights),
// 8 Open(name, rights), 9 Read, 10 Seek, 11 Size, 12 Write, 13 Close,
// 14 Get_Date_Time, 15 Set_Date_Time, 16 Error); bool returns where RA2
// returns a byte.

#ifndef WWLIB_WWFILE_H
#define WWLIB_WWFILE_H

#include <stdio.h>      // SEEK_SET 0, SEEK_CUR 1, SEEK_END 2 (the Win32 FILE_* values)

enum FileAccessType {
    READ = 1,
    WRITE = 2
};

class FileClass
{
public:
    virtual ~FileClass(void) {}
    virtual char const *File_Name(void) const = 0;
    virtual char const *Set_Name(char const *filename) = 0;
    virtual bool Create(void) = 0;
    virtual bool Delete(void) = 0;
    virtual bool Is_Available(bool forced = false) = 0;
    virtual bool Is_Open(void) const = 0;
    virtual int Open(int rights = READ) = 0;
    virtual int Open(char const *filename, int rights = READ) = 0;
    virtual long Read(void *buffer, long size) = 0;
    virtual long Seek(long pos, int dir = SEEK_CUR) = 0;
    virtual long Size(void) = 0;
    virtual long Write(void const *buffer, long size) = 0;
    virtual void Close(void) = 0;
    // game.exe 0x006386B0
    virtual unsigned long Get_Date_Time(void) { return 0; }
    // game.exe 0x006386C0
    virtual bool Set_Date_Time(unsigned long) { return false; }
    virtual void Error(int error, bool canretry = false, char const *filename = 0) = 0;

    operator char const *() { return File_Name(); }
};

#endif
