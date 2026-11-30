// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// InfantryClass of game.exe 1.006 (Infantry.CPP; 0x5D8 bytes) and the
// infantry vector. Up to four infantry share a cell, each on a spot
// (sub-cell): spot 0 the centre (128,128), 1 (64,64)... see
// Spot_Coord; the cell's occupation bits 1 << spot mark the taken ones.

#ifndef RA2_INFANTRY_H
#define RA2_INFANTRY_H

#include "Foot.h"
#include "Typelist.h"

class InfantryTypeClass;
class CCINIClass;

class InfantryClass : public FootClass
{
public:
    // game.exe 0x004FF640: in limbo, in the infantry vector.
    InfantryClass(InfantryTypeClass *type, HouseClass *house);
    virtual ~InfantryClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_INFANTRY; }
    virtual int Size_Of(void) const { return 0x5D8; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const;
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;

    // vtable +0xD4 (game.exe 0x00504FD0): outside the map load the spot
    // comes from CellClass::Find_Infantry_Spot (one Random_Ranged(0, 3) for
    // a cell centre); during the load (or outside the usable area) the
    // coordinate's own spot is kept. Then FootClass::Unlimbo and the
    // spot's bit.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x194 (the parts an empty map needs): land speed 0, a
    // building or a unit, or no free spot.
    virtual MoveType Can_Enter_Cell(CellStruct const &cell) const;
    // vtable +0xE8 (game.exe 0x00508410): the spot's bit.
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);
    // game.exe 0x00500550 (Objdraw.cpp)
    virtual void Draw_It(Point2D const &point, Rect const &clip);

    // game.exe 0x00506960 (InfantryClass::Read_INI, inferred name):
    // [Infantry] "house,type,strength,x,y,spot,mission,facing,tag,
    // veterancy,group,onbridge,autocreateno,autocreateyes".
    static void Read_INI(CCINIClass &ini);

    // ---- Phase 5 m5.1 ----
    // vtable +0x5C (game.exe 0x00502D20, partial): Commence when ready
    // (idle mode first without any mission), FootClass::AI, Commence
    // again. The parachute, the gas, the sequences (0x00506F30 ..) and
    // the tiberium damage are not ported.
    virtual void AI(void);
    // vtable +0x1E8 (game.exe 0x00508770): not while Sticky or Rescue or
    // falling; while moving only for Guard, Hunt or an Attack without a
    // target; the sequence's interrupt flag (0x007A3474) is ready at
    // rest.
    virtual bool Ready_To_Commence(void) const;
    // vtable +0x204 / +0x208 (game.exe 0x00506470 / 0x00506490): the
    // deployer cases (0x00507F70; not ported: no Deployer= yet), then
    // FootClass's.
    virtual int Mission_Guard(void);
    virtual int Mission_Area_Guard(void);
    // ---- end m5.1 ----

    InfantryTypeClass *Type;    // +0x5A8

    // --- m5.3 combat (Infantry.cpp "m5.3 combat") ---
    // Firing_AI 0x00507530: face the target at once, fire when ready
    // (the FireUp/FireProne frame wait of the sequence: not ported).
    virtual void Firing_AI(void);
    // 0x004FFB70's death part: the warhead's InfDeath anim (or the
    // type's DeathAnims), removal (the DIE1/DIE2 sequences: not ported).
    virtual void Destroyed(TechnoClass *killer);
    // 0x004FFB70: ProneDamage (prone infantry: not ported, never prone),
    // the warhead kept for the death anim.
    virtual int Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                            TechnoClass *source, bool forced, bool no_escape);
    WarheadTypeClass *LastWarhead;  // port: the warhead of the killing hit
    // --- end m5.3 ---
};

// 0x00A35E4C (count 0x00A35E58): every infantry.
extern TypeList<InfantryClass *> Infantry;

// game.exe 0x00483390 (inferred name): the offset of a spot in its cell
// (0x00850E50, x/y/z per spot).
CoordStruct Spot_Coord(int spot);
// The spot of a coordinate (the quadrant of its offset in the cell, 0 at
// the centre).
int Coord_Spot(CoordStruct const &coord);

#endif
