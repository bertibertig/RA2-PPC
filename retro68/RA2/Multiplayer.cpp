// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MPGameModeClass of game.exe 1.006 (see Multiplayer.h).

#include "FileNames.h"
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
    CCFileClass file(MPMODES_INI_NAME);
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
    RulesINI(0),
    WOLTournament(true)
{
    Copy_Wide(UIName, uiname, sizeof(UIName) / sizeof(UIName[0]));
    Copy_Wide(ToolTip, tooltip, sizeof(ToolTip) / sizeof(ToolTip[0]));
    strncpy(RulesFile, rulesfile, sizeof(RulesFile) - 1);
    RulesFile[sizeof(RulesFile) - 1] = 0;
    strncpy(Filter, filter, sizeof(Filter) - 1);
    Filter[sizeof(Filter) - 1] = 0;
#if RA2_YURI
    // gamemd.exe 0x005D5BEA..0x005D5D11.
    AlliesAllowed = true;
    MustAlly = false;
    CCINIClass *ini = Rules_INI();
    if (ini != 0 && ini->Is_Present("MultiplayerDialogSettings")) {
        AlliesAllowed = ini->Get_Bool("MultiplayerDialogSettings", "AlliesAllowed", AlliesAllowed);
        MustAlly = ini->Get_Bool("MultiplayerDialogSettings", "MustAlly", MustAlly);
    }
    if (!AlliesAllowed)
        MustAlly = false;
#endif
}

// The base destructor (0x005B8E10's scalar part) frees the override INI.
MPGameModeClass::~MPGameModeClass(void)
{
    delete RulesINI;
}

// game.exe 0x005B7840 (Phase 7, m7.4)
CCINIClass *MPGameModeClass::Rules_INI(void)
{
    if (RulesINI == 0) {
        RulesINI = new CCINIClass;
        CCFileClass file(RulesFile);
        if (file.Is_Available())
            RulesINI->Load(file, false);
        else
            RA2Log("Rules_INI: %s not found", RulesFile);
    }
    return RulesINI;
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

// ---------------------------------------------------------------------
// m4.4: the start positions and the start units.

#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Map.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Rules.h"
#include "Scenario.h"
#include "Type.h"
#include "Unit.h"

// game.exe 0x005B7C00
void MPGameModeClass::Assign_Start_Positions(void)
{
    TypeList<CellStruct> cells;
    Start_Waypoints(cells);
    bool taken[WAYPOINT_COUNT];
    for (int i = 0; i < WAYPOINT_COUNT; i++)
        taken[i] = false;
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *house = Houses[i];
        if (house->Type->MultiplayPassive)
            continue;
        RA2Log("Assigning Starting Points for house %d (%s)", i, house->Type->ID);
        CellStruct cell = Pick_Start_Cell(i, cells, taken);
        house->StartCoord = Make_Coord(cell.X * LEPTONS_PER_CELL + 128, cell.Y * LEPTONS_PER_CELL + 128, 0);
    }
}

// game.exe 0x005B7920 (the observer branches are not ported: a skirmish
// has no observer)
CellStruct MPGameModeClass::Pick_Start_Cell(int house, TypeList<CellStruct> const &cells, bool *taken)
{
    int count = cells.Count();
    bool any = false;
    for (int i = 0; i < count; i++)
        if (taken[i])
            any = true;
    if (count == 0)
        return Make_Cell(0, 0);
    if (!any) {
        int first = Scen.Random.Random_Ranged(0, count - 1);
        RA2Log("First cell taken: %d (%d,%d)", first, cells[first].X, cells[first].Y);
        taken[first] = true;
        return cells[first];
    }
    Init_Fast_Math();
    int best = -1;
    int best_index = -1;
    for (int i = 0; i < count; i++) {
        if (taken[i])
            continue;
        int sum = 0;
        for (int j = 0; j < count; j++) {
            if (!taken[j])
                continue;
            double dx = (double)(short)(cells[i].X - cells[j].X);
            double dy = (double)(short)(cells[i].Y - cells[j].Y);
            sum += (short)(int)Fast_Sqrt(dx * dx + dy * dy);
        }
        if (best < sum) {
            best = sum;
            best_index = i;
        }
    }
    if (best_index < 0)
        best_index = 0;
    taken[best_index] = true;
    RA2Log("Starting cell taken: %d (%d,%d)", best_index, cells[best_index].X, cells[best_index].Y);
    return cells[best_index];
}

namespace {

bool Is_Base_Unit(TechnoTypeClass const *type)
{
    for (int i = 0; i < Rule.BaseUnit.Count(); i++)
        if (Rule.BaseUnit[i] == type)
            return true;
    return false;
}

}  // namespace

// game.exe 0x005B7CE0
bool MPGameModeClass::Create_Start_Units(void)
{
    int budget = 0;
    if (SessionUnitCount > 0) {
        unsigned owners = 0;
        for (int i = 0; i < Houses.Count(); i++)
            if (!Houses[i]->Type->MultiplayPassive)
                owners |= 1u << (Houses[i]->Type->ArrayIndex & 0x1F);
        int total = 0;
        int types = 0;
        for (int i = 0; i < UnitTypeClass::Array.Count(); i++) {
            UnitTypeClass *type = UnitTypeClass::Array[i];
            if (!type->AllowedToStartInMultiplayer || (type->Owner & owners) == 0 ||
                type->TechLevel > SessionTechLevel || Is_Base_Unit(type))
                continue;
            types++;
            total += type->Cost;  // vtable +0xAC (0x006DACE0): Cost
        }
        for (int i = 0; i < InfantryTypeClass::Array.Count(); i++) {
            InfantryTypeClass *type = InfantryTypeClass::Array[i];
            if (!type->AllowedToStartInMultiplayer || (type->Owner & owners) == 0 ||
                type->TechLevel > SessionTechLevel)
                continue;
            types++;
            total += type->Cost;
        }
        if (types == 0)
            types = 1;
        budget = ((types / 2 + total) / types) * SessionUnitCount;
        RA2Log("Start units: %d types, average cost %d, budget %d per house", types,
               (types / 2 + total) / types, budget);
    }
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *house = Houses[i];
        if (house->Type->MultiplayPassive)
            continue;
        if (house->IsObserver)
            continue;
        int left = budget;
        if (!Create_Base_Unit(house) || !Create_Units(house, left))
            return false;
        // The leftover money (the exe passes a register that holds the
        // budget's rest; a spent budget is not positive).
        if (left > 0)
            house->Give_Money(left);
        // 0x005B7F0B..: four AI lists' vtable +0xC (resets; not ported).
    }
    int check = Scen.Random.Random_Ranged(0, 0xFFFF);
    RA2Log("Finished unit generation. Random number is %d", check);
    return true;
}

// game.exe 0x005B7F90
bool MPGameModeClass::Create_Base_Unit(HouseClass *house)
{
    if (!SessionBases)
        return true;
    // 0x004EF6F0: the first BaseUnit with the country's bit in Owner.
    int country = HouseTypeClass::Find_Index(house->Type->ParentCountry);
    UnitTypeClass *type = 0;
    for (int i = 0; i < Rule.BaseUnit.Count() && type == 0; i++)
        if ((Rule.BaseUnit[i]->Owner & (1u << (country & 0x1F))) != 0)
            type = Rule.BaseUnit[i];
    if (type == 0)
        return false;
    UnitClass *unit = new UnitClass(type, house);
    if (unit->Unlimbo(house->StartCoord, 0))
        return true;
    if (Scatter_Unlimbo(unit, Coord_Cell(house->StartCoord), 1))
        return true;
    delete unit;
    return false;
}

// game.exe 0x005B8060
bool MPGameModeClass::Create_Units(HouseClass *house, int &budget)
{
    int initial = budget;
    if (initial <= 0)
        return true;
    unsigned bit = 1u << (house->Type->ArrayIndex & 0x1F);
    TypeList<TechnoTypeClass *> units;
    TypeList<TechnoTypeClass *> infantry;
    for (int i = 0; i < UnitTypeClass::Array.Count(); i++) {
        UnitTypeClass *type = UnitTypeClass::Array[i];
        if (type->AllowedToStartInMultiplayer && (type->Owner & bit) != 0 && type->TechLevel <= house->TechLevel &&
            !Is_Base_Unit(type))
            units.Add(type);
    }
    for (int i = 0; i < InfantryTypeClass::Array.Count(); i++) {
        InfantryTypeClass *type = InfantryTypeClass::Array[i];
        if (type->AllowedToStartInMultiplayer && (type->Owner & bit) != 0 && type->TechLevel <= house->TechLevel)
            infantry.Add(type);
    }
    if (units.Count() == 0 && infantry.Count() == 0)
        return false;
    int tries = 20;
    CellStruct start = Coord_Cell(house->StartCoord);
    while (budget > 0 && tries > 0) {
        TechnoTypeClass *type;
        bool vehicle = initial / 3 < budget && units.Count() != 0;
        if (!vehicle && infantry.Count() == 0)
            break;  // the exe would index an empty list
        if (vehicle)
            type = units[Scen.Random.Random_Ranged(0, units.Count() - 1)];
        else
            type = infantry[Scen.Random.Random_Ranged(0, infantry.Count() - 1)];
        // The type's vtable +0x8C (Create_One_Of).
        TechnoClass *techno;
        if (vehicle)
            techno = new UnitClass((UnitTypeClass *)type, house);
        else
            techno = new InfantryClass((InfantryTypeClass *)type, house);
        if (!Scatter_Unlimbo(techno, start, 4)) {
            delete techno;
            tries--;
        } else {
            budget -= type->Cost;
            // Scen flag 0x200: veterans (0x00713550; not ported).
            techno->Assign_Mission(house->Is_Human() ? MISSION_GUARD : MISSION_AREA_GUARD);
        }
    }
    return true;
}
