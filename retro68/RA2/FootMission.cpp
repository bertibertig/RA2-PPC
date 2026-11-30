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
        // not ported (no such buildings at the start).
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
            Guard_Look();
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
