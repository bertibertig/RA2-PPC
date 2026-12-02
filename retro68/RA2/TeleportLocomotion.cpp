// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TeleportLocomotionClass of game.exe 1.006 (see TeleportLocomotion.h).
// m5.7 (locomotors).
//
// Exactness: the frozen time is integer math on Fast_Sqrt of the jump's
// length (ftol, truncation; Combat_Chop); no Scen.Random draws.
//
// Not ported (each place says so): parasites leaving the unit, crates (CollectCrate),
// ScatterContent, MapClass::NearByLocation (a port stand-in searches the
// nearest enterable cell), the chronosphere states 2..5, the IPiggyback
// interface and the save stream.

#include "TeleportLocomotion.h"

#include <stdlib.h>

#include "Anim.h"
#include "Bullet.h"
#include "Cell.h"
#include "Combat.h"
#include "Foot.h"
#include "Infantry.h"
#include "Logic.h"
#include "Map.h"
#include "Mouse.h"
#include "Matrix3d.h"
#include "Rules.h"
#include "Techno.h"
#include "Type.h"
#include "Unit.h"
#include "Vocclass.h"  // m6.3
#include "ra2_platform.h"
#include "Locomotion.h"  // m5.7 (Loco_Trace_Once)

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;

namespace {

bool Is_Empty(CoordStruct const &c)
{
    return c.X == 0 && c.Y == 0 && c.Z == 0;
}

bool Same_Coord(CoordStruct const &a, CoordStruct const &b)
{
    return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Is_Bridge(CellClass const *cell)
{
    return cell != 0 && (cell->Flags & 0x100) != 0;
}

void Unported_Once(bool &done, char const *what)
{
    if (!done) {
        done = true;
        RA2Log("unported: TeleportLocomotionClass %s", what);
    }
}

bool LoggedNearby = false;
bool LoggedChrono = false;

// Port stand-in for MapClass::NearByLocation (0x0056DC20, not ported):
// the nearest cell around `cell` (rings of growing radius, the ring's
// cells from the north-west corner row by row) that `foot` may enter and
// that lies in the same movement zone; (0,0) when none within 16 cells.
CellStruct Nearby_Enterable(FootClass *foot, CellStruct const &cell)
{
    Unported_Once(LoggedNearby, "MapClass::NearByLocation (port stand-in: nearest enterable cell)");
    for (int radius = 1; radius <= 16; radius++) {
        for (int dy = -radius; dy <= radius; dy++) {
            for (int dx = -radius; dx <= radius; dx++) {
                if (abs(dx) != radius && abs(dy) != radius)
                    continue;
                CellStruct c;
                c.X = (short)(cell.X + dx);
                c.Y = (short)(cell.Y + dy);
                if (!Map.Is_Within_Usable_Area(c, true))
                    continue;
                if (foot->Can_Enter_Cell(Map[c], -1, -1, 0, true) != MOVE_OK)
                    continue;
                if (!foot->Is_Destination_Reachable(Cell_Coord(c)))
                    continue;
                return c;
            }
        }
    }
    CellStruct none;
    none.X = 0;
    none.Y = 0;
    return none;
}

// game.exe 0x00461470 (BulletClass::LoseTarget): a bullet aimed at an
// object that is not in the air (vtable +0x54, 0x005D5410: Height() >=
// twice 0x00A72F40) now flies at the cell the object stood on.
void Bullets_Lose_Target(TechnoClass *object)
{
    for (int i = BulletClass::Array.Count() - 1; i >= 0; i--) {
        BulletClass *b = BulletClass::Array[i];
        if (b == 0 || b->Target != object)
            continue;
        // 0x00A40774 (a global that forces 0) is not identified: taken as 0.
        b->Target = Map[object->Get_Cell()];
    }
}

} // namespace

// game.exe 0x006D7C80 (inferred name Techno_Lose_Target): every techno
// that targets `object` goes back to its suspended mission and drops the
// target. The exe walks TechnoClass::Array backwards; the port walks the
// logic list backwards (the same technos; the order of creation). Its
// second loop (an array at 0x0086617C with two target slots) is not
// ported. Skirmish AI pass: also for a destroyed wall's cell
// (Explosion_Damage 0x0047E6D1), hence the AbstractClass.
void Technos_Lose_Target(AbstractClass *object)
{
    for (int i = Logic.Count() - 1; i >= 0; i--) {
        ObjectClass *o = Logic[i];
        if (o == 0 || !o->Is_Techno())
            continue;
        TechnoClass *t = static_cast<TechnoClass *>(o);
        if (t->TarCom != object)
            continue;
        t->Restore_Mission();
        // An aircraft on mission 0x19 (+0xA8 = 0, +0x5BA = 0): no aircraft yet.
        if (t->TarCom == object)
            t->Assign_Target(0);
    }
}

// game.exe 0x006DFCA0. The timer starts now with no time.
TeleportLocomotionClass::TeleportLocomotionClass(void) :
    MovingTo(Make_Coord(0, 0, 0)),
    Target(Make_Coord(0, 0, 0)),
    IsMoving(false),
    Unknown35(false),
    Unknown36(false),
    State(0),
    Timer(),
    Piggybackee(0)
{
    Timer.Set(0);
}

TeleportLocomotionClass::~TeleportLocomotionClass(void)
{
}

// game.exe 0x006DFD20
bool TeleportLocomotionClass::Is_Moving(void)
{
    return IsMoving;
}

// game.exe 0x006DFD40
CoordStruct TeleportLocomotionClass::Destination(void)
{
    return Is_Moving() ? MovingTo : Owner->Coord;
}

// game.exe 0x006DFED0
void TeleportLocomotionClass::Stop_Moving(void)
{
    MovingTo = Make_Coord(0, 0, 0);
    IsMoving = false;
    Unknown36 = false;
}

// game.exe 0x006E0DE0
void TeleportLocomotionClass::Do_Turn(short dir)
{
    Owner->PrimaryFacing.Set_Desired(dir);
}

// game.exe 0x006E1B50
void TeleportLocomotionClass::Mark_All_Occupation_Bits(int mark)
{
    if (mark == MARK_UP)
        Owner->Clear_Occupation_Bits(Head_To_Coord());
}

// game.exe 0x006E16F0
void TeleportLocomotionClass::Timer_Check(void)
{
    if (Timer.Remaining() != 0)
        return;
    Owner->WarpingOut = false;
    if (State > 0)
        State++;
}

// game.exe 0x006E06B0
bool TeleportLocomotionClass::Pick_Destination(CoordStruct const &to)
{
    FootClass *foot = Owner;
    foot->Clear_Occupation_Bits(Is_Empty(Target) ? foot->Coord : Target);
    if (Is_Empty(to)) {
        Target = to;
    } else {
        // The bridge deck when the target cell is a bridge and the object
        // stands above three levels of its floor.
        bool deck = Is_Bridge(Map[Coord_Cell(to)]) &&
                    foot->Coord.Z > Map.Get_Cell_Floor_Height(to) + 3 * CELL_HEIGHT;
        if (foot->What_Am_I() != RTTI_INFANTRY) {
            if (!foot->IsImmobilized) {
                CellStruct cell = Coord_Cell(to);
                if (cell.X != 0 || cell.Y != 0) {
                    if (foot->Can_Enter_Cell(Map[cell], -1, -1, 0, true) != MOVE_OK)
                        cell = Nearby_Enterable(foot, cell);
                }
                if (cell.X != 0 || cell.Y != 0) {
                    foot->Clear_Occupation_Bits(Target);
                    Target = Cell_Coord(cell);
                    Target.Z = Map.Get_Cell_Floor_Height(Target);
                    foot->Mark_Occupation_Bits(Target);
                }
            } else {
                foot->Mark_Occupation_Bits(Target);
            }
        } else {
            // A spot already taken by the object the infantry is to
            // capture, enter or patrol to may be used.
            bool force = false;
            MissionType m = foot->Get_Mission();
            if (m == MISSION_CAPTURE || m == MISSION_EATEN || m == MISSION_ENTER ||
                m == MISSION_PATROL) {
                AbstractClass *nav = foot->NavCom;
                if (nav != 0) {
                    RTTIType rtti = nav->What_Am_I();
                    if ((rtti == RTTI_UNIT || rtti == RTTI_AIRCRAFT) &&
                        Coord_Cell(static_cast<ObjectClass *>(nav)->Coord).X == Coord_Cell(to).X &&
                        Coord_Cell(static_cast<ObjectClass *>(nav)->Coord).Y == Coord_Cell(to).Y)
                        force = true;
                    // A building target (RTTI 6) owning the cell: the port's
                    // cells have no building link here (not ported).
                }
            }
            CellClass *cell = Map[Coord_Cell(to)];
            Target = Find_Infantry_Subposition(cell, to, force, deck);
            if (foot->Can_Enter_Cell(Map[Coord_Cell(Target)], -1, -1, 0, true) != MOVE_OK)
                Target = Make_Coord(0, 0, 0);
            if (Is_Empty(Target) && foot->NavCom != 0 &&
                foot->NavCom->What_Am_I() == RTTI_CELL) {
                // The exe's NavCom flag test (+0x14 & 2) and NearByLocation
                // around the NavCom's cell.
                CellStruct near = Nearby_Enterable(foot, Coord_Cell(to));
                if (near.X != 0 || near.Y != 0)
                    Target = Find_Infantry_Subposition(Map[near], Cell_Coord(near), force, deck);
            }
        }
    }
    if (Is_Empty(Target)) {
        foot->Mark_Occupation_Bits(foot->Coord);
        return false;
    }
    foot->Mark_Occupation_Bits(Target);
    return true;
}

// game.exe 0x006DFDA0. The EMP and carried tests (vtable +0x324, +0x328)
// are false in the port.
void TeleportLocomotionClass::Move_To(CoordStruct to)
{
    FootClass *foot = Owner;
    if (foot->BeingWarpedOut || foot->WarpingOut) {
        foot->NavCom = 0;
        foot->Destination = 0;  // the port's mirror of NavCom (m5.1)
        return;
    }
    // Owner +0x190 set on infantry: ScatterContent at the target cell
    // (not ported; the flag is never set in the port).
    Pick_Destination(to);
    if (Is_Empty(Target)) {
        foot->Assign_Destination(0, true);
        return;
    }
    IsMoving = true;
    MovingTo = Target;
}

// Process state 0 with a move: the jump.
void TeleportLocomotionClass::Teleport(void)
{
    FootClass *foot = Owner;
    Technos_Lose_Target(foot);
    Bullets_Lose_Target(foot);
    AnimTypeClass *warp = Rule.Anims[RulesClass::AV_WARP_OUT];
    if (warp != 0)
        new AnimClass(warp, foot->Coord, 0, 1, 0x600, 0);
    CoordStruct c = foot->Center_Coord();
    int distance = Coord_Length(c.X - Target.X, c.Y - Target.Y, c.Z - Target.Z);
    Timer.Set(0);
    if (Rule.ChronoTrigger)
        Timer.Set(distance / Rule.ChronoDistanceFactor);
    if (Timer.Remaining() <= Rule.ChronoMinimumDelay)
        Timer.Set(Rule.ChronoMinimumDelay);
    if (distance < Rule.ChronoRangeMinimum)
        Timer.Set(Rule.ChronoMinimumDelay);
    foot->WarpingOut = true;
    if (foot->What_Am_I() == RTTI_UNIT) {
        UnitClass *unit = static_cast<UnitClass *>(foot);
        if (unit->Type != 0 && unit->Type->Harvester) {
            // The chrono miner is not frozen.
            Timer.Set(0);
            foot->WarpingOut = false;
        }
    }
    // not ported: ParasiteClass::ExitUnit (Foot +0x580, no parasites yet).
    foot->Mark(MARK_UP);
    // m6.3: 0x006E1100, ChronoOutSound= (type +0x4FC, else Rules +0x214)
    // where the unit leaves.
    TechnoTypeClass const *sound_type = foot->Techno_Type_Class();
    int sound = sound_type != 0 ? sound_type->ChronoOutSound : -1;
    if (sound == -1)
        sound = Rules_Sound(0x214);
    if (sound != -1)
        VocClass::Play_At(sound, foot->Coord);
    foot->Set_Coord(Target);
    foot->OnBridge = Is_Bridge(Map[Coord_Cell(Target)]);
    foot->Set_Coord(Target);
    foot->Set_Height(0);
    foot->Mark(MARK_DOWN);
    // m6.3: 0x006E11DE, ChronoInSound= (type +0x4F8, else Rules +0x210)
    // where it arrives.
    sound = sound_type != 0 ? sound_type->ChronoInSound : -1;
    if (sound == -1)
        sound = Rules_Sound(0x210);
    if (sound != -1)
        VocClass::Play_At(sound, foot->Coord);
    foot->Per_Cell_Process(PCP_END);
    Stop_Moving();
    // not ported: CellClass::CollectCrate (no crates).
    foot->Assign_Destination(0, true);
    if (warp != 0)
        new AnimClass(warp, foot->Coord, 0, 1, 0x600, 0);
    foot->ChronoState = 0;
    if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Teleport: %s jumped %d leptons to (%d,%d,%d) frame %d, frozen %d frames", foot->Name(),
           distance, foot->Coord.X, foot->Coord.Y, foot->Coord.Z, Frame, Timer.Remaining());
}

// game.exe 0x006E0E10
bool TeleportLocomotionClass::Process(void)
{
    Combat_Chop chop;
    FootClass *foot = Owner;
    if (foot->WarpingOut && State == 0 && foot->ChronoState == 0) {
        Timer_Check();
        return false;
    }
    if (State == 0 && foot->ChronoState != 0) {
        State = foot->ChronoState;
        return false;
    }
    if (!foot->IsImmobilized) {
        if (State < 1) {
            if (Is_Moving()) {
                if (Same_Coord(foot->Coord, Target) || Is_Empty(Target)) {
                    foot->Assign_Destination(0, true);
                    Stop_Moving();
                    return false;
                }
                Teleport();
            }
            return false;
        }
    } else if (State == 0) {
        // A chrono weapon's victim: held for 60 frames, then the warp.
        foot->BeingWarpedOut = true;
        Timer.Set(60);
        State++;
        return false;
    }
    switch (State) {
    case 1:
    case 6:
        Timer_Check();
        break;
    case 7:
        foot->WarpingOut = false;
        foot->Set_Archive_Target(0);
        foot->Assign_Destination(0, true);
        IsMoving = false;
        foot->ChronoState = 0;
        State = 0;
        break;
    default:
        // not ported: states 2..5 (the chronosphere's placement at
        // ChronoDestCoords 0x006DFF00, the water test 0x006E0430, the
        // ChronoDelay lock, the sounds and anims).
        Unported_Once(LoggedChrono, "chronosphere warp states 2..5");
        break;
    }
    return false;
}

// ---- Phase 7 (m7.2): save games (Locomotion.cpp Locomotor_Persist) ----
// game.exe 0x006E1770 / 0x006E1810: the image after LocomotionClass's part.

#include "TechnoPersist.h"

void TeleportLocomotionClass::Persist(PersistImage &image)
{
    LocomotionClass::Persist(image);
    image.Coord(0x1C, MovingTo);
    image.Coord(0x28, Target);
    image.Bool(0x34, IsMoving);
    image.Bool(0x35, Unknown35);
    image.Bool(0x36, Unknown36);
    image.I32(0x38, State);
    Persist_Timer(image, 0x3C, Timer);
    // +0x48 Piggybackee: the flag and the carried locomotor follow the image.
}
// ---- end Phase 7 ----
