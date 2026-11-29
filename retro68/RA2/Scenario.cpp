// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Scenario.CPP of game.exe 1.006 (Scenario.h): SavegameInformation. The
// exe reads the summary with OLE (StgOpenStorage, IPropertySetStorage::
// Open of FMTID_SummaryInformation per property, ReadMultiple); the port
// reads the same stream with RA2StgReadStream and decodes the property
// set (MS-OLEPS) field by field.

#include "Scenario.h"

#include <stdlib.h>
#include <string.h>

#include "ra2_platform.h"

namespace {

// FMTID_SummaryInformation {F29F85E0-4FF9-1068-AB91-08002B27B3D9} as it
// is stored (0x007AFD60).
unsigned char const SummaryFormat[16] = {0xE0, 0x85, 0x9F, 0xF2, 0xF9, 0x4F, 0x68, 0x10,
                                         0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9};

enum {
    VT_I2_ = 2,
    VT_I4_ = 3,
    VT_LPSTR_ = 0x1E,
    VT_LPWSTR_ = 0x1F,
    VT_FILETIME_ = 0x40
};

unsigned Le32(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

unsigned Le16(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

// The summary section of a property set stream.
struct PropertySet
{
    unsigned char const *Section;
    unsigned Size;
    unsigned Count;

    bool Open(unsigned char const *data, unsigned size)
    {
        Section = 0;
        if (size < 48 || Le16(data) != 0xFFFE)
            return false;
        unsigned sets = Le32(data + 24);
        for (unsigned i = 0; i < sets && 28 + i * 20 + 20 <= size; i++) {
            unsigned char const *entry = data + 28 + i * 20;
            if (memcmp(entry, SummaryFormat, 16) != 0)
                continue;
            unsigned offset = Le32(entry + 16);
            if (offset + 8 > size)
                return false;
            Section = data + offset;
            Size = Le32(Section);
            if (Size > size - offset)
                Size = size - offset;
            Count = Le32(Section + 4);
            if (8 + Count * 8 > Size)
                Count = Size < 8 ? 0 : (Size - 8) / 8;
            return true;
        }
        return false;
    }

    // The value of property `id` (its type word first), 0 when missing.
    unsigned char const *Find(unsigned id, unsigned *room) const
    {
        for (unsigned i = 0; i < Count; i++) {
            if (Le32(Section + 8 + i * 8) != id)
                continue;
            unsigned offset = Le32(Section + 8 + i * 8 + 4);
            if (offset + 4 > Size)
                return 0;
            *room = Size - offset - 4;
            return Section + offset;
        }
        return 0;
    }

    // ReadMultiple of a number (0x0065A7C0).
    void Read_Int(unsigned id, int *value) const
    {
        unsigned room;
        unsigned char const *p = Find(id, &room);
        if (p == 0)
            return;
        unsigned type = Le16(p);
        if (type == VT_I4_ && room >= 4)
            *value = (int)Le32(p + 4);
        else if (type == VT_I2_ && room >= 2)
            *value = (short)Le16(p + 4);
    }

    // ReadMultiple of a FILETIME (0x0065AF80).
    void Read_Time(unsigned id, FILETIME *value) const
    {
        unsigned room;
        unsigned char const *p = Find(id, &room);
        if (p == 0 || Le16(p) != VT_FILETIME_ || room < 8)
            return;
        value->dwLowDateTime = Le32(p + 4);
        value->dwHighDateTime = Le32(p + 8);
    }

    // ReadMultiple of a string, wide (0x0065A620) or narrow (0x0065A540;
    // the exe converts with the ANSI code page, here Latin-1).
    void Read_String(unsigned id, wchar_t *wide, char *narrow, int size) const
    {
        int length = 0;
        unsigned room;
        unsigned char const *p = Find(id, &room);
        if (p != 0 && room >= 4) {
            unsigned type = Le16(p);
            unsigned count = Le32(p + 4);
            unsigned char const *text = p + 8;
            room -= 4;
            if (type == VT_LPWSTR_) {
                for (; (unsigned)length < count && (unsigned)length * 2 + 2 <= room && length < size - 1; length++) {
                    unsigned c = Le16(text + length * 2);
                    if (c == 0)
                        break;
                    if (wide != 0)
                        wide[length] = (wchar_t)c;
                    else
                        narrow[length] = (char)(c < 0x100 ? c : '?');
                }
            } else if (type == VT_LPSTR_) {
                for (; (unsigned)length < count && (unsigned)length < room && length < size - 1; length++) {
                    unsigned c = text[length];
                    if (c == 0)
                        break;
                    if (wide != 0)
                        wide[length] = (wchar_t)c;
                    else
                        narrow[length] = (char)c;
                }
            }
        }
        if (wide != 0)
            wide[length] = 0;
        else
            narrow[length] = 0;
    }
};

} // namespace

// game.exe 0x00659240
SavegameInformation::SavegameInformation(void)
{
    InternalVersion = 0;
    Version = 0;
    Description[0] = 0;
    PlayerHouse[0] = 0;
    CampaignIndex = -1;
    ScenarioNumber = 0;
    PlayerName[0] = 0;
    ExecutableName[0] = 0;
    StartTime.dwLowDateTime = StartTime.dwHighDateTime = 0;
    PlayTime.dwLowDateTime = PlayTime.dwHighDateTime = 0;
    LastSaveTime.dwLowDateTime = LastSaveTime.dwHighDateTime = 0;
    GameType = 0;
}

// game.exe 0x00657FA0 with Read 0x00659A90 (its IPropertySetStorage
// path; the fallback over the plain stream, 0x00659DFC.., reads the
// same properties): title, subject, the versions, the three times, the
// application and author names and the three numbers 0x64..0x66.
bool SavegameInformation::ReadFromFile(char const *name)
{
    unsigned char *data = 0;
    DWORD size = 0;
    if (!RA2StgReadStream(name, "\005SummaryInformation", &data, &size))
        return false;
    PropertySet set;
    bool ok = set.Open(data, size);
    if (ok) {
        set.Read_String(2, Description, 0, 0x80);
        set.Read_String(3, PlayerHouse, 0, 0x40);
        set.Read_Int(9, &Version);
        set.Read_Int(0x10, &InternalVersion);
        set.Read_Time(0xC, &StartTime);
        set.Read_Time(0xD, &LastSaveTime);
        set.Read_Time(0xA, &PlayTime);
        set.Read_String(0x12, 0, ExecutableName, 0x40);
        set.Read_String(4, 0, PlayerName, 0x40);
        set.Read_Int(0x64, &ScenarioNumber);
        set.Read_Int(0x65, &CampaignIndex);
        set.Read_Int(0x66, &GameType);
    }
    free(data);
    return ok;
}
