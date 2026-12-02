// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseTypeClass of game.exe 1.006 (Hdata.cpp; see Hdata.h).

#include "Hdata.h"
#include "Persist.h"  // Phase 7

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Rules.h"
#include "Side.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<HouseTypeClass *> HouseTypeClass::Array;  // 0x00A35D0C

namespace {

// The multiplier keys of 0x004F9550, in order (floats at +0x100).
char const *const MultNames[HouseTypeClass::MULT_COUNT] = {
    "ArmorInfantryMult", "ArmorUnitsMult", "ArmorAircraftMult", "ArmorBuildingsMult",
    "ArmorDefensesMult", "CostInfantryMult", "CostUnitsMult", "CostAircraftMult",
    "CostBuildingsMult", "CostDefensesMult", "SpeedInfantryMult", "SpeedUnitsMult",
    "SpeedAircraftMult", "BuildTimeInfantryMult", "BuildTimeUnitsMult", "BuildTimeAircraftMult",
    "BuildTimeBuildingsMult", "BuildTimeDefensesMult", "IncomeMult",
};

template<class T>
void Read_Veterans(CCINIClass &ini, char const *section, char const *entry, TypeList<T *> &list)
{
    Read_Type_List(ini, section, entry, list);
}

} // namespace

// game.exe 0x004F90F0
HouseTypeClass::HouseTypeClass(char const *name) :
    AbstractTypeClass(name),
    Side(-1),
    Color(0),
    Firepower(1.0),
    Groundspeed(1.0),
    Airspeed(1.0),
    ArmorBias(1.0),
    ROF(1.0),
    CostBias(1.0),
    BuildTime(1.0),
    Prefix(0),
    Multiplay(false),
    MultiplayPassive(false),
    WallOwner(false),
    SmartAI(false)
{
    ParentCountry[0] = 0;
    Suffix[0] = 0;
    for (int i = 0; i < MULT_COUNT; i++)
        Mult[i] = 1.0f;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x004FA430
HouseTypeClass::~HouseTypeClass(void)
{
    Array.Remove(this);
}

// game.exe 0x004F9550
bool HouseTypeClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;

    char buffer[0x80];
    ini.Get_String(ID, "Suffix", "", buffer, 4);
    Copy_Type_Name(Suffix, buffer, sizeof(Suffix));
    ini.Get_String(ID, "ParentCountry", ID, buffer, 0x19);
    Copy_Type_Name(ParentCountry, buffer, sizeof(ParentCountry));
    // 0x00469F50: the colour by [Colors] name. The exe keeps the index
    // of the colour's ColorScheme (two schemes per [Colors] entry, the
    // one with the full shades); the port keeps the [Colors] index until
    // the colour schemes are ported.
    Color = Rule.Get_Color(ini, ID, "Color", Color);
    char prefix[2] = {Prefix, 0};
    ini.Get_String(ID, "Prefix", prefix, buffer, 2);
    Prefix = buffer[0];
    Firepower = ini.Get_Double(ID, "Firepower", Firepower);
    Groundspeed = ini.Get_Double(ID, "Groundspeed", Groundspeed);
    Airspeed = ini.Get_Double(ID, "Airspeed", Airspeed);
    ArmorBias = ini.Get_Double(ID, "Armor", ArmorBias);
    ROF = ini.Get_Double(ID, "ROF", ROF);
    CostBias = ini.Get_Double(ID, "Cost", CostBias);
    BuildTime = ini.Get_Double(ID, "BuildTime", BuildTime);
    Multiplay = ini.Get_Bool(ID, "Multiplay", Multiplay);
    MultiplayPassive = ini.Get_Bool(ID, "MultiplayPassive", MultiplayPassive);
    WallOwner = ini.Get_Bool(ID, "WallOwner", WallOwner);
    SmartAI = ini.Get_Bool(ID, "SmartAI", SmartAI);
    for (int i = 0; i < MULT_COUNT; i++)
        Mult[i] = (float)ini.Get_Double(ID, MultNames[i], Mult[i]);
    Read_Veterans(ini, ID, "VeteranInfantry", VeteranInfantry);
    Read_Veterans(ini, ID, "VeteranUnits", VeteranUnits);
    Read_Veterans(ini, ID, "VeteranAircraft", VeteranAircraft);
    // 0x0046AB30: Side= by name (SideClass::Find_Index 0x0067AF90).
    if (ini.Get_String(ID, "Side", "", buffer, sizeof(buffer)) != 0) {
        int side = SideClass::Find_Index(buffer);
        if (side != -1)
            Side = side;
    }
    return true;
}

HouseTypeClass *HouseTypeClass::Find(char const *name)
{
    return Type_Find(Array, name);
}

// game.exe 0x004F94D0
int HouseTypeClass::Find_Index(char const *name)
{
    if (name == 0)
        return -1;
    if (_stricmp(name, "<random>") == 0)
        return -2;
    return Type_Find_Index(Array, name);
}

// game.exe 0x004FA350
HouseTypeClass *HouseTypeClass::Find_Or_Make(char const *name)
{
    return Type_Find_Or_Make(Array, name);
}

int HouseTypeClass::Find_Or_Make_Index(char const *name)
{
    int index = Find_Index(name);
    if (index != -1)
        return index;
    HouseTypeClass *house = Find_Or_Make(name);
    return house != 0 ? house->ArrayIndex : -1;
}

// Part of game.exe 0x006437F0: [Countries] in the section's order, each
// name made once (HouseTypeClass::Find_Or_Make, 0x004FA350).
void Rules_Read_Countries(CCINIClass &ini)
{
    int count = ini.Entry_Count("Countries");
    for (int i = 0; i < count; i++) {
        char value[0x80];
        ini.Get_String("Countries", ini.Get_Entry("Countries", i), "", value, sizeof(value));
        if (value[0] != 0)
            HouseTypeClass::Find_Or_Make(value);
    }
}

void Read_House_Types(CCINIClass &ini)
{
    for (int i = 0; i < HouseTypeClass::Count(); i++)
        HouseTypeClass::Get(i)->Read_INI(ini);
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

#include "PersistVector.h"

HouseTypeClass::HouseTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    ArrayIndex(-1),
    Side(-1),
    Color(0)
{
    ParentCountry[0] = 0;
}

// game.exe 0x004F9F60 / 0x004FA150: the colour (+0xC0) is set by the game's
// set-up (Assign_Color_And_Money); the rest is the INI's.
void HouseTypeClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
    image.I32(0xC0, Color);
}

// The three veteran vectors (+0x14C, +0x168, +0x184; count + type
// pointers each), static: read and dropped, written from the port's lists.
bool HouseTypeClass::Persist_Extra(PersistStream &stream)
{
    if (stream.Loading) {
        for (int i = 0; i < 3; i++)
            Persist_Skip_Vector(stream, 4);
        return !stream.Failed;
    }
    return Persist_Pointer_Vector(stream, VeteranInfantry) && Persist_Pointer_Vector(stream, VeteranUnits)
           && Persist_Pointer_Vector(stream, VeteranAircraft);
}

PERSIST_TYPE_FACTORY(HouseTypeClass, RTTI_HOUSETYPE, HouseTypeClass::Array);
