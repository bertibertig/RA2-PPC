// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TeamTypeClass of game.exe 1.006 (TeamType.cpp; see Team.h).

#include "Team.h"
#include "Persist.h"  // Phase 7

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Hdata.h"
#include "House.h"
#include "MapZones.h"  // skirmish AI pass: 0x0056A900
#include "Scenario.h"
#include "Script.h"
#include "Session.h"
#include "Tag.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<TeamTypeClass *> TeamTypes;

// game.exe 0x006BE9B0
TeamTypeClass::TeamTypeClass(char const *name) :
    AbstractTypeClass(name),
    ArrayIndex(-1),
    Group(-1),
    VeteranLevel(1),
    Loadable(false),
    Full(false),
    Annoyance(false),
    GuardSlower(false),
    Recruiter(false),
    Autocreate(false),
    Prebuild(false),
    Reinforce(false),
    Whiner(false),
    Aggressive(false),
    LooseRecruit(false),
    Suicide(false),
    Droppod(false),
    UseTransportOrigin(false),
    OnTransOnly(false),
    Priority(7),
    Max(-1),
    House(0),
    TechLevel(0),
    Tag(0),
    Waypoint(-1),
    TransportWaypoint(-1),
    InstanceCount(0),
    Script(0),
    TaskForce(0),
    IsGlobal(false),
    MovementZone(9),
    NoNaval(true),
    HasAmphibious(false),
    AvoidThreats(false),
    IonImmune(false),
    TransportsReturnOnUnload(false),
    AreTeamMembersRecruitable(true),
    IsBaseDefense(false),
    OnlyTargetHouseEnemy(false)
{
    ArrayIndex = TeamTypes.Count();
    TeamTypes.Add(this);
}

TeamTypeClass::~TeamTypeClass(void)
{
    TeamTypes.Remove(this);
}

namespace {

char const *Waypoint_Name(int waypoint, char *buffer)
{
    // 0x007249F0: "A".."Z", "AA".. (empty for none).
    buffer[0] = 0;
    if (waypoint < 0)
        return buffer;
    if (waypoint < 26) {
        buffer[0] = (char)('A' + waypoint);
        buffer[1] = 0;
    } else {
        buffer[0] = (char)('A' + waypoint / 26 - 1);
        buffer[1] = (char)('A' + waypoint % 26);
        buffer[2] = 0;
    }
    return buffer;
}

}  // namespace

// game.exe 0x006BF330
bool TeamTypeClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;
    char const *section = ID;
    // House= a country (0x0046AA00); the house of that country.
    char country[0x40];
    if (ini.Get_String(section, "House", "", country, sizeof(country)) > 0) {
        int index = HouseTypeClass::Find_Index(country);
        if (index != -1)
            House = House_By_Country(index);
    }
    VeteranLevel = ini.Get_Int(section, "VeteranLevel", VeteranLevel);
    Loadable = ini.Get_Bool(section, "Loadable", Loadable);
    Full = ini.Get_Bool(section, "Full", Full);
    Annoyance = ini.Get_Bool(section, "Annoyance", Annoyance);
    GuardSlower = ini.Get_Bool(section, "GuardSlower", GuardSlower);
    Autocreate = ini.Get_Bool(section, "Autocreate", Autocreate);
    Prebuild = ini.Get_Bool(section, "Prebuild", Prebuild);
    Reinforce = ini.Get_Bool(section, "Reinforce", Reinforce);
    Droppod = ini.Get_Bool(section, "Droppod", Droppod);
    UseTransportOrigin = ini.Get_Bool(section, "UseTransportOrigin", UseTransportOrigin);
    Recruiter = ini.Get_Bool(section, "Recruiter", Recruiter);
    Whiner = ini.Get_Bool(section, "Whiner", Whiner);
    Suicide = ini.Get_Bool(section, "Suicide", Suicide);
    LooseRecruit = ini.Get_Bool(section, "LooseRecruit", LooseRecruit);
    Aggressive = ini.Get_Bool(section, "Aggressive", Aggressive);
    OnTransOnly = ini.Get_Bool(section, "OnTransOnly", OnTransOnly);
    Priority = ini.Get_Int(section, "Priority", Priority);
    Max = ini.Get_Int(section, "Max", Max);
    TechLevel = ini.Get_Int(section, "TechLevel", TechLevel);
    char text[0x80];
    if (ini.Get_String(section, "Tag", "", text, sizeof(text)) != 0)
        Tag = TagTypeClass::Find_Or_Make(text);
    Group = ini.Get_Int(section, "Group", Group);
    AvoidThreats = ini.Get_Bool(section, "AvoidThreats", AvoidThreats);
    IonImmune = ini.Get_Bool(section, "IonImmune", IonImmune);
    IsBaseDefense = ini.Get_Bool(section, "IsBaseDefense", IsBaseDefense);
    OnlyTargetHouseEnemy = ini.Get_Bool(section, "OnlyTargetHouseEnemy", OnlyTargetHouseEnemy);
    TransportsReturnOnUnload = ini.Get_Bool(section, "TransportsReturnOnUnload", TransportsReturnOnUnload);
    AreTeamMembersRecruitable = ini.Get_Bool(section, "AreTeamMembersRecruitable", AreTeamMembersRecruitable);
    char name[0x40];
    char def[0x40];
    if (ini.Get_String(section, "Waypoint", Waypoint_Name(Waypoint, def), name, sizeof(name)) > 0)
        Waypoint = Waypoint_From_Name(name);
    if (ini.Get_String(section, "TransportWaypoint", Waypoint_Name(TransportWaypoint, def), name, sizeof(name)) > 0)
        TransportWaypoint = Waypoint_From_Name(name);
    if (ini.Get_String(section, "Script", "", text, sizeof(text)) != 0)
        Script = ScriptTypeClass::Find_Or_Make(text);
    if (ini.Get_String(section, "TaskForce", "", text, sizeof(text)) != 0)
        TaskForce = TaskForceClass::Find_Or_Make(text);
    return true;
}

// game.exe 0x006BF260
TeamTypeClass *TeamTypeClass::Find(char const *name)
{
    if (name == 0)
        return 0;
    for (int i = 0; i < TeamTypes.Count(); i++)
        if (_stricmp(TeamTypes[i]->ID, name) == 0)
            return TeamTypes[i];
    return 0;
}

// game.exe 0x006BFB10
TeamTypeClass *TeamTypeClass::Find_Or_Make(char const *name)
{
    if (name == 0 || _stricmp(name, "<none>") == 0 || _stricmp(name, "none") == 0)
        return 0;
    TeamTypeClass *type = Find(name);
    if (type == 0)
        type = new TeamTypeClass(name);
    return type;
}

// game.exe 0x006BFBA0
void TeamTypeClass::Read_All(CCINIClass &ini, bool global)
{
    static char const section[] = "TeamTypes";
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char name[0x18];
        if (ini.Get_String(section, ini.Get_Entry(section, i), "", name, sizeof(name)) <= 0)
            continue;
        TeamTypeClass *type = Find_Or_Make(name);
        if (type == 0)
            continue;
        type->Read_INI(ini);
        type->IsGlobal = global;
    }
}

void TeamTypeClass::Clear_All(void)
{
    while (TeamTypes.Count() > 0)
        delete TeamTypes[TeamTypes.Count() - 1];
}

// game.exe 0x006C0180
void TeamTypeClass::Process_Task_Force(void)
{
    NoNaval = true;
    HasAmphibious = false;
    MovementZone = 9;
    if (TaskForce != 0) {
        for (int i = 0; i < TaskForce->Count; i++) {
            TechnoTypeClass const *type = TaskForce->Entries[i].Type;
            if (type == 0)
                continue;
            if (type->Naval) {
                if (type->Passengers == 0)
                    NoNaval = false;
                else
                    HasAmphibious = true;
            }
            MovementZone = Combine_Movement_Zones(type->MovementZone, MovementZone);
        }
    }
    if (IsBaseDefense)
        NoNaval = false;
}

// game.exe 0x006BEC80
TeamClass *TeamTypeClass::Create_One_Of(HouseClass *house)
{
    if (house == 0)
        house = House;
    if (ScenarioLoading == 0 && Max > -1) {
        int count = InstanceCount;
        if (SessionType != 0) {
            // 0x004F35F0: the house's teams of the type.
            count = 0;
            for (int i = 0; i < Teams.Count(); i++)
                if (Teams[i]->Type == this && Teams[i]->House == house)
                    count++;
        }
        if (Max <= count)
            return 0;
    }
    RA2Log("Creating a new team named '%s'", Name);
    return new TeamClass(this, house, 0);
}

// game.exe 0x006BED10
void TeamTypeClass::Destroy_All_Instances(void)
{
    for (int i = 0; i < Teams.Count(); i++)
        if (Teams[i]->Type == this)
            Teams[i]->Remove();
}

// game.exe 0x006BFA60
int TeamTypeClass::Get_Group(void) const
{
    if (Group == -1 && TaskForce != 0)
        return TaskForce->Group;
    return Group;
}

// game.exe 0x006BFA90
CellStruct TeamTypeClass::Waypoint_Cell(void) const
{
    if (Waypoint < 0 || Waypoint >= WAYPOINT_COUNT)
        return No_Cell();
    return Scen.Get_Waypoint(Waypoint);
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TeamTypeClass::TeamTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    ArrayIndex(-1),
    House(0),
    InstanceCount(0),
    Script(0),
    TaskForce(0)
{
}

// game.exe 0x006BFDA0 / 0x006BFD80: the running game changes the instance
// count (+0xD4); the house (+0xC0, swizzled) is a HouseClass, re-created
// by the load. The rest is static (the scenario's INI). A scratch object
// (an unmatched ID) requests no fix-up: it is deleted before the
// swizzle manager runs.
void TeamTypeClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
    image.I32(0xD4, InstanceCount);
    if (!image.Loading || TeamTypes.Index_Of(this) >= 0)
        image.Ptr(0xC0, House);
}

PERSIST_TYPE_FACTORY(TeamTypeClass, RTTI_TEAMTYPE, TeamTypes);
