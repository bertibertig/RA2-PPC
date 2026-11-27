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
// Modified for RA2 PPC: EA's RAMFILE.CPP, matches game.exe 1.006
// (0x00638310-0x00638600).

#include "Ramfile.h"

#include <string.h>

// game.exe 0x00638310
RAMFileClass::RAMFileClass(void *buffer, int len) :
    Buffer((char *)buffer),
    MaxLength(len),
    Length(len),
    Offset(0),
    Access(READ),
    IsOpen(false),
    IsAllocated(false)
{
    if (buffer == 0 && len > 0) {
        Buffer = new char[len];
        IsAllocated = true;
    }
}

// game.exe 0x00638360
RAMFileClass::~RAMFileClass(void)
{
    Close();
    if (IsAllocated) {
        delete[] Buffer;
        Buffer = 0;
        IsAllocated = false;
    }
}

// game.exe 0x006383A0
bool RAMFileClass::Create(void)
{
    if (!Is_Open()) {
        Length = 0;
        return true;
    }
    return false;
}

// game.exe 0x006383C0
bool RAMFileClass::Delete(void)
{
    if (!Is_Open()) {
        Length = 0;
        return true;
    }
    return false;
}

// game.exe 0x006383E0
bool RAMFileClass::Is_Available(bool)
{
    return true;
}

// game.exe 0x006383F0
bool RAMFileClass::Is_Open(void) const
{
    return IsOpen;
}

// game.exe 0x00638400
int RAMFileClass::Open(char const *, int access)
{
    return Open(access);
}

// game.exe 0x00638410
int RAMFileClass::Open(int access)
{
    if (Buffer == 0 || Is_Open()) {
        return false;
    }
    Offset = 0;
    Access = access;
    IsOpen = true;
    if (access == WRITE) {
        Length = 0;
    }
    return Is_Open();
}

// game.exe 0x00638460
long RAMFileClass::Read(void *buffer, long size)
{
    if (Buffer == 0 || buffer == 0 || size == 0) {
        return 0;
    }
    bool hasopened = false;
    if (!Is_Open()) {
        Open(READ);
        hasopened = true;
    } else if ((Access & READ) == 0) {
        return 0;
    }
    long tocopy = (size < (Length - Offset)) ? size : (Length - Offset);
    memmove(buffer, &Buffer[Offset], tocopy);
    Offset += tocopy;
    if (hasopened) {
        Close();
    }
    return tocopy;
}

// game.exe 0x006384E0
long RAMFileClass::Seek(long pos, int dir)
{
    if (Buffer == 0 || !Is_Open()) {
        return Offset;
    }
    int maxoffset = Length;
    if ((Access & WRITE) != 0) {
        maxoffset = MaxLength;
    }
    switch (dir) {
    case SEEK_CUR:
        Offset += pos;
        break;
    case SEEK_SET:
        Offset = pos;
        break;
    case SEEK_END:
        Offset = maxoffset + pos;
        break;
    default:
        break;
    }
    if (Offset < 0) {
        Offset = 0;
    }
    if (Offset > maxoffset) {
        Offset = maxoffset;
    }
    if (Offset > Length) {
        Length = Offset;
    }
    return Offset;
}

long RAMFileClass::Size(void)
{
    return Length;
}

// game.exe 0x00638570
long RAMFileClass::Write(void const *buffer, long size)
{
    if (Buffer == 0 || buffer == 0 || size == 0) {
        return 0;
    }
    bool hasopened = false;
    if (!Is_Open()) {
        Open(WRITE);
        hasopened = true;
    } else if ((Access & WRITE) == 0) {
        return 0;
    }
    long maxwrite = MaxLength - Offset;
    long towrite = (size < maxwrite) ? size : maxwrite;
    memmove(&Buffer[Offset], buffer, towrite);
    Offset += towrite;
    if (Offset > Length) {
        Length = Offset;
    }
    if (hasopened) {
        Close();
    }
    return towrite;
}

// game.exe 0x00638600
void RAMFileClass::Close(void)
{
    IsOpen = false;
}
