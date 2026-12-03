// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The guard missions of FootClass (game.exe 1.006 Foot.cpp, 0x004C4660
// and 0x004C5900). They sit in their own file so that Foot.cpp stays
// with the movement (m5.2). Phase 5 m5.1.

#include "Foot.h"

#include <math.h>

#include "Cell.h"
#include "Mouse.h"
#include "Scenario.h"
#include "Session.h"  // finishing pass (skirmish-ai)
// finishing pass (skirmish-ai)
#include "Aircraft.h"
#include "Building.h"
#include "Combat.h"
#include "Hdata.h"
#include "House.h"
#include "Target.h"
#include "Infantry.h"
#include "Type.h"
#include "Unit.h"

namespace {

// AbstractClass::DistanceFrom3D (the straight-line distance in leptons
// between the centres).
int Distance_To(ObjectClass const *from, AbstractClass const *to)
{
    CoordStruct a = from->Center_Coord();
    CoordStruct b;
    if (to->What_Am_I() == RTTI_CELL) {
        CellClass const *cell = static_cast<CellClass const *>(to);
        b = Cell_Coord(cell->MapCoords, 0);
        b.Z = a.Z;
    } else {
        b = static_cast<ObjectClass const *>(to)->Center_Coord();
    }
    double dx = (double)(a.X - b.X);
    double dy = (double)(a.Y - b.Y);
    double dz = (double)(a.Z - b.Z);
    return (int)sqrt(dx * dx + dy * dy + dz * dz);
}

}  // namespace

// game.exe 0x004C4660
int FootClass::Mission_Guard(void)
{
    if (TarCom == 0) {
        // The scan of the eight neighbour cells for an own gate building
        // (+0x1218) when the primary weapon's projectile has +0x155 is
        // not ported (no such buildings at the start). vtable +0x408 does
        // not look for targets (Techno.h "auto-targeting"): guarding
        // objects pick them in TechnoClass::AI's targeting timer.
        Guard_Look();
    } else {
        // A type with +0x360 on the floor moves next to its target
        // (TechnoClass::NearbyLocation): m5.2.
    }
    int delay = Control().Normal_Delay();
    // AI infantry with +0xC10 or ability 0xE and an enemy building as the
    // target queue Sabotage: not ported (m5.3, a target first).
    // The +0x244 timer (running: its remainder is the answer) is not
    // started by anything the port has; it reads 0 here.
    return Scen.Random.Random_Ranged(0, 2) + delay;
}

// game.exe 0x004C5900
int FootClass::Mission_Area_Guard(void)
{
    // The AI's team waypoint branch (+0x4AC > 0 without a NavCom) and the
    // AI's archive near an allied building (MapClass::NearByLocation) are
    // not ported (m5.6 / m5.2).
    if (ArchiveTarget == 0 && MissionQueue == MISSION_NONE)
        Set_Archive_Target(Map[Get_Cell()]);
    // AI infantry sabotage: not ported (see Mission_Guard).
    int range = Guard_Range(1);
    if (ArchiveTarget != 0) {
        // A foot object as the archive (the follow case; the exe's flag
        // bit 2 of +0x14): Rules +0x138C (not read yet: no limit).
        RTTIType rtti = ArchiveTarget->What_Am_I();
        if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT)
            range = 0x7FFFFFFF;
        if (Destination == 0 && Distance_To(this, ArchiveTarget) > range) {
            Assign_Target(0);
            Assign_Destination(ArchiveTarget, true);
        }
        if (TarCom == 0) {
            Area_Guard_Scan();
            if (TarCom != 0)
                return 1;
            Guard_Look();  // vtable +0x408 (no scan, Techno.h)
        } else {
            // vtable +0x4C0 (the chase of the target): m5.3.
        }
    }
    // The gate scan as in Mission_Guard: not ported.
    int delay = Control().Normal_Delay();
    if (What_Am_I() == RTTI_AIRCRAFT)
        delay *= 2;
    return Scen.Random.Random_Ranged(1, 5) + delay;
}

// ---- finishing pass (skirmish-ai): Area Guard's scan, Attack and Hunt ----

// game.exe 0x004C5900, the scan without a target. Phase 7 m7.4: the
// exe's tests (0x006D40C0, the targeting timer 0x006D9710) and the scan
// around the archive target (vtable +0x344 with THREAT_AREA, Techno.cpp);
// was a port scan from the own position, skirmish only.
void FootClass::Area_Guard_Scan(void)
{
    if (TarCom != 0 || ArchiveTarget == 0)
        return;
    if (!Can_Passive_Acquire() || !Targeting_Timer_Expired())
        return;
    CoordStruct at;
    if (ArchiveTarget->What_Am_I() == RTTI_CELL)
        at = Cell_Coord(static_cast<CellClass *>(ArchiveTarget)->MapCoords, 0);
    else
        at = static_cast<ObjectClass *>(ArchiveTarget)->Center_Coord();
    if (!Target_And_Estimate(at, 2))
        return;
    // The stand-in for vtable +0x4C0 (Approach_Target 0x004C4C30, the
    // next Mission_Area_Guard in the exe): towards a target out of reach.
    int which = Select_Weapon(TarCom);
    if (!In_Range(TarCom, which) && Is_Object_RTTI(TarCom->What_Am_I()))
        Assign_Destination_Cell(static_cast<ObjectClass *>(TarCom)->Get_Cell(), true);
}

namespace {

// game.exe 0x004C4C30 (FootClass vtable +0x4C0, inferred name
// Approach_Target; partial, Phase 7 m7.4 ALL05): the ring search for a
// cell within weapon range of a building. The radius starts at the
// weapon's range (at least 255 leptons) and shrinks by a cell while it
// is above 204.8 (0x007A17B8); per radius the 25 angle offsets
// 0x007D8178 (0, 1, -1, ... 64, -64) around the direction from the
// target to the attacker (256 steps), the point moved from the target
// (angle (dir * 256 - 0x3FFF) * -2pi/65536, 0x0079B620). A cell counts
// when the weapon reaches the target from it (0x006C4BB0), it is in the
// usable area and IsClearToMove (here: the walker's zone reaches it and
// Can_Enter_Cell is below MOVE_NO); a cell that fails is retried through
// its eight neighbours (0x00851A70). Not ported: the path length test
// (Attempt_Path 0x0042AA30 within the Chebyshev distance + 8), the
// bridge/level parts, the tube and teleport cases.
bool Approach_Ring(FootClass *foot, ObjectClass *target, int which, CellStruct &out)
{
    WeaponStruct const *w = foot->Get_Weapon(which);
    if (w == 0 || w->WeaponType == 0)
        return false;
    int range = w->WeaponType->Range;
    if (range <= 0)
        return false;
    // As In_Range: an arcing projectile measures the plain distance (no
    // building reach; ALL04's destroyers stopped out of range).
    bool arcing = w->WeaponType->Projectile != 0 && w->WeaponType->Projectile->Arcing;
    if (!arcing && target->What_Am_I() == RTTI_BUILDING) {
        BuildingClass const *b = static_cast<BuildingClass const *>(target);
        int fw = 1, fh = 1;
        if (b->Type != 0)
            Foundation_Size(b->Type->Foundation, fw, fh);
        range += 64 * (fw + fh);  // as the port's In_Range (building reach)
    }
    int radius = range < 256 ? 255 : range;
    CoordStruct tc = target->Center_Coord();
    CoordStruct me = foot->Center_Coord();
    double const step = -9.587379924285257e-05;  // -2pi / 65536
    double a0 = atan2((double)-(me.Y - tc.Y), (double)(me.X - tc.X));
    int raw = (int)(0x3FFF + a0 / step) & 0xFFFF;
    int dir = (((raw >> 7) + 1) >> 1) & 0xFF;
    static int const offsets[25] = {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6, 8, -8, 16, -16, 24, -24,
                                    32, -32, 48, -48, 64, -64};
    static int const nx[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static int const ny[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    for (; (double)radius > 204.8; radius -= 256) {
        for (int i = 0; i < 25; i++) {
            int d = (offsets[i] + dir) & 0xFF;
            double a = (double)(d * 256 - 0x3FFF) * step;
            int x = tc.X + (int)(cos(a) * radius);
            int y = tc.Y - (int)(sin(a) * radius);
            CellStruct cell;
            cell.X = (short)(x >> 8);
            cell.Y = (short)(y >> 8);
            for (int k = -1; k < 8; k++) {
                CellStruct c = cell;
                if (k >= 0) {
                    c.X = (short)(cell.X + nx[k]);
                    c.Y = (short)(cell.Y + ny[k]);
                }
                // port: the walker's height (as In_Range measures it); the
                // cell it stands on is out of range (In_Range failed), so
                // it is skipped.
                if (c.X == foot->Get_Cell().X && c.Y == foot->Get_Cell().Y)
                    continue;
                CoordStruct cc = Make_Coord(c.X * 256 + 0x80, c.Y * 256 + 0x80, me.Z);
                // port: an infantry stands off the cell centre (a spot up
                // to half a cell away); the margin keeps it in range there.
                if (Distance_3D(cc, tc) > range - 0x80)
                    continue;
                if (!Map.Is_Within_Usable_Area(c, true))
                    continue;
                CellClass *cp = Map[c];
                if (cp == 0 || !foot->Is_Destination_Reachable(cc))
                    continue;
                // port: the bridge/level part is not ported; a cell under or
                // on a bridge (Flags 0x80 / 0x100) is left out (ALL04: the
                // port's path finder found no way to a bridge cell for the
                // destroyers, and the naval zones do not tell it).
                if ((cp->Flags & 0x180) != 0)
                    continue;
                if (foot->Can_Enter_Cell(cp, -1, -1, 0, true) >= MOVE_NO)
                    continue;
                out = c;
                return true;
            }
        }
    }
    return false;
}

}  // namespace

int FootClass::Combat_Mission_Attack(void)
{
    int delay = Control().Normal_Delay();
    if (delay < 1)
        delay = 1;
    if (TarCom == 0) {
        Assign_Destination(0, true);
        Enter_Idle_Mode(false);
        return 1;
    }
    if (Is_Object_RTTI(TarCom->What_Am_I())) {
        ObjectClass const *o = static_cast<ObjectClass const *>(TarCom);
        if (o->IsInLimbo || !o->IsActive || o->Strength <= 0) {
            Assign_Target(0);
            Assign_Destination(0, true);
            Enter_Idle_Mode(false);
            return 1;
        }
    }
    int which = Select_Weapon(TarCom);
    if (In_Range(TarCom, which)) {
        if (NavCom != 0)
            Assign_Destination(0, true);
    } else if (NavCom == 0) {
        CellStruct cell;
        if (TarCom->What_Am_I() == RTTI_CELL)
            cell = static_cast<CellClass *>(TarCom)->MapCoords;
        else
            cell = static_cast<ObjectClass *>(TarCom)->Get_Cell();
        // Phase 7 m7.4: a building's cell cannot be entered (the walker
        // found no path and the attacker stood still: ALL03's GIs at the
        // psychic beacon). The exe's Approach_Target (FootClass vtable
        // +0x4C0, 0x004C4C30) searches rings of cells within weapon range
        // around the target (the 25 angle offsets 0x007D8178, IsClearToMove,
        // the path length 0x0042AA30) and falls back to
        // MapClass::NearByLocation (0x005502E0) of the target's cell;
        // the ring search: Approach_Ring above (partial).
        CellStruct ring;
        if (TarCom->What_Am_I() == RTTI_BUILDING
            && Approach_Ring(this, static_cast<ObjectClass *>(TarCom), which, ring)) {
            cell = ring;
        } else if (TarCom->What_Am_I() == RTTI_BUILDING) {
            TechnoTypeClass const *type = Techno_Type_Class();
            CellStruct near = Map_Nearby_Location(cell, type != 0 ? type->SpeedType : 0, -1,
                                                  type != 0 ? type->MovementZone : 0, OnBridge, 1, 1, false, false,
                                                  false, true, Get_Cell(), false);
            if (near.X == 0 && near.Y == 0) {
                Assign_Destination(0, true);
                return delay < 15 ? delay : 15;
            }
            cell = near;
        }
        Assign_Destination_Cell(cell, true);
    }
    return delay < 15 ? delay : 15;
}

int FootClass::Combat_Mission_Hunt(void)
{
    if (TarCom == 0) {
        TechnoClass *t = Threat_Scan(-1, true);
        if (t != 0) {
            Assign_Target(t);
            Assign_Destination_Cell(t->Get_Cell(), true);
            Queue_Mission(MISSION_ATTACK, false);
            if (Ready_To_Commence())
                Commence();
        } else {
            Guard_Look();
        }
    } else {
        Queue_Mission(MISSION_ATTACK, false);
        if (Ready_To_Commence())
            Commence();
    }
    return Control().Normal_Delay() + Scen.Random.Random_Ranged(0, 2);
}
// ---- end ----
