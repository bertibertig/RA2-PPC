// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseClass of game.exe 1.006 (House.CPP; see House.h).

#include "House.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "ColorScheme.h"
#include "Externs.h"
#include "Hdata.h"
#include "Super.h"  // m5.9
#include "Options.h"
#include "Persist.h"      // Phase 7
#include "PersistVector.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Side.h"
#include "Stringtable.h"
#include "Techno.h"
#include "Trigger.h"
#include "Type.h"
#include "WaypointPath.h"  // Phase 7
#include "ra2_platform.h"

TypeList<HouseClass *> Houses;
HouseClass *PlayerPtr;
HouseClass *ObserverPtr;

namespace {

// 0x007F3224 (index 8, also the -2 entry 0x007F322C: the observer).
signed char const SessionSchemes[9] = {3, 11, 21, 29, 13, 25, 17, 15, 5};

}  // namespace

// game.exe 0x004E18C0
HouseClass::HouseClass(HouseTypeClass *type) :
    ArrayIndex(0),
    Type(type),
    IQ(2),
    TechLevel(1),
    Allies(0),
    IsDefeated(false),
    StartCredits(0),
    Side(-1),
    IsHuman(false),
    IsPlayerControl(false),
    Balance(0),
    AITimerStart(0),
    AITimerLength(0),
    AllyMask(0),
    ColorSchemeIndex(0),
    Color(-1),
    IsObserver(false)
{
    StartCoord = Make_Coord(0, 0, 0);
    memset(PlanningPaths, 0, sizeof(PlanningPaths));  // Phase 7: 0x004E26E2
    Init_Trigger_Fields();  // m5.6
    // The ID is the house type's name until the set-up names it.
    memset(IniName, 0, sizeof(IniName));
    memset(UIName, 0, sizeof(UIName));
    if (type != 0) {
        strncpy(IniName, type->ID, sizeof(IniName) - 1);
#if RA2_YURI
        // gamemd.exe 0x004F6455..0x004F648A (HouseClass +0x1E8): the sides
        // 0, 1 and 2 (Yuri); -1 otherwise.
        Side = type->Side >= 0 && type->Side <= 2 ? type->Side : -1;
#else
        // Only the sides 0 (Allies) and 1 (Soviets); -1 otherwise.
        Side = type->Side == 0 || type->Side == 1 ? type->Side : -1;
#endif
        for (int i = 0; i < 0x14 && type->UINameText != 0 && type->UINameText[i] != 0; i++)
            UIName[i] = type->UINameText[i];
    }
    AI_Link_Anger();  // m5.5 (HouseAI.cpp)
    ArrayIndex = Houses.Add(this);
    Allies |= 1u << (ArrayIndex & 0x1F);
    House_Make_Supers(this);  // m5.9: 0x004E24AD, before the AI timer's draw
    // 0x004E25EA: Scen.Random, scaled by Rules +0xD80 (AttackDelay).
    int delay = Scen.Random.Random_Ranged(0x1C2, 0x708);
    AITimerStart = 0;  // the frame counter 0x00A40D2C (0 while a scenario loads)
    AITimerLength = (int)((double)delay * Rule.AttackDelay);
}

HouseClass::~HouseClass(void)
{
    AI_Unlink_Anger();  // m5.5
    // Phase 7: 0x004E3100 deletes the planning paths.
    for (int i = 0; i < 12; i++) {
        delete PlanningPaths[i];
        PlanningPaths[i] = 0;
    }
    House_Free_Supers(this);  // m5.9
    Houses.Remove(this);
    if (PlayerPtr == this)
        PlayerPtr = 0;
    if (ObserverPtr == this)
        ObserverPtr = 0;
}

// game.exe 0x004E8300
void HouseClass::Assign_Color_And_Money(int color, int country, int credits)
{
    StartCredits = credits;
    Balance = credits;
    if (Type != 0)
        Type->Color = color;
    ColorSchemeIndex = color;
    Color = color;
}

bool HouseClass::Is_Ally(HouseClass const *house) const
{
    if (house == 0)
        return false;
    if (house == this || house->ArrayIndex == ArrayIndex)
        return true;
    if (house->ArrayIndex == -1)
        return false;
    return (AllyMask & (1u << (house->ArrayIndex & 0x1F))) != 0;
}

// game.exe 0x004EC4E0
bool HouseClass::Can_Ally(HouseClass const *house) const
{
    if (house != 0 && Is_Ally(house))
        return false;
    if (house == 0)
        return false;  // (the exe reads the null house's type here)
    if (house->Type != 0 && house->Type->Side == SideClass::Find_Index("Civilian") && SessionType != 0)
        return false;
    if (ScenarioLoading != 0)
        return true;
    if (IsDefeated)
        return false;
    // Not when every house left would be allied with this one.
    int alive = 0;
    int allied = 0;
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass const *other = Houses[i];
        if (other->IsDefeated || other->Type->MultiplayPassive)
            continue;
        alive++;
        if (Is_Ally(other))
            allied++;
    }
    return alive != allied + 1;
}

// game.exe 0x004E5660 (see House.h)
void HouseClass::Make_Ally(HouseClass *house)
{
    if (!Can_Ally(house))
        return;
    AllyMask |= 1u << (house->ArrayIndex & 0x1F);
    if (ScenarioLoading != 0)
        Allies |= 1u << (house->ArrayIndex & 0x1F);
}

// game.exe 0x004F5B40
int HouseClass::Find_Index_By_Name(char const *name)
{
    if (name == 0)
        return -1;
    for (int i = 0; i < Houses.Count(); i++)
        if (strcmp(Houses[i]->IniName, name) == 0)
            return i;
    return -1;
}

// game.exe 0x006715D0
int Color_Scheme_Of(int color)
{
    if (color == -2)
        return SessionSchemes[8];
    if ((unsigned)color < 9u)
        return SessionSchemes[color];
    return color;
}

// game.exe 0x00663D90 (see House.h)
int Color_Scheme_Index(char const *name, int shades)
{
    for (int i = 0; i < Rule.Colors.Count(); i++)
        if (_stricmp(Rule.Colors[i].Name, name) == 0)
            return i * 2 + (shades == 53 ? 1 : 0);
    return -1;
}

void Free_Houses(void)
{
    while (Houses.Count() > 0)
        delete Houses[Houses.Count() - 1];
    PlayerPtr = 0;
    ObserverPtr = 0;
}

// ---------------------------------------------------------------------------
// m5.6: the campaign houses and the trigger fields.

void HouseClass::Init_Trigger_Fields(void)
{
    ProductionStarted = false;
    AutocreateAllowed = false;
    AITriggersActive = false;
    IsDiscovered = false;
    CiviliansEvacuated = false;
    IsMapRevealed = false;
    IsThieved = false;
    Side1TechInfiltrated = false;
    Side0TechInfiltrated = false;
    BarracksInfiltrated = false;
    WarFactoryInfiltrated = false;
    IQLevel = 0;
    IQLevel2 = 0;
    LastBuiltBuilding = -1;
    LastBuiltInfantry = -1;
    LastBuiltUnit = -1;
    LastBuiltAircraft = -1;
    AllowWinBlockers = 0;
    Edge = -1;
    CurrentUnitCount = 0;
    CurrentNavalCount = 0;
    CurrentBuildingCount = 0;
    CurrentInfantryCount = 0;
    CurrentAircraftCount = 0;
    DestroyedUnits = 0;
    DestroyedBuildings = 0;
    RatioAITriggerTeam = 100;  // m5.5: 0x004E18C0 sets 100
    RatioTeamAircraft = 75;
    RatioTeamInfantry = 75;
    RatioTeamUnits = 75;
    BaseDefenseTeams = 0;
}

namespace {

// game.exe 0x00482AB0 (inferred name Edge_From_Name; the names at
// 0x0079AB50).
int Edge_From_Name(char const *name)
{
    static char const *const names[5] = {"North", "East", "South", "West", "Air"};
    for (int i = 0; i < 5; i++)
        if (_stricmp(names[i], name) == 0)
            return i;
    return -1;
}

// game.exe 0x00469F50: the colour scheme of a [Colors] name, the first
// scheme of that name that is not a one-shade scheme; the default's name
// is the default, `defvalue` the result when none matches.
int Read_Color_Scheme(CCINIClass &ini, char const *section, char const *entry, int defvalue)
{
    char const *def = defvalue >= 0 && defvalue < ColorSchemes.Count() ? ColorSchemes[defvalue]->Name : "";
    char name[0x20];
    ini.Get_String(section, entry, def, name, sizeof(name));
    for (int i = 0; i < ColorSchemes.Count(); i++)
        if (_stricmp(ColorSchemes[i]->Name, name) == 0 && ColorSchemes[i]->ShadeCount != 1)
            return i;
    return defvalue;
}

}  // namespace

// game.exe 0x004EBBB0
void HouseClass::Read_INI(CCINIClass &ini)
{
    char section[0x15];
    strncpy(section, IniName, sizeof(section) - 1);
    section[sizeof(section) - 1] = 0;
    // TechLevel's default is Scen +0x834 (the session's tech level).
    TechLevel = ini.Get_Int(section, "TechLevel", SessionTechLevel);
    StartCredits = ini.Get_Int(section, "Credits", 0) * 100;
    IsPlayerControl = ini.Get_Bool(section, "PlayerControl", false);
    if (!IsPlayerControl || SessionType != 0) {
        Balance = StartCredits;
    } else {
        // The campaign player's money by the difficulty (Options +0x04).
        if (Options.Difficulty == 0)
            Balance = TriggerRules.CampaignMoneyDeltaEasy + StartCredits;
        else if (Options.Difficulty == 2)
            Balance = TriggerRules.CampaignMoneyDeltaHard + StartCredits;
        else
            Balance = StartCredits;
        if (Balance < 1)
            Balance = 0;
    }
    char label[0x20];
    ini.Get_String(section, "UIName", "", label, sizeof(label));
    memset(UIName, 0, sizeof(UIName));
    wchar_t const *text = 0;
    if (label[0] == 0)
        text = Type != 0 ? Type->UINameText : 0;
    else
        text = StringTable::LoadString(label, 0, "D:\\Ra2\\House.CPP", 0x1EDA);
    for (int i = 0; i < 0x14 && text != 0 && text[i] != 0; i++)
        UIName[i] = text[i];
    RatioAITriggerTeam = ini.Get_Int(section, "RatioAITriggerTeam", RatioAITriggerTeam);
    RatioTeamAircraft = ini.Get_Int(section, "RatioTeamAircraft", 75);
    RatioTeamInfantry = ini.Get_Int(section, "RatioTeamInfantry", 75);
    RatioTeamUnits = ini.Get_Int(section, "RatioTeamUnits", 75);
    Side = Type != 0 ? Type->Side : -1;
    if (Side == -1)
        Side = 0;
    int iq = ini.Get_Int(section, "IQ", 0);
    if (iq > TriggerRules.MaxIQLevels)
        iq = 1;
    IQLevel = iq;
    IQLevel2 = iq;
    char edge[0x80];
    if (ini.Get_String(section, "Edge", "", edge, sizeof(edge)) != 0)
        Edge = Edge_From_Name(edge);
    ColorSchemeIndex = Read_Color_Scheme(ini, section, "Color", ColorSchemeIndex);
    // Itself, then the houses of Allies= (names; an unknown name sets bit 31).
    Make_Ally(this);
    char allies[0x80];
    unsigned mask = 0;
    if (ini.Get_String(section, "Allies", "", allies, sizeof(allies)) != 0) {
        TriggerTokens tokens(allies);
        for (char const *name = tokens.Next(); name != 0; name = tokens.Next())
            mask |= 1u << (Find_Index_By_Name(name) & 0x1F);
    }
    for (int i = 0; i < Houses.Count(); i++)
        if ((mask & (1u << (Houses[i]->ArrayIndex & 0x1F))) != 0)
            Make_Ally(Houses[i]);
    Read_Base_Nodes(ini, section);
}

// game.exe 0x0042C460 (BaseClass, inferred name Read_INI; called at the
// end of 0x004EBBB0): NodeCount= entries "NNN=<type>,<x>,<y>" (three
// digits); a type starting with '-' is taken as a number, otherwise a
// building type name (0x004583D0). The exe's node keeps two
// uninitialised stack words (+8, +0xC): the port clears them.
// PercentBuilt= (base +0x1C) is not kept (nothing reads it yet).
// Phase 7 m7.4 (SOV03): the campaign AI builds these nodes (AI_Building).
void HouseClass::Read_Base_Nodes(CCINIClass &ini, char const *section)
{
    int count = ini.Get_Int(section, "NodeCount", 0);
    for (int i = 0; i < count; i++) {
        char key[8];
        char value[0x80];
        sprintf(key, "%03d", i);
        ini.Get_String(section, key, "", value, sizeof(value));
        TriggerTokens tokens(value);
        char const *name = tokens.Next();
        char const *xs = tokens.Next();
        char const *ys = tokens.Next();
        BaseNodeStruct node;
        node.Type = name == 0 ? -1 : name[0] == '-' ? atoi(name) : BuildingTypeClass::Find_Index(name);
        node.Cell.X = (short)(xs != 0 ? atoi(xs) : 0);
        node.Cell.Y = (short)(ys != 0 ? atoi(ys) : 0);
        node.Rebuild = false;
        node.Attempts = 0;
        AIData.Nodes.Add(node);
    }
    if (count > 0)
        RA2Log("Base nodes: %s %d nodes from the map", IniName, AIData.Nodes.Count());
}

// game.exe 0x004EBA20
void HouseClass::Read_Scenario_Houses(CCINIClass &ini)
{
    static char const section[] = "Houses";
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char name[0x14];
        ini.Get_String(section, ini.Get_Entry(section, i), "", name, sizeof(name));
        char country[0x20];
        ini.Get_String(name, "Country", "", country, sizeof(country));
        int type = HouseTypeClass::Find_Index(country);
        if (type == -1)
            type = 0;
        HouseClass *house = new HouseClass(HouseTypeClass::Get(type));
        strncpy(house->IniName, name, sizeof(house->IniName) - 1);
        house->IniName[sizeof(house->IniName) - 1] = 0;
    }
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *house = Houses[i];
        house->Read_INI(ini);
        if (SessionType == 0)
            house->Set_IQ(house->IsHuman || house->IsPlayerControl ? Scen.Difficulty : Scen.CDifficulty);
    }
    // A map without [Houses]: a house per country.
    if (Houses.Count() == 0) {
        for (int i = 0; i < HouseTypeClass::Count(); i++) {
            HouseClass *house = new HouseClass(HouseTypeClass::Get(i));
            house->Read_INI(ini);
        }
    }
    RA2Log("Read_Scenario_Houses: %d houses; unported: the colours' light tint and the AI timers",
           Houses.Count());
}

namespace {

// The count AddTracking/RemoveTracking change; 0 for none. Building
// vtable +0x7C (counted as a unit when true) is not traced: buildings
// count as buildings.
int *Tracking_Count(HouseClass *house, TechnoClass const *techno, int **naval)
{
    *naval = 0;
    TechnoTypeClass const *type = techno->Techno_Type_Class();
    if (type == 0 || type->Insignificant)
        return 0;
    switch (techno->What_Am_I()) {
    case RTTI_UNIT:
        if (type->Naval && type->Passengers == 0)
            *naval = &house->CurrentNavalCount;
        return &house->CurrentUnitCount;
    case RTTI_AIRCRAFT:
        return &house->CurrentAircraftCount;
    case RTTI_BUILDING:
        return &house->CurrentBuildingCount;
    case RTTI_INFANTRY:
        return &house->CurrentInfantryCount;
    default:
        return 0;
    }
}

}  // namespace

// game.exe 0x004EA970 (the unit trackers 0x00491C50 are not ported)
void HouseClass::Add_Tracking(TechnoClass const *techno)
{
    int *naval = 0;
    int *count = Tracking_Count(this, techno, &naval);
    if (count != 0)
        (*count)++;
    if (naval != 0)
        (*naval)++;
    if (count != 0 && Frame > 0)  // m5.9: the score's built count
        Victory.Built++;
}

// game.exe 0x004EA800
void HouseClass::Remove_Tracking(TechnoClass const *techno)
{
    int *naval = 0;
    int *count = Tracking_Count(this, techno, &naval);
    if (count != 0)
        (*count)--;
    if (naval != 0)
        (*naval)--;
}

// ---------------------------------------------------------------------
// m5.4 production and economy (House.h "m5.4"; docs/findings.md
// "Production, buildings and economy (m5.4)").

#include "Aircraft.h"
#include "Building.h"
#include "Combat.h"   // m5.8: Ftol_Int
#include "Economy.h"  // m5.8: EVA_Speak
#include "Vox.h"      // m6.2
#include "Combat.h"
#include "Factory.h"
#include "Infantry.h"
#include "Mouse.h"
#include "Production.h"
#include "Unit.h"

HouseClass::ProductionStruct::ProductionStruct(void)
    : AircraftFactory(0), InfantryFactory(0), UnitFactory(0), NavalFactory(0), BuildingFactory(0),
      DefenseFactory(0), PowerOutput(0), PowerDrain(0), IsRecalcNeeded(true), IsPowerChanged(false),
      IsRecheckTechTree(true), WasLowPower(false), CreditsSpent(0), Tiberium(0), PendingType(-1)
{
}

// The IHouse interface's +0x18 (0x004B93B5 calls it): the balance and the
// stored ore.
int HouseClass::Available_Money(void) const
{
    return Balance + Production.Tiberium;
}

// game.exe 0x004E5280
void HouseClass::Spend_Money(int amount)
{
    if (amount <= 0)
        return;
    int from_balance = amount;
    if (Balance < amount) {
        from_balance = Balance;
        int rest = amount - Balance;
        int take = rest < Production.Tiberium ? rest : Production.Tiberium;
        Production.Tiberium -= take;
    }
    Balance -= from_balance;
    Production.CreditsSpent += amount;
}

// game.exe 0x004F5960
float HouseClass::Cost_Multiplier(TechnoTypeClass const *type) const
{
    if (Type == 0 || type == 0)
        return 1.0f;
    switch (type->What_Am_I()) {
    case RTTI_INFANTRYTYPE:
        return Type->Mult[5];
    case RTTI_UNITTYPE:
        return Type->Mult[6];
    case RTTI_AIRCRAFTTYPE:
        return Type->Mult[7];
    case RTTI_BUILDINGTYPE:
        return ((BuildingTypeClass const *)type)->BuildCat == 5 ? Type->Mult[9] : Type->Mult[8];
    default:
        return 1.0f;
    }
}

// game.exe 0x004F5A70
float HouseClass::Build_Time_Multiplier(TechnoTypeClass const *type) const
{
    if (Type == 0 || type == 0)
        return 1.0f;
    switch (type->What_Am_I()) {
    case RTTI_INFANTRYTYPE:
        return Type->Mult[13];
    case RTTI_UNITTYPE:
        return Type->Mult[14];
    case RTTI_AIRCRAFTTYPE:
        return Type->Mult[15];
    case RTTI_BUILDINGTYPE:
        return ((BuildingTypeClass const *)type)->BuildCat == 5 ? Type->Mult[17] : Type->Mult[16];
    default:
        return 1.0f;
    }
}

// game.exe 0x00491D10 and the kinds' counts: the house's objects of
// `type` out of limbo.
int HouseClass::Owned_Count(TechnoTypeClass const *type) const
{
    int count = 0;
    switch (type->What_Am_I()) {
    case RTTI_BUILDINGTYPE:
        for (int i = 0; i < Buildings.Count(); i++)
            if (Buildings[i]->House == this && Buildings[i]->Type == type && !Buildings[i]->IsInLimbo)
                count++;
        break;
    case RTTI_UNITTYPE:
        for (int i = 0; i < Units.Count(); i++)
            if (Units[i]->House == this && Units[i]->Type == type && !Units[i]->IsInLimbo)
                count++;
        break;
    case RTTI_INFANTRYTYPE:
        for (int i = 0; i < Infantry.Count(); i++)
            if (Infantry[i]->House == this && Infantry[i]->Type == type && !Infantry[i]->IsInLimbo)
                count++;
        break;
    case RTTI_AIRCRAFTTYPE:
        for (int i = 0; i < Aircraft.Count(); i++)
            if (Aircraft[i]->House == this && Aircraft[i]->Type == type && !Aircraft[i]->IsInLimbo)
                count++;
        break;
    default:
        break;
    }
    return count;
}

namespace {

// A building of the house out of limbo of the type with heap index `id`.
bool Owns_Building(HouseClass const *house, int id)
{
    if (id < 0 || id >= BuildingTypeClass::Array.Count())
        return false;
    return house->Owned_Count(BuildingTypeClass::Array[id]) > 0;
}

}  // namespace

// game.exe 0x004E3660
int HouseClass::Can_Build(TechnoTypeClass const *type, bool skip_prereq, bool include_production) const
{
    if (type == 0)
        return 0;
    if (!skip_prereq) {
        // type +0xAA4 (a "never build" flag, not read by the port) gives 0.
        bool overridden = false;
        for (int i = 0; i < type->PrerequisiteOverride.Count() && !overridden; i++)
            overridden = Owns_Building(this, type->PrerequisiteOverride[i]);
        if (!overridden) {
            if (type->TechLevel == -1)
                return 0;
            // The stolen tech flags (type +0xB4B/+0xB4C, house +0x204..)
            // are not ported. The house type bit is HouseType +0xB8 (the
            // country's index; the port's ArrayIndex).
            unsigned bit = Type != 0 ? 1u << (Type->ArrayIndex & 0x1F) : 0;
            if (type->RequiredHouses != 0xFFFFFFFFu && (type->RequiredHouses & bit) == 0)
                return 0;
            if (type->ForbiddenHouses != 0xFFFFFFFFu && (type->ForbiddenHouses & bit) != 0)
                return 0;
            // m5.9: a superweapon building with the superweapons switched
            // off in the session (0x00A3D2C3) and a DisableableFromShell
            // superweapon.
            if (!SessionSuperWeapons && type->What_Am_I() == RTTI_BUILDINGTYPE) {
                int sw = ((BuildingTypeClass const *)type)->SuperWeapon;
                if (sw >= 0 && sw < SuperWeaponTypeClass::Array.Count() &&
                    SuperWeaponTypeClass::Array[sw]->DisableableFromShell)
                    return 0;
            }
            if (type->TechLevel > TechLevel)
                return 0;
            // A computer house skips the prerequisites (0x004E3878: in a
            // multiplayer game every non-human house, in a campaign one
            // neither human nor the player's).
            bool human = SessionType != 0 ? IsHuman : (IsHuman || IsPlayerControl);
            if (!human)
                return 1;
            for (int i = 0; i < type->Prerequisite.Count(); i++) {
                int p = type->Prerequisite[i];
                bool ok = false;
                if (p < 0 && p >= -6) {
                    TypeList<int> const &group = ProductionRules.PrerequisiteGroup[-p - 1];
                    for (int g = 0; g < group.Count() && !ok; g++)
                        ok = Owns_Building(this, group[g]);
                } else {
                    // The add-on buildings (type +0xC20) count the
                    // upgrades: not ported.
                    ok = Owns_Building(this, p);
                }
                if (!ok)
                    return 0;
            }
        }
    }
    // 0x004E3C5A: the build limit.
    int limit = type->BuildLimit;
    int owned = Owned_Count(type);
    if (limit < 1)
        return -limit <= owned ? 0 : 1;
    if (owned < limit)
        return 1;
    if (include_production) {
        FactoryClass const *factory = Factory_Of(type);
        if (factory != 0 && factory->Count_Total(type) > 0)
            return 1;
    }
    return -1;
}

// game.exe 0x004F4F30
bool HouseClass::Limit_Reached(TechnoTypeClass const *type) const
{
    if (type == 0 || type->BuildLimit < 1)
        return false;
    int count = Owned_Count(type);
    FactoryClass const *factory = Factory_Of(type);
    if (factory != 0)
        count += factory->Count_Total(type);
    return count >= type->BuildLimit;
}

// game.exe 0x004EB980
int HouseClass::Factory_Count(int rtti, bool naval) const
{
    int count = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House != this || b->IsInLimbo || b->Type == 0)
            continue;
        if (b->Type->FactoryType == rtti && b->Type->Naval == naval)
            count++;
    }
    return count;
}

// game.exe 0x005D5FC0 (for this house)
BuildingClass *HouseClass::Who_Can_Build(TechnoTypeClass const *type, bool need_power,
                                         bool check_canbuild) const
{
    if (type == 0)
        return 0;
    int rtti = type->What_Am_I();
    unsigned bit = Type != 0 ? 1u << (Type->ArrayIndex & 0x1F) : 0;
    BuildingClass *found = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass *b = Buildings[i];
        if (b->House != this || b->IsInLimbo || b->Type == 0 || b->Type->FactoryType != rtti)
            continue;
        if (need_power && !b->IsPowered)
            continue;
        if (b->Mission == MISSION_SELLING)
            continue;
        if (check_canbuild && Can_Build(type, true, true) <= 0)
            continue;
        // The factory's owner bits (vtable +0x70) against the type's Owner=.
        // Campaign pass: 0x005D5FD5/0x005D6036 compare the two TYPES' owner
        // bits (the factory building type's against the built type's), not
        // the house's country: a campaign house (Country=Player, SOV01)
        // has its own country index outside every Owner= list.
        (void)bit;
        if ((type->Owner & b->Type->Owner) == 0)
            continue;
        // Naval units come from naval factories (the helipad link of the
        // aircraft is not ported).
        if (rtti == RTTI_UNITTYPE && b->Type->Naval != type->Naval)
            continue;
        if (b->Build.IsPrimaryFactory)
            return b;
        found = b;
    }
    return found;
}

FactoryClass *&HouseClass::Factory_Slot(TechnoTypeClass const *type)
{
    switch (type->What_Am_I()) {
    case RTTI_AIRCRAFTTYPE:
        return Production.AircraftFactory;
    case RTTI_INFANTRYTYPE:
        return Production.InfantryFactory;
    case RTTI_BUILDINGTYPE:
        return ((BuildingTypeClass const *)type)->BuildCat == 5 ? Production.DefenseFactory
                                                                : Production.BuildingFactory;
    case RTTI_UNITTYPE:
    default:
        return type->Naval ? Production.NavalFactory : Production.UnitFactory;
    }
}

// game.exe 0x004EB580
FactoryClass *HouseClass::Factory_Of(TechnoTypeClass const *type) const
{
    return const_cast<HouseClass *>(this)->Factory_Slot(type);
}

// game.exe 0x004E5E30
int HouseClass::Begin_Production(int rtti, int id, bool naval, bool from_queue)
{
    TechnoTypeClass *type = Techno_Type_Of(rtti, id);
    if (type == 0)
        return 0;
    // 0x004EB810: the house's "started production" flags (+0x52FC..;
    // the AI's, m5.5).
    if (Who_Can_Build(type, true, true) == 0 &&
        (!from_queue || Who_Can_Build(type, false, true) == 0)) {
        RA2Log("Request to Begin_Production of '%s' was rejected. No-one can build.", type->ID);
        return 3;
    }
    FactoryClass *&slot = Factory_Slot(type);
    if (slot == 0) {
        slot = new FactoryClass;
        slot->House = this;
    }
    FactoryClass *factory = slot;
    if (factory->Rate != 0 && !factory->IsSuspended && type->What_Am_I() == RTTI_BUILDINGTYPE) {
        RA2Log("Request to Begin_Production of '%s' was rejected. Cannot queue buildings.",
               type->ID);
        return 0;
    }
    bool resume = factory->IsSuspended && factory->Object != 0 &&
                  factory->Object->Techno_Type_Class() == type;
    if (!resume) {
        if (!factory->Demand_Production(type, this, from_queue)) {
            RA2Log("Request to Begin_Production of '%s' was rejected. Factory was unable to "
                   "create the requested object.", type->ID);
            if (factory->Queue.Count() == 0 && factory->Object == 0) {
                slot = 0;
                factory->House = 0;
                delete factory;
            }
            return 0;
        }
    }
    if (factory->Queue.Count() != 0 && !from_queue && !resume) {
        if (this == PlayerPtr)
            Map.Repaint_Strip(type);
    }
    factory->Start();
    // The multiplayer build-off (a human's head start in the stage,
    // 0x004E61E0) is not ported.
    if (this == PlayerPtr)
        Map.Factory_Link(factory, type);
    (void)naval;
    return 1;
}

// game.exe 0x004E63F0
int HouseClass::Suspend_Production(int rtti, int id, bool naval)
{
    (void)naval;
    TechnoTypeClass *type = Techno_Type_Of(rtti, id);
    if (type == 0)
        return 0;
    FactoryClass *factory = Factory_Slot(type);
    if (factory == 0)
        return 0;
    factory->Suspend(true);
    if (this == PlayerPtr)
        Map.Repaint_Strip(type);
    return 1;
}

// game.exe 0x004E64F0
int HouseClass::Abandon_Production(int rtti, int id, bool naval)
{
    (void)naval;
    TechnoTypeClass *type = Techno_Type_Of(rtti, id);
    if (type == 0)
        return 0;
    FactoryClass *&slot = Factory_Slot(type);
    FactoryClass *factory = slot;
    if (factory == 0)
        return 0;
    // A queued one goes first (buildings are never queued).
    if (factory->Queue.Count() > 0 && type->What_Am_I() != RTTI_BUILDINGTYPE) {
        if (factory->Object == 0 || factory->Object->Techno_Type_Class() != type ||
            factory->Is_Queued(type)) {
            if (factory->Remove_From_Queue(type)) {
                if (this == PlayerPtr)
                    Map.Repaint_Strip(type);
                return 1;
            }
        }
    }
    if (factory->Object != 0 && factory->Object->Techno_Type_Class() != type)
        return 0;
    if (this == PlayerPtr) {
        Map.Abandon_Link(type);
        if (type->What_Am_I() == RTTI_BUILDINGTYPE)
            Production.PendingType = -1;
    }
    factory->Abandon();
    if (factory->Queue.Count() != 0) {
        factory->Start_Next();
    } else {
        slot = 0;
        factory->House = 0;
        delete factory;
    }
    return 1;
}

// ---- campaign pass: 0x004E6950 calls Abandon_Production (0x004E64F0)
// with the PLACE event's id, -1: no queued object is removed and the
// factory's object is not compared; the factory resets and the queue's
// next object starts (0x004B9D70), else the factory goes. The port passed
// the placed type's index, which removed one queued object per finished
// one (of 20 queued conscripts one came out).
static void Abandon_Placed_Production(HouseClass *house, TechnoTypeClass const *type)
{
    FactoryClass *&slot = house->Factory_Slot(type);
    FactoryClass *factory = slot;
    if (factory == 0)
        return;
    if (house == PlayerPtr) {
        Map.Abandon_Link(type);
        if (type->What_Am_I() == RTTI_BUILDINGTYPE)
            house->Production.PendingType = -1;
    }
    factory->Abandon();
    if (factory->Queue.Count() != 0) {
        factory->Start_Next();
    } else {
        slot = 0;
        factory->House = 0;
        delete factory;
    }
}
// ---- end ----

// game.exe 0x004E6950
int HouseClass::Place_Object(int rtti, CellStruct const &cell, bool naval)
{
    TechnoTypeClass *type = Techno_Type_Of(rtti, -1);
    // The exe finds the factory by kind: the event's RTTI names it.
    FactoryClass *factory = 0;
    switch (rtti) {
    case RTTI_UNIT:
    case RTTI_UNITTYPE:
        factory = naval ? Production.NavalFactory : Production.UnitFactory;
        break;
    case RTTI_AIRCRAFT:
    case RTTI_AIRCRAFTTYPE:
        factory = Production.AircraftFactory;
        break;
    case RTTI_INFANTRY:
    case RTTI_INFANTRYTYPE:
        factory = Production.InfantryFactory;
        break;
    case RTTI_BUILDING:
    case RTTI_BUILDINGTYPE:
        // The defense factory when its object is the one done.
        factory = Production.DefenseFactory != 0 && Production.DefenseFactory->Is_Done() &&
                          !(Production.BuildingFactory != 0 && Production.BuildingFactory->Is_Done())
                      ? Production.DefenseFactory
                      : Production.BuildingFactory;
        break;
    default:
        break;
    }
    (void)type;
    if (factory == 0 || !factory->Is_Done() || factory->Object == 0)
        return 0;
    TechnoClass *object = factory->Object;
    TechnoTypeClass const *otype = object->Techno_Type_Class();
    int id = Techno_Type_Index(otype);
    if (cell.X != -1 || cell.Y != -1) {
        // A building at `cell`.
        BuildingClass *builder = Who_Can_Build(otype, false, false);
        if (builder == 0)
            return 0;
        if (!object->Unlimbo(Cell_Coord(cell), 0)) {
            RA2Log("m5.4: %s cannot be placed at %d,%d", object->Name(), cell.X, cell.Y);
            if (this == PlayerPtr)
                EVA_Speak("EVA_CannotDeployHere");  // m6.2: 0x004E6BD4
            return 0;
        }
        factory->Completed();
        LastBuiltBuilding = id;
        Abandon_Placed_Production(this, otype);  // campaign pass (was Abandon_Production(.., id, ..))
        if (this == PlayerPtr)
            Production.PendingType = -1;
        RA2Log("m5.4: %s placed at %d,%d at frame %d", object->Name(), cell.X, cell.Y,
               Production_Frame());
        return 1;
    }
    BuildingClass *builder = Who_Can_Build(otype, false, false);
    if (builder == 0 || builder->Exit_Object(object) == 0) {
        RA2Log("Failed to exit object from factory - deleting object.");
        return 0;
    }
    // m6.2: 0x004E6E3E..0x004E6E99: the current player's house hears
    // "unit ready" when the radar event (type 6 at the object, 0x0063B5B0)
    // is new; RadarEventClass is not ported, so every unit speaks (the
    // exe stays quiet while an earlier type-6 event within 2 cells lives).
    if (Vox_Is_Current_Player(this))
        EVA_Speak("EVA_UnitReady");
    switch (otype->What_Am_I()) {
    case RTTI_UNITTYPE:
        LastBuiltUnit = id;
        break;
    case RTTI_INFANTRYTYPE:
        LastBuiltInfantry = id;
        break;
    case RTTI_AIRCRAFTTYPE:
        LastBuiltAircraft = id;
        break;
    default:
        break;
    }
    factory->Completed();
    Abandon_Placed_Production(this, otype);  // campaign pass (was Abandon_Production(.., id, ..))
    return 1;
}

// game.exe 0x004E8330
double HouseClass::Power_Fraction(void) const
{
    if (Production.PowerDrain <= Production.PowerOutput || Production.PowerDrain == 0)
        return 1.0;
    if (Production.PowerOutput == 0)
        return 0.0;
    return (double)Production.PowerOutput / (double)Production.PowerDrain;
}

// game.exe 0x004F2CC0
void HouseClass::Recalc_Power(void)
{
    int output = 0;
    int drain = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        // The exe tests +0x74 and +0x76. In a campaign it also skips the
        // undiscovered (+0x373) buildings of a human or player-controlled
        // house; not kept: the port never sets +0x373 (docs/findings.md
        // "Power at low output").
        if (b->House != this || b->IsInLimbo || !b->IsActive)
            continue;
        output += b->Power_Output();
        drain += b->Power_Drain();
    }
    // The spy's blackout (+0x1EC): no output while the timer runs.
    if (BlackoutTimer.Remaining() != 0)
        output = 0;
    Production.PowerOutput = output;
    Production.PowerDrain = drain;
    // 0x0044FA40 (the buildings' power anims) and the factories' rates
    // (0x004B9EB0).
    for (int i = 0; i < Factories.Count(); i++)
        if (Factories[i]->House == this)
            Factories[i]->Update_Rate();
    bool low = Power_Fraction() < 1.0;
    if (low != Production.WasLowPower) {
        // 0x004F4B20: the "low power" voice and the sidebar's state.
        Production.WasLowPower = low;
        // m5.8: the voice (the exe's 0x004E48D6 repeats it on a timer
        // in HouseClass::AI; the port speaks once per drop).
        if (low && this == PlayerPtr)
            EVA_Speak("EVA_LowPower");
        if (this == PlayerPtr)
            RA2Log("m5.4: %s power %s (output %d, drain %d)", IniName, low ? "low" : "ok", output,
                   drain);
    }
    Production.IsPowerChanged = true;
    House_Update_Supers_Power(this);  // m5.9: 0x004F2CC0 ends with 0x004F4B20
}

// game.exe 0x004F5800
void HouseClass::Power_Blackout(int frames)
{
    Production.IsRecalcNeeded = true;
    BlackoutTimer.Set(frames);
}

// game.exe 0x004F3170
void HouseClass::Update_Factories_Queues(void)
{
    FactoryClass **slots[6] = {&Production.AircraftFactory, &Production.InfantryFactory,
                               &Production.UnitFactory, &Production.NavalFactory,
                               &Production.BuildingFactory, &Production.DefenseFactory};
    for (int s = 0; s < 6; s++) {
        FactoryClass *factory = *slots[s];
        if (factory == 0)
            continue;
        for (int q = factory->Queue.Count() - 1; q >= 0; q--)
            if (Can_Build(factory->Queue[q], false, true) == 0)
                factory->Remove_From_Queue(factory->Queue[q]);
        if (factory->Object == 0)
            continue;
        TechnoTypeClass const *type = factory->Object->Techno_Type_Class();
        if (Can_Build(type, false, true) == 0) {
            Abandon_Production(type->What_Am_I(), Techno_Type_Index(type), type->Naval);
            continue;
        }
        if (Who_Can_Build(type, true, true) == 0) {
            factory->Suspend(false);
        } else if (factory->IsSuspended && !factory->IsManual) {
            factory->Start();
        }
    }
}

// House AI 0x004E4110's production part
void HouseClass::Production_AI(void)
{
    // m5.8: game.exe 0x004E4729 (HouseClass::AI): "insufficient funds"
    // when the speech timer ran out, the money is below 100 and the house
    // has a factory; then the timer gets SpeakDelay minutes.
    if (this == PlayerPtr && Frame >= Economy.FundsSpeakFrame && Available_Money() < 100) {
        bool factory = false;
        for (int i = 0; i < Buildings.Count() && !factory; i++) {
            BuildingClass const *b = Buildings[i];
            factory = b->House == this && !b->IsInLimbo && b->Type != 0 && b->Type->FactoryType != 0;
        }
        if (factory) {
            Read_Economy_Rules();
            EVA_Speak("EVA_InsufficientFunds");
            Economy.FundsSpeakFrame = Frame + Ftol_Int(EconomyRules.SpeakDelay * 900.0);
        }
    }
    // game.exe 0x004E411C (the start of HouseClass::AI): in the blackout's
    // last frame the timer is set to 0 and the power recounted.
    if (BlackoutTimer.Remaining() == 1) {
        BlackoutTimer.Set(0);
        Production.IsRecalcNeeded = true;
    }
    if (Production.IsRecalcNeeded) {
        Production.IsRecalcNeeded = false;
        Recalc_Power();
    }
    bool m59_recheck = Production.IsRecheckTechTree;  // m5.9
    if (Production.IsRecheckTechTree && this == PlayerPtr) {
        Production.IsRecheckTechTree = false;
        // Every active building's vtable +0x46C (0x00441EB0): the types its
        // factory makes into the sidebar; then the sidebar's recalc.
        for (int i = 0; i < Buildings.Count(); i++) {
            BuildingClass const *b = Buildings[i];
            if (b->House != this || b->IsInLimbo || b->Type == 0 || b->Type->FactoryType == 0)
                continue;
            Map.Add_Buildables(b);
        }
        Map.Recalc();
    } else {
        Production.IsRecheckTechTree = false;
    }
    // m5.9: 0x004E4E75, the end of HouseClass::AI: the supers' buildings
    // and power checked, new ones granted.
    if (m59_recheck) {
        House_Update_Supers_Power(this);
        House_Update_Supers_Grant(this);
    }
}
// --- end m5.4 ---

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic"; re/formats/save.md).

// game.exe 0x004E1680 (the load constructor: the vectors empty, the
// vtables; nothing registered, no anger nodes, no supers, no random draw).
HouseClass::HouseClass(NoInitClass const &x) :
    AbstractClass(x),
    ArrayIndex(-1),
    Type(0),
    IQ(2),
    TechLevel(1),
    Allies(0),
    IsDefeated(false),
    StartCredits(0),
    Side(-1),
    IsHuman(false),
    IsPlayerControl(false),
    Balance(0),
    AITimerStart(0),
    AITimerLength(0),
    AllyMask(0),
    ColorSchemeIndex(0),
    Color(-1),
    IsObserver(false)
{
    StartCoord = Make_Coord(0, 0, 0);
    memset(PlanningPaths, 0, sizeof(PlanningPaths));
    Init_Trigger_Fields();
    memset(IniName, 0, sizeof(IniName));
    memset(UIName, 0, sizeof(UIName));
}

// game.exe 0x004EDA60 / 0x004EE440 (the image part): the fields the port
// keeps, at the exe's offsets. The pointer vectors in the image (+0x38
// tags, +0x50.. buildings, +0x19C supers, +0x54F4 anger, +0x550C scouts,
// the BaseClass vectors) are rebuilt from the extras (Persist_Extra),
// as the exe's Load does; the 12 CounterClasses at +0x5420.. are not
// kept (the port counts the objects when asked).
void HouseClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.I32(0x30, ArrayIndex);
    image.Ptr(0x34, Type);
    image.I32(0xC8, IQ);
    image.Double(0xD0, Handicap.Firepower);
    image.Double(0xD8, Handicap.Groundspeed);
    image.Double(0xE0, Handicap.Airspeed);
    image.Double(0xE8, Handicap.Armor);
    image.Double(0xF0, Handicap.ROF);
    image.Double(0xF8, Handicap.Cost);
    image.Double(0x100, Handicap.BuildTime);
    image.Double(0x108, Handicap.RepairDelay);
    image.Double(0x110, Handicap.BuildDelay);
    image.I32(0x118, IQLevel);
    image.I32(0x11C, TechLevel);
    image.U32(0x120, Allies);
    image.I32(0x124, StartCredits);
    image.I32(0x128, Edge);
    image.I32(0x12C, AIData.Mode);
    image.I32(0x130, Side);
    image.Bool(0x134, IsHuman);
    image.Bool(0x135, IsPlayerControl);
    image.Bool(0x136, ProductionStarted);
    image.Bool(0x137, AutocreateAllowed);
    image.Bool(0x138, AIData.NodeLogic);
    image.Bool(0x139, AIData.BaseSearch);
    image.Bool(0x13A, AITriggersActive);
    image.Bool(0x13B, AIData.AutoBaseBuilding);
    image.Bool(0x13C, IsDiscovered);
    image.Bool(0x13D, IsDefeated);
    image.Bool(0x13E, Victory.IsToDie);
    image.Bool(0x13F, Victory.IsToWin);
    image.Bool(0x140, Victory.IsToLose);
    image.Bool(0x141, CiviliansEvacuated);
    image.Bool(0x144, Production.IsRecheckTechTree);
    for (int i = 0; i < 12; i++)
        image.Ptr(0x158 + 4 * i, PlanningPaths[i]);
    image.Bool(0x188, IsMapRevealed);
    image.Bool(0x189, Economy.NoOreLeft);
    image.Bool(0x18B, IsThieved);
    image.Bool(0x204, Side1TechInfiltrated);   // Phase 7 m7.4 (spies)
    image.Bool(0x205, Side0TechInfiltrated);
    image.Bool(0x206, BarracksInfiltrated);
    image.Bool(0x207, WarFactoryInfiltrated);
    image.I32(0x194, IQLevel2);
    image.I32(0x198, AIData.AIMode);
    image.I32(0x1B4, LastBuiltBuilding);
    image.I32(0x1B8, LastBuiltInfantry);
    image.I32(0x1BC, LastBuiltUnit);
    image.I32(0x1C0, LastBuiltAircraft);
    image.I32(0x1C4, AllowWinBlockers);
    image.I32(0x1E0, Victory.BorrowedStart);  // CDTimerClass: start, -, left
    image.I32(0x1E8, Victory.BorrowedLeft);
    image.I32(0x1EC, BlackoutTimer.StartFrame);  // CDTimerClass: start, -, left
    image.I32(0x1F4, BlackoutTimer.TimeLeft);
    image.I32(0x21C, Production.CreditsSpent);
    image.I32(0x228, CurrentUnitCount);
    image.I32(0x22C, CurrentNavalCount);
    image.I32(0x230, CurrentBuildingCount);
    image.I32(0x234, CurrentInfantryCount);
    image.I32(0x238, CurrentAircraftCount);
    image.I32(0x24C, Balance);
    image.I32(0x52D0, Production.PowerOutput);
    image.I32(0x52D4, Production.PowerDrain);
    image.Ptr(0x52D8, Production.AircraftFactory);
    image.Ptr(0x52DC, Production.InfantryFactory);
    image.Ptr(0x52E0, Production.UnitFactory);
    image.Ptr(0x52E4, Production.NavalFactory);
    image.Ptr(0x52E8, Production.BuildingFactory);
    image.Ptr(0x52F8, Production.DefenseFactory);
    image.I32(0x5360, DestroyedUnits);
    image.I32(0x53B4, DestroyedBuildings);
    image.Coord(0x53BC, StartCoord);
    image.I32(0x5408, AIData.LastAttackFrame);
    image.I32(0x5418, Economy.Harvested);
    image.I32(0x54E0, AITimerStart);
    image.I32(0x54E8, AITimerLength);
    image.I32(0x54F0, AIData.EnemyHouse);
    image.I32(0x5524, AIData.ExpertTimerStart);
    image.I32(0x552C, AIData.ExpertTimerLength);
    image.I32(0x5530, AIData.EnemyTimerStart);
    image.I32(0x5538, AIData.EnemyTimerLength);
    image.I32(0x553C, AIData.BuildStructure);
    image.I32(0x5540, AIData.BuildUnit);
    image.I32(0x5544, AIData.BuildInfantry);
    image.I32(0x5548, AIData.BuildAircraft);
    image.I32(0x554C, RatioAITriggerTeam);
    image.I32(0x5550, RatioTeamAircraft);
    image.I32(0x5554, RatioTeamInfantry);
    image.I32(0x5558, RatioTeamUnits);
    image.I32(0x555C, BaseDefenseTeams);
    // BaseClass +0x55F0: Center +0x50 (the extras repeat its 0x78 bytes;
    // the exe's BaseClass::Load takes those) and the owner +0x74.
    image.Cell(0x5640, AIData.BaseCenter);
    if (!image.Loading)
        image.Put32(0x5664, Swizzle_Id(this));
    image.Bool(0x5668, Production.IsRecalcNeeded);
    image.Bool(0x5669, Production.IsPowerChanged);
    image.U32(0x5674, AllyMask);
    image.I32(0x5684, AIData.TeamTimerStart);
    image.I32(0x568C, AIData.TeamTimerLength);
    // +0x56C0 a CDTimerClass (start, -, left); the port keeps its end frame.
    if (image.Loading) {
        int start = (int)image.Get32(0x56C0);
        int left = (int)image.Get32(0x56C8);
        Economy.FundsSpeakFrame = start == -1 ? Frame + left : start + left;
    } else {
        image.Put32(0x56C0, (unsigned)Economy.FundsSpeakFrame);
        image.Put32(0x56C8, 0);
    }
    image.Bytes(0x15EE0, IniName, 0x15);
    IniName[0x14] = 0;
    image.WString(0x15F16, UIName, 0x15);
    UIName[0x14] = 0;
    image.I32(0x15F40, ColorSchemeIndex);
}

// game.exe 0x004EDA60 / 0x004EE440 (the extras, in the exe's order).
bool HouseClass::Persist_Extra(PersistStream &stream)
{
    // BaseClass::Save 0x0042C8E0 / Load 0x0042C6A0: the object's 0x78
    // bytes (vtable, the vectors' headers, PercentBuilt +0x1C, Center
    // +0x50, Owner +0x74), then the nodes (16 bytes: type, cell, the
    // rebuild flag at +8, the attempts at +0xC), Cells_24 (the base area's
    // border cells, the port's BaseCells) and Cells_38 (not kept).
    unsigned char base[0x78];
    memset(base, 0, sizeof(base));
    if (!stream.Loading) {
        base[0x50] = (unsigned char)AIData.BaseCenter.X;
        base[0x51] = (unsigned char)((unsigned short)AIData.BaseCenter.X >> 8);
        base[0x52] = (unsigned char)AIData.BaseCenter.Y;
        base[0x53] = (unsigned char)((unsigned short)AIData.BaseCenter.Y >> 8);
        unsigned id = Swizzle_Id(this);
        for (int i = 0; i < 4; i++)
            base[0x74 + i] = (unsigned char)(id >> (8 * i));
    }
    if (!stream.Bytes(base, sizeof(base)))
        return false;
    if (stream.Loading) {
        AIData.BaseCenter.X = (short)(base[0x50] | (base[0x51] << 8));
        AIData.BaseCenter.Y = (short)(base[0x52] | (base[0x53] << 8));
    }
    int count = AIData.Nodes.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        AIData.Nodes.Clear();
        if (count < 0 || count > 0x10000) {
            stream.Failed = true;
            return false;
        }
    }
    for (int i = 0; i < count; i++) {
        BaseNodeStruct node;
        memset(&node, 0, sizeof(node));
        if (!stream.Loading)
            node = AIData.Nodes[i];
        unsigned char rebuild = node.Rebuild ? 1 : 0;
        unsigned char pad[3] = {0, 0, 0};
        stream.I32(node.Type);
        stream.I16(node.Cell.X);
        stream.I16(node.Cell.Y);
        stream.U8(rebuild);
        stream.Bytes(pad, 3);
        stream.I32(node.Attempts);
        if (stream.Failed)
            return false;
        if (stream.Loading) {
            node.Rebuild = rebuild != 0;
            AIData.Nodes.Add(node);
        }
    }
    count = AIData.BaseCells.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        AIData.BaseCells.Clear();
        if (count < 0 || count > 0x100000) {
            stream.Failed = true;
            return false;
        }
    }
    for (int i = 0; i < count; i++) {
        CellStruct cell;
        cell.X = 0;
        cell.Y = 0;
        if (!stream.Loading)
            cell = AIData.BaseCells[i];
        if (!stream.I16(cell.X) || !stream.I16(cell.Y))
            return false;
        if (stream.Loading)
            AIData.BaseCells.Add(cell);
    }
    Persist_Skip_Vector(stream, 4);  // Cells_38
    // The 12 CounterClasses (Save 0x00491DB0 / Load 0x00491E10: count +
    // count ints): owned, active and factory-produced types per kind.
    for (int i = 0; i < 12; i++) {
#if RA2_YURI
        // gamemd.exe's CounterClass::Save 0x0049FB70 writes its total
        // (+0x10) first.
        int total = 0;
        stream.I32(total);
#endif
        Persist_Skip_Vector(stream, 4);
    }
    if (stream.Failed)
        return false;
    // +0x19C the supers (the SuperClass objects follow in their own list).
    if (!Persist_Pointer_Vector(stream, SuperList))
        return false;
    // +0x38 the related tags (the port's House_Triggers list).
    if (!Persist_Pointer_Vector(stream, House_Triggers(this)))
        return false;
    // +0x54F4 the anger nodes (house, anger).
    count = AIData.AngerNodes.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        AIData.AngerNodes.Clear();
        if (count < 0 || count > 0x1000) {
            stream.Failed = true;
            return false;
        }
    }
    for (int i = 0; i < count; i++) {
        unsigned id = stream.Loading ? 0 : Swizzle_Id(AIData.AngerNodes[i].House);
        int anger = stream.Loading ? 0 : AIData.AngerNodes[i].Anger;
        if (!stream.U32(id) || !stream.I32(anger))
            return false;
        if (stream.Loading) {
            AngerStruct node;
            node.House = (HouseClass *)(size_t)id;
            node.Anger = anger;
            AIData.AngerNodes.Add(node);
        }
    }
    if (stream.Loading)
        for (int i = 0; i < count; i++)
            Swizzle_Request((void **)(void *)&AIData.AngerNodes[i].House);
    // +0x550C the scout nodes (house, bool; not used by the exe's AI).
    Persist_Skip_Vector(stream, 8);
    // +0x50 conyards, +0x68 buildings, +0x80 repair bays, +0x98 grinders,
    // +0xB0 absorbers (the port walks Buildings instead).
#if RA2_YURI
    // gamemd.exe 0x00504080: eleven building vectors (+0x54 .. +0x144),
    // then +0x170, whose items are written as the pointer and two shorts
    // of the item (8 bytes each).
    for (int i = 0; i < 11; i++)
        Persist_Skip_Vector(stream, 4);
    Persist_Skip_Vector(stream, 8);
#else
    for (int i = 0; i < 5; i++)
        Persist_Skip_Vector(stream, 4);
#endif
    // +0x56CC (gamemd.exe +0x57E0): an optional COM object (OleSaveToStream); 0 in every save
    // seen. Not ported: a save with one fails to load.
    unsigned flag = 0;
    if (!stream.U32(flag))
        return false;
    if (stream.Loading && flag != 0) {
        Persist_Log("house %s: the object at +0x56CC is not ported", IniName);
        stream.Failed = true;
        return false;
    }
    return !stream.Failed;
}

// The exe's Load-time state (the object was in Houses since its COM
// creation) and the port's caches.
void HouseClass::Persist_Loaded(void)
{
    if (Houses.Index_Of(this) < 0) {
        int at = Houses.Count();
        for (int i = 0; i < Houses.Count(); i++)
            if (Houses[i]->ArrayIndex > ArrayIndex) {
                at = i;
                break;
            }
        Houses.Insert(at, this);
    }
    if (IsPlayerControl)
        PlayerPtr = this;
    IsObserver = ObserverPtr == this;
    Color = -1;
    for (int i = 0; i < 8; i++)
        if (SessionSchemes[i] == ColorSchemeIndex)
            Color = i;
    for (int i = AIData.AngerNodes.Count() - 1; i >= 0; i--)
        if (AIData.AngerNodes[i].House == 0)
            AIData.AngerNodes.Delete(i);
    for (int i = SuperList.Count() - 1; i >= 0; i--)
        if (SuperList[i] == 0)
            SuperList.Delete(i);
    TypeList<TagClass *> &tags = House_Triggers(this);
    for (int i = tags.Count() - 1; i >= 0; i--)
        if (tags[i] == 0)
            tags.Delete(i);
    AIData.HasBaseCenter = AIData.BaseCenter.X != 0 || AIData.BaseCenter.Y != 0;
    Production.WasLowPower = Power_Fraction() < 1.0;
}

PERSIST_FACTORY(HouseClass, RTTI_HOUSE);
