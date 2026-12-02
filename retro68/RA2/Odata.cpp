// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// OverlayTypeClass of game.exe 1.006 (Odata.cpp; see Type.h).

#include "Type.h"

#include <stdio.h>

#include "Ccini.h"
#include "Externs.h"
#include "Mixfile.h"
#include "Persist.h"  // Phase 7

TypeList<OverlayTypeClass *> OverlayTypeClass::Array;  // 0x00A35DEC

// game.exe 0x005DC5A0
OverlayTypeClass::OverlayTypeClass(char const *name) :
    ObjectTypeClass(name),
    Land(0),
    CellAnim(0),
    DamageLevels(1),
    OverlayStrength(1),
    Wall(false),
    Tiberium(false),
    Crate(false),
    CrateTrigger(false),
    NoUseTileLandType(true),
    IsVeinholeMonster(false),
    IsVeins(false),
    DemandLoad(false),
    Explodes(false),
    ChainReaction(false),
    Overrides(false),
    DrawFlat(true),
    IsRubble(false),
    IsARock(false)
{
    RadarInvisible = true;
    Insignificant = true;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x005DD290
OverlayTypeClass::~OverlayTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
OverlayTypeClass::OverlayTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(OverlayTypeClass, RTTI_OVERLAYTYPE, OverlayTypeClass::Array);
// (Load 0x005DCE10 / Save 0x005DCF10: nothing after the image.)
// ---- end Phase 7 ----

// game.exe 0x005DCAA0 (all of it)
bool OverlayTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;

    Land = ini.Get_LandType(ID, "Land", Land);
    OverlayStrength = ini.Get_Int(ID, "Strength", OverlayStrength);
    Wall = ini.Get_Bool(ID, "Wall", Wall);
    Tiberium = ini.Get_Bool(ID, "Tiberium", Tiberium);
    Crate = ini.Get_Bool(ID, "Crate", Crate);
    CrateTrigger = ini.Get_Bool(ID, "CrateTrigger", CrateTrigger);
    Explodes = ini.Get_Bool(ID, "Explodes", Explodes);
    Overrides = ini.Get_Bool(ID, "Overrides", Overrides);
    char buffer[0x80];
    if (ini.Get_String(ID, "CellAnim", "", buffer, sizeof(buffer)) != 0)
        CellAnim = AnimTypeClass::Find_Or_Make(buffer);

    CCINIClass &art = *ArtINI;
    DamageLevels = art.Get_Int(ImageFile, "DamageLevels", DamageLevels);
    DemandLoad = art.Get_Bool(ImageFile, "DemandLoad", DemandLoad);
    // Tiberium is wood-armoured, and Tiberium land unless Land= says else.
    if (Tiberium) {
        Armor = 6;
        if (Land == 0)
            Land = 5;
    }
    if (!Theater && !DemandLoad)
        Image = Retrieve_Shape(ImageFile);
    NoUseTileLandType = ini.Get_Bool(ID, "NoUseTileLandType", NoUseTileLandType);
    IsVeinholeMonster = ini.Get_Bool(ID, "IsVeinholeMonster", IsVeinholeMonster);
    IsVeins = ini.Get_Bool(ID, "IsVeins", IsVeins);
    ChainReaction = ini.Get_Bool(ID, "ChainReaction", ChainReaction);
    DrawFlat = ini.Get_Bool(ID, "DrawFlat", DrawFlat);
    IsARock = ini.Get_Bool(ID, "IsARock", IsARock);
    IsRubble = ini.Get_Bool(ID, "IsRubble", IsRubble);
    return true;
}

// game.exe 0x005DC960
void OverlayTypeClass::Init(TheaterType theater)
{
    if (theater == THEATER_NONE)
        return;
    for (int i = 0; i < Array.Count(); i++) {
        OverlayTypeClass *type = Array[i];
        if (type->DemandLoad) {
            if ((type->Theater || type->NewTheater) && type->Image != 0 && type->ImageAllocated) {
                delete[] (char *)type->Image;
                type->Image = 0;
                type->ImageAllocated = false;
            }
            continue;
        }
        char name[0x104];
        if (type->Theater) {
            snprintf(name, sizeof(name), "%s.%s", type->ImageFile, Theaters[theater].Suffix);
        } else if (type->NewTheater) {
            snprintf(name, sizeof(name), "%s.SHP", type->ImageFile);
            Theater_Name(name, theater);
        } else {
            continue;
        }
        type->Image = (SHPStruct const *)MixFileClass::Retrieve(name);
        if (type->Image == 0) {
            Generic_Name(name);
            type->Image = (SHPStruct const *)MixFileClass::Retrieve(name);
        }
    }
}
