// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HoverLocomotionClass of game.exe 1.006 (see HoverLocomotion.h).
// m5.7 (locomotors).
//
// Exactness: Process runs under the game's x87 control word (53-bit
// precision, rounding toward zero; Combat_Chop). The speed fraction
// ramps (1 / (HoverAcceleration * 900) per frame), the step along the
// heading (Fast_Sin/Fast_Cos of the 16-bit direction), the bob (a
// Fast_Sin wave of period HoverBob * 900 frames, 10% longer for objects
// with an even ID) and the vertical velocity are doubles in the exe's
// evaluation order; every ftol is a truncation (Ftol_Int).
//
// Not ported (no such objects or systems yet; each place says so): the
// save stream, tubes, crates (CollectCrate is "nothing there"), gates
// (MakeTraversable), Scatter (ScatterContent), attacking a blocking
// object (vtable +0x1DC), the cell shimmer (RevealCellObjects), radio
// links, the veins (ActivateVeins), the ion storm (Is_Ion_Sensitive's
// building test, IonSensitivesShouldBeOffline), the tilt of Draw_Matrix
// (the owner's +0x280/+0x284 tilt is never set in the port), the sinking
// of an unpowered hover on water (ObjectClass vtable +0xE4), the
// "can't move" sound and TeamClass::ScanLimit.

#include "HoverLocomotion.h"

#include <stdlib.h>
#include <string.h>

#include "Anim.h"
#include "Cell.h"
#include "Combat.h"
#include "Foot.h"
#include "Ftimer.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Matrix3d.h"
#include "Random.h"
#include "Rules.h"
#include "Scenario.h"
#include "Type.h"
#include "WalkLocomotion.h"
#include "ra2_platform.h"

namespace {

// 0x00851AC0 AdjacentCoord: the lepton offset of the neighbour cell per
// FacingType (0 north = -Y, clockwise).
int const AdjacentCoordX[8] = {0, 256, 256, 256, 0, -256, -256, -256};
int const AdjacentCoordY[8] = {-256, -256, 0, 256, 256, 256, 0, -256};

// Doubles of the exe.
double const OneDouble = 1.0;           // 0x0079A708
double const EvenIdBobFactor = 1.1;     // 0x007A32E0
double const FramesPerMinute = 900.0;   // 0x0079B608
double const TwoPi = 6.283185307179586; // 0x0079C9B8
double const HalfSpeed = 0.5;           // (immediate 0x3FE00000)
int const BridgeHeight = 4 * CELL_HEIGHT;  // 0x00A410A8 (416)

bool Is_Empty(CoordStruct const &c)
{
    return c.X == 0 && c.Y == 0 && c.Z == 0;
}

bool Same_Cell(CellStruct const &a, CellStruct const &b)
{
    return a.X == b.X && a.Y == b.Y;
}

bool Is_Bridge(CellClass const *cell)
{
    return cell != 0 && (cell->Flags & 0x100) != 0;
}

// The centre of the cell `coord` lies in, Z 0.
CoordStruct Cell_Centre(CoordStruct const &coord)
{
    CellStruct cell = Coord_Cell(coord);
    return Make_Coord(cell.X * 256 + 128, cell.Y * 256 + 128, 0);
}

// The exe's inline direction from `from` to `to` (Fast_ArcTan2 of
// (from.Y - to.Y, to.X - from.X), as a DirStruct: 0 north, clockwise).
short Dir_To(CoordStruct const &from, CoordStruct const &to)
{
    double y = (double)(from.Y - to.Y);
    double x = (double)(to.X - from.X);
    return Dir_From_Rad(Fast_ArcTan2(y, x));
}

// game.exe 0x005D47D0 (ObjectClass::GetCellLevel): the cell's level, 4
// more on a bridge.
int Cell_Level(FootClass const *foot)
{
    return Map[foot->Get_Cell()]->Level + (foot->OnBridge ? 4 : 0);
}

// The FootClass vtable +0x4C coordinate (0x004CA6F0): a tube's exit
// (no tubes), else the locomotor's head-to coordinate.
CoordStruct Foot_Head_To(FootClass *foot)
{
    return foot->Locomotor != 0 ? foot->Locomotor->Head_To_Coord() : foot->Center_Coord();
}

void Shift_Path(FootClass *foot)
{
    memmove(&foot->PathDirections[0], &foot->PathDirections[1],
            (PATH_LENGTH - 1) * sizeof(foot->PathDirections[0]));
    foot->PathDirections[PATH_LENGTH - 1] = PATH_END;
}

bool Gone(FootClass const *foot)
{
    return !foot->IsActive || foot->IsInLimbo || foot->IsFallingDown;
}

void Unported_Once(bool &done, char const *what)
{
    if (!done) {
        done = true;
        RA2Log("unported: HoverLocomotionClass %s", what);
    }
}

bool LoggedSink = false;
bool LoggedAttack = false;
bool LoggedScatter = false;
bool LoggedGate = false;

} // namespace

// game.exe 0x004FB8D0. FacingClass(0) (0x004B89F0): ROT 0 until
// Link_To_Object.
HoverLocomotionClass::HoverLocomotionClass(void) :
    DestinationCoord(Make_Coord(0, 0, 0)),
    HeadToCoord(Make_Coord(0, 0, 0)),
    Heading(),
    TargetSpeed(0.0),
    CurrentSpeed(0.0),
    Boost(1.0),
    ZVelocity(0.0),
    IsSpinning(false),
    Spin(0),
    IsPushed(false)
{
}

HoverLocomotionClass::~HoverLocomotionClass(void)
{
}

// game.exe 0x004FB960: the base link, then a new heading FacingClass
// with twice the type's ROT.
void HoverLocomotionClass::Link_To_Object(FootClass *object)
{
    LocomotionClass::Link_To_Object(object);
    Heading = FacingClass();
    TechnoTypeClass const *type = object != 0 ? object->Techno_Type_Class() : 0;
    Heading.Set_ROT(type != 0 ? type->ROT * 2 : 0);
}

// game.exe 0x004FC880
bool HoverLocomotionClass::Is_Moving(void)
{
    return !Is_Empty(DestinationCoord) || !Is_Empty(HeadToCoord);
}

// game.exe 0x004FC900
CoordStruct HoverLocomotionClass::Destination(void)
{
    return DestinationCoord;
}

// game.exe 0x004FC960
CoordStruct HoverLocomotionClass::Head_To_Coord(void)
{
    return Is_Empty(HeadToCoord) ? Owner->Coord : HeadToCoord;
}

// game.exe 0x004FBBF0. The tilt (the owner's +0x280/+0x284 floats at
// least 0.005: a pitch/roll matrix and key -1) is not ported (never
// set). An unpowered hover sits on the ground: the key gets the cell's
// ramp, the voxel drawer adds the slope (Objdraw).
Matrix3D HoverLocomotionClass::Draw_Matrix(int *key)
{
    if (!Is_Powered() && key != 0 && *key != -1)
        *key = (*key << 6) + Map[Owner->Get_Cell()]->SlopeIndex;
    return LocomotionClass::Draw_Matrix(key);
}

// game.exe 0x004FBF50 (key -1 only while tilted: never in the port).
Matrix3D HoverLocomotionClass::Shadow_Matrix(int *key)
{
    return LocomotionClass::Shadow_Matrix(key);
}

// game.exe 0x004FC8D0
bool HoverLocomotionClass::Is_Moving_Now(void)
{
    return Is_Moving() && TargetSpeed != 0.0;
}

// game.exe 0x004FDF40: a move still heading for its next cell keeps
// that cell (the destination becomes the cell it heads for).
void HoverLocomotionClass::Stop_Moving(void)
{
    if (DestinationCoord.X != HeadToCoord.X || DestinationCoord.Y != HeadToCoord.Y ||
        DestinationCoord.Z != HeadToCoord.Z) {
        DestinationCoord = Make_Coord(0, 0, 0);
        Owner->PathDirections[0] = PATH_END;
    }
}

// game.exe 0x004FDF90
void HoverLocomotionClass::Do_Turn(short dir)
{
    Owner->PrimaryFacing.Set_Desired(dir);
}

// game.exe 0x004FEC30. The owner's +0x98 (an unidentified ObjectClass
// field; 0 and 7 refuse the spin) is taken as allowing it.
void HoverLocomotionClass::Start_Spin(void)
{
    IsSpinning = true;
    Spin = Scen.Random.Random_Ranged(20, 30);
    if (Scen.Random.Random_Ranged(0, 99) < 50)
        Spin = -Spin;
}

// game.exe 0x004FE800
bool HoverLocomotionClass::Power_Off(void)
{
    if (Is_Powered())
        Start_Spin();
    if (Is_Moving())
        Stop_Moving();
    return LocomotionClass::Power_Off();
}

// game.exe 0x004FE880: powered, or still in the air.
bool HoverLocomotionClass::Is_Powered(void)
{
    return Powered || Owner->Height() > 0;
}

// game.exe 0x004FE8B0. False for a hover docked at a building with the
// type's +0x1357 flag (radio links and docks are not ported): true.
bool HoverLocomotionClass::Is_Ion_Sensitive(void)
{
    return true;
}

// game.exe 0x004FEA20: one cell in direction `dir` (a DirType >> 5
// FacingType) when it can be entered.
bool HoverLocomotionClass::Push(short dir)
{
    if (!Is_Powered() || IsPushed)
        return false;
    int f = ((unsigned short)dir >> 13) & 7;
    CoordStruct c = Owner->Coord;
    CoordStruct to = Cell_Centre(Make_Coord(c.X + AdjacentCoordX[f], c.Y + AdjacentCoordY[f], 0));
    CellClass *cell = Map[Coord_Cell(to)];
    if (Owner->Can_Enter_Cell(cell, -1, -1, 0, true) != MOVE_OK)
        return false;
    IsPushed = true;
    if (!Is_Moving()) {
        Move_To(to);
        return true;
    }
    Owner->PathDirections[0] = PATH_END;
    Clear_Head_To();
    HeadToCoord = to;
    int floor = Map.Get_Cell_Floor_Height(to);
    HeadToCoord.Z = floor;
    if (Owner->Coord.Z >= floor + 3 * CELL_HEIGHT)
        HeadToCoord.Z = floor + BridgeHeight;
    Owner->Mark_Occupation_Bits(HeadToCoord);
    return true;
}

// game.exe 0x004FEBD0: a push with a spin.
bool HoverLocomotionClass::Shove(short dir)
{
    bool pushed = Push(dir);
    if (Is_Powered())
        Start_Spin();
    return pushed;
}

// game.exe 0x004FEDD0
void HoverLocomotionClass::Mark_All_Occupation_Bits(int mark)
{
    if (mark == MARK_UP)
        Owner->Clear_Occupation_Bits(Head_To_Coord());
}

// game.exe 0x004FEE20
bool HoverLocomotionClass::Is_Moving_Here(CoordStruct to)
{
    CoordStruct h = Head_To_Coord();
    return Same_Cell(Coord_Cell(h), Coord_Cell(to)) && abs(h.Z - to.Z) <= CELL_HEIGHT;
}

void HoverLocomotionClass::Halt(void)
{
    TargetSpeed = 0.0;
    CurrentSpeed = 0.0;
    Owner->Set_Speed(0.0);
}

void HoverLocomotionClass::Clear_Head_To(void)
{
    if (!Is_Empty(HeadToCoord)) {
        Owner->Clear_Occupation_Bits(HeadToCoord);
        HeadToCoord = Make_Coord(0, 0, 0);
    }
}

// game.exe 0x004FDA80
void HoverLocomotionClass::Stop_Now(void)
{
    Halt();
    Clear_Head_To();
}

// game.exe 0x004FC9E0. The busy test (vtable +0x328) is false in the
// port; the ion storm's power-off (House IonSensitivesShouldBeOffline)
// is not ported.
void HoverLocomotionClass::Move_To(CoordStruct to)
{
    DestinationCoord = to;
    DestinationCoord.Z = Map.Get_Cell_Floor_Height(to);
    if (Is_Bridge(Map[Coord_Cell(to)]))
        DestinationCoord.Z += BridgeHeight;
    if (Is_Empty(to) || !Is_Powered())
        return;
    if (!Is_Moving_Now()) {
        Owner->Set_Speed(1.0);
        Path_AI(0);
        Next_Cell(true);
        return;
    }
    if (!Is_Empty(HeadToCoord))
        return;
    TargetSpeed = 1.0;
    Owner->Set_Speed(1.0);
    Path_AI(0);
    Next_Cell(true);
}

// game.exe 0x004FB9D0
void HoverLocomotionClass::Bob(void)
{
    FootClass *foot = Owner;
    int const hover = Rule.HoverHeight;
    int height = foot->Height();
    int lift = height;
    int pd = foot->PathDirections[0];
    if (pd != PATH_END) {
        CoordStruct ahead = foot->Coord;
        ahead.X += AdjacentCoordX[pd & 7];
        ahead.Y += AdjacentCoordY[pd & 7];
        if (Map.Get_Cell_Floor_Height(ahead) > Map.Get_Cell_Floor_Height(foot->Coord))
            lift = height - hover;
    }
    int base = Ftol_Int((double)height + ZVelocity);
    // IRTTITypeInfo slot 4 (Fetch_ID): the object's unique ID.
    int id = (int)foot->UniqueID;
    double period = ((id & 1) ? OneDouble : EvenIdBobFactor) * Rule.HoverBob * FramesPerMinute;
    int phase = (Frame + id * 2) % Ftol_Int(period);
    double wave = (double)Fast_Sin((double)phase * TwoPi / period);
    int newheight = Ftol_Int(wave + wave + (double)base);
    if (newheight < 0) {
        ZVelocity = 0.0;
        newheight = 0;
    }
    bool down = foot->IsDown;
    foot->IsDown = false;
    foot->Set_Height(newheight);
    foot->IsDown = down;
    if (lift < hover) {
        if (Powered) {  // the base flag (0x0053D230), not Is_Powered
            double h = (double)hover;
            ZVelocity += (h + h - (double)lift) / h * (double)CombatRules.Gravity;
        }
        if (lift < hover / 4)
            ZVelocity += (double)(CombatRules.Gravity / 3);
    }
    ZVelocity = ZVelocity - (double)CombatRules.Gravity;
    ZVelocity = ZVelocity * Rule.HoverDampen;
}

// game.exe 0x004FDAF0
void HoverLocomotionClass::Velocity_AI(void)
{
    FootClass *foot = Owner;
    if (Is_Moving() && !Is_Empty(HeadToCoord)) {
        CoordStruct center = foot->Center_Coord();
        short dir = Dir_To(center, HeadToCoord);
        if (IsPushed)
            Heading.Set(dir);
        else
            Heading.Set_Desired(dir);
        bool aligned = false;
        if (Is_Powered()) {
            int diff = (short)(Heading.Current() - dir);
            aligned = abs(diff) <= 0x2000;
        }
        if (aligned || IsPushed) {
            bool near;
            if (Is_Empty(DestinationCoord)) {
                near = Coord_Length(center.X - HeadToCoord.X, center.Y - HeadToCoord.Y,
                                    center.Z - HeadToCoord.Z) < 256;
            } else {
                near = Coord_Length(center.X - DestinationCoord.X, center.Y - DestinationCoord.Y,
                                    center.Z - DestinationCoord.Z) < 256;
            }
            if (near) {
                TargetSpeed = HalfSpeed;
            } else {
                TargetSpeed = 1.0;
                if (IsPushed)
                    CurrentSpeed = 1.0;
            }
        } else {
            TargetSpeed = 0.0;
        }
        if (TargetSpeed > 0.0) {
            Boost = 1.0;
            int pd = foot->PathDirections[0];
            if (pd != PATH_END && pd == foot->PathDirections[1])
                Boost = Rule.HoverBoost;
        }
        double target = Boost * TargetSpeed;
        if (target > OneDouble)
            target = OneDouble;
        if (target > CurrentSpeed) {
            double v = OneDouble / (Rule.HoverAcceleration * FramesPerMinute) + CurrentSpeed;
            CurrentSpeed = v < target ? v : target;
        }
        if (target < CurrentSpeed) {
            double v = CurrentSpeed - OneDouble / (Rule.HoverBrake * FramesPerMinute);
            CurrentSpeed = v <= 0.0 ? 0.0 : v;
        }
        if (TargetSpeed > 0.0 && !IsPushed) {
            CoordStruct t = HeadToCoord;
            int pd = foot->PathDirections[0];
            if (pd != PATH_END && pd != 8) {
                t.X += AdjacentCoordX[pd & 7];
                t.Y += AdjacentCoordY[pd & 7];
            }
            foot->PrimaryFacing.Set_Desired(Dir_To(foot->Center_Coord(), t));
        }
        return;
    }
    if (Is_Moving() && Is_Empty(HeadToCoord)) {
        foot->Set_Speed(1.0);
        Path_AI(0);
        Next_Cell(true);
    }
}

// game.exe 0x004FDFD0. The TarCom branch (vtable +0x354) is not taken
// by a move order.
void HoverLocomotionClass::Trim_Path(void)
{
    FootClass *foot = Owner;
    if (!Is_Moving() || foot->PathDirections[0] == PATH_END || foot->NavCom == 0)
        return;
    RTTIType what = foot->NavCom->What_Am_I();
    if (what != RTTI_UNIT && what != RTTI_INFANTRY)
        return;
    CoordStruct c = foot->Center_Coord();
    int n = Coord_Length(c.X - DestinationCoord.X, c.Y - DestinationCoord.Y,
                         c.Z - DestinationCoord.Z) / 256;
    if (n < PATH_LENGTH)
        foot->PathDirections[n] = PATH_END;
}

// game.exe 0x004FE0F0
void HoverLocomotionClass::Path_AI(int mode)
{
    FootClass *foot = Owner;
    Trim_Path();
    int pd = foot->PathDirections[0];
    if (!Is_Empty(DestinationCoord) && Same_Cell(foot->Get_Cell(), Coord_Cell(DestinationCoord)) &&
        abs(Foot_Head_To(foot).Z - DestinationCoord.Z) < 2 * CELL_HEIGHT) {
        Stop_Moving();
        foot->Assign_Destination(0);
        return;
    }
    if (pd != PATH_END || Is_Empty(DestinationCoord))
        return;
    if (Same_Cell(foot->Get_Cell(), Coord_Cell(DestinationCoord)) &&
        abs(Foot_Head_To(foot).Z - DestinationCoord.Z) <= 2 * CELL_HEIGHT)
        return;
    if (foot->PathDelayTimer.Remaining() != 0)
        return;
    if (foot->Update_Pathfinding(Coord_Cell(DestinationCoord), 0, mode)) {
        foot->PathDelayTimer.Set(Ftol_Int(Rule.PathDelay * FramesPerMinute));
        // A standing own object right ahead while the destination is
        // close: the move ends there (allied techno, no radio link).
        CoordStruct c = foot->Center_Coord();
        int f = foot->PathDirections[0] & 7;
        CellStruct next = Coord_Cell(Make_Coord(c.X + AdjacentCoordX[f], c.Y + AdjacentCoordY[f], 0));
        if (Map.Is_Within_Usable_Area(next, true)) {
            CellClass *cell = Map[next];
            if (foot->Can_Enter_Cell(cell, foot->PathDirections[0], Cell_Level(foot)) == MOVE_TEMP) {
                // CellClass::FindTechnoNearestTo + the alliance test
                // (0x004E5580): MOVE_TEMP is an own standing object.
                if (Coord_Length(c.X - DestinationCoord.X, c.Y - DestinationCoord.Y,
                                 c.Z - DestinationCoord.Z) < Rule.CloseEnough &&
                    abs(DestinationCoord.Z - foot->Coord.Z) < 2 * CELL_HEIGHT &&
                    Map[foot->Get_Cell()]->LandType != LAND_TUNNEL) {
                    Stop_Moving();
                    foot->Assign_Destination(0, true);
                    return;
                }
                // not ported: CellClass::ScatterContent (the blocker makes way).
                Unported_Once(LoggedScatter, "ScatterContent (a blocker does not make way)");
            }
        }
        foot->PathWaitTimes = 10;
        return;
    }
    foot->PathDelayTimer.Set(Ftol_Int(Rule.PathDelay * FramesPerMinute));
    if (!foot->Is_Destination_Reachable(DestinationCoord)) {
        foot->Assign_Destination(0);
        return;
    }
    bool done = false;
    if (foot->Mission != MISSION_ENTER) {
        CoordStruct c = foot->Center_Coord();
        if (Coord_Length(c.X - DestinationCoord.X, c.Y - DestinationCoord.Y,
                         c.Z - DestinationCoord.Z) < Rule.CloseEnough &&
            (foot->Get_Mission() == MISSION_MOVE || foot->Get_Mission() == MISSION_AREA_GUARD)) {
            foot->Assign_Destination(0);
            if (!foot->IsActive)
                return;
            done = true;
        }
    }
    if (!done) {
        if (foot->PathWaitTimes < 1) {
            foot->Assign_Destination(0);
            if (!foot->IsActive)
                return;
            // not ported: the "can't move" sound while ShouldScan.
            foot->ShouldScan = false;
        } else {
            foot->PathWaitTimes--;
        }
    }
    if (!Is_Moving() && foot->TarCom != 0 && !foot->In_Range(foot->TarCom, 0)) {
        foot->IsScanLimited = true;
        // not ported: TeamClass::ScanLimit of the foot's team.
        foot->Assign_Target(0);
    }
    Clear_Head_To();
    Stop_Moving();
}

// game.exe 0x004FCBC0
int HoverLocomotionClass::Next_Cell(bool retry)
{
    FootClass *foot = Owner;
    Clear_Head_To();
    // The busy test (vtable +0x328) is false in the port.
    if (!Is_Moving() || Is_Empty(DestinationCoord))
        return 0;
    int pd = foot->PathDirections[0];
    if (pd == 8) {
        // not ported: tubes (no RA2 map has them).
        foot->PathDirections[0] = PATH_END;
        return 0;
    }
    if (pd == PATH_END) {
        Path_AI(0);
        return 0;
    }
    CoordStruct c = foot->Coord;
    CoordStruct ahead = Make_Coord(c.X + AdjacentCoordX[pd & 7], c.Y + AdjacentCoordY[pd & 7], c.Z);
    HeadToCoord = Cell_Centre(ahead);
    int floor = Map.Get_Cell_Floor_Height(HeadToCoord);
    HeadToCoord.Z = floor;
    if (floor + 3 * CELL_HEIGHT <= foot->Coord.Z)
        HeadToCoord.Z = floor + BridgeHeight;
    // not ported: CellClass::CollectCrate (no crates: "nothing there").
    if (Gone(foot))
        return MOVE_NO;
    if (Is_Bridge(Map[Coord_Cell(ahead)]) != foot->OnBridge)
        foot->IsDeploying = true;  // +0x57B (a bridge level change ahead; inferred)
    CellClass *cell = Map[Coord_Cell(HeadToCoord)];
    int r = foot->Can_Enter_Cell(cell, pd, Cell_Level(foot), 0, true);
    switch (r) {
    case MOVE_OK:
        foot->Per_Cell_Process(PCP_END);
        if (Gone(foot))
            return MOVE_NO;
        if (foot->IsWithinUsableArea)
            foot->Mark_Occupation_Bits(HeadToCoord);
        Shift_Path(foot);
        foot->CurrentMapCoords = Coord_Cell(HeadToCoord);
        return MOVE_OK;

    case MOVE_CLOAK:
    case MOVE_NO:
        // not ported: CellClass::RevealCellObjects (the shimmer).
        if (retry) {
            Stop_Now();
            foot->PathDelayTimer.Set(0);
            foot->PathDirections[0] = PATH_END;
            Path_AI(0);
            r = Next_Cell(false);
        }
        if (r != MOVE_OK) {
            HeadToCoord = Make_Coord(0, 0, 0);
            Halt();
        }
        return r;

    case MOVE_MOVING_BLOCK: {
        HeadToCoord = Make_Coord(0, 0, 0);
        Halt();
        if (!foot->IsWaitingBlockagePath) {
            foot->IsWaitingBlockagePath = true;
            foot->BlockagePathTimer.Set(Rule.BlockagePathDelay);
        }
        if (foot->PathDelayTimer.Expired())
            foot->PathDirections[0] = PATH_END;
        int blocked = foot->IsWaitingBlockagePath && foot->BlockagePathTimer.Expired() ? 1 : 0;
        Path_AI(blocked + 1);
        return r;
    }

    case MOVE_CLOSED_GATE:
        HeadToCoord = Make_Coord(0, 0, 0);
        Halt();
        // not ported: gates (MakeTraversable).
        Unported_Once(LoggedGate, "gates (MakeTraversable)");
        return r;

    case MOVE_FRIENDLY_DESTROYABLE:
    case MOVE_DESTROYABLE:
        HeadToCoord = Make_Coord(0, 0, 0);
        if (retry) {
            Stop_Now();
            foot->PathDelayTimer.Set(0);
            foot->PathDirections[0] = PATH_END;
            Path_AI(0);
            return Next_Cell(false);
        }
        // not ported: attacking the blocking object (vtable +0x1DC with
        // the cell's object).
        Unported_Once(LoggedAttack, "attacking a blocking object (vtable +0x1DC)");
        return r;

    case MOVE_TEMP: {
        if (retry) {
            Stop_Now();
            foot->PathDelayTimer.Set(0);
            foot->PathDirections[0] = PATH_END;
            Path_AI(0);
            return Next_Cell(false);
        }
        CoordStruct center = foot->Center_Coord();
        if (Coord_Length(center.X - DestinationCoord.X, center.Y - DestinationCoord.Y,
                         center.Z - DestinationCoord.Z) < Rule.CloseEnough &&
            abs(DestinationCoord.Z - foot->Coord.Z) < 2 * CELL_HEIGHT &&
            Map[foot->Get_Cell()]->LandType != LAND_TUNNEL) {
            Stop_Moving();
            foot->Assign_Destination(0, true);
            return MOVE_NO;
        }
        // not ported: CellClass::ScatterContent of the HeadTo cell.
        Unported_Once(LoggedScatter, "ScatterContent (a blocker does not make way)");
        HeadToCoord = Make_Coord(0, 0, 0);
        Halt();
        return r;
    }

    default:
        break;
    }
    return r;
}

// game.exe 0x004FBFC0
bool HoverLocomotionClass::Process(void)
{
    Combat_Chop chop;
    FootClass *foot = Owner;
    if (Is_Moving() && Is_Moving()) {
        Velocity_AI();
        if (!foot->IsActive)
            return false;
        int z = foot->Coord.Z;
        int speed = Ftol_Int((double)foot->Current_Speed() * CurrentSpeed);
        short dir = Dir_To(foot->Center_Coord(), HeadToCoord);
        if (speed == 0 && Heading.Current() == dir) {
            bool next = Is_Empty(HeadToCoord) ||
                        Same_Cell(foot->Get_Cell(), Coord_Cell(HeadToCoord));
            TargetSpeed = 1.0;
            foot->Set_Speed(1.0);
            Path_AI(0);
            if (next)
                Next_Cell(true);
            speed = Ftol_Int((double)foot->Current_Speed() * CurrentSpeed);
        }
        int dx = foot->Coord.X - HeadToCoord.X;
        int dy = foot->Coord.Y - HeadToCoord.Y;
        int dist = Ftol_Int(Fast_Sqrt((double)dy * (double)dy + (double)dx * (double)dx));
        bool tail = false;
        if (dist <= speed) {
            foot->MarksOccupation = true;
            foot->IsWaitingBlockagePath = false;
            IsPushed = false;
            Path_AI(0);
            if (foot->PathDirections[0] == PATH_END && Is_Empty(DestinationCoord))
                HeadToCoord = Make_Coord(0, 0, 0);
            // The radio contact's destination cell (no radio links in the
            // port: never the owner's cell).
            bool at_contact = false;
            if (!Is_Empty(DestinationCoord) || at_contact) {
                int r = Next_Cell(true);
                if (Gone(foot))
                    return true;
                if (r == MOVE_OK && Is_Empty(HeadToCoord)) {
                    foot->Per_Cell_Process(PCP_END);
                    if (Gone(foot))
                        return false;
                }
                if (r == MOVE_NO) {
                    if (foot->TubeIndex >= 0)
                        return false;
                    foot->Assign_Destination(0);
                    Halt();
                } else if (r != MOVE_OK) {
                    Halt();
                    Clear_Head_To();
                    tail = true;
                }
            }
        }
        if (!tail && speed > 0) {
            if (foot->Occupation_Marking() && !Is_Empty(HeadToCoord)) {
                foot->Clear_Occupation_Bits(foot->Coord);
                foot->MarksOccupation = false;
                foot->IsWaitingBlockagePath = false;
            }
            CoordStruct c = foot->Coord;
            double angle = Rad_From_Dir(Heading.Current());
            double s = (double)speed;
            CoordStruct to = c;
            to.Y = Ftol_Int((double)c.Y - Fast_Sin(angle) * s);
            to.X = Ftol_Int(Fast_Cos(angle) * s + (double)c.X);
            to.Z = c.Z;
            if (Same_Cell(Coord_Cell(to), foot->Get_Cell())) {
                bool down = foot->IsDown;
                foot->IsDown = false;
                foot->Set_Coord(to);
                foot->Coord.Z = z;  // 0x005D4920 (not down: no re-marking)
                foot->IsDown = down;
            } else {
                foot->Mark(MARK_UP);
                foot->Set_Coord(to);
                foot->Coord.Z = z;
                CellClass *cell = Map[foot->Get_Cell()];
                if (!foot->OnBridge && Is_Bridge(cell) && foot->Height() >= BridgeHeight)
                    foot->OnBridge = true;
                if (foot->OnBridge && !Is_Bridge(cell))
                    foot->OnBridge = false;
                foot->Mark(MARK_DOWN);
            }
        }
    }
    // The wake on water, every 10 frames.
    if (Is_Moving_Now() && Frame % 10 == 0 && !foot->OnBridge &&
        Map[foot->Get_Cell()]->LandType == LAND_WATER && CombatRules.Wake != 0)
        new AnimClass(CombatRules.Wake, foot->Coord, 0, 1, 0x600, 0);
    Bob();
    if (IsSpinning) {
        if (Is_Powered()) {
            foot->PrimaryFacing.Set((short)(foot->PrimaryFacing.Current() + Spin * 256));
            int step = abs(Spin) > 0 ? 1 : 0;
            if (Spin >= 0)
                step = -step;
            Spin += step;
            if (Spin == 0)
                IsSpinning = false;
        } else {
            IsSpinning = false;
        }
    }
    if (!IsSpinning) {
        // not ported: CellClass::ActivateVeins (veins).
        CellClass *cell = Map[foot->Get_Cell()];
        if (cell->LandType == LAND_WATER &&
            foot->Coord.Z < Map.Get_Cell_Floor_Height(foot->Coord) + CELL_HEIGHT) {
            // not ported: ObjectClass vtable +0xE4 (an unpowered hover on
            // water sinks: IsFallingDown and the drowning).
            Unported_Once(LoggedSink, "sinking on water (vtable +0xE4)");
        }
    }
    return Is_Moving();
}

// ---- Phase 7 (m7.2): save games (Locomotion.cpp Locomotor_Persist) ----
// game.exe 0x004FECC0 / 0x0053D360: the image after LocomotionClass's part.

#include "TechnoPersist.h"

void HoverLocomotionClass::Persist(PersistImage &image)
{
    LocomotionClass::Persist(image);
    image.Coord(0x18, DestinationCoord);
    image.Coord(0x24, HeadToCoord);
    Persist_Facing(image, 0x30, Heading);
    image.Double(0x48, TargetSpeed);
    image.Double(0x50, CurrentSpeed);
    image.Double(0x58, Boost);
    image.Double(0x60, ZVelocity);
    image.Bool(0x68, IsSpinning);
    image.I32(0x6C, Spin);
    image.Bool(0x70, IsPushed);
}
// ---- end Phase 7 ----
