// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TargetClass of game.exe 1.006 (5 bytes in the events: a dword ID and an
// RTTI byte; xTargetClass in the Westwood code base). A cell is RTTI_CELL
// with the ID x + y * 1000; every other object is RTTI_ABSTRACT (0x34)
// with its UniqueID, found again through the unique ID table
// (Abstract.h). An empty target is ID 0, RTTI 0. Phase 5 m5.1.

#ifndef RA2_TARGET_H
#define RA2_TARGET_H

#include "Abstract.h"

class ObjectClass;
class TechnoClass;
class CellClass;
class BuildingClass;

class TargetClass
{
public:
    TargetClass(void) : ID(0), RTTI(RTTI_NONE) {}
    // game.exe 0x006B54A0
    explicit TargetClass(AbstractClass const *object);

    // game.exe 0x006B5810: the cell or the object (dynamic_cast to
    // AbstractClass), 0 for an unknown ID.
    AbstractClass *As_Abstract(void) const;
    // game.exe 0x006B5910: the object when it is a techno.
    TechnoClass *As_Techno(void) const;
    // game.exe 0x006B59E0: the object when it is an ObjectClass.
    ObjectClass *As_Object(void) const;
    // game.exe 0x006B6470: the object when it is a building.
    BuildingClass *As_Building(void) const;
    // The cell of an RTTI_CELL target.
    CellClass *As_Cell(void) const;

    bool Is_Valid(void) const { return RTTI != RTTI_NONE; }

    long ID;              // +0
    unsigned char RTTI;   // +4
};

// The RTTI kinds that are technos (the exe's dynamic_cast to TechnoClass).
inline bool Is_Techno_RTTI(RTTIType rtti)
{
    return rtti == RTTI_UNIT || rtti == RTTI_AIRCRAFT || rtti == RTTI_BUILDING
           || rtti == RTTI_INFANTRY;
}
// ... and the ones that are ObjectClasses.
bool Is_Object_RTTI(RTTIType rtti);

#endif
