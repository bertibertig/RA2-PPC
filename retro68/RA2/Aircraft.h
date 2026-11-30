// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AircraftClass of game.exe 1.006 (Aircraft.cpp) and the aircraft vector.
// Map aircraft stand on the ground at rest (the flight follows with the
// locomotors).

#ifndef RA2_AIRCRAFT_H
#define RA2_AIRCRAFT_H

#include "Foot.h"
#include "Typelist.h"

class AircraftTypeClass;
class CCINIClass;

class AircraftClass : public FootClass
{
public:
    // game.exe 0x00413A40: in limbo, in the aircraft vector.
    AircraftClass(AircraftTypeClass *type, HouseClass *house);
    virtual ~AircraftClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_AIRCRAFT; }
    virtual int Size_Of(void) const { return 0x5C0; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const;
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);

    // game.exe 0x0041A840 (AircraftClass::Read_INI, inferred name):
    // [Aircraft] "house,type,strength,x,y,facing,mission,tag,veterancy,
    // group,autocreateno,autocreateyes".
    static void Read_INI(CCINIClass &ini);

    AircraftTypeClass *Type;
    // ---- m5.7-rocket ----
    bool IsKamikaze;  // +0x5B2 a launched missile (KamikazeControl, SpawnManager.cpp)
    // ---- end ----
};

// Every aircraft (the exe's AircraftClass vector).
extern TypeList<AircraftClass *> Aircraft;

#endif
