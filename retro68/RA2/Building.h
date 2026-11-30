// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BuildingClass of game.exe 1.006 (Building.cpp; 0x5E0 bytes) and the
// building vector. A building's coordinate is the centre of the top-left
// cell of its foundation; it occupies Foundation width x height cells.

#ifndef RA2_BUILDING_H
#define RA2_BUILDING_H

#include "Techno.h"
#include "Typelist.h"

class BuildingTypeClass;
class CCINIClass;

class BuildingClass : public TechnoClass
{
public:
    // game.exe 0x00438CE0: in limbo, in the building vector.
    BuildingClass(BuildingTypeClass *type, HouseClass *house);
    virtual ~BuildingClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_BUILDING; }
    virtual int Size_Of(void) const { return 0x5E0; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const;
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;

    // vtable +0xB4 (BuildingClass): ObjectClass's
    // Sort_Y (game.exe 0x00445380), +0x20 for a type with +0x135F set
    // (not read by the port's type yet), -0x10 with +0x1351 (Gate).
    virtual int Sort_Y(void) const;
    // vtable +0x100: the foundation's cells.
    virtual CellStruct const *Occupy_List(void) const;
    // vtable +0x194 (the parts an empty map needs): any foundation cell
    // with an occupier or land the type cannot be built on.
    virtual MoveType Can_Enter_Cell(CellClass *cell, int facing = -1, int level = -1,
                                    CellClass *from = 0, bool flag = true);
    // Cell occupation bit 0x40 on every foundation cell.
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);
    virtual bool Mark(MarkType mark);
    // game.exe 0x00453C70 (vtable +0xA8): the top left corner of the
    // foundation, Coord - (128, 128).
    virtual CoordStruct Render_Coord(void) const;
    // game.exe 0x0043A5E0 (Objdraw.cpp)
    virtual void Draw_It(Point2D const &point, Rect const &clip);

    // game.exe 0x0044AB80 (BuildingClass::Read_INI, inferred name):
    // [Structures] "house,type,strength,x,y,facing,tag,sellable,rebuild,
    // powered,upgrades,spotlight,upgrade1,upgrade2,upgrade3,
    // airepairable,nominal" (the player's house's entries are skipped in
    // multiplayer games).
    static void Read_INI(CCINIClass &ini);

    // ---- Phase 5 m5.1 ----
    // vtable +0x5C (game.exe 0x0043C930, partial): Commence when ready,
    // TechnoClass::AI, Commence again. The power, the animations, the
    // upgrades, the repair and the factory parts are not ported.
    virtual void AI(void);
    // vtable +0x1E8 (game.exe 0x0044F3B0): +0x5AD.
    virtual bool Ready_To_Commence(void) const { return IsReadyToCommence; }
    // vtable +0x204 (game.exe 0x00445620, partial): an unarmed building
    // (vtable +0x28C) answers Normal_Delay * 3 + Random_Ranged(0, 2)
    // (Normal_Delay + Random_Ranged(0, 2) with +0x1349); an armed one sets
    // +0x5AD and attacks its target (m5.3). The refinery and helipad
    // radio cases are not ported.
    virtual int Mission_Guard(void);
    // vtable +0x208 (game.exe 0x00445940): Mission_Guard.
    virtual int Mission_Area_Guard(void) { return Mission_Guard(); }

    bool IsReadyToCommence;     // +0x5AD (inferred name)
    // ---- end m5.1 ----

    BuildingTypeClass *Type;    // +0x418
    bool IsAllowedToSell;       // [Structures] sellable
    bool IsToRebuild;           // rebuild
    bool IsPowered;             // powered (the exe keeps IsPowerOn)
    int Spotlight;              // spotlight
    bool AIRepairable;          // AIRepairable
    bool Nominal;               // Nominal

    // --- m5.3 combat (Building.cpp "m5.3 combat") ---
    // Mission_Attack 0x00446920's firing part (and the turret).
    virtual void Firing_AI(void);
    // 0x0043E270 (the destruction, partial): the destroy anims, removal.
    virtual void Destroyed(TechnoClass *killer);
    // --- end m5.3 ---

private:
    CellStruct OccupyCells[64];
};

// 0x00A40AFC (count 0x00A40B08): every building.
extern TypeList<BuildingClass *> Buildings;

// The width and height of a foundation (BSizeType, 0x007D19B8 names).
void Foundation_Size(int foundation, int &width, int &height);

#endif
