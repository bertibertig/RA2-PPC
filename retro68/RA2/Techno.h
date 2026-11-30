// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TechnoClass of game.exe 1.006 (Techno.CPP; the base of units,
// infantry, buildings and aircraft): owner, facings, sight. Techno.cpp
// holds TechnoTypeClass (Type.h) as well, as in the exe.

#ifndef RA2_TECHNO_H
#define RA2_TECHNO_H

#include "Facing.h"
#include "Radio.h"

class TechnoClass : public RadioClass
{
public:
    // game.exe 0x006C0CD0 (the shared part of the techno constructors):
    // the owner; one Scen.Random() draw, its low 16 bits kept at +0x320.
    explicit TechnoClass(HouseClass *house);
    virtual ~TechnoClass(void);

    virtual HouseClass *Owner(void) const { return House; }
    virtual bool Is_Techno(void) const { return true; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const = 0;
    virtual ObjectTypeClass const *Class_Of(void) const;

    // vtable +0xD4 (game.exe 0x006C4610): ObjectClass::Unlimbo, then the
    // sight (Look), the facings (dir << 8; the turret too) and idle mode.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x418 (Look, inferred name): the owner sees the cells
    // within Sight= (Map.Sight_From); the range is kept at +0x1F4.
    virtual void Look(void);
    // vtable +0x414 (Enter_Idle_Mode, inferred name; the [Units] reader
    // calls it for computer houses): the mission at rest (Guard).
    virtual void Enter_Idle_Mode(bool initial);

    // m5.6: the destination the teams give (vtable +0x410, Assign_Destination
    // (AbstractClass *, bool); m5.2 moves the object there). The port's
    // cells are no AbstractClass: a cell destination comes through
    // Assign_Destination_Cell. A 0 target clears the destination.
    virtual void Assign_Destination(AbstractClass *target, bool = true) { (void)target; }
    virtual void Assign_Destination_Cell(CellStruct const &cell, bool = true) { (void)cell; }
    // m5.6 end

    HouseClass *House;          // +0x1B4 the owner
    int Group;                  // +0x1AC [Units] group (-1)
    int LastSightRange;         // +0x1F4 the sight of the last Look
    unsigned short RandomValue; // +0x320 (the constructor's draw)
    bool IsWithinUsableArea;    // +0x32D (Unlimbo: the cell is in the map's local area)
    int Veterancy;              // [Units] veterancy (VeterancyStruct at +0x150 in the exe; percent here)
    FacingClass PrimaryFacing;  // the body
    FacingClass TurretFacing;   // the turret (or the body again)
};

// The Scen.Random draws since the seed (the check mode tags every techno
// with its constructor's draw).
int Random_Draws(void);

#endif
