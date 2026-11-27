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
// Modified for RA2 PPC: EA's RAMFILE.H, as in game.exe 1.006 (vtable
// RAMFileClass; WinMain reads the public key INI from one).

#ifndef WWLIB_RAMFILE_H
#define WWLIB_RAMFILE_H

#include "Wwfile.h"

class RAMFileClass : public FileClass
{
public:
    RAMFileClass(void *buffer, int len);
    virtual ~RAMFileClass(void);

    virtual char const *File_Name(void) const { return "UNKNOWN"; }
    virtual char const *Set_Name(char const *) { return File_Name(); }
    virtual bool Create(void);
    virtual bool Delete(void);
    virtual bool Is_Available(bool forced = false);
    virtual bool Is_Open(void) const;
    virtual int Open(int access = READ);
    virtual int Open(char const *filename, int access = READ);
    virtual long Read(void *buffer, long size);
    virtual long Seek(long pos, int dir = SEEK_CUR);
    virtual long Size(void);
    virtual long Write(void const *buffer, long size);
    virtual void Close(void);
    virtual unsigned long Get_Date_Time(void) { return 0; }
    virtual bool Set_Date_Time(unsigned long) { return true; }
    virtual void Error(int, bool = false, char const * = 0) {}

private:
    char *Buffer;       // +0x04
    int MaxLength;      // +0x08
    int Length;         // +0x0C
    int Offset;         // +0x10
    int Access;         // +0x14
    bool IsOpen;        // +0x18
    bool IsAllocated;   // +0x19

    RAMFileClass(RAMFileClass const &);
    RAMFileClass &operator=(RAMFileClass const &);
};

#endif
