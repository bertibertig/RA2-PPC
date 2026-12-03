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
#include "ra2_platform.h"  // Phase 7 m7.4: RA2GetEnv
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

// ---- finishing pass (skirmish-ai): threats, Attack and Hunt ----

namespace {

// A target this object may pick: an active enemy techno outside a
// passive house (the civilians), not in limbo.
bool Threat_Candidate(FootClass const *self, TechnoClass const *t)
{
    if (t == self || !t->IsActive || t->IsInLimbo || t->Strength <= 0 || t->House == 0 || self->House == 0)
        return false;
    if (t->House->Is_Ally(self->House))
        return false;
    if (t->House->Type != 0 && t->House->Type->MultiplayPassive)
        return false;
    return true;
}

struct ThreatSearch {
    FootClass *Self;
    CoordStruct From;
    int Range;
    TechnoClass *Best;
    int BestScore;
};

void Threat_Test(TechnoClass *t, ThreatSearch &s)
{
    if (!Threat_Candidate(s.Self, t))
        return;
    CoordStruct c = t->Center_Coord();
    double dx = (double)(c.X - s.From.X);
    double dy = (double)(c.Y - s.From.Y);
    int d = (int)sqrt(dx * dx + dy * dy);
    if (s.Range >= 0 && d > s.Range)
        return;
    WeaponStruct const *w = t->Get_Weapon(0);
    int score = w != 0 && w->WeaponType != 0 ? d / 2 : d;
    if (s.Best != 0 && score >= s.BestScore)
        return;
    int which = s.Self->Select_Weapon(t);
    int e = s.Self->Can_Fire(t, which, false);
    if (e == FIRE_ILLEGAL || e == FIRE_CANT)
        return;
    s.Best = t;
    s.BestScore = score;
}

}  // namespace

TechnoClass *FootClass::Threat_Scan(int range, bool buildings)
{
    WeaponStruct const *w = Get_Weapon(0);
    if (w == 0 || w->WeaponType == 0)
        return 0;
    ThreatSearch s;
    s.Self = this;
    s.From = Center_Coord();
    s.Range = range;
    s.Best = 0;
    s.BestScore = 0;
    for (int i = 0; i < Units.Count(); i++)
        Threat_Test(Units[i], s);
    for (int i = 0; i < Infantry.Count(); i++)
        Threat_Test(Infantry[i], s);
    for (int i = 0; i < Aircraft.Count(); i++)
        Threat_Test(Aircraft[i], s);
    if (buildings || s.Best == 0) {
        for (int i = 0; i < Buildings.Count(); i++) {
            BuildingClass *b = Buildings[i];
            // The guard scan takes armed buildings only.
            if (!buildings && (b->Get_Weapon(0) == 0 || b->Get_Weapon(0)->WeaponType == 0))
                continue;
            Threat_Test(b, s);
        }
    }
    return s.Best;
}

// Port gate (skirmish-ai finishing pass): the guard scans run in
// skirmish and multiplayer games only (SessionType != 0). In the campaign
// they made SOV01's enemy infantry shoot the engineer on its way to the
// bridge hut, so phase5-sov01-play (written against the m5.3 stubs that
// never scan) no longer reached the Pentagon; the campaign keeps the
// stubs' behaviour until its plays expect defending enemies (docs/todo.md).
// Phase 7 m7.4: RA2_CAMPAIGN_GUARD_SCANS=1 turns them on in the campaign
// too (the exe's behaviour) while the campaign plays are checked.
static bool Guard_Scans_Enabled(void)
{
    static int campaign = -1;
    if (campaign < 0) {
        char const *v = RA2GetEnv("RA2_CAMPAIGN_GUARD_SCANS");
        campaign = v != 0 && *v == '1' ? 1 : 0;
    }
    return SessionType != 0 || campaign == 1;
}

bool FootClass::Guard_Look(void)
{
    if (TarCom != 0)
        return true;
    if (!Guard_Scans_Enabled())
        return false;
    // The look reaches as far as the weapons (Guard_Range(0) is
    // GuardRange= only, 0 for most types; the exe's infantry look
    // 0x00503E00 is not traced). With the old 0x1000 SOV01's conscripts
    // picked an enemy pickup 15 cells off just after their move order
    // and never reached the Pentagon (phase5-sov01-play).
    int r1 = Weapon_Range(1);
    int r0 = Weapon_Range(0);
    int reach = Guard_Range(0);
    if (reach < r0)
        reach = r0;
    if (reach < r1)
        reach = r1;
    TechnoClass *t = Threat_Scan(reach, false);
    if (t == 0)
        return false;
    Assign_Target(t);
    return true;
}

void FootClass::Area_Guard_Scan(void)
{
    if (TarCom != 0)
        return;
    if (!Guard_Scans_Enabled())
        return;
    TechnoClass *t = Threat_Scan(Guard_Range(1), false);
    if (t == 0)
        return;
    Assign_Target(t);
    int which = Select_Weapon(t);
    if (!In_Range(t, which))
        Assign_Destination_Cell(t->Get_Cell(), true);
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
