// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseClass of game.exe 1.006 (House.CPP; see House.h).

#include "House.h"

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "ColorScheme.h"
#include "Externs.h"
#include "Hdata.h"
#include "Options.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Side.h"
#include "Stringtable.h"
#include "Techno.h"
#include "Trigger.h"
#include "Type.h"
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
    Init_Trigger_Fields();  // m5.6
    // The ID is the house type's name until the set-up names it.
    memset(IniName, 0, sizeof(IniName));
    memset(UIName, 0, sizeof(UIName));
    if (type != 0) {
        strncpy(IniName, type->ID, sizeof(IniName) - 1);
        // Only the sides 0 (Allies) and 1 (Soviets); -1 otherwise.
        Side = type->Side == 0 || type->Side == 1 ? type->Side : -1;
        for (int i = 0; i < 0x14 && type->UINameText != 0 && type->UINameText[i] != 0; i++)
            UIName[i] = type->UINameText[i];
    }
    ArrayIndex = Houses.Add(this);
    Allies |= 1u << (ArrayIndex & 0x1F);
    // 0x004E25EA: Scen.Random, scaled by Rules +0xD80 (AttackDelay).
    int delay = Scen.Random.Random_Ranged(0x1C2, 0x708);
    AITimerStart = 0;  // the frame counter 0x00A40D2C (0 while a scenario loads)
    AITimerLength = (int)((double)delay * Rule.AttackDelay);
}

HouseClass::~HouseClass(void)
{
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
    RatioAITriggerTeam = 0;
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
    RA2Log("Read_Scenario_Houses: %d houses; unported: the colours' light tint, the AI timers and "
           "the base nodes of 0x004EBBB0",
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
