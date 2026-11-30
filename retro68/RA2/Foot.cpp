// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass of game.exe 1.006 (Foot.cpp; see Foot.h). The path finding
// glue (UpdatePathfinding, FindPath) is in FootPath.cpp.

#include "Foot.h"

#include "AStar.h"

#include <stdlib.h>

#include "Ccini.h"
#include "Externs.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Locomotion.h"
#include "Map.h"
#include "Mouse.h"
#include "Rules.h"
#include "Scenario.h"
#include "Type.h"
#include "Unit.h"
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

// The mission rates (MissionControlClass at 0x00A403B0, +0x10 Rate in
// minutes, rules.ini [<mission name>] Rate=). Port stand-in until m5.1
// ports MissionControlClass: read once from RULES.INI.
double Mission_Rate(int mission)
{
    static double rates[MISSION_COUNT];
    static bool read = false;
    if (!read) {
        read = true;
        for (int i = 0; i < MISSION_COUNT; i++) {
            rates[i] = 0.016;
            if (RuleINI != 0)
                rates[i] = RuleINI->Get_Double(Mission_Name(i), "Rate", rates[i]);
        }
    }
    if (mission < 0 || mission >= MISSION_COUNT)
        return 0.016;
    return rates[mission];
}

int Mission_Delay(int mission)
{
    // ftol(Rate * 900.0 [0x0079B608]).
    return (int)(Mission_Rate(mission) * 900.0);
}

} // namespace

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
    IsFallingDown(false),
    AutocreateNo(false),
    AutocreateYes(false)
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
    PathDelayTimer.Start_At(0);
    Timer540.Start_At(0);
    SightTimer.Start_At(0);
    BlockagePathTimer.Start_At(0);
    GuardScanTimer.Start_At(0);
    Foots.Add(this);
}

FootClass::~FootClass(void)
{
    delete Locomotor;
    Locomotor = 0;
    Foots.Remove(this);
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

// game.exe 0x004C8730 (inferred name; spec m5.2 spec-foot 4.2). The
// level and bridge test: the port has no bridges and no tunnels yet, so
// a cell on another level than the mover's (more than one step) is the
// only refusal it makes.
MoveType FootClass::Check_Level(CellClass *cell, int facing, int level, CellClass *from, bool flag)
{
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
    if (target == 0) {
        // Aircraft attacking keep moving (TarCom; aircraft are later).
        if (Locomotor != 0)
            Locomotor->Stop_Moving();
        NavCom = 0;
    } else {
        // +0x25C (an attached object) is not ported.
        if (Locomotor != 0) {
            if (Locomotor->Kind() == LOCO_HOVER && PathDelayTimer.Expired())
                PathDelayTimer.Start_At(1);
            if (SkipNextMoveTo) {
                SkipNextMoveTo = false;
            } else {
                Locomotor->Move_To(target->Destination_Coord(this));
            }
        }
    }
    IsWaitingBlockagePath = false;
    BlockagePathTimer.Start_At(Rule.BlockagePathDelay);
    PathDelayTimer.Start_At(0);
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
    // HasAbility(0) (veteran FASTER): veterancy follows with combat.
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
    int delay = Mission_Delay(Mission);
    return delay + Scen.Random.Random_Ranged(0, 2);
}

// game.exe 0x004C4660 (no targets yet: the scan and the engineer's repair
// branch come with combat).
int FootClass::Mission_Guard(void)
{
    int rate = Mission_Delay(Mission);
    int remaining = GuardScanTimer.Remaining();
    if (remaining != 0)
        return remaining;
    return rate + Scen.Random.Random_Ranged(0, 2);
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
