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
// Modified for RA2 PPC: CCINIClass::Load of game.exe 1.006. As in Red
// Alert, a [Digest] section holds the SHA-1 of the rest of the file as
// saved by INIClass::Save; RA2 returns 2 (instead of failing) when it is
// missing or wrong.

#include "Ccini.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Hdata.h"
#include "Shapipe.h"
#include "Xstraw.h"

// game.exe 0x004696B0
int CCINIClass::Load(FileClass &file, bool withdigest, bool keep_comments)
{
    FileStraw straw(file);
    return Load(straw, withdigest, keep_comments);
}

// game.exe 0x004697E0
int CCINIClass::Load(Straw &file, bool withdigest, bool keep_comments)
{
    int result = INIClass::Load(file, keep_comments);
    Digested = false;
    if (result != 0 && withdigest) {
        unsigned char digest[20];
        int length = Get_UUBlock("Digest", digest, sizeof(digest));
        if (length == 0) {
            return 2;
        }
        if (length > 0) {
            Clear("Digest");
            SHAPipe sha;
            INIClass::Save(sha);
            sha.Result(Digest);
            Digested = true;
            if (memcmp(digest, Digest, sizeof(Digest)) != 0) {
                return 2;
            }
        }
    }
    return result;
}

// game.exe 0x004698F0: as Red Alert's CCINIClass::Save. Without the
// digest the INI goes to the file through a FilePipe as it is; with it,
// the old [Digest] goes, the SHA-1 of the INI's text is taken through a
// SHAPipe and stored as a new [Digest] block before the INI is written.
int CCINIClass::Save(FileClass &file, bool withdigest)
{
    if (!withdigest) {
        return INIClass::Save(file);
    }
    Clear("Digest");
    SHAPipe sha;
    INIClass::Save(sha);
    unsigned char digest[20];
    sha.Result(digest);
    Put_UUBlock("Digest", digest, sizeof(digest));
    return INIClass::Save(file);
}

// The name tables of the typed getters (game.exe data; the order is the
// value).
namespace {

// 0x0079DE28 (ArmorType)
char const *const ArmorNames[] = {"none", "flak", "plate", "light", "medium", "heavy",
                                  "wood", "steel", "concrete", "special_1", "special_2"};
// 0x007D38A8 (SpeedType)
char const *const SpeedNames[] = {"Foot", "Track", "Wheel", "Hover", "Winged", "Float",
                                  "Amphibious", "FloatBeach"};
// 0x007D3878 (LandType)
char const *const LandNames[] = {"Clear", "Road", "Water", "Rock", "Wall", "Tiberium",
                                 "Beach", "Rough", "Ice", "Railroad", "Tunnel", "Weeds"};
// 0x007D38C8 (LayerType)
char const *const LayerNames[] = {"Underground", "Surface", "Ground", "Air", "Top"};
// 0x007D19B8 (BSizeType: name, value pairs; the value is the index)
char const *const FoundationNames[] = {"1x1", "2x1", "1x2", "2x2", "2x3", "3x2", "3x3", "3x5",
                                       "4x2", "3x3Refinery", "1x3", "3x1", "4x3", "1x4", "1x5",
                                       "2x6", "2x5", "5x3", "4x4", "3x4", "6x4", "0x0"};

// 0x007D1A68 (MovementZone)
char const *const ZoneNames[] = {"Normal", "Crusher", "Destroyer", "AmphibiousDestroyer",
                                 "AmphibiousCrusher", "Amphibious", "Subterannean", "Infantry",
                                 "InfantryDestroyer", "Fly", "Water", "WaterBeach"};

int const ZoneCount = sizeof(ZoneNames) / sizeof(ZoneNames[0]);
int const ArmorCount = sizeof(ArmorNames) / sizeof(ArmorNames[0]);
int const SpeedCount = sizeof(SpeedNames) / sizeof(SpeedNames[0]);
int const LandCount = sizeof(LandNames) / sizeof(LandNames[0]);
int const LayerCount = sizeof(LayerNames) / sizeof(LayerNames[0]);
int const FoundationCount = sizeof(FoundationNames) / sizeof(FoundationNames[0]);

int Name_Index(char const *const *names, int count, char const *name)
{
    for (int i = 0; i < count; i++)
        if (_stricmp(names[i], name) == 0)
            return i;
    return -1;
}

} // namespace

// game.exe 0x0046A8B0: the name (default the default's name), then
// 0x00733A20, which gives 0 (none) for an unknown name.
int CCINIClass::Get_Armor(char const *section, char const *entry, int defvalue)
{
    char buffer[0x80];
    char const *def = defvalue >= 0 && defvalue < ArmorCount ? ArmorNames[defvalue] : "";
    Get_String(section, entry, def, buffer, sizeof(buffer));
    int index = Name_Index(ArmorNames, ArmorCount, buffer);
    return index < 0 ? 0 : index;
}

// game.exe 0x0046C400 (0x00482F60 name, 0x00482F20 lookup, -1 unknown)
int CCINIClass::Get_SpeedType(char const *section, char const *entry, int defvalue)
{
    char buffer[0x80];
    char const *def = defvalue >= 0 && defvalue < SpeedCount ? SpeedNames[defvalue] : "<none>";
    if (Get_String(section, entry, def, buffer, sizeof(buffer)) == 0)
        return defvalue;
    return Name_Index(SpeedNames, SpeedCount, buffer);
}

// game.exe 0x0046A970 (0x00482F00 name, 0x00482EB0 lookup: "<none>" and
// unknown names give -1)
int CCINIClass::Get_LandType(char const *section, char const *entry, int defvalue)
{
    char buffer[0x80];
    char const *def = defvalue >= 0 && defvalue < LandCount ? LandNames[defvalue] : "<none>";
    if (Get_String(section, entry, def, buffer, sizeof(buffer)) == 0)
        return defvalue;
    if (_stricmp(buffer, "<none>") == 0)
        return -1;
    return Name_Index(LandNames, LandCount, buffer);
}

// game.exe 0x0046C490 (0x00482FC0 name, 0x00482F80 lookup, -1 unknown)
int CCINIClass::Get_Layer(char const *section, char const *entry, int defvalue)
{
    char buffer[0x80];
    char const *def = defvalue >= 0 && defvalue < LayerCount ? LayerNames[defvalue] : "<none>";
    if (Get_String(section, entry, def, buffer, sizeof(buffer)) == 0)
        return defvalue;
    return Name_Index(LayerNames, LayerCount, buffer);
}

// game.exe 0x0046A260: 0 (1x1) for an unknown name.
int CCINIClass::Get_Foundation(char const *section, char const *entry, int defvalue)
{
    char buffer[0x20];
    char const *def = defvalue >= 0 && defvalue < FoundationCount ? FoundationNames[defvalue] : "";
    Get_String(section, entry, def, buffer, sizeof(buffer));
    int index = Name_Index(FoundationNames, FoundationCount, buffer);
    return index < 0 ? 0 : index;
}

// game.exe 0x0046A300: -1 for an unknown name (the default's name is the
// default text, so a missing entry gives the default).
int CCINIClass::Get_MovementZone(char const *section, char const *entry, int defvalue)
{
    char buffer[0x20];
    char const *def = defvalue >= 0 && defvalue < ZoneCount ? ZoneNames[defvalue] : "";
    Get_String(section, entry, def, buffer, sizeof(buffer));
    return Name_Index(ZoneNames, ZoneCount, buffer);
}

// game.exe 0x00469AE0: a number of cells (Get_Double, default -1.0)
// times 256, truncated (_ftol); the default when the entry is missing.
int CCINIClass::Get_Lepton(char const *section, char const *entry, int defvalue)
{
    double value = Get_Double(section, entry, -1.0);
    if (value == -1.0)
        return defvalue;
    return (int)(value * 256.0);
}

// game.exe 0x0046A590: a comma list of house type names as a bit field
// (bit = the house type's index; unknown names add nothing).
unsigned CCINIClass::Get_Owners(char const *section, char const *entry, unsigned defvalue)
{
    char buffer[0x80];
    if (Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return defvalue;
    unsigned owners = 0;
    for (char *name = strtok(buffer, ","); name != 0; name = strtok(0, ",")) {
        int index = HouseTypeClass::Find_Index(name);
        if (index != -1)
            owners |= 1u << (index & 0x1F);
    }
    return owners;
}

// game.exe 0x0046A010
void CCINIClass::Get_RGB(char const *section, char const *entry, unsigned char rgb[3],
                         unsigned char const defvalue[3])
{
    char def[0x40];
    char buffer[0x40];
    sprintf(def, "%d,%d,%d", defvalue[0], defvalue[1], defvalue[2]);
    if (Get_String(section, entry, def, buffer, sizeof(buffer)) == 0) {
        rgb[0] = defvalue[0];
        rgb[1] = defvalue[1];
        rgb[2] = defvalue[2];
        return;
    }
    int r = 0, g = 0, b = 0;
    sscanf(buffer, "%d,%d,%d", &r, &g, &b);
    rgb[0] = (unsigned char)r;
    rgb[1] = (unsigned char)g;
    rgb[2] = (unsigned char)b;
}
