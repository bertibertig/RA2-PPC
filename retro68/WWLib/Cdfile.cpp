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
// Modified for RA2 PPC: reconstructed from game.exe 1.006 (0x0046FD30-
// 0x00470470), based on EA's CDFILE.CPP. RA2 differences: Set_Search_Drives
// keeps the previous RawPath in front of the new list, appends '\' unless
// a path ends in ':' or '\', and resolves "?:" through the CD drive
// manager (only when a CD drive is set); Refresh appends RawPath to itself
// (RA2 bug, kept); Open(name) bypasses the search
// for WRITE only; the Find_First/Find_Next helpers are new.

#include "Cdfile.h"

#include <windows.h>
#include <stdlib.h>
#include <string.h>

CDFileClass::SearchDriveType *CDFileClass::First = 0;
int CDFileClass::CurrentCDDrive = 0;
int CDFileClass::LastCDDrive = 0;
char CDFileClass::RawPath[512];
int (*CDFileClass::Get_CD_Number)(void) = 0;

// game.exe 0x007D27D4
static HANDLE FindHandle = INVALID_HANDLE_VALUE;

// game.exe 0x0046FD30
CDFileClass::CDFileClass(char const *filename) :
    IsDisabled(false)
{
    CDFileClass::Set_Name(filename);
}

// game.exe 0x0046FD90
CDFileClass::CDFileClass(void) :
    IsDisabled(false)
{
}

// game.exe 0x0046FE10
int CDFileClass::Open(int rights)
{
    return BufferIOFileClass::Open(rights);
}

// game.exe 0x0046FE20
void CDFileClass::Refresh_Search_Drives(void)
{
    Clear_Search_Drives();
    Set_Search_Drives(RawPath);
}

// game.exe 0x0046FE70
int CDFileClass::Set_Search_Drives(char *pathlist)
{
    bool found = false;
    if (pathlist == 0) {
        return false;
    }
    char *list = strdup(pathlist);
    // RA2 compares the copy (never RawPath itself), so the list is always
    // appended to RawPath, also by Refresh_Search_Drives.
    if (list != RawPath) {
        strcat(RawPath, ";");
        strcat(RawPath, list);
    }
    char path[256];
    for (char *token = strtok(list, ";"); token != 0; token = strtok(0, ";")) {
        if (strlen(token) == 0) {
            continue;
        }
        strcpy(path, token);
        size_t len = strlen(path);
        if (path[len - 1] != ':' && path[len - 1] != '\\') {
            strcat(path, "\\");
        }
        if (strncmp(path, "?:", 2) == 0) {
            if (CurrentCDDrive != 0) {
                found = true;
                if ((Get_CD_Number != 0 ? Get_CD_Number() : -1) >= 0) {
                    path[0] = (char)('A' + CurrentCDDrive);
                    Add_Search_Drive(path);
                }
            }
        } else {
            found = true;
            Add_Search_Drive(path);
        }
    }
    free(list);
    return !found;
}

// game.exe 0x00470090
void CDFileClass::Add_Search_Drive(char *path)
{
    SearchDriveType *srch = new SearchDriveType;
    srch->Path = strdup(path);
    srch->Next = 0;
    if (First == 0) {
        First = srch;
        return;
    }
    SearchDriveType *last = First;
    while (last->Next != 0) {
        last = last->Next;
    }
    last->Next = srch;
}

// game.exe 0x004700E0
void CDFileClass::Set_CD_Drive(int drive)
{
    LastCDDrive = CurrentCDDrive;
    CurrentCDDrive = drive;
}

// game.exe 0x00470100
void CDFileClass::Clear_Search_Drives(void)
{
    SearchDriveType *srch = First;
    while (srch != 0) {
        SearchDriveType *next = srch->Next;
        if (srch->Path != 0) {
            free(srch->Path);
        }
        delete srch;
        srch = next;
    }
    First = 0;
}

// game.exe 0x00470150
char const *CDFileClass::Set_Name(char const *filename)
{
    BufferIOFileClass::Set_Name(filename);
    if (IsDisabled || First == 0) {
        return File_Name();
    }
    if (BufferIOFileClass::Is_Available(false)) {
        return File_Name();
    }
    char path[512];
    for (SearchDriveType *srch = First; srch != 0; srch = srch->Next) {
        strcpy(path, srch->Path);
        strcat(path, filename);
        BufferIOFileClass::Set_Name(path);
        if (BufferIOFileClass::Is_Available(false)) {
            return File_Name();
        }
    }
    BufferIOFileClass::Set_Name(filename);
    return File_Name();
}

// game.exe 0x00470250
int CDFileClass::Open(char const *filename, int rights)
{
    BufferIOFileClass::Close();
    if (filename == 0) {
        Error(2, false);
    }
    if (!IsDisabled && rights != WRITE) {
        Set_Name(filename);
        return BufferIOFileClass::Open(rights);
    }
    BufferIOFileClass::Set_Name(filename);
    return BufferIOFileClass::Open(rights);
}

// game.exe 0x004702B0
bool CDFileClass::Find_First(char *pattern)
{
    if (pattern == 0) {
        return false;
    }
    if (FindHandle != INVALID_HANDLE_VALUE) {
        FindClose(FindHandle);
        FindHandle = INVALID_HANDLE_VALUE;
    }
    char path[512];
    WIN32_FIND_DATAA data;
    strcpy(path, pattern);
    HANDLE handle = FindFirstFileA(path, &data);
    SearchDriveType *srch = First;
    while (handle == INVALID_HANDLE_VALUE || (data.dwFileAttributes & 0x116) != 0) {
        if (srch == 0) {
            // RA2 leaves a handle open when the match was a directory.
            return false;
        }
        strcpy(path, srch->Path);
        strcat(path, pattern);
        handle = FindFirstFileA(path, &data);
        srch = srch->Next;
    }
    strcpy(pattern, data.cFileName);
    FindHandle = handle;
    return true;
}

// game.exe 0x00470400
bool CDFileClass::Find_Next(char *name)
{
    if (name == 0) {
        return false;
    }
    if (FindHandle != INVALID_HANDLE_VALUE) {
        WIN32_FIND_DATAA data;
        if (FindNextFileA(FindHandle, &data) == TRUE) {
            strcpy(name, data.cFileName);
            return true;
        }
    }
    *name = '\0';
    return false;
}

// game.exe 0x00470470
void CDFileClass::Find_Close(void)
{
    if (FindHandle != INVALID_HANDLE_VALUE) {
        FindClose(FindHandle);
        FindHandle = INVALID_HANDLE_VALUE;
    }
}
