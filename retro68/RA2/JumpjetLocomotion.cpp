// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// m5.7-jumpjet: JumpjetLocomotionClass of game.exe 1.006 (see
// JumpjetLocomotion.h).
//
// Exactness: the logic runs under the game's x87 control word (53-bit
// precision, rounding toward zero; Logic_FPU_Enter). The products below
// are exact in double (floats or small integers times small integers);
// the chop matters in Fast_ArcTan2, the facing scale, 2 pi / (15 /
// Wobbles), Fast_Sin/Fast_Cos and the Fast_Sqrt distance, each kept in
// the exe's operand order.

#include "JumpjetLocomotion.h"

#include "Cell.h"
#include "Foot.h"
#include "Infantry.h"
#include "Layer.h"
#include "Map.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Rules.h"
#include "Scenario.h"
#include "Ftimer.h"
#include "Type.h"
#include "WalkLocomotion.h"
#include "ra2_platform.h"
#include "Locomotion.h"  // m5.7 (Loco_Trace_Once)

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;

namespace {

// 0x0079B628 -16383/(pi/2), 0x0079B620 -(pi/2)/16383, 0x0079B630 pi/2
// (as in WalkLocomotion.cpp), 0x0079C9B8 2 pi, 0x007A5398 15.0,
// 0x007A05D8 0.75, 0x0079D568 1.5.
double const RadiansToDir = -10430.060040584269;
double const DirToRadians = -9.587672516830327e-05;
double const HalfPi = 1.5707963267948966;
double const TwoPi = 6.283185307179586;

// 0x00A6E418 LevelHeight (104) and 0x00A6E408 BridgeHeight (416).
int const BridgeHeight = 4 * CELL_HEIGHT;

// 0x00851AC0 AdjacentCoord (Point2D per FacingType, built by 0x004916D0).
int const AdjacentCoordX[8] = {0, 256, 256, 256, 0, -256, -256, -256};
int const AdjacentCoordY[8] = {-256, -256, 0, 256, 256, 256, 0, -256};
// The cell offsets of CellClass::GetNeighbourCell (0x00476AC0).
int const AdjacentCellX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
int const AdjacentCellY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

bool Is_Empty(CoordStruct const &c)
{
    return c.X == 0 && c.Y == 0 && c.Z == 0;
}

CoordStruct Empty_Coord(void)
{
    return Make_Coord(0, 0, 0);
}

bool Same_Cell(CellStruct const &a, CellStruct const &b)
{
    return a.X == b.X && a.Y == b.Y;
}

bool Is_Bridge(CellClass const *cell)
{
    return (cell->Flags & 0x100) != 0;
}

// __ftol (0x0077F110): truncation.
inline int Ftol(double value)
{
    return (int)(long long)value;
}

// The exe's inline direction from `from` to `to`: Fast_ArcTan2 of
// (from.Y - to.Y, to.X - from.X), as a DirStruct.
short Dir_From(CoordStruct const &from, CoordStruct const &to)
{
    double y = (double)(from.Y - to.Y);
    double x = (double)(to.X - from.X);
    double r = Fast_ArcTan2(y, x);
    return (short)Ftol((r - HalfPi) * RadiansToDir);
}

// The owner's vtable +0x1B0 (Height): above the floor, less the bridge
// deck when the object stands on it.
int Owner_Height(FootClass const *owner)
{
    return owner->Height() - (owner->OnBridge ? BridgeHeight : 0);
}

// game.exe 0x005D4920 (ObjectClass::Set_Z, inferred name): the Z
// coordinate, with the object lifted and put down again while it is down.
void Owner_Set_Z(FootClass *owner, int z)
{
    if (owner->IsDown) {
        owner->Mark(MARK_UP);
        owner->Coord.Z = z;
        owner->Mark(MARK_DOWN);
    } else {
        owner->Coord.Z = z;
    }
}

bool Owner_Is_Entering(FootClass *owner)
{
    return owner->MissionQueue == MISSION_ENTER || owner->Get_Mission() == MISSION_ENTER;
}

bool Owner_Balloon(FootClass *owner)
{
    TechnoTypeClass const *type = owner->Techno_Type_Class();
    return type != 0 && type->BalloonHover;
}

int Owner_Speed_Type(FootClass *owner)
{
    TechnoTypeClass const *type = owner->Techno_Type_Class();
    return type != 0 ? type->SpeedType : 0;
}

// The aircraft tracker (AircraftTrackerClass 0x00839EA0) is not ported;
// its Add/Update/Remove keep the owner's LastFlightMapCoords (vtable
// +0x2CC), which the hover state reads.
void Tracker_Add(FootClass *owner)
{
    owner->LastFlightMapCoords = owner->Get_Cell();  // 0x004131E0
}

void Tracker_Update(FootClass *owner)
{
    CellStruct cell = owner->Get_Cell();
    if (!Same_Cell(cell, owner->LastFlightMapCoords))
        owner->LastFlightMapCoords = cell;  // 0x00413600
}

void Tracker_Remove(FootClass *owner)
{
    owner->LastFlightMapCoords = Make_Cell(0, 0);  // 0x00413310 (0x00839E68)
}

// game.exe 0x006D1470 -> 0x00615360: the AI script event of the owner's
// +0x408 object (teams and scripts); not ported.
void Script_Event(void)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: JumpjetLocomotionClass script event 0x006D1470 (owner +0x408)");
    }
}

} // namespace

// game.exe 0x0052F160
JumpjetLocomotionClass::JumpjetLocomotionClass(void) :
    TurnRate(0),
    Speed(0),
    Climb(0.0f),
    Crash(0.0f),
    Height(0),
    Accel(0.0f),
    Wobbles(0.0f),
    Deviation(0),
    NoWobbles(false),
    IsMoving(false),
    State(JJ_GROUNDED),
    CurrentSpeed(0.0),
    TargetSpeed(0.0),
    TargetHeight(0),
    WobblePhase(0.0),
    Reserved(false)
{
    DestinationCoord = Empty_Coord();
    // The ROT of Rules [JumpjetControls] TurnRate (Rules +0x368; not read
    // by the port); Link_To_Object sets the type's before any use.
    Facing.Set_ROT(4);
    Facing.Set_Desired(0x4000);
    Facing.Set(0x4000);
}

JumpjetLocomotionClass::~JumpjetLocomotionClass(void)
{
}

// game.exe 0x0052F230
void JumpjetLocomotionClass::Link_To_Object(FootClass *object)
{
    TechnoTypeClass const *type = object != 0 ? object->Techno_Type_Class() : 0;
    if (type != 0) {
        TurnRate = type->JumpjetTurnRate;
        Speed = type->JumpjetSpeed;
        Climb = type->JumpjetClimb;
        Crash = type->JumpjetCrash;
        Height = type->JumpjetHeight;
        if (Height < 2 * CELL_HEIGHT)
            Height = 2 * CELL_HEIGHT;
        Accel = type->JumpjetAccel;
        Wobbles = type->JumpjetWobbles;
        Deviation = type->JumpjetDeviation;
        NoWobbles = type->JumpjetNoWobbles;
    }
    // The exe makes a new FacingClass with the type's turn rate.
    Facing = FacingClass();
    Facing.Set_ROT(TurnRate);
    Facing.Set_Desired(0x4000);
    Facing.Set(0x4000);
    LocomotionClass::Link_To_Object(object);
}

// game.exe 0x0052F360
CoordStruct JumpjetLocomotionClass::Destination(void)
{
    return Is_Moving() ? DestinationCoord : Empty_Coord();
}

// game.exe 0x005312D0
CoordStruct JumpjetLocomotionClass::Head_To_Coord(void)
{
    if (State == JJ_GROUNDED)
        return Owner->Coord;
    return DestinationCoord;
}

// game.exe 0x0052FB70: the owner's body facing.
void JumpjetLocomotionClass::Do_Turn(short dir)
{
    Owner->PrimaryFacing.Set(dir);
}

// game.exe 0x0052FC10
LayerType JumpjetLocomotionClass::In_Which_Layer(void)
{
    int h = Owner_Height(Owner);
    if (!Owner->OnBridge && Is_Bridge(Map[Owner->Get_Cell()]) && h >= BridgeHeight && !Owner->IsFallingDown)
        h -= BridgeHeight;
    if (h == 0)
        return LAYER_GROUND;
    if (h >= Height)
        return LAYER_TOP;
    return LAYER_AIR;
}

// game.exe 0x00530AE0
bool JumpjetLocomotionClass::Is_Moving_Now(void)
{
    return State != JJ_GROUNDED && State != JJ_HOVERING;
}

// game.exe 0x00531250
void JumpjetLocomotionClass::Mark_All_Occupation_Bits(int mark)
{
    if (mark != 0)
        return;
    CoordStruct head = Head_To_Coord();
    if (Is_Empty(head))
        return;
    if (State != JJ_GROUNDED && !Reserved)
        return;
    Owner->Clear_Occupation_Bits(head);
    Reserved = false;
}

// game.exe 0x0052F3C0
bool JumpjetLocomotionClass::Process(void)
{
    LayerType old = In_Which_Layer();
    if (Is_Moving() || Is_Moving_Now()) {
        Movement_AI();
        if (!Owner->IsActive)
            return false;
        // HouseClass 0x0051FC80 (ion storm) is false in 1.006: no crash.
        if (Owner->IsCrashing && State != JJ_CRASHING && State != JJ_CRASHED && Owner_Height(Owner) > 0) {
            TargetHeight = -5;
            Set_State(JJ_CRASHING);
            if (Owner->What_Am_I() == RTTI_INFANTRY)
                static_cast<InfantryClass *>(Owner)->Do_Action(0x22, false, false);
        }
        switch (State) {
        case JJ_GROUNDED:
            Process_Grounded();
            break;
        case JJ_ASCENDING:
            Process_Ascending();
            break;
        case JJ_HOVERING:
            Process_Hovering();
            break;
        case JJ_CRUISING:
            Process_Cruising();
            break;
        case JJ_DESCENDING:
            Process_Descending();
            break;
        case JJ_CRASHING:
            Process_Crashing();
            break;
        default:
            break;
        }
        // Not ported: a selected object of another house that moves under
        // the shroud is unselected (0x00568140, 0x005683C0); the player's
        // discovery of it (vtable +0x180).
    }
    if (Owner->IsActive && In_Which_Layer() != old)
        Submit_To_Layer(Owner);
    return false;
}

// game.exe 0x0052FCA0
void JumpjetLocomotionClass::Process_Grounded(void)
{
    if (!Is_Moving())
        return;
    Owner->Set_Speed(1.0);
    Facing.Set(Owner->PrimaryFacing.Current());
    CurrentSpeed = 0.0;
    TargetSpeed = 0.0;
    TargetHeight = Height;
    if (Same_Cell(Owner->LastFlightMapCoords, Make_Cell(0, 0)))
        Tracker_Add(Owner);
    Set_State(JJ_ASCENDING);
}

// The inline random retarget (0x0052FE08, 0x0053034C, 0x005305B0).
void JumpjetLocomotionClass::Move_To_Neighbour(CellStruct const &cell)
{
    int dir = Scen.Random.Random_Ranged(0, 7);
    CellClass *next = Map[Make_Cell(cell.X + AdjacentCellX[dir], cell.Y + AdjacentCellY[dir])];
    Owner->Assign_Destination(next);
}

int JumpjetLocomotionClass::Height_Over_Ground(void)
{
    int h = Owner_Height(Owner);
    if (!Owner->OnBridge && Is_Bridge(Map[Owner->Get_Cell()]) && h >= BridgeHeight)
        h -= BridgeHeight;
    return h;
}

// game.exe 0x0052FD50
void JumpjetLocomotionClass::Process_Ascending(void)
{
    int h = Height_Over_Ground();
    CellStruct cell = Owner->Get_Cell();
    Tracker_Update(Owner);
    if (h >= TargetHeight) {
        if (Map[Owner->Get_Cell()]->Jumpjet_Taken(Owner)) {
            Move_To_Neighbour(cell);
            Set_State(JJ_CRUISING);
        } else {
            Map[Owner->Get_Cell()]->Set_Jumpjet(Owner);
            Set_State(JJ_HOVERING);
        }
        return;
    }
    int limit;
    if (Owner->What_Am_I() == RTTI_UNIT && Owner_Balloon(Owner))
        limit = TargetHeight / 2;
    else
        limit = TargetHeight / 4;
    if (h <= limit)
        return;
    TargetSpeed = (double)Speed;
    Facing.Set_Desired(Dir_From(Owner->Coord, DestinationCoord));
    // Not ported: radio contact 0 a factory (BuildingType +0x1357, +0x1367,
    // +0x1368) gets the 0x117B message (the object left it).
    if (Same_Cell(cell, Coord_Cell(DestinationCoord)) && !Owner_Balloon(Owner)) {
        TargetHeight = Owner_Height(Owner);
        Set_State(JJ_CRUISING);
    }
}

// game.exe 0x0052FFF0
void JumpjetLocomotionClass::Process_Hovering(void)
{
    if (!Is_Moving())
        return;
    if (DestinationCoord.X == Owner->Coord.X && DestinationCoord.Y == Owner->Coord.Y) {
        if (Owner->TarCom == 0) {
            Set_State(Owner_Balloon(Owner) ? JJ_HOVERING : JJ_DESCENDING);
            Script_Event();
        }
        return;
    }
    Facing.Set_Desired(Dir_From(Owner->Coord, DestinationCoord));
    CellClass *own = Map[Owner->Get_Cell()];
    if (own->Jumpjet == 0) {
        CellClass *last = Map[Owner->LastFlightMapCoords];
        if (last->Jumpjet == Owner)
            last->Set_Jumpjet(0);
    }
    Map[Owner->Get_Cell()]->Set_Jumpjet(0);
    Set_State(JJ_CRUISING);
}

// game.exe 0x00530180
void JumpjetLocomotionClass::Process_Cruising(void)
{
    CoordStruct c = Owner->Coord;
    CellStruct cell = Owner->Get_Cell();
    Tracker_Update(Owner);
    Facing.Set_Desired(Dir_From(c, DestinationCoord));
    int diff = ((((unsigned short)Facing.Difference() >> 7) + 1) >> 1) & 0xFF;
    bool balloon = Owner_Balloon(Owner);
    int dx = c.X - DestinationCoord.X;
    int dy = c.Y - DestinationCoord.Y;
    int dist = Ftol(Fast_Sqrt((double)dx * (double)dx + (double)dy * (double)dy));
    if (dist < 20) {
        CurrentSpeed = 0.0;
        TargetSpeed = 0.0;
        bool down = Owner->IsDown;
        Owner->IsDown = false;
        Owner->Set_Coord(Make_Coord(DestinationCoord.X, DestinationCoord.Y, c.Z));
        Owner->IsDown = down;
        if (Owner->TarCom == 0 && !balloon) {
            TargetHeight = 0;
            Set_State(JJ_DESCENDING);
            Script_Event();
        } else if (Map[Owner->Get_Cell()]->Jumpjet_Taken(Owner)) {
            // The neighbour of the cell the frame started in.
            Move_To_Neighbour(cell);
        } else {
            Map[Owner->Get_Cell()]->Set_Jumpjet(Owner);
            Set_State(JJ_HOVERING);
        }
    } else {
        int s = Speed;
        if (dist < s) {
            TargetSpeed = (double)(s / 8);
            if (Owner->TarCom == 0)
                TargetHeight = Height / 2;
        } else if (dist < 2 * s) {
            TargetSpeed = (double)(s / 4);
            if (Owner->TarCom == 0)
                TargetHeight = Height / 2;
            if (diff > TurnRate) {
                TargetSpeed = (double)(s / 10);
                if (TargetSpeed < 1.0)
                    TargetSpeed = 1.0;
            }
        } else if (TurnRate != 0 && dist < s * 50 / TurnRate) {
            TargetSpeed = (double)(s / 2);
            if (Owner->TarCom == 0)
                TargetHeight = Ftol((double)Height * 0.75);
            if (diff > TurnRate * 5) {
                TargetSpeed = (double)(s / 5);
                if (TargetSpeed < 1.0)
                    TargetSpeed = 1.0;
            }
        } else {
            // (A TurnRate of 0 would divide by zero in the exe.)
            TargetHeight = Height;
            TargetSpeed = (double)s;
        }
    }
    int land = Map[Coord_Cell(DestinationCoord)]->LandType;
    if (balloon || land == LAND_WATER || land == LAND_BEACH)
        TargetHeight = Height;
}

// game.exe 0x00530550
void JumpjetLocomotionClass::Process_Descending(void)
{
    CellClass *dest = Map[Coord_Cell(DestinationCoord)];
    if ((dest->LandType == LAND_WATER || dest->LandType == LAND_BEACH) && !Owner_Is_Entering(Owner)) {
        if (Map[Owner->Get_Cell()]->Jumpjet_Taken(Owner)) {
            Move_To_Neighbour(Owner->Get_Cell());
            Set_State(JJ_CRUISING);
        } else {
            Map[Owner->Get_Cell()]->Set_Jumpjet(Owner);
            Set_State(JJ_HOVERING);
            TargetHeight = Height;
        }
        return;
    }
    MoveType move = Owner->Can_Enter_Cell(dest, -1, -1, 0, true);
    int spot = Coord_Spot(DestinationCoord);
    bool ok = dest->Is_Spot_Free(spot, Is_Bridge(dest)) || Reserved;
    if (Owner->What_Am_I() == RTTI_UNIT && spot == 0)
        ok = true;
    if (!Owner_Is_Entering(Owner)) {
        if (!ok) {
            Stop_Moving();
            return;
        }
        if (!Is_Bridge(Map[Coord_Cell(DestinationCoord)]) && (move > MOVE_MOVING_BLOCK ||
                                                             (move == MOVE_MOVING_BLOCK && !Reserved))) {
            Stop_Moving();
            return;
        }
        if (!Reserved) {
            Reserved = true;
            Owner->Mark_Occupation_Bits(DestinationCoord);
        }
    }
    TargetHeight = 0;
    if (Height_Over_Ground() != 0)
        return;
    Owner->Set_Speed(0.0);
    Owner->Mark(MARK_UP);
    Owner->Set_Coord(DestinationCoord);
    if (Owner->Coord.Z > Map.Get_Cell_Floor_Height(Owner->Coord) && Is_Bridge(Map[Owner->Get_Cell()]))
        Owner->OnBridge = true;
    Owner->Mark(MARK_DOWN);
    DestinationCoord = Empty_Coord();
    IsMoving = false;
    Owner->Per_Cell_Process(PCP_END);
    Owner->Assign_Destination(0, true);
    if (!Owner->IsActive || Owner->IsInLimbo || Owner->IsFallingDown)
        return;
    // Not ported: TechnoClass 0x006D5E90 (vtable +0x41C).
    Owner->Look();
    if (Owner->IsActive)
        Map.Reveal_Area3(Owner->Coord, Owner->LastSightRange - 3, Owner->LastSightRange + 3);
    CellClass *cell = Map[Owner->Get_Cell()];
    if (cell->Jumpjet == Owner)
        cell->Set_Jumpjet(0);
    Tracker_Remove(Owner);
    Set_State(JJ_GROUNDED);
    Reserved = false;
}

// game.exe 0x00530940
void JumpjetLocomotionClass::Process_Crashing(void)
{
    CoordStruct c = Owner->Coord;
    c.Z = Ftol((double)c.Z - Crash);
    Facing.Set_Desired((short)(Facing.Current() + 0x2D00));
    if (Map.Coordinates_Legal(Coord_Cell(c))) {
        Remove_From_Layer(Owner);
        Owner->Mark(MARK_UP);
        Owner->Set_Coord(c);
        Owner->Mark(MARK_DOWN);
        Submit_To_Layer(Owner);
    }
    if (Owner_Height(Owner) > 0)
        return;
    CellClass *cell = Map[Owner->Get_Cell()];
    if (cell->Jumpjet == Owner)
        cell->Set_Jumpjet(0);
    Tracker_Remove(Owner);
    TargetSpeed = 0.0;
    Set_State(JJ_CRASHED);
    Owner->Jumpjet_Crash_Landed();  // radio 0x117C
}

// game.exe 0x00531140
int JumpjetLocomotionClass::Ground_Ahead(void)
{
    CoordStruct c = Owner->Coord;
    int here = Map[Coord_Cell(c)]->Height_With_Objects();
    if (Is_Bridge(Map[Coord_Cell(c)]))
        here += BridgeHeight;
    if (!(CurrentSpeed > 0.0))
        return here;
    int dir = ((((unsigned short)Facing.Current() >> 12) + 1) >> 1) & 7;
    c.X += AdjacentCoordX[dir];
    c.Y += AdjacentCoordY[dir];
    int ahead = Map[Coord_Cell(c)]->Height_With_Objects();
    // The exe adds the bridge deck of the cell ahead to the own cell's
    // height, not to the one ahead.
    if (Is_Bridge(Map[Coord_Cell(c)]))
        here += BridgeHeight;
    if (ahead > here)
        return ahead;
    return (ahead + here) / 2;
}

// game.exe 0x00530B00
void JumpjetLocomotionClass::Movement_AI(void)
{
    bool markup = State != JJ_HOVERING && State != JJ_CRUISING;
    bool down = Owner->IsDown;
    if (markup)
        Owner->Mark(MARK_UP);
    else
        Owner->IsDown = false;

    if (!(TargetSpeed <= CurrentSpeed)) {
        CurrentSpeed = (double)Accel + CurrentSpeed;
        if (!(CurrentSpeed < (double)Speed))
            CurrentSpeed = (double)Speed;
    }
    if (TargetSpeed < CurrentSpeed) {
        double v = CurrentSpeed - (double)Accel * 1.5;
        if (v <= 0.0)
            v = 0.0;
        CurrentSpeed = v;
    }
    Owner->Set_Speed(CurrentSpeed / (double)Speed);

    bool samecell = Same_Cell(Owner->Get_Cell(), Coord_Cell(DestinationCoord));
    if ((State == JJ_HOVERING || State == JJ_CRUISING) && !NoWobbles)
        WobblePhase = TwoPi / (15.0 / (double)Wobbles) + WobblePhase;
    else
        WobblePhase = 0.0;
    int desired = Ftol((double)Fast_Sin(WobblePhase) * (double)Deviation + (double)TargetHeight);

    int z = Owner->Coord.Z;
    int floor = Map.Get_Cell_Floor_Height(Owner->Coord);
    if (Is_Bridge(Map[Owner->Get_Cell()]) && Owner->Coord.Z >= floor + BridgeHeight)
        floor += BridgeHeight;
    int height;
    if (State != JJ_DESCENDING && State != JJ_GROUNDED && (!samecell || Owner_Balloon(Owner)))
        height = z - Ground_Ahead();
    else
        height = z - floor;

    bool changed = false;
    if (height < desired) {
        int h = Owner_Height(Owner);
        if (Is_Bridge(Map[Owner->Get_Cell()]) && !Owner->OnBridge &&
            Owner->Coord.Z >= Map.Get_Cell_Floor_Height(Owner->Coord) + BridgeHeight)
            h -= BridgeHeight;
        if (h == 0) {
            Owner->Clear_Occupation_Bits(Owner->Coord);
            Owner->OnBridge = false;
        }
        if ((double)desired < (double)height + (double)Climb)
            z += desired - height;
        else
            z = Ftol((double)z + (double)Climb);
        changed = true;
    } else if (height > desired) {
        if ((double)desired <= (double)height - (double)Climb)
            z = Ftol((double)z - (double)Climb);
        else
            z += desired - height;
        if (!(z > floor))
            z = floor;
        if (height <= 0)
            height = 0;
        changed = true;
    }
    if (!Same_Cell(Owner->Get_Cell(), Coord_Cell(DestinationCoord))) {
        if (height < desired / 2)
            CurrentSpeed = 0.0;
        if (height < desired / 4)
            CurrentSpeed = 0.0;
    }
    if (changed) {
        Owner_Set_Z(Owner, z);
        if (markup)
            Owner->Mark(MARK_UP);
    }

    CoordStruct c = Owner->Coord;
    int speed = Ftol(CurrentSpeed);
    double angle = (double)((int)Facing.Current() - 0x3FFF) * DirToRadians;
    int y = Ftol((double)c.Y - (double)Fast_Sin(angle) * (double)speed);
    int x = Ftol((double)Fast_Cos(angle) * (double)speed + (double)c.X);
    Owner->Set_Coord(Make_Coord(x, y, c.Z));
    // Not ported: a building of the owner's ally with type +0x135A (a
    // laser fence post) in the new cell (0x00450CB0).
    Owner->PrimaryFacing.Set(Facing.Current());
    if (markup)
        Owner->Mark(MARK_DOWN);
    else
        Owner->IsDown = down;
}

// game.exe 0x0052F600
void JumpjetLocomotionClass::Move_To(CoordStruct to)
{
    if (!Is_Empty(DestinationCoord) && State != JJ_GROUNDED && Reserved) {
        Owner->Clear_Occupation_Bits(DestinationCoord);
        Reserved = false;
    }
    DestinationCoord = to;
    if (Is_Empty(to)) {
        IsMoving = false;
        return;
    }
    CellStruct cell = Coord_Cell(to);
    CellStruct const none = Make_Cell(0, 0);
    int speed = Owner_Speed_Type(Owner);
    bool unit = Owner->What_Am_I() == RTTI_UNIT;
    CellStruct near;
    if (unit && !Owner_Balloon(Owner))
        near = Map_Nearby_Location(cell, speed, -1, 9, false, 1, 1, false, false, false, false, none, false);
    else
        near = Map_Nearby_Location(cell, speed, -1, 9, Is_Bridge(Map[cell]), 1, 1, false, false, false, true,
                                   none, false);
    // 0x0049CB70: the free infantry spot of the cell (Z 0, so never the
    // bridge deck).
    CoordStruct centre = Make_Coord(near.X * 256 + 0x80, near.Y * 256 + 0x80, 0);
    CoordStruct r = Find_Infantry_Subposition(Map[near], centre, false, false);
    if (Is_Empty(r))
        return;
    r.Z = Map.Get_Cell_Floor_Height(r);
    if (Is_Bridge(Map[Coord_Cell(r)]))
        r.Z += BridgeHeight;
    if (!unit || (!Owner_Balloon(Owner) && !Owner_Is_Entering(Owner)))
        DestinationCoord = r;
    if (!Owner_Is_Entering(Owner))
        Owner->NavCom = Map[Coord_Cell(DestinationCoord)];
    IsMoving = true;
    if (State == JJ_DESCENDING) {
        Set_State(JJ_ASCENDING);
        TargetHeight = Height;
    }
}

// game.exe 0x0052F960
void JumpjetLocomotionClass::Stop_Moving(void)
{
    if (ScenarioLoading != 0 || !IsMoving)
        return;
    if (!Is_Empty(DestinationCoord) && State != JJ_GROUNDED && Reserved) {
        Owner->Clear_Occupation_Bits(DestinationCoord);
        Reserved = false;
    }
    TechnoTypeClass const *type = Owner->Techno_Type_Class();
    int mzone = type != 0 ? type->MovementZone : 0;
    CellStruct const none = Make_Cell(0, 0);
    CellStruct cell = Map_Nearby_Location(Owner->Get_Cell(), Owner_Speed_Type(Owner), -1, mzone, false, 1, 1,
                                          false, false, false, true, none, false);
    if (!Same_Cell(cell, none)) {
        CoordStruct c = Make_Coord(cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0);
        c.Z = Map.Get_Cell_Floor_Height(c);
        if (Is_Bridge(Map[cell]))
            c.Z += BridgeHeight;
        Move_To(c);
        return;
    }
    // Nowhere to go: the object is destroyed (Rules C4Warhead, forced).
    if (Owner->Strength > 0 && Rule.C4Warhead != 0) {
        int damage = Owner->Strength;
        Owner->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
        DestinationCoord = Empty_Coord();
    }
}

// Port: the state change in the log (the autotests wait for it).
void JumpjetLocomotionClass::Set_State(int state)
{
    if (state == State)
        return;
    CellStruct cell = Owner != 0 ? Owner->Get_Cell() : Make_Cell(0, 0);
    static char const *const names[] = {"grounded", "ascending", "hovering", "cruising",
                                        "descending", "crashing", "crashed"};
    if (Owner != 0)
        if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Jumpjet: %s %s at (%d,%d) height %d frame %d", Owner->Name(),
               state >= 0 && state <= JJ_CRASHED ? names[state] : "?", cell.X, cell.Y, Owner_Height(Owner),
               Frame);
    State = state;
}

// ---- Phase 7 (m7.2): save games (Locomotion.cpp Locomotor_Persist) ----
// game.exe 0x0052FBE0 / 0x0053D360: the image after LocomotionClass's part.

#include "TechnoPersist.h"

void JumpjetLocomotionClass::Persist(PersistImage &image)
{
    LocomotionClass::Persist(image);
    image.I32(0x18, TurnRate);
    image.I32(0x1C, Speed);
    image.Float(0x20, Climb);
    image.Float(0x24, Crash);
    image.I32(0x28, Height);
    image.Float(0x2C, Accel);
    image.Float(0x30, Wobbles);
    image.I32(0x34, Deviation);
    image.Bool(0x38, NoWobbles);
    image.Coord(0x3C, DestinationCoord);
    image.Bool(0x48, IsMoving);
    image.I32(0x4C, State);
    Persist_Facing(image, 0x50, Facing);
    image.Double(0x68, CurrentSpeed);
    image.Double(0x70, TargetSpeed);
    image.I32(0x78, TargetHeight);
    image.Double(0x80, WobblePhase);
    image.Bool(0x88, Reserved);
}
// ---- end Phase 7 ----
