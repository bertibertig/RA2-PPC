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
// Modified for RA2 PPC: RawFileClass as in game.exe 1.006 (vtable
// 0x007A8CC4; Win32 only, a byte for the date/time fields, the
// read-abort flag, Is_Available's forced path and Seek reporting errors
// themselves).

#ifndef WWLIB_RAWFILE_H
#define WWLIB_RAWFILE_H

#include <windows.h>
#include "Wwfile.h"

class RawFileClass : public FileClass
{
public:
    RawFileClass(char const *filename);
    RawFileClass(void);
    virtual ~RawFileClass(void);

    virtual char const *File_Name(void) const { return Filename; }    // 0x00401940
    virtual char const *Set_Name(char const *filename);
    virtual bool Create(void);
    virtual bool Delete(void);
    virtual bool Is_Available(bool forced = false);
    virtual bool Is_Open(void) const;
    virtual int Open(int rights = READ);
    virtual int Open(char const *filename, int rights = READ);
    virtual long Read(void *buffer, long size);
    virtual long Seek(long pos, int dir = SEEK_CUR);
    virtual long Size(void);
    virtual long Write(void const *buffer, long size);
    virtual void Close(void);
    virtual unsigned long Get_Date_Time(void);
    virtual bool Set_Date_Time(unsigned long datetime);
    virtual void Error(int error, bool canretry = false, char const *filename = 0);

    void Bias(int start, int length = -1);
    HANDLE Get_File_Handle(void) const { return Handle; }

protected:
    long Raw_Seek(long pos, int dir = SEEK_CUR);

    int Rights;             // +0x04
    int BiasStart;          // +0x08
    int BiasLength;         // +0x0C
    HANDLE Handle;          // +0x10
    char const *Filename;   // +0x14
    unsigned short Date;    // +0x18
    unsigned short Time;    // +0x1A
    bool Allocated;         // +0x1C

private:
    RawFileClass(RawFileClass const &);
    RawFileClass &operator=(RawFileClass const &);
};

#endif
