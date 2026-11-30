// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TargetClass of game.exe 1.006 (see Target.h; the exe's functions sit in
// TagType.cpp's neighbourhood, 0x006B54A0 .. 0x006B6470). Phase 5 m5.1.

#include "Target.h"

#include "Building.h"
#include "Cell.h"
#include "Mouse.h"
#include "Object.h"
#include "Techno.h"

bool Is_Object_RTTI(RTTIType rtti)
{
    switch (rtti) {
    case RTTI_UNIT:
    case RTTI_AIRCRAFT:
    case RTTI_ANIM:
    case RTTI_BUILDING:
    case RTTI_BULLET:
    case RTTI_INFANTRY:
    case RTTI_OVERLAY:
    case RTTI_PARTICLE:
    case RTTI_PARTICLESYSTEM:
    case RTTI_SMUDGE:
    case RTTI_TERRAIN:
    case RTTI_VOXELANIM:
    case RTTI_WAVE:
        return true;
    default:
        return false;
    }
}

// game.exe 0x006B54A0
TargetClass::TargetClass(AbstractClass const *object) :
    ID(0),
    RTTI(RTTI_NONE)
{
    if (object == 0)
        return;
    if (object->What_Am_I() == RTTI_CELL) {
        CellClass const *cell = static_cast<CellClass const *>(object);
        RTTI = RTTI_CELL;
        ID = (long)cell->MapCoords.X + (long)cell->MapCoords.Y * 1000;
        return;
    }
    RTTI = RTTI_ABSTRACT;
    ID = object->UniqueID;
}

CellClass *TargetClass::As_Cell(void) const
{
    if (RTTI != RTTI_CELL)
        return 0;
    return Map[Make_Cell((short)(ID % 1000), (short)(ID / 1000))];
}

// game.exe 0x006B5810
AbstractClass *TargetClass::As_Abstract(void) const
{
    if (RTTI == RTTI_CELL)
        return As_Cell();
    if (RTTI != RTTI_ABSTRACT)
        return 0;
    return Unique_ID_Find(ID);
}

// game.exe 0x006B5910
TechnoClass *TargetClass::As_Techno(void) const
{
    if (RTTI != RTTI_ABSTRACT)
        return 0;
    AbstractClass *object = Unique_ID_Find(ID);
    if (object == 0 || !Is_Techno_RTTI(object->What_Am_I()))
        return 0;
    return static_cast<TechnoClass *>(object);
}

// game.exe 0x006B59E0
ObjectClass *TargetClass::As_Object(void) const
{
    if (RTTI != RTTI_ABSTRACT)
        return 0;
    AbstractClass *object = Unique_ID_Find(ID);
    if (object == 0 || !Is_Object_RTTI(object->What_Am_I()))
        return 0;
    return static_cast<ObjectClass *>(object);
}

// game.exe 0x006B6470
BuildingClass *TargetClass::As_Building(void) const
{
    if (RTTI != RTTI_ABSTRACT)
        return 0;
    AbstractClass *object = Unique_ID_Find(ID);
    if (object == 0 || object->What_Am_I() != RTTI_BUILDING)
        return 0;
    return static_cast<BuildingClass *>(object);
}
