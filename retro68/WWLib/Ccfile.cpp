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
// Modified for RA2 PPC: reconstructed from game.exe 1.006 (0x00468F50-
// 0x00469400, 0x00401980), based on EA's CCFILE.CPP. RA2 differences:
// Open of a non-cached archive member re-opens through the virtual
// Open(name) of the archive's own file name (so archives inside archives
// work), Is_Available/Size look in the archives only when the plain file
// is not there, Error() asks for the CD, the date/time of an archive
// member is the archive's.

#include "Ccfile.h"
#include "Mixfile.h"
#include "Wwhooks.h"

#include <stdlib.h>
#include <string.h>

// game.exe 0x00468F50
CCFileClass::CCFileClass(char const *filename) :
    Position(0)
{
    CDFileClass::Set_Name(filename);
}

// game.exe 0x00468FD0
CCFileClass::CCFileClass(void) :
    Position(0)
{
}

// game.exe 0x00469000
void CCFileClass::Error(int, bool, char const *)
{
    if (WWLib_Force_CD_Available != 0) {
        WWLib_Force_CD_Available(WWLib_Required_CD);
    }
}

// game.exe 0x00469030
long CCFileClass::Write(void const *buffer, long size)
{
    if (Is_Resident()) {
        Error(13, false, File_Name());
    }
    return CDFileClass::Write(buffer, size);
}

// game.exe 0x00469060
long CCFileClass::Read(void *buffer, long size)
{
    bool opened = false;
    if (!Is_Open()) {
        if (Open(READ)) {
            opened = true;
        }
    }
    if (!Is_Resident()) {
        long got = CDFileClass::Read(buffer, size);
        if (opened) {
            Close();
        }
        return got;
    }
    long maximum = Data.Get_Size() - Position;
    if (maximum < size) {
        size = maximum;
    }
    if (size != 0) {
        memmove(buffer, (char *)Data.Get_Buffer() + Position, size);
        Position += size;
    }
    if (opened) {
        Close();
    }
    return size;
}

// game.exe 0x004690F0
long CCFileClass::Seek(long pos, int dir)
{
    if (!Is_Resident()) {
        return CDFileClass::Seek(pos, dir);
    }
    switch (dir) {
    case SEEK_SET:
        Position = 0;
        break;
    case SEEK_END:
        Position = Data.Get_Size();
        break;
    default:
        break;
    }
    Position += pos;
    if (Position < 0) {
        Position = 0;
    }
    if (Position > Data.Get_Size()) {
        Position = Data.Get_Size();
    }
    return Position;
}

// game.exe 0x00469150
long CCFileClass::Size(void)
{
    if (Is_Resident()) {
        return Data.Get_Size();
    }
    if (!CDFileClass::Is_Available(false)) {
        long size = 0;
        MixFileClass::Offset(File_Name(), 0, 0, 0, &size);
        return size;
    }
    return CDFileClass::Size();
}

// game.exe 0x004691A0
bool CCFileClass::Is_Available(bool)
{
    if (Is_Open()) {
        return true;
    }
    if (MixFileClass::Offset(File_Name(), 0, 0, 0, 0)) {
        return true;
    }
    return CDFileClass::Is_Available(false);
}

// game.exe 0x004691E0
bool CCFileClass::Is_Open(void) const
{
    if (Is_Resident()) {
        return true;
    }
    return CDFileClass::Is_Open();
}

// game.exe 0x004691F0
void CCFileClass::Close(void)
{
    Data.Init(0, 0);
    Position = 0;
    CDFileClass::Close();
}

// game.exe 0x00469220
int CCFileClass::Open(int rights)
{
    Close();
    if ((rights & WRITE) != 0 || CDFileClass::Is_Available(false)) {
        return CDFileClass::Open(rights);
    }
    void *pointer = 0;
    MixFileClass *mixfile = 0;
    long offset = 0;
    long length = 0;
    if (!MixFileClass::Offset(File_Name(), &pointer, &mixfile, &offset, &length)) {
        return CDFileClass::Open(rights);
    }
    if (pointer == 0 && mixfile != 0) {
        // Open the archive (or, for an archive inside an archive, the
        // window of the outer one) under the archive's name, keep this
        // file's own name, and narrow the window to the member.
        char *dupfile = strdup(File_Name());
        Open(mixfile->Filename, READ);
        IsDisabled = true;
        Set_Name(dupfile);
        IsDisabled = false;
        free(dupfile);
        Bias(0);
        Bias(offset, length);
        Seek(0, SEEK_SET);
        return true;
    }
    Data.Init(pointer, length);
    Position = 0;
    return true;
}

// game.exe 0x00401980
int CCFileClass::Open(char const *filename, int rights)
{
    Set_Name(filename);
    return Open(rights);
}

// game.exe 0x00469350
unsigned long CCFileClass::Get_Date_Time(void)
{
    unsigned long datetime = RawFileClass::Get_Date_Time();
    if (datetime == 0) {
        MixFileClass *mixfile = 0;
        if (MixFileClass::Offset(File_Name(), 0, &mixfile, 0, 0)) {
            CCFileClass file(mixfile->Filename);
            return file.Get_Date_Time();
        }
    }
    return datetime;
}

// game.exe 0x00469400
bool CCFileClass::Set_Date_Time(unsigned long datetime)
{
    bool ok = RawFileClass::Set_Date_Time(datetime);
    if (!ok) {
        MixFileClass *mixfile = 0;
        if (MixFileClass::Offset(File_Name(), 0, &mixfile, 0, 0)) {
            CCFileClass file(mixfile->Filename);
            return file.Set_Date_Time(datetime);
        }
    }
    return ok;
}
