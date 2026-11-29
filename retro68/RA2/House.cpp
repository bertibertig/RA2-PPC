// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseClass of game.exe 1.006 (House.CPP; see House.h).

#include "House.h"

#include <string.h>

#include <windows.h>

#include "Externs.h"
#include "Hdata.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Side.h"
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
