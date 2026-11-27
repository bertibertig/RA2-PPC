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
// Modified for RA2 PPC: CDFileClass of game.exe 1.006 (vtable 0x0079A658):
// the search drive list, "?:" entries resolved through the CD drive
// manager, Find_First/Find_Next over the search paths.

#ifndef WWLIB_CDFILE_H
#define WWLIB_CDFILE_H

#include "Bfiofile.h"

class CDFileClass : public BufferIOFileClass
{
public:
    CDFileClass(char const *filename);
    CDFileClass(void);
    virtual ~CDFileClass(void) {}

    virtual char const *Set_Name(char const *filename);
    virtual int Open(int rights = READ);
    virtual int Open(char const *filename, int rights = READ);

    void Searching(bool on) { IsDisabled = !on; }

    static bool Is_There_Search_Drives(void) { return First != 0; }
    static int Set_Search_Drives(char *pathlist);
    static void Add_Search_Drive(char *path);
    static void Clear_Search_Drives(void);
    static void Refresh_Search_Drives(void);
    static void Set_CD_Drive(int drive);
    static int Get_CD_Drive(void) { return CurrentCDDrive; }
    static int Get_Last_CD_Drive(void) { return LastCDDrive; }

    // Wildcard search through the current directory and the search paths
    // (game.exe 0x004702B0 / 0x00470400 / 0x00470470).
    static bool Find_First(char *pattern);
    static bool Find_Next(char *name);
    static void Find_Close(void);

    // Number of the CD in CurrentCDDrive, or -1 (CDDriveManagerClass::
    // GetCDNumber in the game; installed by the game, NULL: -1).
    static int (*Get_CD_Number)(void);

protected:
    bool IsDisabled;        // +0x50

private:
    struct SearchDriveType {
        SearchDriveType *Next;
        char *Path;
    };
    static SearchDriveType *First;      // 0x00850898
    static int CurrentCDDrive;          // 0x0085089C
    static int LastCDDrive;             // 0x008508A0
    static char RawPath[512];           // 0x008508A4
};

#endif
