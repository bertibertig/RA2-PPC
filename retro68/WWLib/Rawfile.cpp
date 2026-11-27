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
// Modified for RA2 PPC: reconstructed from game.exe 1.006 (Win32 branch of
// EA's RAWFILE.CPP, with RA2's differences: Open no longer loops on
// errors and returns whether a handle was obtained, READ|WRITE opens with
// OPEN_ALWAYS, READ uses FILE_FLAG_SEQUENTIAL_SCAN and shares read+write,
// Read stops early when WWLib_Read_Abort is set, Seek/Raw_Seek report a
// closed file with error 9, the date/time come from
// GetFileInformationByHandle).

#include "Rawfile.h"
#include "Win32ext.h"
#include "Wwhooks.h"

#include <stdlib.h>
#include <string.h>

// game.exe 0x00AB663C
bool WWLib_Read_Abort = false;

// game.exe 0x00638B30
void RawFileClass::Error(int, bool, char const *)
{
}

// game.exe 0x00638B40
RawFileClass::RawFileClass(char const *filename) :
    Rights(0),
    BiasStart(0),
    BiasLength(-1),
    Handle(INVALID_HANDLE_VALUE),
    Filename(filename),
    Date(0),
    Time(0),
    Allocated(false)
{
}

// game.exe: inlined into the default constructors of the derived classes
RawFileClass::RawFileClass(void) :
    Rights(0),
    BiasStart(0),
    BiasLength(-1),
    Handle(INVALID_HANDLE_VALUE),
    Filename(0),
    Date(0),
    Time(0),
    Allocated(false)
{
}

// game.exe 0x00638AC0 (deleting form 0x00639450)
RawFileClass::~RawFileClass(void)
{
    if (RawFileClass::Is_Open()) {
        if (!CloseHandle(Handle)) {
            Error(GetLastError(), false, Filename);
        }
        Handle = INVALID_HANDLE_VALUE;
    }
    if (Allocated && Filename != 0) {
        free((char *)Filename);
        Filename = 0;
        Allocated = false;
    }
}

// game.exe 0x00638B70
char const *RawFileClass::Set_Name(char const *filename)
{
    if (Filename != 0 && Allocated) {
        free((char *)Filename);
        Filename = 0;
        Allocated = false;
    }
    if (filename == 0) {
        return 0;
    }
    BiasStart = 0;
    BiasLength = -1;
    Filename = strdup(filename);
    if (Filename == 0) {
        Error(12, false, filename);     // ENOMEM
        return 0;
    }
    Allocated = true;
    return Filename;
}

// game.exe 0x00638BE0
int RawFileClass::Open(char const *filename, int rights)
{
    Set_Name(filename);
    return Open(rights);
}

// game.exe 0x00638C00
int RawFileClass::Open(int rights)
{
    Close();
    if (Filename == 0) {
        Error(2, false);
        return false;
    }
    Rights = rights;
    switch (rights) {
    case READ:
        Handle = CreateFileA(Filename, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0,
                             OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN | FILE_ATTRIBUTE_NORMAL, 0);
        break;
    case WRITE:
        Handle = CreateFileA(Filename, GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, 0);
        break;
    case READ | WRITE:
        Handle = CreateFileA(Filename, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, 0);
        break;
    default:
        break;
    }
    if (BiasStart != 0 || BiasLength != -1) {
        Seek(0, SEEK_SET);
    }
    return Handle != INVALID_HANDLE_VALUE;
}

// game.exe 0x00638CA0
bool RawFileClass::Is_Available(bool forced)
{
    if (Filename == 0) {
        return false;
    }
    if (Is_Open()) {
        return true;
    }
    if (forced) {
        // RA2: a failed forced open still reports the file as available.
        RawFileClass::Open(READ);
        if (!Is_Open()) {
            return true;
        }
        if (!CloseHandle(Handle)) {
            Error(GetLastError(), false, Filename);
        }
        Handle = INVALID_HANDLE_VALUE;
        return true;
    }
    Handle = CreateFileA(Filename, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, 0);
    if (Handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    if (!CloseHandle(Handle)) {
        Error(GetLastError(), false, Filename);
    }
    Handle = INVALID_HANDLE_VALUE;
    return true;
}

// game.exe 0x006394D0
bool RawFileClass::Is_Open(void) const
{
    return Handle != INVALID_HANDLE_VALUE;
}

// game.exe 0x00638D50
void RawFileClass::Close(void)
{
    if (Is_Open()) {
        if (!CloseHandle(Handle)) {
            Error(GetLastError(), false, Filename);
        }
        Handle = INVALID_HANDLE_VALUE;
    }
}

// game.exe 0x00638D90
long RawFileClass::Read(void *buffer, long size)
{
    bool opened = false;
    if (!Is_Open()) {
        if (!Open(READ)) {
            return 0;
        }
        opened = true;
    }
    if (BiasLength != -1) {
        long remainder = BiasLength - Seek(0, SEEK_CUR);
        if (remainder <= size) {
            size = remainder;
        }
    }
    long total = 0;
    while (size > 0) {
        DWORD got = 0;
        if (!ReadFile(Handle, buffer, (DWORD)size, &got, 0)) {
            if (WWLib_Read_Abort) {
                total += got;
                break;
            }
            Error(GetLastError(), true, Filename);
        } else if (got == 0) {
            break;
        }
        size -= got;
        buffer = (char *)buffer + got;
        total += got;
    }
    WWLib_Read_Abort = false;
    if (opened) {
        Close();
    }
    return total;
}

// game.exe 0x00638E80
long RawFileClass::Write(void const *buffer, long size)
{
    bool opened = false;
    if (!Is_Open()) {
        if (!Open(WRITE)) {
            return 0;
        }
        opened = true;
    }
    DWORD written = 0;
    if (!WriteFile(Handle, buffer, (DWORD)size, &written, 0)) {
        Error(GetLastError(), false, Filename);
    }
    if (BiasLength != -1) {
        if (Raw_Seek(0, SEEK_CUR) > BiasStart + BiasLength) {
            BiasLength = Raw_Seek(0, SEEK_CUR) - BiasStart;
        }
    }
    if (opened) {
        Close();
    }
    return (long)written;
}

// game.exe 0x00638FB0
long RawFileClass::Seek(long pos, int dir)
{
    if (BiasLength == -1) {
        return Raw_Seek(pos, dir);
    }
    switch (dir) {
    case SEEK_SET:
        if (pos > BiasLength) {
            pos = BiasLength;
        }
        pos += BiasStart;
        break;
    case SEEK_END:
        dir = SEEK_SET;
        pos += BiasStart + BiasLength;
        break;
    default:
        break;
    }
    long newpos = Raw_Seek(pos, dir) - BiasStart;
    if (newpos < 0) {
        newpos = Raw_Seek(BiasStart, SEEK_SET) - BiasStart;
    }
    if (newpos > BiasLength) {
        newpos = Raw_Seek(BiasStart + BiasLength, SEEK_SET) - BiasStart;
    }
    return newpos;
}

// game.exe 0x00639180
long RawFileClass::Size(void)
{
    if (BiasLength != -1) {
        return BiasLength;
    }
    long size = 0;
    if (Is_Open()) {
        size = (long)GetFileSize(Handle, 0);
        if (size == -1) {
            Error(GetLastError(), false, Filename);
        }
    } else if (Open(READ)) {
        size = Size();
        Close();
    }
    BiasLength = size - BiasStart;
    return BiasLength;
}

// game.exe 0x00639200
bool RawFileClass::Create(void)
{
    Close();
    if (!Open(WRITE)) {
        return false;
    }
    if (BiasLength != -1) {
        Seek(0, SEEK_SET);
    }
    Close();
    return true;
}

// game.exe 0x00639240
bool RawFileClass::Delete(void)
{
    Close();
    if (Filename == 0) {
        Error(2, false);
        return false;
    }
    if (!Is_Available()) {
        return false;
    }
    if (!DeleteFileA(Filename)) {
        Error(GetLastError(), false, Filename);
        return false;
    }
    return true;
}

// game.exe 0x006392A0
unsigned long RawFileClass::Get_Date_Time(void)
{
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(Handle, &info)) {
        return 0;
    }
    WORD dosdate = 0, dostime = 0;
    FileTimeToDosDateTime(&info.ftLastWriteTime, &dosdate, &dostime);
    return ((unsigned long)dosdate << 16) | dostime;
}

// game.exe 0x006392F0
bool RawFileClass::Set_Date_Time(unsigned long datetime)
{
    if (RawFileClass::Is_Open()) {
        BY_HANDLE_FILE_INFORMATION info;
        if (GetFileInformationByHandle(Handle, &info)) {
            FILETIME filetime;
            if (DosDateTimeToFileTime((WORD)(datetime >> 16), (WORD)datetime, &filetime)) {
                return SetFileTime(Handle, &info.ftCreationTime, &filetime, &filetime) != 0;
            }
        }
    }
    return false;
}

// game.exe 0x00639360
void RawFileClass::Bias(int start, int length)
{
    if (start == 0) {
        BiasStart = 0;
        BiasLength = -1;
        return;
    }
    int size = RawFileClass::Size();
    BiasLength = size;
    BiasStart += start;
    if (length != -1) {
        BiasLength = (length <= size) ? length : size;
    }
    if (BiasLength < 1) {
        BiasLength = 0;
    }
    if (Is_Open()) {
        RawFileClass::Seek(0, SEEK_SET);
    }
}

// game.exe 0x006393D0
long RawFileClass::Raw_Seek(long pos, int dir)
{
    if (!Is_Open()) {
        Error(9, false, Filename);
        return 0;
    }
    DWORD result = SetFilePointer(Handle, pos, 0, (DWORD)dir);
    if (result == 0xFFFFFFFFUL) {
        Error(GetLastError(), false, Filename);
        return 0;
    }
    return (long)result;
}
