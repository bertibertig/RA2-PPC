// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MPGameModeClass of game.exe 1.006 (see Multiplayer.h).

#include "Multiplayer.h"

#include <stdlib.h>
#include <string.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Session.h"
#include "Stringtable.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\Multiplayer.cpp";

int const kMaxModes = 16;
MPGameModeClass *Modes[kMaxModes];
int ModeCount = 0;

// MPBattleClass (Battle ctor 0x005A2320, vtable 0x007A66B4): the
// standard game, the only one with computer players.
class MPBattleClass : public MPGameModeClass
{
public:
    MPBattleClass(wchar_t const *n, wchar_t const *t, char const *r, char const *f, bool m, int id) :
        MPGameModeClass(n, t, r, f, m, id)
    {
    }
    // game.exe 0x005A2370
    virtual bool Skirmish_Allowed(void) const { return true; }
};

// MPFreeForAllClass (ctor 0x005A7060, vtable 0x007A6914).
class MPFreeForAllClass : public MPGameModeClass
{
public:
    MPFreeForAllClass(wchar_t const *n, wchar_t const *t, char const *r, char const *f, bool m, int id) :
        MPGameModeClass(n, t, r, f, m, id)
    {
    }
    // game.exe 0x005A71B0
    virtual bool Skirmish_Allowed(void) const { return true; }
};

// The other modes keep the base's answers: ManBattle (ctor 0x005A74B0,
// vtable 0x007A69DC), Unholy (0x005AC330, 0x007A6C84), Cooperative
// (0x005A2960, 0x007A678C); Siege has no class in 1.006 (the section is
// commented out in MPMODES.INI).
class MPOtherModeClass : public MPGameModeClass
{
public:
    MPOtherModeClass(wchar_t const *n, wchar_t const *t, char const *r, char const *f, bool m, int id) :
        MPGameModeClass(n, t, r, f, m, id)
    {
    }
};

void Copy_Wide(wchar_t *dest, wchar_t const *source, int size)
{
    int i = 0;
    for (; source != 0 && source[i] != 0 && i < size - 1; i++)
        dest[i] = source[i];
    dest[i] = 0;
}

// The tokenizer of the exe's string class (0x0076F200 with ",", then
// 0x0076E4C0/0x0076E520 trim the blanks on both sides): the next field
// of `value` from `*pos` into `out`; false at the end.
bool Next_Field(char const *value, int *pos, char *out, int size)
{
    if (*pos < 0 || value[*pos] == 0)
        return false;
    char const *start = value + *pos;
    char const *comma = strchr(start, ',');
    int length = comma != 0 ? (int)(comma - start) : (int)strlen(start);
    *pos = comma != 0 ? (int)(comma - value) + 1 : -1;
    while (length > 0 && (*start == ' ' || *start == '\t')) {
        start++;
        length--;
    }
    while (length > 0 && (start[length - 1] == ' ' || start[length - 1] == '\t'))
        length--;
    if (length > size - 1)
        length = size - 1;
    memcpy(out, start, (size_t)length);
    out[length] = 0;
    return true;
}

// game.exe 0x005B8490 (inferred name, __fastcall section, factory): every
// entry of one MPMODES.INI section, "UIName, tooltip, rules file, map
// filter[, random maps allowed]" with the mode ID as key, made by the
// section's class and put into the list in ID order.
void Read_Mode_Section(char const *section)
{
    CCFileClass file("MPModes.ini");
    if (!file.Is_Available())
        return;
    CCINIClass ini;
    if (ini.Load(file, false) <= 0)
        return;
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char const *entry = ini.Get_Entry(section, i);
        int id = atoi(entry);
        char value[0x200];
        if (ini.Get_String(section, entry, "", value, sizeof(value)) <= 0)
            continue;
        int pos = 0;
        char name[0x40], tip[0x40], rules[0x40], filter[0x40], random[0x40];
        if (!Next_Field(value, &pos, name, sizeof(name)) || name[0] == 0)
            continue;
        wchar_t const *uiname = StringTable::LoadString(name, 0, kFile, 0x305);
        if (!Next_Field(value, &pos, tip, sizeof(tip)) || tip[0] == 0)
            continue;
        wchar_t const *tooltip = StringTable::LoadString(tip, 0, kFile, 0x310);
        if (!Next_Field(value, &pos, rules, sizeof(rules)) || rules[0] == 0)
            continue;
        filter[0] = 0;
        random[0] = 0;
        Next_Field(value, &pos, filter, sizeof(filter));
        Next_Field(value, &pos, random, sizeof(random));
        bool randommaps = true;
        if (random[0] != 0)
            randommaps = _stricmp(random, "false") != 0;
        if (uiname == 0 || uiname[0] == 0 || filter[0] == 0)
            continue;
        if (ModeCount >= kMaxModes) {
            RA2Log("Init_MP_Game_Modes: more than %d modes", kMaxModes);
            return;
        }
        MPGameModeClass *mode;
        if (strcmp(section, "Battle") == 0)
            mode = new MPBattleClass(uiname, tooltip, rules, filter, randommaps, id);
        else if (strcmp(section, "FreeForAll") == 0)
            mode = new MPFreeForAllClass(uiname, tooltip, rules, filter, randommaps, id);
        else
            mode = new MPOtherModeClass(uiname, tooltip, rules, filter, randommaps, id);
        int at = 0;
        while (at < ModeCount && Modes[at]->ID <= mode->ID)
            at++;
        memmove(&Modes[at + 1], &Modes[at], (size_t)(ModeCount - at) * sizeof(Modes[0]));
        Modes[at] = mode;
        ModeCount++;
    }
}

} // namespace

MPGameModeClass::MPGameModeClass(wchar_t const *uiname, wchar_t const *tooltip, char const *rulesfile,
                                 char const *filter, bool randommaps, int id) :
    ID(id),
    RandomMapsAllowed(randommaps),
    WOLTournament(true)
{
    Copy_Wide(UIName, uiname, sizeof(UIName) / sizeof(UIName[0]));
    Copy_Wide(ToolTip, tooltip, sizeof(ToolTip) / sizeof(ToolTip[0]));
    strncpy(RulesFile, rulesfile, sizeof(RulesFile) - 1);
    RulesFile[sizeof(RulesFile) - 1] = 0;
    strncpy(Filter, filter, sizeof(Filter) - 1);
    Filter[sizeof(Filter) - 1] = 0;
}

// game.exe 0x005B7400. A map that is not official counts as well unless
// 0x0073C370 (a Westwood Online check, false outside WOL) says no; the
// port takes the filter for every map.
int MPGameModeClass::First_Valid_Map(void) const
{
    for (int i = 0; i < MultiMissionCount(); i++) {
        MultiMission const *map = MultiMissionAt(i);
        bool ok = map->Is_Random_Map() ? Random_Maps_Allowed() : map->Allows_Mode(Filter);
        if (ok)
            return i;
    }
    return -1;
}

// game.exe 0x005B7550
void MPGameModeClass::Fill_Map_List(HWND list, MultiMission *const *maps, int count,
                                    MultiMission const *current) const
{
    SendMessageA(list, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < count; i++) {
        MultiMission *map = maps[i];
        LRESULT index = SendMessageA(list, 0x4CD, 0, (LPARAM)map->Description);
        if (map == current)
            SendMessageA(list, LB_SETCURSEL, (WPARAM)index, 0);
        SendMessageA(list, LB_SETITEMDATA, (WPARAM)index, (LPARAM)map);
    }
}

// game.exe 0x005B7470
bool MPGameModeClass::Allows(MultiMission const *map) const
{
    if (map->Is_Random_Map())
        return Random_Maps_Allowed();
    if (!map->Official && SessionType == 4) {
        RA2Log("unported: Westwood Online map check (0x0073C370)");
        return false;
    }
    return map->Allows_Mode(Filter);
}

// game.exe 0x005B6F80
int MPGameModeClass::Count(void)
{
    return ModeCount;
}

MPGameModeClass *MPGameModeClass::Get_Index(int index)
{
    return index >= 0 && index < ModeCount ? Modes[index] : 0;
}

// game.exe 0x005B6FE0
MPGameModeClass *MPGameModeClass::Get(int id)
{
    for (int i = 0; i < ModeCount; i++)
        if (Modes[i]->ID == id)
            return Modes[i];
    return 0;
}

// game.exe 0x005B6EC0
MPGameModeClass *MPGameModeClass::First(void)
{
    return ModeCount > 0 ? Modes[0] : 0;
}

// game.exe 0x005B8BD0
void Init_MP_Game_Modes(void)
{
    for (int i = 0; i < ModeCount; i++)
        delete Modes[i];
    ModeCount = 0;
    static char const *const sections[] = {"Battle", "ManBattle", "Siege", "Unholy", "FreeForAll", "Cooperative"};
    for (unsigned i = 0; i < sizeof(sections) / sizeof(sections[0]); i++)
        Read_Mode_Section(sections[i]);
}

// game.exe 0x005C34D0
MPGameModeClass *MP_Game_Mode_Or_First(int id)
{
    MPGameModeClass *mode = MPGameModeClass::Get(id);
    return mode != 0 ? mode : MPGameModeClass::First();
}

// game.exe 0x005B71E0. Partial: the Westwood Online tournament filter
// (+0x3C with 0x0073C370) and the observer filter (vtable +0xA0 when
// 0x007E6D90 is 0 and the local player observes) are not ported; every
// mode of 1.006 passes the latter.
void Fill_Game_Mode_List(HWND list, int current)
{
    SendMessageA(list, LB_RESETCONTENT, 0, 0);
    bool skirmish = SessionType == 5;
    for (int i = 0; i < ModeCount; i++) {
        MPGameModeClass *mode = Modes[i];
        if (skirmish && !mode->Skirmish_Allowed())
            continue;
        LRESULT index = SendMessageA(list, 0x4CD, 0, (LPARAM)mode->UIName);
        if (mode->ID == current)
            SendMessageA(list, LB_SETCURSEL, (WPARAM)index, 0);
        SendMessageA(list, LB_SETITEMDATA, (WPARAM)index, (LPARAM)mode);
    }
}
