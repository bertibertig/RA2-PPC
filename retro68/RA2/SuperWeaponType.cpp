// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SuperWeaponTypeClass of game.exe 1.006 (file name inferred; see Type.h).

#include "Type.h"

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Mixfile.h"
#include "Persist.h"  // Phase 7

TypeList<SuperWeaponTypeClass *> SuperWeaponTypeClass::Array;  // 0x00A4033C

namespace {

// 0x007F6648: the Type=/PreDependent= names (the value is the index).
// Yuri's Revenge (gamemd.exe 0x008425C0, 12 names) adds five kinds.
char const *const SuperNames[] = {"MultiMissile", "IronCurtain", "LightningStorm", "ChronoSphere",
                                  "ChronoWarp", "ParaDrop", "AmerParaDrop"
#if RA2_YURI
                                  , "PsychicDominator", "SpyPlane", "GeneticConverter", "ForceShield",
                                  "PsychicReveal"
#endif
};

int Super_Index(char const *name, int defvalue)
{
    if (name[0] == 0)
        return defvalue;
    for (unsigned i = 0; i < sizeof(SuperNames) / sizeof(SuperNames[0]); i++)
        if (_stricmp(SuperNames[i], name) == 0)
            return (int)i;
    return defvalue;
}

} // namespace

// game.exe 0x0069F000
SuperWeaponTypeClass::SuperWeaponTypeClass(char const *name) :
    AbstractTypeClass(name),
    WeaponType(0),
    RechargeTime(4500),
    Type(-1),
    SidebarImage(0),
    AuxBuilding(0),
    UseChargeDrain(false),
    IsPowered(true),
    DisableableFromShell(false),
    PreClick(false),
    PostClick(false),
    PreDependent(-1),
    ShowTimer(false),
    ManualControl(false),
    Action(0)  // m5.9
#if RA2_YURI
    , SpecialSound(-1), StartSound(-1), AIDefendAgainst(false), FlashSidebarTabFrames(-1),
    Range(0.0f), LineMultiplier(0)
#endif
{
    Copy_Type_Name(SidebarImageFile, ID, sizeof(SidebarImageFile));
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x0069F8C0
SuperWeaponTypeClass::~SuperWeaponTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
SuperWeaponTypeClass::SuperWeaponTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(SuperWeaponTypeClass, RTTI_SUPERWEAPONTYPE, SuperWeaponTypeClass::Array);
// (Load 0x0069F230 / Save 0x0069F300: nothing after the image.)
// ---- end Phase 7 ----

// game.exe 0x0069F450; gamemd.exe 0x006CEA20 (RA2_YURI: the entries
// Yuri's Revenge added)
bool SuperWeaponTypeClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;

    char buffer[0x100];
    if (ini.Get_String(ID, "WeaponType", "", buffer, 0x80) != 0)
        WeaponType = WeaponTypeClass::Find_Or_Make(buffer);
    IsPowered = ini.Get_Bool(ID, "IsPowered", IsPowered);
    DisableableFromShell = ini.Get_Bool(ID, "DisableableFromShell", DisableableFromShell);
#if RA2_YURI
    FlashSidebarTabFrames = ini.Get_Int(ID, "FlashSidebarTabFrames", FlashSidebarTabFrames);
    AIDefendAgainst = ini.Get_Bool(ID, "AIDefendAgainst", AIDefendAgainst);
#endif
    PreClick = ini.Get_Bool(ID, "PreClick", PreClick);
    PostClick = ini.Get_Bool(ID, "PostClick", PostClick);
    ShowTimer = ini.Get_Bool(ID, "ShowTimer", ShowTimer);
#if RA2_YURI
    // An unknown sound name keeps the old value (0x006CEB96).
    SpecialSound = Read_Sound(ini, ID, "SpecialSound", SpecialSound);
    StartSound = Read_Sound(ini, ID, "StartSound", StartSound);
    Range = (float)ini.Get_Double(ID, "Range", (double)Range);
    LineMultiplier = ini.Get_Int(ID, "LineMultiplier", LineMultiplier);
#endif
    ini.Get_String(ID, "Type", "", buffer, 0x28);
    Type = Super_Index(buffer, Type);
    ini.Get_String(ID, "PreDependent", "", buffer, 0x28);
    PreDependent = Super_Index(buffer, PreDependent);
    if (ini.Get_String(ID, "AuxBuilding", "", buffer, 0x80) != 0)
        AuxBuilding = BuildingTypeClass::Find_Or_Make(buffer);
    UseChargeDrain = ini.Get_Bool(ID, "UseChargeDrain", UseChargeDrain);
    ManualControl = ini.Get_Bool(ID, "ManualControl", ManualControl);
    // m5.9: Action= (0x0046A3A0 looks the name up in the action names;
    // every RA2 superweapon has one).
    {
        char action[0x20];
        if (ini.Get_String(ID, "Action", "", action, sizeof(action)) > 0)
            Action = _stricmp(action, "none") != 0 ? 1 : 0;
    }
    double minutes = ini.Get_Double(ID, "RechargeTime", 0.0);
    if (minutes != 0.0)
        RechargeTime = (int)(minutes * 900.0f);
    if (ini.Get_String(ID, "SidebarImage", SidebarImageFile, buffer, sizeof(buffer)) != 0)
        Copy_Type_Name(SidebarImageFile, buffer, 0x19);
    SidebarImage = Retrieve_Shape(SidebarImageFile);
    if (SidebarImage == 0)
        SidebarImage = (SHPStruct const *)MixFileClass::Retrieve("XXICON.SHP");
    return true;
}
