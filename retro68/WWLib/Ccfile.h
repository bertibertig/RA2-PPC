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
// Modified for RA2 PPC: CCFileClass of game.exe 1.006 (vtable 0x0079A6A0):
// a file that is looked up in the registered MIX archives first (cached
// archives give a memory image, the others a biased window of the archive
// file, nested archives through the recursive Open), then on disk through
// the CD search paths.

#ifndef WWLIB_CCFILE_H
#define WWLIB_CCFILE_H

#include "Cdfile.h"
#include "Buff.h"

class CCFileClass : public CDFileClass
{
public:
    CCFileClass(char const *filename);
    CCFileClass(void);
    virtual ~CCFileClass(void) {}

    bool Is_Resident(void) const { return Data.Get_Buffer() != 0; }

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

    // Start of the open window in the physical file (MixFileClass needs it
    // for DataStart).
    long Bias_Start(void) const { return BiasStart; }

private:
    ::Buffer Data;      // +0x54
    long Position;      // +0x60
};

#endif
