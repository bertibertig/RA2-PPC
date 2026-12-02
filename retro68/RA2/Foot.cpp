// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass of game.exe 1.006 (Foot.cpp; see Foot.h). The path finding
// glue (UpdatePathfinding, FindPath) is in FootPath.cpp.

#include "Foot.h"
#include "Tag.h"  // campaign pass

#include "AStar.h"

#include <stdio.h>
#include <stdlib.h>

#include "Ccini.h"
#include "Externs.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "JumpjetLocomotion.h"  // m5.7-jumpjet (Move_Trace)
#include "Locomotion.h"
#include "Map.h"
#include "Mouse.h"
#include "Objdraw.h"
#include "Rules.h"
#include "Scenario.h"
#include "Type.h"
#include "Unit.h"
#include "Vocclass.h"  // m6.3
#include "ra2_platform.h"
#include "ra2_prof.h"

TypeList<FootClass *> Foots;

namespace {

// 0x00851A70 AdjacentCell: the neighbour of a cell per FacingType (0
// north = -Y, clockwise).
short const AdjacentX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
short const AdjacentY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

void Count_Neighbours(CellStruct const &cell, int delta)
{
    for (int i = 0; i < 8; i++) {
        CellClass *n = Map[Make_Cell(cell.X + AdjacentX[i], cell.Y + AdjacentY[i])];
        n->TerrainAround = (unsigned char)(n->TerrainAround + delta);
    }
}

} // namespace
#include "Team.h"  // m5.6

// game.exe 0x004C2930
FootClass::FootClass(HouseClass *house) :
    TechnoClass(house),
    Locomotor(0),
    PlanningPathIdx(-1),
    ThreatAvoidanceCoefficient(0.0),
    WalkedFramesSoFar(0),
    IsMoveSoundPlaying(false),
    MoveSoundDelay(0),
    SpeedPercentage(0.0),
    SpeedMultiplier(1.0),
    Unknown490(0),
    NavCom(0),
    LastDestination(0),
    PathWaitTimes(10),
    TubeIndex(-1),
    TubeFaceIndex(0),
    WaypointIndex(0),
    ShouldScatter(false),
    IsScanLimited(false),
    IsInitiated(false),
    ShouldScan(false),
    IsDeploying(false),
    Unknown57C(false),
    IsFiring(false),
    Unknown57E(false),
    SkipNextMoveTo(false),
    TurretRotating(false),
    Unknown59A(false),
    Unknown59C(false),
    InIdleMode(false),
    Unknown59E(false),
    IsCrushing(false),
    MarksOccupation(true),
    IsWaitingBlockagePath(false),
    IsSinking(false),
    AutocreateNo(true),   // m5.5: TechnoClass 0x006C0CD0 sets +0x379 and +0x37A to 1
    AutocreateYes(true)
{
    WaypointNearbyDelta = Make_Cell(0, 0);
    WaypointCell = Make_Cell(0, 0);
    CurrentMapCoords = Make_Cell(0, 0);
    LastMapCoords = Make_Cell(0, 0);
    LastFlightMapCoords = Make_Cell(0, 0);
    TubeCoord = Make_Coord(0, 0, 0);
    Coord568 = Make_Coord(0, 0, 0);
    for (int i = 0; i < PATH_LENGTH; i++)
        PathDirections[i] = PATH_END;
    PathDelayTimer.Set(0);
    Timer540.Set(0);
    SightTimer.Set(0);
    BlockagePathTimer.Set(0);
    GuardScanTimer.Set(0);
    WasNavigating = false;
    ArrivalFrame = -100;
    IsCrashing = false;  // m5.7-jumpjet
    QueueUpToEnter = 0;  // m5.7-transport
    Foots.Add(this);
}

FootClass::~FootClass(void)
{
    delete Locomotor;
    Locomotor = 0;
    Foots.Remove(this);
}

// m5.6: every team, the removed ones too (they are deleted after the
// loop), lets the dying object go.
void FootClass::Leave_Teams(void)
{
    for (int i = 0; i < Teams.Count(); i++)
        if (Teams[i]->Is_Member(this))
            Teams[i]->Liberate_Member(this, true);
}

// game.exe 0x004C5E40
bool FootClass::Unlimbo(CoordStruct const &coord, int dir)
{
    if (!TechnoClass::Unlimbo(coord, dir))
        return false;
    if (Locomotor != 0) {
        Locomotor->Unlimbo();
        // The ion storm test (HouseClass::IonSensitivesShouldBeOffline)
        // has no storms yet: power on.
        Locomotor->Power_On();
    }
    // vtable +0x180 with the house (not analysed; the owner's bookkeeping).
    PathDirections[0] = PATH_END;
    CellStruct cell = Get_Cell();
    Count_Neighbours(cell, 1);
    // vtable +0x54 (in the air): the aircraft tracker; else the cell.
    LastMapCoords = cell;
    // ThreatAvoidanceCoefficient = the type's +0x2C0 (rules
    // ThreatAvoidanceCoefficient=; the AI's threat paths come later).
    // SensorsSight (vtable +0x474): the sensors come with the cloaking.
    return true;
}

// game.exe 0x004CA130
LayerType FootClass::In_Which_Layer(void) const
{
    if (Locomotor == 0)
        return LAYER_GROUND;
    return Locomotor->In_Which_Layer();
}

// game.exe 0x004C2E60
bool FootClass::Mark(MarkType mark)
{
    if (mark == MARK_CHANGE)
        return true;
    // ---- m5.7-jumpjet ----
    // 0x004C2E60 puts the object into its cells (MapClass 0x0054AB70 /
    // 0x0054AF70) only in the ground layer; in the air (a jumpjet) only
    // IsDown changes (ObjectClass 0x005D4160).
    if (In_Which_Layer() != LAYER_GROUND) {
        if (IsInLimbo)
            return false;
        if (mark == MARK_UP) {
            if (!IsDown)
                return false;
            IsDown = false;
            return true;
        }
        if (IsDown)
            return false;
        IsDown = true;
        return true;
    }
    // ---- end ----
    return TechnoClass::Mark(mark);
}

bool FootClass::Occupation_Marking(void) const
{
    return MarksOccupation;
}

// game.exe 0x004C86E0
MoveType FootClass::Can_Enter_Cell(CellClass *cell, int facing, int level, CellClass *from, bool flag)
{
    if (Locomotor != 0 && flag)
        return Locomotor->Can_Enter_Cell(cell->MapCoords);
    return MOVE_OK;
}

// game.exe 0x004C8730 (inferred name Check_Level; vtable +0x198, `this`
// unused). Skirmish-ai gather pass: was a stub (MOVE_OK), so a foot could
// step from a bridge deck onto the deck's outer cell (flag 0x100 without
// 0x200) and so down to the ground under the bridge, or between cells
// four levels apart; it was then in a zone the zone tables (rightly) call
// cut off, and every later path failed (MP06T2: the AI's harvesters and
// infantry stranded at 52,71..52,73 under the bridge 54,69 - 54,76).
// Without `from` the cell behind the mover (against `facing`) is taken.
// Level steps: 0 needs the mover's level (unless -1) on the cell's level,
// or a deck cell with 0x200 entered from a deck; 1 needs a ramp
// (SlopeIndex +0x11C) on the lower cell; 4 is a deck's ramp end only
// (up: from a deck at the cell's level; down: onto a 0x200 deck cell,
// `alt` set); any other step is refused.
MoveType FootClass::Check_Level(CellClass *cell, int facing, int &level, bool &alt, CellClass *from)
{
    if (from == 0)
        from = cell->Adjacent_Cell((facing - 4) & 7);
    if (facing == -1) {
        if (level == -1 && (cell->Flags & 0x100) != 0)
            level = cell->Level + 4;
        return MOVE_OK;
    }
    if (from == 0)
        return MOVE_OK;
    if (level == -1 && (from->Flags & 0x100) != 0) {
        level = from->Level + 4;
        if ((cell->Flags & 0x200) == 0)
            return MOVE_NO;
    }
    int here = cell->Level;
    bool from_deck = (from->Flags & 0x100) != 0;
    int there = from_deck ? from->Level : level;
    int step = there - here;
    int size = step < 0 ? -step : step;
    if (step == 0) {
        if (((cell->Flags & 0x100) == 0 || (cell->Flags & 0x200) == 0 || !from_deck) && level != -1 && level != here)
            return MOVE_NO;
    } else if (size == 1) {
        if (step < 1) {
            if (from->SlopeIndex == 0)
                return MOVE_NO;
        } else if (cell->SlopeIndex == 0) {
            return MOVE_NO;
        }
    } else {
        if (size != 4)
            return MOVE_NO;
        if (from->Level == here - 4) {
            if (level != here)
                return MOVE_NO;
            if (!from_deck)
                return MOVE_NO;
        }
        if (here == from->Level - 4) {
            if ((cell->Flags & 0x100) == 0 || (cell->Flags & 0x200) == 0)
                return MOVE_NO;
            alt = true;
            return MOVE_OK;
        }
    }
    return MOVE_OK;
}

// game.exe 0x004CA160
void FootClass::Set_Coord(CoordStruct const &coord)
{
    if (!IsDown) {
        ObjectClass::Set_Coord(coord);
        return;
    }
    Mark(MARK_UP);
    ObjectClass::Set_Coord(coord);
    Mark(MARK_DOWN);
}

// game.exe 0x004C8030
void FootClass::Assign_Destination(AbstractClass *target, bool flag)
{
    Unknown490 = 0;
    NavCom = target;
    Destination = target;  // m5.1's port field (Detach, the event log)
    if (target == 0) {
        // Aircraft attacking keep moving (TarCom; aircraft are later).
        if (Locomotor != 0)
            Locomotor->Stop_Moving();
        NavCom = 0;
        Destination = 0;
    } else {
        // +0x25C (an attached object) is not ported.
        if (Locomotor != 0) {
            if (Locomotor->Kind() == LOCO_HOVER && PathDelayTimer.Expired())
                PathDelayTimer.Set(1);
            if (SkipNextMoveTo) {
                SkipNextMoveTo = false;
            } else {
                Locomotor->Move_To(target->Destination_Coord(this));
            }
        }
    }
    IsWaitingBlockagePath = false;
    BlockagePathTimer.Set(Rule.BlockagePathDelay);
    PathDelayTimer.Set(0);
}

// game.exe 0x004C7220 (the parts without triggers, cloaking, sensors,
// laser fences, waypoint paths and the threat regions; see
// docs/findings.md "Movement" for what is left).
void FootClass::Per_Cell_Process(PCPType why)
{
    if (why == PCP_END) {
        Unknown59C = false;
        Unknown59A = false;
        CellStruct cell = Get_Cell();
        if (LastMapCoords.X != 0 || LastMapCoords.Y != 0) {
            // The threat regions (0x0054E370, 0x006D95A0/0x006D95D0)
            // follow with the AI (m5.x).
            Count_Neighbours(LastMapCoords, -1);
            LastMapCoords = cell;
            Count_Neighbours(LastMapCoords, 1);
        }
        // TarCom in range during a hunt/attack (stop where it can shoot)
        // comes with combat (m5.3).
        // ---- campaign pass: 0x004C7316..0x004C73A3, the cell's tag
        // (CellClass +0x3C) springs "entered by" (event 1) unless the
        // object is cloaked (+0x1B8 == 2, no cloaking in the port) or the
        // cell is a bridge cell (+0x140 & 0x500) the object is not on.
        // The spy events 0x35/0x36 and the horizontal/vertical line
        // events 0x19/0x1A (+0x140 & 0x100000 / 0x200000) are not ported.
        CellClass *here = Map[cell];
        if (here != 0 && here->CellTag != 0 && ((here->Flags & 0x500) == 0 || OnBridge))
            here->CellTag->Spring(1, this, cell, false, 0);  // TEVENT_ENTERED_BY
        // ---- end ----
    }
    // TechnoClass::Per_Cell_Process 0x006C2B40: tags, veins; nothing a move needs.
}

// game.exe 0x004C9B10
int FootClass::Current_Speed(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0)
        return 0;
    // HouseClass 0x004F5A20: the country's SpeedAircraftMult (+0x130),
    // SpeedInfantryMult (+0x128) or SpeedUnitsMult (+0x12C), else 1.0f.
    float bias = 1.0f;
    if (House != 0 && House->Type != 0) {
        switch (type->What_Am_I()) {
        case RTTI_AIRCRAFTTYPE:
            bias = House->Type->Mult[12];
            break;
        case RTTI_INFANTRYTYPE:
            bias = House->Type->Mult[10];
            break;
        case RTTI_UNITTYPE:
            bias = House->Type->Mult[11];
            break;
        default:
            break;
        }
    }
    // vtable +0x338: the type's Speed (0..255).
    int speed = (int)((double)type->Speed * (double)bias * SpeedMultiplier);
    // HasAbility(0): a FASTER veteran x VeteranSpeed (m5.3 finishing).
    if (Has_Ability(TechnoTypeClass::ABILITY_FASTER))
        speed = (int)((double)speed * Rule.VeteranSpeed);
    speed = (int)((double)speed * SpeedPercentage);
    if (What_Am_I() == RTTI_UNIT && static_cast<UnitClass *>(this)->FlagHouse != -1)
        speed /= 2;
    return speed;
}

// game.exe 0x004C2DF0
void FootClass::Set_Speed(double percentage)
{
    if (percentage >= 1.0)
        SpeedPercentage = 1.0;
    else if (percentage <= 0.0)
        SpeedPercentage = 0.0;
    else
        SpeedPercentage = percentage;
}

// game.exe 0x004C2EF0 (the zone test, 0x0054F7C0, is the path finder's;
// AStar.h). Without a MovementZone every destination is reachable.
bool FootClass::Is_Destination_Reachable(CoordStruct const &coord)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0 || type->MovementZone == -1)
        return true;
    CellStruct dest = Coord_Cell(coord);
    if (dest.X == 0 && dest.Y == 0)
        return false;
    return Map_Zone_Reachable(Coord_Cell(Center_Coord()), dest, type->MovementZone, OnBridge);
}

// game.exe 0x004C4B60
void FootClass::Stop_Driver(void)
{
    if (Locomotor != 0)
        Locomotor->Stop_Moving();
}

// game.exe 0x004CD9B0
void FootClass::Abort_Motion(void)
{
    Unknown490 = 0;
    NavCom = 0;
    Destination = 0;
}

// game.exe 0x004C38D0
int FootClass::Mission_Move(void)
{
    if (NavCom == 0 && (Locomotor == 0 || !Locomotor->Is_Moving()) &&
        MissionQueue == MISSION_NONE) {
        Enter_Idle_Mode(false);
        return 1;
    }
    // ftol first, then the draw (the binary's call order).
    int delay = Control().Normal_Delay();
    return delay + Scen.Random.Random_Ranged(0, 2);
}

// game.exe 0x004C8FF0, the movement part (after TechnoClass::AI).
void FootClass::Movement_AI(void)
{
    if (!IsActive)
        return;
    InIdleMode = false;
    Pre_Movement_AI();  // m5.2-W: TechnoClass::AI's stage clock (infantry)
    if (Locomotor != 0 && !IsSinking && !IsFallingDown) {
        RA2_PROF_BEGIN(RA2_PROF_MOVE);
        Locomotor->Process();
        RA2_PROF_END(RA2_PROF_MOVE);
        if (!IsActive)
            return;
    }
    // The move sounds (AudioController +0x43C, NonCriticalRandom only)
    // and the 64-frame scatter test follow with the sounds and the
    // scatter logic.
    Unknown59E = false;
    Post_Movement_AI();  // m5.2-W: the class AI after FootClass::AI (infantry sequences)
}

// game.exe 0x004C8FF0 (partial): the tiberium damage, the balloon latch,
// the air sight timer, the move sounds, the 64-frame scatter test, the
// piggyback end and the parasite are not ported (docs/findings.md
// "Movement, locomotors and pathfinding").
void FootClass::AI(void)
{
    TechnoClass::AI();
    if (!IsActive)
        return;
    Movement_AI();
    Move_Trace();
    // Port: the end of a move in the debug log (the autotests wait for
    // it): the destination gone and the locomotor at rest.
    bool navigating = NavCom != 0 || Is_Locomotor_Moving();
    if (WasNavigating && !navigating) {
        CellStruct cell = Get_Cell();
        int images = 0;
        int bytes = 0;
        Voxel_Cache_Stats(images, bytes);
        RA2Log("Move: %s arrived at (%d,%d) coord (%d,%d,%d) frame %d (voxel cache %d images, %d bytes)",
               Name(), cell.X, cell.Y, Coord.X, Coord.Y, Coord.Z, Frame, images, bytes);
        ArrivalFrame = Frame;
    }
    WasNavigating = navigating;
    if (!IsActive)
        return;
    Move_Sound_AI();  // m6.3
    // ---- m5.7-transport ----
    // 0x004C8FF0 calls 0x006D7F70 after the movement (+0x59E cleared).
    Enter_Queue_AI();
    if (!IsActive || IsInLimbo)
        return;
    // ---- end ----
    // m5.3's firing (TechnoClass::Combat_AI) in the class AIs' order:
    // after FootClass::AI (Unit 0x006FB100: Firing_AI, Rotation_AI).
    Combat_AI();
}

// m6.3: game.exe 0x004C93DE..0x004C9770, the move sound. While the
// locomotor moves (and the foot is not falling): one of MoveSound= (audio
// random) starts in +0x43C unless one plays; it outlasts a stop by 3
// frames, then ends (EndLooping, so a non-looping sample finishes). Every
// frame the kept sound follows the foot (Update_At). The exe also counts
// a path step (+0x430) as moving and tests +0x37D (not kept by the port);
// the falling, crashing and sinking voices of the same block are not
// ported.
void FootClass::Move_Sound_AI(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0)
        return;
    if (Is_Locomotor_Moving() && !IsFallingDown) {
        int n = type->MoveSound.Count();
        if (!IsMoveSoundPlaying && n > 0) {
            MoveSoundController.Stop();
            VocClass::Play_At(type->MoveSound[Audio_Random() % (unsigned)n], Coord, &MoveSoundController);
            IsMoveSoundPlaying = true;
        }
        MoveSoundDelay = 3;
    } else if (IsMoveSoundPlaying) {
        if (MoveSoundDelay != 0 && !IsFallingDown) {
            MoveSoundDelay--;
        } else {
            MoveSoundController.End_Looping();
            IsMoveSoundPlaying = false;
            MoveSoundDelay = 0;
        }
    }
    VocClass::Update_At(Coord, &MoveSoundController);
}

// Port: RA2_MOVE_TRACE=1 logs every frame of every foot with a
// destination or a moving locomotor, in the columns of the ra2ref traces
// (tools/ra2trace): frame, coordinate, cell, body facing (desired, start,
// timer start and length), turret desired, mission, path.
void FootClass::Move_Trace(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        char const *value = getenv("RA2_MOVE_TRACE");
        enabled = value != 0 && value[0] == '1';
    }
    if (!enabled || !IsActive || IsInLimbo)
        return;
    if (NavCom == 0 && !Is_Locomotor_Moving() && !PrimaryFacing.Is_Rotating() &&
        Frame - ArrivalFrame > 2)
        return;
    char path[PATH_LENGTH * 3 + 1];
    int len = 0;
    for (int i = 0; i < PATH_LENGTH && PathDirections[i] != PATH_END; i++)
        len += sprintf(path + len, i ? ",%d" : "%d", PathDirections[i]);
    path[len] = 0;
    CellStruct cell = Get_Cell();
    RA2Log("MOVE f=%d %s %08lX %d %d %d cell=(%d,%d) face=%d,%d,%d,%d tur=%d mis=%d path=%s", Frame,
           Name(), (unsigned long)UniqueID, Coord.X, Coord.Y, Coord.Z, cell.X, cell.Y,
           (unsigned short)PrimaryFacing.Desired, (unsigned short)PrimaryFacing.Start,
           PrimaryFacing.Timer.StartFrame, PrimaryFacing.Timer.TimeLeft,
           (unsigned short)TurretFacing.Desired, (int)Mission, path);
    // ---- m5.7-jumpjet ----
    // The flight of a jumpjet: height above the floor, locomotor state,
    // current/target speed (leptons per frame, truncated), target height.
    if (Locomotor != 0 && Locomotor->Kind() == LOCO_JUMPJET) {
        JumpjetLocomotionClass const *jj = static_cast<JumpjetLocomotionClass const *>(Locomotor);
        RA2Log("MOVEJJ f=%d %s %08lX h=%d state=%d spd=%d tgt=%d th=%d face=%d", Frame, Name(),
               (unsigned long)UniqueID, Height(), jj->State, (int)jj->CurrentSpeed, (int)jj->TargetSpeed,
               jj->TargetHeight, (unsigned short)jj->Facing.Current());
    }
    // ---- end ----
}

// ---- campaign pass: see Foot.h (0x004B65C0, TeamClass::LiberateMember).
void FootClass::Liberate_From_Team(void)
{
    TeamClass *team = Team_Of(this);
    if (team != 0)
        team->Liberate_Member(this);
}
// ---- end ----

// game.exe 0x004C9BD0, the movement part (see Foot.h). The audio end,
// the sensors and the aircraft tracker are not ported.
void FootClass::Limbo_Movement(void)
{
    if (IsInLimbo || Class_Of() == 0)
        return;
    Count_Neighbours(LastMapCoords, -1);
    Stop_Driver();
}

// vtable +0x28
void FootClass::Detach(AbstractClass *target, bool all)
{
    if (NavCom == target) {
        NavCom = 0;
        Unknown490 = 0;
    }
    if (LastDestination == target)
        LastDestination = 0;
    if (Unknown490 == target)
        Unknown490 = 0;
    // ---- m5.7-transport ----
    if (QueueUpToEnter == target)
        QueueUpToEnter = 0;
    // ---- end ----
    TechnoClass::Detach(target, all);
}

void FootClass::Assign_Destination_Cell(CellStruct const &cell, bool flag)
{
    Assign_Destination(Map[cell], flag);
}

bool FootClass::Is_Locomotor_Moving(void) const
{
    return Locomotor != 0 && Locomotor->Is_Moving();
}

// game.exe 0x004C8C90
void FootClass::Clear_Navigation(void)
{
    DestinationQueue.Clear();
}

// ---- m5.7-jumpjet ----
// The 0x117C radio message (see Foot.h): not ported.
void FootClass::Jumpjet_Crash_Landed(void)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: radio 0x117C (a crashed jumpjet on the ground; UnitClass 0x00709890)");
    }
}
// ---- end ----

// ---- m5.7-teleport ----
#include "Anim.h"
#include "Combat.h"

// game.exe 0x006FB100 / 0x00502D20, the warp part (see Foot.h). The
// temporal weapon's links (TemporalImUsing +0x208, TemporalTargetingMe
// +0x20C) are not ported: a unit held by a chrono weapon skips its AI as
// when TemporalTargetingMe is set.
bool FootClass::Chrono_Warp_AI(void)
{
    if ((BeingWarpedOut || WarpingOut) && Frame % 24 == 0) {
        AnimTypeClass *sparkle = Rule.Anims[RulesClass::AV_CHRONO_SPARKLE1];
        if (sparkle != 0) {
            CoordStruct at = Make_Coord(Coord.X + 0x78, Coord.Y + 0x78, Coord.Z);
            new AnimClass(sparkle, at, 0, 1, 0x600, 0);
        }
    }
    if (WarpingOut || (BeingWarpedOut && IsImmobilized)) {
        if (Locomotor != 0)
            Locomotor->Process();
        if (!IsActive)
            return true;
    }
    if (!BeingWarpedOut)
        return false;
    if (What_Am_I() == RTTI_INFANTRY) {
        if (TarCom != 0)
            Assign_Target(0);
        if (NavCom != 0)
            Assign_Destination(0, true);
    }
    return true;
}
// ---- end ----

// ---- Phase 5 finishing (combat): the obstacle attack of Start_Of_Move ----
// game.exe 0x004A3B14 (DriveLocomotionClass::Start_Of_Move, the second
// pass of MOVE_DESTROYABLE / MOVE_FRIENDLY_DESTROYABLE; Walk the same):
// the object in the next cell (CellClass 0x00471830, the pick at the
// cell's point 0,0 with fallbacks; the port takes the cell's first
// techno) is attacked when it is not an ally; with no object, a wall
// overlay (OverlayTypeClass +0x278) is attacked through the cell. The
// attack is FootClass::Override_Mission 0x004C7AC0 (MISSION_ATTACK,
// target, 0): the NavCom kept at +0x498, TechnoClass 0x006CD840 (the
// TarCom kept as SuspendedTarCom, MissionClass 0x00594D20, SetTarCom
// vtable +0x370), Assign_Destination(0, true). Without it the port's
// blocked unit asked for a new path every frame (a stuck unit, and the
// G3's slowest logic frames).
void Foot_Attack_Obstacle(FootClass *foot, CellClass *cell)
{
    if (foot == 0 || cell == 0)
        return;
    AbstractClass *target = 0;
    for (ObjectClass *o = cell->OccupierPtr; o != 0; o = o->Next) {
        if (o != foot && o->Is_Techno()) {
            HouseClass *owner = o->Owner();
            if (owner == 0 || foot->House == 0 || !foot->House->Is_Ally(owner))
                target = o;
            break;
        }
    }
    if (target == 0 && cell->OccupierPtr == 0 && cell->OverlayTypeIndex >= 0 &&
        cell->OverlayTypeIndex < OverlayTypeClass::Array.Count() &&
        OverlayTypeClass::Array[cell->OverlayTypeIndex]->Wall)
        target = cell;
    if (target == 0)
        return;
    foot->LastDestination = foot->NavCom;     // 0x004C7AC0: +0x498
    foot->SuspendedTarCom = foot->TarCom;     // 0x006CD840: +0x22C
    foot->Override_Mission(MISSION_ATTACK);   // 0x00594D20
    foot->Assign_Target(target);              // SetTarCom (vtable +0x370)
    foot->Assign_Destination(0, true);        // vtable +0x410
}
// ---- end ----

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. FootClass::Load (game.exe 0x004C9D10) /
// Save (0x004C9FE0): after TechnoClass's part two pointer vectors (the
// NavQueue +0x478 and the DestinationQueue +0x49C: u32 count + items),
// then the locomotor through OleSaveToStream (Locomotor_Persist,
// Locomotion.cpp). Load clears +0x490, +0x434 and +0x438 and requests
// fix-ups for +0x494, +0x498, +0x4C4, +0x4C8, +0x4CC, +0x4B8, +0x4BC,
// +0x580 and +0x588 (the last seven are not kept by the port: team
// links and the like, agent docs).

#include "TechnoPersist.h"

FootClass::FootClass(NoInitClass const &x) :
    TechnoClass(x)
{
    Locomotor = 0;
    PlanningPathIdx = -1;
    WaypointNearbyDelta = Make_Cell(0, 0);
    WaypointCell = Make_Cell(0, 0);
    ThreatAvoidanceCoefficient = 0.0;
    WalkedFramesSoFar = 0;
    IsMoveSoundPlaying = false;
    MoveSoundDelay = 0;
    CurrentMapCoords = Make_Cell(0, 0);
    LastMapCoords = Make_Cell(0, 0);
    LastFlightMapCoords = Make_Cell(0, 0);
    TubeCoord = Make_Coord(0, 0, 0);
    SpeedPercentage = 0.0;
    SpeedMultiplier = 1.0;
    Unknown490 = 0;
    NavCom = 0;
    LastDestination = 0;
    for (int i = 0; i < PATH_LENGTH; i++)
        PathDirections[i] = PATH_END;
    PathWaitTimes = 10;
    Coord568 = Make_Coord(0, 0, 0);
    TubeIndex = -1;
    TubeFaceIndex = 0;
    WaypointIndex = 0;
    ShouldScatter = false;
    IsScanLimited = false;
    IsInitiated = false;
    ShouldScan = false;
    IsDeploying = false;
    Unknown57C = false;
    IsFiring = false;
    Unknown57E = false;
    SkipNextMoveTo = false;
    TurretRotating = false;
    Unknown59A = false;
    Unknown59C = false;
    InIdleMode = false;
    Unknown59E = false;
    IsCrushing = false;
    MarksOccupation = true;
    IsWaitingBlockagePath = false;
    IsSinking = false;
    WasNavigating = false;
    ArrivalFrame = -100;
    IsCrashing = false;
    QueueUpToEnter = 0;
    AutocreateNo = true;
    AutocreateYes = true;
}

void FootClass::Persist(PersistImage &image)
{
    TechnoClass::Persist(image);
    image.Bool(0x325, IsSinking);
    image.Bool(0x379, AutocreateNo);
    image.Bool(0x37A, AutocreateYes);
    image.Ptr(0x3F8, QueueUpToEnter);
    image.I32(0x418, PlanningPathIdx);
    image.Cell(0x41C, WaypointNearbyDelta);
    image.Cell(0x420, WaypointCell);
    image.Double(0x428, ThreatAvoidanceCoefficient);
    image.I32(0x430, WalkedFramesSoFar);
    image.Cell(0x450, CurrentMapCoords);
    image.Cell(0x454, LastMapCoords);
    image.Cell(0x458, LastFlightMapCoords);
    image.Coord(0x45C, TubeCoord);
    image.Double(0x468, SpeedPercentage);
    image.Double(0x470, SpeedMultiplier);
    image.Ptr(0x494, NavCom);
    image.Ptr(0x498, LastDestination);
    // +0x4C4 the team, +0x4C8 the next member (Team.cpp keeps the chain
    // until the teams' Persist_Loaded rebuild their member lists).
    Team_Persist_Member(image, this);
    for (int i = 0; i < PATH_LENGTH; i++)
        image.I32(0x4D0 + 4 * i, PathDirections[i]);
    Persist_Timer(image, 0x530, PathDelayTimer);
    image.I32(0x53C, PathWaitTimes);
    Persist_Timer(image, 0x540, Timer540);
    Persist_Timer(image, 0x54C, SightTimer);
    Persist_Timer(image, 0x558, BlockagePathTimer);
    image.Coord(0x568, Coord568);
    image.I8(0x574, TubeIndex);
    image.I8(0x575, TubeFaceIndex);
    image.I8(0x576, WaypointIndex);
    image.Bool(0x577, ShouldScatter);
    image.Bool(0x578, IsScanLimited);
    image.Bool(0x579, IsInitiated);
    image.Bool(0x57A, ShouldScan);
    image.Bool(0x57B, IsDeploying);
    image.Bool(0x57C, Unknown57C);
    image.Bool(0x57D, IsFiring);
    image.Bool(0x57E, Unknown57E);
    image.Bool(0x598, SkipNextMoveTo);
    image.Bool(0x599, TurretRotating);
    image.Bool(0x59A, Unknown59A);
    image.Bool(0x59C, Unknown59C);
    image.Bool(0x59D, InIdleMode);
    image.Bool(0x59E, Unknown59E);
    image.Bool(0x59F, IsCrushing);
    image.Bool(0x5A0, MarksOccupation);
    image.Bool(0x5A1, IsWaitingBlockagePath);
    if (image.Loading) {
        // Load's own clears: the move sound (+0x434/+0x438) and +0x490.
        IsMoveSoundPlaying = false;
        MoveSoundDelay = 0;
        Unknown490 = 0;
        // Port-only state: no exe field (GuardScanTimer's Techno.h note
        // +0x244 is the ROF timer's place; it restarts expired).
        GuardScanTimer.Set(0);
        WasNavigating = false;
        ArrivalFrame = -100;
        IsCrashing = false;
    }
}

bool FootClass::Persist_Extra(PersistStream &stream)
{
    if (!TechnoClass::Persist_Extra(stream))
        return false;
    if (!Persist_Pointer_Vector(stream, NavQueue))
        return false;
    if (!Persist_Pointer_Vector(stream, DestinationQueue))
        return false;
    if (stream.Loading) {
        delete Locomotor;
        Locomotor = 0;
    }
    return Locomotor_Persist(stream, Locomotor);
}

// Port-only: Foots is the port's list of every foot object (the exe has
// none; Get_All fills the class lists).
void FootClass::Persist_Loaded(void)
{
    TechnoClass::Persist_Loaded();
    if (Foots.Index_Of(this) < 0)
        Foots.Add(this);
}
