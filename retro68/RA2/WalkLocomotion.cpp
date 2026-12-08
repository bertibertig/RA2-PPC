// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WalkLocomotionClass of game.exe 1.006 (see WalkLocomotion.h) and
// Fast_ArcTan2 with its table.
//
// Exactness: the movement runs under the game's x87 control word (53-bit
// precision, rounding toward zero; Combat_Chop). Every product and sum
// below is exact in double (24-bit floats times small integers), so the
// rounding only matters in Fast_ArcTan2's division and the facing scale,
// where the chop is required.

#include "WalkLocomotion.h"
#include "Crate.h"  // Phase 5 finishing (skirmish-start)

#include <fenv.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "AStar.h"
#include "Cell.h"
#include "Foot.h"
#include "Infantry.h"
#include "Map.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Rules.h"
#include "Ftimer.h"
#include "Type.h"

namespace {

// --- The exe's constant data (program logic, not game data; see the
// m5.2 table rule). ---

// 0x00851AC0 AdjacentCoord (built by 0x004916D0): the lepton offset of the
// neighbour cell per FacingType (0 north = -Y, clockwise).
int const AdjacentCoordX[8] = {0, 256, 256, 256, 0, -256, -256, -256};
int const AdjacentCoordY[8] = {-256, -256, 0, 256, 256, 256, 0, -256};

// 0x0079B620 -(pi/2)/16383, 0x0079B628 -16383/(pi/2), 0x0079B630 pi/2,
// 0x0079D158 pi (doubles; the decimal forms round-trip to the exe's bits
// BF19222D989F5E57, C0C45F07AF68ECEF, 3FF921FB54442D18, 400921FB54442D18).
double const DirToRadians = -9.587672516830327e-05;
double const RadiansToDir = -10430.060040584269;
double const HalfPi = 1.5707963267948966;
double const Pi = 3.141592653589793;
// 0x007A0F8C / 0x007A0F90: +-pi/2 as floats (0x3FC90FDB, 0xBFC90FDB).
float const HalfPiF = 1.5707963705062866f;

// 0x00817DF8 ATAN_STEP (0x3CC7FE84): the table's tangent step, 100/4096
// rounded to a float. 0x00813DF4 ATAN_TABLE (4097 floats) is initialised
// data in the exe; its generator (found for m5.2, matches all 4097
// entries of the user's game.exe, the Python check in the m5.2 notes):
// x_0 = 0, entry_i = atan(x_i) truncated to float, x_(i+1) = (x_i + step)
// truncated to float, i.e. the exe's dead builder 0x004BAB30 with the
// real atan run under the chop control word with a float accumulator.
float const AtanStep = 0.024413354694843292f;
enum { ATAN_ENTRIES = 0x1001 };
float AtanTable[ATAN_ENTRIES];
bool AtanReady = false;

// A double truncated (toward zero) to a float; positive normal values
// and zero (all the table needs). Bit-exact independent of the rounding
// mode.
float Truncate_Float(double value)
{
    if (value == 0.0)
        return 0.0f;
    unsigned long long bits;
    memcpy(&bits, &value, sizeof(bits));
    unsigned long sign = (unsigned long)(bits >> 63) << 31;
    int exponent = (int)((bits >> 52) & 0x7FF) - 1023 + 127;
    unsigned long mantissa = (unsigned long)((bits >> 29) & 0x7FFFFFUL);
    unsigned long f = sign | ((unsigned long)exponent << 23) | mantissa;
    float result;
    memcpy(&result, &f, sizeof(result));
    return result;
}

void Init_Atan_Table(void)
{
    int old = fegetround();
    fesetround(FE_TONEAREST);
    double step = (double)AtanStep;
    double x = 0.0;
    for (int i = 0; i < ATAN_ENTRIES; i++) {
        AtanTable[i] = Truncate_Float(atan(x));
        x = (double)Truncate_Float(x + step);
    }
    fesetround(old);
    AtanReady = true;
}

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

// __ftol (0x0077F110): truncation, the low 32 bits.
inline int Ftol(double value)
{
    return (int)(long long)value;
}

// game.exe 0x0041B780 (inferred name Length): the distance of a
// coordinate difference, ftol(Fast_Sqrt(x*x + y*y + z*z)).
int Length(int x, int y, int z)
{
    double sum = (double)x * (double)x + (double)y * (double)y + (double)z * (double)z;
    return Ftol(Fast_Sqrt(sum));
}

// The exe's inline direction from `from` to `to` (twice in Movement_AI):
// the angle of (to.X - from.X, from.Y - to.Y), as a DirStruct (0 north,
// clockwise).
short Dir_From(CoordStruct const &from, CoordStruct const &to)
{
    double y = (double)(from.Y - to.Y);
    double x = (double)(to.X - from.X);
    double r = Fast_ArcTan2(y, x);
    return (short)Ftol((r - HalfPi) * RadiansToDir);
}

// The FootClass vtable +0x4C coordinate (game.exe 0x004CA6F0): a tube's
// exit, else the locomotor's head-to coordinate, else the centre. No RA2
// map has tubes.
CoordStruct Foot_Head_To(FootClass *foot)
{
    CoordStruct c = foot->Locomotor != 0 ? foot->Locomotor->Head_To_Coord() : Empty_Coord();
    if (Is_Empty(c))
        return foot->Center_Coord();
    return c;
}

// game.exe 0x005D47D0 (ObjectClass::GetCellLevel): the cell's level, 4
// more on a bridge.
int Cell_Level(FootClass *foot)
{
    return Map[foot->Get_Cell()]->Level + (foot->OnBridge ? 4 : 0);
}

} // namespace

// game.exe 0x004BA600
double Fast_ArcTan2(double y, double x)
{
    if (!AtanReady)
        Init_Atan_Table();
    float yf = (float)y;
    float xf = (float)x;
    if (xf == 0.0f) {
        if (yf == 0.0f)
            return 0.0;
        return yf > 0.0f ? (double)HalfPiF : -(double)HalfPiF;
    }
    // fld y; fdiv x; fdiv step (53 bits, chop); ftol; abs.
    double q = (double)yf / (double)xf;
    q = q / (double)AtanStep;
    int index = abs(Ftol(q));
    double r = index < ATAN_ENTRIES ? (double)AtanTable[index] : (double)HalfPiF;
    if (xf < 0.0f)
        r = Pi - r;
    if (yf < 0.0f)
        r = -r;
    return r;
}

// game.exe 0x0071DE00
WalkLocomotionClass::WalkLocomotionClass(void) :
    IsMoving(false),
    IsInProcess(false),
    IsReallyMoving(false)
{
    DestinationCoord = Empty_Coord();
    HeadToCoord = Empty_Coord();
}

// game.exe 0x0071DE70 (the piggybacked locomotor's release: not ported)
WalkLocomotionClass::~WalkLocomotionClass(void)
{
}

// game.exe 0x0071DF10
CoordStruct WalkLocomotionClass::Destination(void)
{
    return Is_Moving() ? DestinationCoord : Empty_Coord();
}

// game.exe 0x0071DF70
CoordStruct WalkLocomotionClass::Head_To_Coord(void)
{
    if (Is_Empty(HeadToCoord))
        return Owner != 0 ? Owner->Coord : Empty_Coord();
    return HeadToCoord;
}

// game.exe 0x0071DEB0
bool WalkLocomotionClass::Is_Moving_Now(void)
{
    return Is_Moving() && Owner->SpeedPercentage > 0.0 && !Is_Empty(HeadToCoord);
}

// game.exe 0x0071DFF0
bool WalkLocomotionClass::Process(void)
{
    IsInProcess = true;
    Movement_AI(true);
    IsInProcess = false;
    return Is_Moving();
}

// game.exe 0x0071E020
void WalkLocomotionClass::Move_To(CoordStruct to)
{
    // vtable +0x324 (Techno +0x3FC > 0), +0x1BC (+0x204), +0x1C0 (+0x205):
    // movement locks of the techno (not ported, never set).
    DestinationCoord = to;
    if (!Is_Empty(to)) {
        // A bridge deck target adds 0x006A29B0(0x3C) to Z: bridges are not
        // ported (cell flag 0x100 is never set).
        IsMoving = true;
    } else if (Is_Empty(HeadToCoord)) {
        bool was = IsMoving;
        IsMoving = false;
        if (was)
            Owner->Walk_Stopped();
    }
}

// game.exe 0x0071E110
void WalkLocomotionClass::Stop_Moving(void)
{
    DestinationCoord = Empty_Coord();
    if (Is_Empty(HeadToCoord)) {
        IsMoving = false;
        IsReallyMoving = false;
        Owner->Walk_Stopped();
    }
}

// game.exe 0x0071E170 (FacingClass 0x004B8B10: desired and current at once)
void WalkLocomotionClass::Do_Turn(short dir)
{
    Owner->PrimaryFacing.Set(dir);
}

// game.exe 0x0071E1A0
void WalkLocomotionClass::Force_Immediate_Destination(CoordStruct coord)
{
    bool was = IsMoving;
    HeadToCoord = coord;
    if (Is_Empty(HeadToCoord) && Is_Empty(DestinationCoord)) {
        IsMoving = false;
        if (was)
            Owner->Walk_Stopped();
    }
}

// game.exe 0x0071FCE0
void WalkLocomotionClass::Mark_All_Occupation_Bits(int mark)
{
    if (mark == 0) {
        CoordStruct head = Head_To_Coord();
        Owner->Clear_Occupation_Bits(head);
    }
}

// game.exe 0x0071FD30
bool WalkLocomotionClass::Is_Moving_Here(CoordStruct to)
{
    CoordStruct head = Head_To_Coord();
    if (!Same_Cell(Coord_Cell(head), Coord_Cell(to)))
        return false;
    return abs(head.Z - to.Z) <= CELL_HEIGHT;
}

// Inline in game.exe 0x0071E220 (MOVE_TEMP, MOVE_NO, MOVE_CLOAK and the
// destroyables on the first pass): a new path right away.
void WalkLocomotionClass::Restart_Path(void)
{
    Owner->PathDirections[0] = PATH_END;
    HeadToCoord = Empty_Coord();
    Owner->PathDelayTimer.Set(0);
    Movement_AI(false);
}

// game.exe 0x0071F590
bool WalkLocomotionClass::Set_Head_To(CoordStruct const &want)
{
    FootClass *foot = Owner;
    CoordStruct current = Is_Empty(HeadToCoord) ? foot->Coord : HeadToCoord;
    foot->Clear_Occupation_Bits(current);
    if (Is_Empty(want)) {
        HeadToCoord = want;
    } else {
        // An Enter/Capture/... mission (7, 8, 9, 0x0B, 0x19) takes the
        // spot it wants when NavCom stands in that cell.
        bool force = false;
        // Campaign pass 2: vtable +0x16C (Get_Mission, 0x00594770): a
        // queued mission counts while the walker has not commenced it.
        int mission = foot->Get_Mission();
        if (mission == 8 || mission == 9 || mission == 7 || mission == 0xB || mission == 0x19) {
            AbstractClass *nav = foot->NavCom;
            CellStruct wantcell = Coord_Cell(want);
            if (nav != 0 && nav->What_Am_I() == RTTI_UNIT &&
                Same_Cell(Coord_Cell(nav->Center_Coord()), wantcell))
                force = true;
            if (nav != 0 && nav->What_Am_I() == RTTI_AIRCRAFT &&
                Same_Cell(Coord_Cell(nav->Center_Coord()), wantcell))
                force = true;
            if (nav != 0 && nav->What_Am_I() == RTTI_BUILDING &&
                Map[wantcell]->Find_Object(RTTI_BUILDING) == nav)
                force = true;
        }
        // The bridge deck spot (cell flag 0x100 and the walker above the
        // floor + 3 levels): bridges are not ported, the flag is never set.
        CellClass *cell = Map[Coord_Cell(want)];
        bool bridge = (cell->Flags & 0x100) != 0 &&
                      foot->Coord.Z > Map.Get_Cell_Floor_Height(want) + 3 * CELL_HEIGHT;
        HeadToCoord = Find_Infantry_Subposition(cell, want, force, bridge);
        // Phase 5 finishing (skirmish-start): CellClass::Collect_Crate
        // 0x00476CC0 on the spot's cell (Crate.cpp); refused, the walker
        // stays.
        if (!Cell_Collect_Crate(Map[Coord_Cell(HeadToCoord)], foot) && !foot->IsInLimbo) {
            HeadToCoord = Make_Coord(0, 0, 0);
            if (!foot->IsActive)
                return false;
        }
    }
    if (!Is_Empty(HeadToCoord)) {
        foot->Mark_Occupation_Bits(HeadToCoord);
        return true;
    }
    foot->Mark_Occupation_Bits(foot->Coord);
    return false;
}

void Drive_Scatter_Cell(FootClass *foot, CellClass *cell);  // DriveLocomotion.cpp (0x00476920)

// game.exe 0x0071E220
void WalkLocomotionClass::Movement_AI(bool retry)
{
    FootClass *foot = Owner;

    if (!Is_Empty(HeadToCoord)) {
        // (D) Walking to the reserved spot.
        IsReallyMoving = true;
        CoordStruct center = foot->Center_Coord();
        int dx = center.X - HeadToCoord.X;
        int dy = center.Y - HeadToCoord.Y;
        int distance = Ftol(Fast_Sqrt((double)dx * (double)dx + (double)dy * (double)dy));
        if (distance < 0x11) {
            // Arrived: onto the spot, the path one step on.
            foot->Mark(MARK_UP);
            if (foot->PathDirections[0] == PATH_END)
                foot->PathDirections[1] = PATH_END;
            memmove(&foot->PathDirections[0], &foot->PathDirections[1],
                    (PATH_LENGTH - 1) * sizeof(foot->PathDirections[0]));
            foot->PathDirections[PATH_LENGTH - 1] = PATH_END;
            foot->Set_Coord(HeadToCoord);
            foot->CurrentMapCoords = Coord_Cell(HeadToCoord);
            foot->Set_Height(0);
            foot->IsWaitingBlockagePath = false;
            Set_Head_To(Empty_Coord());
            if (foot->PathDirections[0] == PATH_END)
                foot->Set_Speed(0.0);
            foot->Per_Cell_Process(PCP_END);
            if (!foot->IsActive || foot->IsInLimbo || foot->IsFallingDown)
                return;
            CoordStruct head = Foot_Head_To(foot);
            CellStruct destcell = Coord_Cell(DestinationCoord);
            if (Is_Empty(DestinationCoord) ||
                (Same_Cell(Coord_Cell(head), destcell) &&
                 abs(head.Z - DestinationCoord.Z) < 2 * CELL_HEIGHT)) {
                foot->Assign_Destination(0, true);
                foot->Set_Speed(0.0);
                HeadToCoord = Empty_Coord();
                Stop_Moving();
                IsReallyMoving = false;
            }
            foot->Mark(MARK_DOWN);
            foot->ShouldScan = false;
            return;
        }
        // vtable +0x324 (Techno +0x3FC > 0, a movement lock): not ported.
        foot->Set_Speed(1.0);
        int speed = foot->Current_Speed();
        foot->IsWaitingBlockagePath = false;
        short dir = Dir_From(center, HeadToCoord);
        Do_Turn(dir);
        CellStruct cell = foot->Get_Cell();
        CoordStruct coord = foot->Coord;
        double angle = (double)((int)dir - 0x3FFF) * DirToRadians;
        CoordStruct next;
        next.Y = Ftol((double)coord.Y - (double)Fast_Sin(angle) * (double)speed);
        next.X = Ftol((double)Fast_Cos(angle) * (double)speed + (double)coord.X);
        next.Z = coord.Z;
        CellStruct nextcell = Coord_Cell(next);
        if (Same_Cell(nextcell, cell)) {
            bool down = foot->IsDown;
            foot->IsDown = false;
            foot->Set_Coord(next);
            foot->Set_Height(0);
            foot->IsDown = down;
        } else {
            foot->Mark(MARK_UP);
            foot->Set_Coord(next);
            CellClass *from = Map[cell];
            CellClass *to = Map[nextcell];
            if (to->Level == from->Level - 4 && (to->Flags & 0x100) != 0)
                foot->OnBridge = true;
            else if ((to->Flags & 0x100) == 0 && (from->Flags & 0x100) != 0)
                foot->OnBridge = false;
            foot->Set_Height(0);
            foot->Mark(MARK_DOWN);
            // CellClass::Activate_Veins 0x0047BB30 on the new cell: no veins.
        }
        foot->ShouldScan = false;
        return;
    }

    if (Is_Empty(DestinationCoord)) {
        // (A) Idle.
        if (foot->SpeedPercentage > 0.0)
            foot->Set_Speed(0.0);
        foot->ShouldScan = false;
        return;
    }

    if (foot->PathDirections[0] == PATH_END) {
        // (B) A path first.
        if (foot->PathDelayTimer.Remaining() != 0) {
            foot->Walk_Blocked();
            return;
        }
        foot->PathDelayTimer.Set(Ftol(Rule.PathDelay * 900.0));
        if (!foot->Update_Pathfinding(Coord_Cell(DestinationCoord), 0, 0)) {
            IsReallyMoving = false;
            if (!foot->Is_Destination_Reachable(DestinationCoord)) {
                foot->Assign_Destination(0, true);
                return;
            }
            foot->Path_Failed();
            CoordStruct center = foot->Center_Coord();
            int length = Length(center.X - DestinationCoord.X, center.Y - DestinationCoord.Y,
                                center.Z - DestinationCoord.Z);
            // Techno +0x370 (a radio passenger link, inferred): not ported.
            if (length < Rule.CloseEnough) {
                foot->Assign_Destination(0, true);
            } else if (foot->PathWaitTimes != 0) {
                foot->PathWaitTimes--;
            } else {
                // The scold sound (Rules +0x620, VocClass::Play_Global
                // 0x00713DB0) when +0x57A: sounds are not ported.
                foot->ShouldScan = false;
                CellStruct destcell = Coord_Cell(DestinationCoord);
                TechnoTypeClass const *type = foot->Techno_Type_Class();
                int zone = type != 0 ? type->MovementZone : -1;
                if (foot->IsWithinUsableArea) {
                    CellStruct here = Coord_Cell(Foot_Head_To(foot));
                    if (!Map_Zone_Reachable(here, destcell, zone, foot->OnBridge))
                        foot->Assign_Destination(0, true);
                }
                if (foot->TarCom != 0 && foot->IsWithinUsableArea) {
                    CellStruct here = Coord_Cell(Foot_Head_To(foot));
                    CellStruct target = Coord_Cell(foot->TarCom->Center_Coord());
                    if (!Map_Zone_Reachable(here, target, zone, foot->OnBridge))
                        foot->Assign_Target(0);
                }
            }
            foot->Set_Speed(0.0);
            Stop_Moving();
            return;
        }
        foot->PathWaitTimes = 10;
        if (foot->Path_Found())
            return;
    }

    // (C) The next step of the path.
    int dir = foot->PathDirections[0];
    if (dir == PATH_TUBE) {
        // The tube step: no RA2 map has tubes; the exe's branch for a
        // cell without one.
        foot->PathDirections[0] = PATH_END;
        HeadToCoord = Empty_Coord();
        Stop_Moving();
        foot->Assign_Destination(0, true);
        return;
    }
    CoordStruct next = Make_Coord(foot->Coord.X + AdjacentCoordX[dir & 7],
                                  foot->Coord.Y + AdjacentCoordY[dir & 7], foot->Coord.Z);
    CellStruct nextcell = Coord_Cell(next);
    CellClass *cell = Map[nextcell];
    if ((((cell->Flags >> 8) & 1) != 0) != foot->OnBridge)
        foot->IsDeploying = true;   // +0x57B (a bridge level change ahead; inferred)
    int level = Cell_Level(foot);
    MoveType move = foot->Can_Enter_Cell(cell, dir, level, 0, true);
    if (move == MOVE_OK) {
        if (Set_Head_To(next)) {
            IsReallyMoving = true;
            if (!foot->IsActive)
                return;
            CoordStruct center = foot->Center_Coord();
            Do_Turn(Dir_From(center, HeadToCoord));
            foot->Set_Speed(1.0);
        } else {
            foot->Set_Speed(0.0);
        }
        foot->ShouldScan = false;
        return;
    }

    IsReallyMoving = false;
    foot->Walk_Blocked();
    switch (move) {
    case MOVE_TEMP: {
        if (retry) {
            Restart_Path();
            return;
        }
        CoordStruct center = foot->Center_Coord();
        int length = Length(center.X - DestinationCoord.X, center.Y - DestinationCoord.Y,
                            center.Z - DestinationCoord.Z);
        // RadioClass::Has_Any_Link 0x00636F10: no radio contacts yet.
        if (length < Rule.CloseEnough && abs(DestinationCoord.Z - foot->Coord.Z) < 2 * CELL_HEIGHT &&
            Map[foot->Get_Cell()]->LandType != LAND_TUNNEL) {
            HeadToCoord = Empty_Coord();
            Stop_Moving();
            foot->Set_Speed(0.0);
            foot->Assign_Destination(0, true);
            foot->PathDirections[0] = PATH_END;
            return;
        }
        // CellClass::Scatter_Content 0x00476920 (0x0071EBDE: coordinate
        // 0, forced, "no kidding"; the bridge deck when the levels differ
        // by more than 2): the friends standing there make room. Without
        // it a crowd of the AI's idle infantry walled in Yuri's slaves for
        // good (m9.3). DriveLocomotion.cpp's Drive_Scatter_Cell is the
        // same call.
        Drive_Scatter_Cell(foot, cell);
        return;
    }
    case MOVE_MOVING_BLOCK: {
        if (!foot->IsWaitingBlockagePath) {
            foot->IsWaitingBlockagePath = true;
            foot->BlockagePathTimer.Set(Rule.BlockagePathDelay);
        }
        if (foot->PathDelayTimer.Remaining() != 0)
            return;
        int mode = (foot->IsWaitingBlockagePath && foot->BlockagePathTimer.Remaining() == 0) ? 2 : 1;
        bool found = foot->Update_Pathfinding(Coord_Cell(DestinationCoord), 0, mode);
        foot->PathDelayTimer.Set(Ftol(Rule.PathDelay * 900.0));
        if (found) {
            foot->Path_Found();
            return;
        }
        if (!foot->Is_Destination_Reachable(DestinationCoord))
            foot->Assign_Destination(0, true);
        else
            foot->Path_Failed();
        return;
    }
    case MOVE_CLOSED_GATE:
        // MapClass 0x0055ACD0 opens the gate: gates are not ported.
        foot->PathWaitTimes = 10;
        return;
    case MOVE_DESTROYABLE:
    case MOVE_FRIENDLY_DESTROYABLE:
        // CellClass 0x00471830 picks the object; on the second pass the
        // walker attacks an enemy object or wall in the way (vtable +0x1DC;
        // Phase 5 finishing, combat: Foot_Attack_Obstacle, Foot.cpp).
        if (retry)
            Restart_Path();
        else
            Foot_Attack_Obstacle(foot, cell);
        return;
    case MOVE_CLOAK:
        // CellClass 0x00478740 reveals the cloaked objects: not ported.
    case MOVE_NO:
        if (retry)
            Restart_Path();
        return;
    default:
        foot->PathDirections[0] = PATH_END;
        foot->Set_Speed(0.0);
        Stop_Moving();
        foot->ShouldScan = false;
        return;
    }
}

// ---- Phase 7 (m7.2): save games (Locomotion.cpp Locomotor_Persist) ----
// game.exe 0x0071F940 / 0x0071F9C0: the image after LocomotionClass's part.

#include "TechnoPersist.h"

void WalkLocomotionClass::Persist(PersistImage &image)
{
    LocomotionClass::Persist(image);
    image.Coord(0x1C, DestinationCoord);
    image.Coord(0x28, HeadToCoord);
    image.Bool(0x34, IsMoving);
    image.Bool(0x35, IsInProcess);
    image.Bool(0x36, IsReallyMoving);
    // +0x38 Piggybackee is not ported (the flag is written 0; a carried one is dropped on load).
}
// ---- end Phase 7 ----
