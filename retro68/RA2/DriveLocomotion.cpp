// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DriveLocomotionClass of game.exe 1.006 (see DriveLocomotion.h).
//
// Exactness: Process runs under the game's x87 control word (53-bit
// precision, rounding toward zero; Combat_Chop). The speed ramps
// (SpeedPercentage +- the type's factors), the end-of-track refund and
// the sub-point interpolation (a float factor) depend on it; every ftol
// is a truncation (Ftol_Int).
//
// Not ported (no such objects or systems yet; each place says so): the
// piggyback interface and the save stream, tubes, crates (Goodie_Check
// is true), gates (Make_Traversable is true), Scatter, the cell shimmer,
// the scold sound, radio links, trains running over objects, the tilt
// (TiltX/Y/TiltRate) and the ramp matrices of Draw_Matrix.

#include "DriveLocomotion.h"
#include "Crate.h"  // Phase 5 finishing (skirmish-start)

#include <stdlib.h>
#include <string.h>

#include "Anim.h"
#include "Cell.h"
#include "Combat.h"
#include "Foot.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Matrix3d.h"
#include "Rules.h"
#include "Ftimer.h"
#include "Type.h"
#include "Unit.h"

namespace {

// --- The exe's constant data (program logic, not game data). ---

// 0x00851AC0 AdjacentCoord: the lepton offset of the neighbour cell per
// FacingType (0 north = -Y, clockwise).
int const AdjacentCoordX[8] = {0, 256, 256, 256, 0, -256, -256, -256};
int const AdjacentCoordY[8] = {-256, -256, 0, 256, 256, 256, 0, -256};

// Doubles of the exe (the decimal forms round-trip to its bits).
double const SlowFloor = 0.30000001192092896;       // 0x0079EA48 (0.3f widened)
double const SinkFloor = 0.10000000149011612;       // 0x0079EA50 (0.1f widened)
double const SinkRate = 0.001500000013038516;       // 0x0079EA58 (0.0015f widened)
double const CrushSpeed = 0.2;                      // 0x0079C260
double const DamagedSpeed = 0.75;                   // [ConditionYellow] factor
double const OneSeventh = 0.14285714285714285;      // 0x007A05C0
double const OneEleventh = 0.09090909090909091;     // 0x007A05D0
double const PointUnits = 7.0;                      // 0x007A05C8
int const BridgeHeight = 4 * CELL_HEIGHT;           // 0x008529C0 (416)

// game.exe: (((d >> 4) + 1) >> 1) & 7, a DirType (0..255) as a FacingType.
int Dir8(int dir)
{
    return (((dir >> 4) + 1) >> 1) & 7;
}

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

// game.exe 0x0041B780 (inferred name Length) on a coordinate difference:
// the int products (they wrap as in the exe), Fast_Sqrt, ftol.
int Distance(CoordStruct const &a, CoordStruct const &b)
{
    unsigned dx = (unsigned)(a.X - b.X);
    unsigned dy = (unsigned)(a.Y - b.Y);
    unsigned dz = (unsigned)(a.Z - b.Z);
    int xy = (int)(dx * dx + dy * dy);
    int zz = (int)(dz * dz);
    return Ftol_Int(Fast_Sqrt((double)xy + (double)zz));
}

// game.exe 0x005D47D0 (ObjectClass::GetCellLevel): the cell's level, 4
// more on a bridge.
int Cell_Level(FootClass const *foot)
{
    return Map[foot->Get_Cell()]->Level + (foot->OnBridge ? 4 : 0);
}

// UnitTypeClass +0xBA4 Passive of a unit; false for the other feet.
bool Is_Passive_Unit(FootClass const *foot)
{
    if (foot->What_Am_I() != RTTI_UNIT)
        return false;
    UnitClass const *unit = static_cast<UnitClass const *>(foot);
    return unit->Type != 0 && unit->Type->Passive;
}

OverlayTypeClass const *Overlay_Of(CellClass const *cell)
{
    if (cell == 0 || cell->OverlayTypeIndex == -1 || cell->OverlayTypeIndex < 0 ||
        cell->OverlayTypeIndex >= OverlayTypeClass::Array.Count())
        return 0;
    return OverlayTypeClass::Array[cell->OverlayTypeIndex];
}

bool Crushable_Overlay(CellClass const *cell)
{
    OverlayTypeClass const *overlay = Overlay_Of(cell);
    return overlay != 0 && overlay->Crushable;
}

// The Can_Enter_Cell overrides of Start_Of_Move: a train enters
// everything short of MOVE_NO, a crusher an object to destroy where no
// overlay lies.
int Drive_Can_Enter(FootClass *foot, CellClass *cell, int dir, int level)
{
    int r = foot->Can_Enter_Cell(cell, dir, level, 0, true);
    TechnoTypeClass const *type = foot->Techno_Type_Class();
    if (r < MOVE_NO && type->IsTrain)
        r = MOVE_OK;
    else if ((r == MOVE_FRIENDLY_DESTROYABLE || r == MOVE_DESTROYABLE) && type->Crusher &&
             cell->OverlayTypeIndex == 0)
        r = MOVE_OK;
    return r;
}

// vtable +0x414 Enter_Idle_Mode(false, true). The port's returns nothing
// (m5.1 owns it); the exe's answer (true when the NavQueue gave a new
// destination) is taken as false.
bool Enter_Idle(FootClass *foot)
{
    foot->Enter_Idle_Mode(false);
    return false;
}

// The exe's inline "give up the move": Assign_Destination(0) when the
// NavQueue is empty (false), else AbortMotion and the idle mode.
bool Give_Up(FootClass *foot)
{
    if (foot->NavQueue.Count() == 0) {
        foot->Assign_Destination(0, true);
        return false;
    }
    foot->Abort_Motion();
    return Enter_Idle(foot);
}

void Shift_Path(FootClass *foot, int by)
{
    memmove(&foot->PathDirections[0], &foot->PathDirections[by],
            (PATH_LENGTH - by) * sizeof(foot->PathDirections[0]));
}

// The unit's train cars (FollowerCar chain; trains are not on the RA2
// maps the port plays yet): Stop_Moving (stop) or Set_Speed (speed).
void Train_Cars(FootClass *foot, bool stop, double speed)
{
    if (foot->What_Am_I() != RTTI_UNIT)
        return;
    UnitClass *unit = static_cast<UnitClass *>(foot);
    for (UnitClass *car = unit->FollowerCar; car != 0 && car != unit; car = car->FollowerCar) {
        if (!stop)
            car->Set_Speed(speed);
        else if (car->Locomotor != 0)
            car->Locomotor->Stop_Moving();
        if (car->FollowerCar == car)
            break;
    }
}

} // namespace

// ---------------------------------------------------------------------
// The track tables (constant data of the exe, program logic).

namespace {

// 0x0079EA60 Track1 (24 points)
TrackPoint const Track1[24] = {
    {0, 245, 0}, {0, 234, 0}, {0, 223, 0}, {0, 212, 0}, {0, 201, 0}, {0, 190, 0}, {0, 179, 0},
    {0, 168, 0}, {0, 157, 0}, {0, 146, 0}, {0, 135, 0}, {0, 124, 0}, {0, 113, 0}, {0, 102, 0},
    {0, 91, 0}, {0, 80, 0}, {0, 69, 0}, {0, 58, 0}, {0, 47, 0}, {0, 36, 0}, {0, 25, 0},
    {0, 14, 0}, {0, 3, 0}, {0, 0, 0},
};
// 0x0079EB80 Track2 (32 points)
TrackPoint const Track2[32] = {
    {-248, 248, 32}, {-240, 240, 32}, {-232, 232, 32}, {-224, 224, 32}, {-216, 216, 32},
    {-208, 208, 32}, {-200, 200, 32}, {-192, 192, 32}, {-184, 184, 32}, {-176, 176, 32},
    {-168, 168, 32}, {-160, 160, 32}, {-152, 152, 32}, {-144, 144, 32}, {-136, 136, 32},
    {-129, 129, 32}, {-120, 120, 32}, {-112, 112, 32}, {-104, 104, 32}, {-96, 96, 32},
    {-88, 88, 32}, {-80, 80, 32}, {-72, 72, 32}, {-64, 64, 32}, {-56, 56, 32}, {-48, 48, 32},
    {-40, 40, 32}, {-32, 32, 32}, {-24, 24, 32}, {-16, 16, 32}, {-8, 8, 32}, {0, 0, 32},
};
// 0x0079ED00 Track3 (55 points)
TrackPoint const Track3[55] = {
    {-256, 501, 0}, {-256, 490, 0}, {-256, 479, 0}, {-256, 468, 0}, {-256, 457, 0},
    {-256, 446, 0}, {-256, 435, 0}, {-256, 424, 0}, {-256, 413, 0}, {-256, 402, 0},
    {-256, 391, 0}, {-256, 383, 0}, {-256, 373, 0}, {-256, 363, 0}, {-254, 352, 1},
    {-252, 341, 3}, {-250, 332, 4}, {-248, 321, 5}, {-245, 311, 7}, {-241, 302, 8},
    {-237, 292, 9}, {-233, 282, 11}, {-229, 272, 12}, {-225, 263, 13}, {-220, 252, 15},
    {-216, 243, 16}, {-212, 236, 17}, {-206, 224, 19}, {-202, 215, 20}, {-195, 207, 21},
    {-190, 198, 23}, {-183, 186, 24}, {-179, 176, 25}, {-168, 168, 27}, {-160, 160, 28},
    {-152, 152, 29}, {-144, 144, 31}, {-136, 136, 32}, {-129, 129, 32}, {-120, 120, 32},
    {-112, 112, 32}, {-104, 104, 32}, {-96, 96, 32}, {-88, 88, 32}, {-80, 80, 32},
    {-72, 72, 32}, {-64, 64, 32}, {-56, 56, 32}, {-48, 48, 32}, {-40, 40, 32}, {-32, 32, 32},
    {-24, 24, 32}, {-16, 16, 32}, {-8, 8, 32}, {0, 0, 32},
};
// 0x0079EF98 Track4 (39 points)
TrackPoint const Track4[39] = {
    {-256, 245, 0}, {-256, 235, 0}, {-256, 224, 0}, {-256, 213, 0}, {-255, 203, 0},
    {-253, 192, 0}, {-251, 181, 1}, {-249, 171, 1}, {-246, 160, 2}, {-243, 149, 3},
    {-240, 139, 4}, {-236, 127, 5}, {-232, 117, 8}, {-228, 109, 12}, {-222, 99, 16},
    {-219, 90, 20}, {-213, 82, 23}, {-206, 72, 27}, {-201, 64, 32}, {-195, 56, 36},
    {-186, 48, 39}, {-177, 43, 43}, {-168, 36, 47}, {-160, 32, 51}, {-147, 27, 54},
    {-135, 23, 57}, {-126, 20, 60}, {-113, 17, 62}, {-104, 13, 63}, {-94, 9, 64}, {-84, 6, 64},
    {-75, 4, 66}, {-64, 3, 64}, {-53, 2, 64}, {-43, 1, 64}, {-32, 0, 64}, {-21, 0, 64},
    {-11, 0, 64}, {0, 0, 64},
};
// 0x0079F170 Track5 (62 points)
TrackPoint const Track5[62] = {
    {-504, -8, 32}, {-496, -16, 32}, {-488, -24, 32}, {-480, -32, 32}, {-472, -40, 32},
    {-464, -48, 32}, {-456, -56, 32}, {-448, -64, 32}, {-440, -72, 32}, {-432, -80, 32},
    {-424, -88, 32}, {-416, -96, 32}, {-408, -104, 32}, {-400, -112, 32}, {-392, -120, 32},
    {-385, -127, 32}, {-376, -136, 32}, {-368, -143, 32}, {-361, -150, 32}, {-353, -158, 32},
    {-344, -166, 32}, {-336, -173, 35}, {-329, -181, 38}, {-322, -188, 41}, {-316, -194, 44},
    {-306, -199, 47}, {-296, -204, 50}, {-288, -208, 53}, {-277, -211, 56}, {-267, -212, 59},
    {-256, -213, 62}, {-245, -212, 66}, {-235, -211, 69}, {-225, -208, 72}, {-216, -204, 75},
    {-208, -199, 78}, {-198, -194, 81}, {-188, -188, 84}, {-181, -181, 87}, {-176, -173, 90},
    {-168, -166, 93}, {-160, -158, 96}, {-152, -150, 96}, {-144, -143, 96}, {-136, -136, 96},
    {-129, -129, 96}, {-120, -120, 96}, {-112, -112, 96}, {-104, -104, 96}, {-96, -96, 96},
    {-88, -88, 96}, {-80, -80, 96}, {-72, -72, 96}, {-64, -64, 96}, {-56, -56, 96},
    {-48, -48, 96}, {-40, -40, 96}, {-32, -32, 96}, {-24, -24, 96}, {-16, -16, 96},
    {-8, -8, 96}, {0, 0, 96},
};
// 0x0079F458 Track6 (57 points)
TrackPoint const Track6[57] = {
    {-512, 256, 32}, {-504, 248, 32}, {-496, 240, 32}, {-488, 232, 32}, {-480, 224, 32},
    {-472, 216, 32}, {-464, 208, 32}, {-456, 200, 32}, {-448, 192, 32}, {-440, 184, 32},
    {-432, 176, 32}, {-424, 168, 32}, {-416, 160, 32}, {-408, 152, 32}, {-400, 144, 32},
    {-392, 136, 32}, {-385, 129, 32}, {-376, 120, 32}, {-368, 112, 32}, {-360, 104, 32},
    {-352, 96, 32}, {-344, 88, 32}, {-338, 85, 32}, {-328, 78, 35}, {-320, 72, 37},
    {-311, 66, 40}, {-302, 59, 43}, {-294, 55, 45}, {-285, 50, 48}, {-277, 43, 51},
    {-267, 38, 53}, {-258, 34, 56}, {-248, 28, 59}, {-238, 25, 61}, {-229, 21, 64},
    {-218, 17, 64}, {-208, 14, 64}, {-199, 11, 64}, {-189, 9, 64}, {-178, 7, 64}, {-169, 5, 64},
    {-158, 3, 64}, {-147, 1, 64}, {-137, 0, 64}, {-129, 0, 64}, {-117, 0, 64}, {-107, 0, 64},
    {-96, 0, 64}, {-85, 0, 64}, {-75, 0, 64}, {-64, 0, 64}, {-53, 0, 64}, {-43, 0, 64},
    {-32, 0, 64}, {-21, 0, 64}, {-11, 0, 64}, {0, 0, 64},
};
// 0x0079F708 Track7 (28 points)
TrackPoint const Track7[28] = {
    {-1, 6, 0}, {-2, 12, 4}, {-4, 17, 8}, {-6, 24, 12}, {-10, 31, 16}, {-13, 36, 19},
    {-16, 43, 22}, {-3, 48, 23}, {-21, 53, 24}, {-24, 56, 25}, {-26, 60, 26}, {-29, 64, 27},
    {-32, 67, 28}, {-35, 70, 29}, {-33, 67, 30}, {-31, 64, 30}, {-29, 60, 30}, {-27, 56, 30},
    {-25, 53, 31}, {-23, 48, 31}, {-21, 43, 31}, {-19, 36, 31}, {-15, 31, 31}, {-12, 24, 32},
    {-9, 17, 32}, {-6, 12, 32}, {-3, 6, 32}, {0, 0, 32},
};
// 0x0079F858 Track8 (22 points)
TrackPoint const Track8[22] = {
    {-4, 3, 32}, {-9, 6, 36}, {-15, 10, 40}, {-21, 12, 44}, {-28, 13, 46}, {-36, 14, 48},
    {-43, 15, 50}, {-48, 16, 52}, {-55, 17, 54}, {-62, 18, 56}, {-64, 17, 58}, {-62, 16, 60},
    {-55, 14, 62}, {-49, 12, 64}, {-43, 10, 64}, {-38, 8, 64}, {-30, 6, 64}, {-23, 4, 64},
    {-17, 2, 64}, {-11, 1, 64}, {-7, 0, 64}, {0, 0, 64},
};
// 0x0079F960 Track9 (31 points)
TrackPoint const Track9[31] = {
    {2, -11, 0}, {4, -21, 2}, {6, -32, 4}, {9, -43, 6}, {12, -50, 9}, {15, -56, 11},
    {18, -64, 13}, {21, -72, 16}, {18, -64, 18}, {14, -56, 20}, {10, -50, 22}, {4, -43, 24},
    {0, -34, 26}, {-8, -23, 28}, {-14, -18, 30}, {-21, -11, 32}, {-31, -3, 34}, {-40, 2, 36},
    {-46, 7, 39}, {-53, 11, 41}, {-59, 16, 43}, {-66, 19, 45}, {-73, 21, 48}, {-66, 19, 50},
    {-59, 17, 52}, {-52, 11, 54}, {-44, 8, 56}, {-33, 5, 58}, {-21, 3, 62}, {-11, 1, 64},
    {0, 0, 64},
};
// 0x0079FAD8 Track10 (28 points)
TrackPoint const Track10[28] = {
    {11, -10, 32}, {21, -16, 37}, {32, -21, 42}, {43, -23, 47}, {50, -27, 52}, {56, -29, 57},
    {64, -32, 60}, {56, -30, 62}, {50, -28, 64}, {42, -27, 68}, {30, -26, 70}, {21, -25, 72},
    {11, -24, 74}, {0, -23, 76}, {-11, -24, 78}, {-21, -25, 80}, {-32, -26, 82}, {-43, -27, 84},
    {-50, -28, 86}, {-59, -30, 88}, {-64, -32, 90}, {-59, -29, 92}, {-50, -27, 94},
    {-43, -23, 95}, {-32, -21, 96}, {-21, -16, 96}, {-11, -10, 96}, {0, 0, 96},
};
// 0x0079FC28 Track11 (14 points)
TrackPoint const Track11[14] = {
    {0, 256, 160}, {8, 243, 160}, {16, 229, 160}, {24, 214, 160}, {32, 200, 160},
    {40, 185, 160}, {48, 171, 160}, {56, 156, 160}, {64, 141, 160}, {72, 127, 160},
    {80, 113, 160}, {88, 100, 160}, {96, 85, 160}, {0, 0, 160},
};
// 0x0079FCD0 Track12 (13 points)
TrackPoint const Track12[13] = {
    {96, -171, 160}, {88, -156, 160}, {80, -143, 160}, {72, -129, 160}, {64, -115, 160},
    {56, -100, 160}, {48, -85, 160}, {40, -71, 160}, {32, -56, 160}, {24, -42, 160},
    {16, -27, 160}, {8, -13, 160}, {0, 0, 160},
};
// 0x0079FD70 Track13 (69 points)
TrackPoint const Track13[69] = {
    {-670, -68, 64}, {-660, -67, 64}, {-650, -66, 64}, {-639, -65, 64}, {-630, -64, 64},
    {-620, -63, 64}, {-610, -62, 64}, {-600, -61, 64}, {-590, -60, 64}, {-580, -59, 64},
    {-570, -58, 64}, {-560, -57, 64}, {-550, -56, 64}, {-540, -55, 64}, {-530, -54, 64},
    {-520, -53, 64}, {-510, -52, 64}, {-500, -51, 64}, {-490, -50, 64}, {-480, -49, 64},
    {-470, -48, 64}, {-460, -47, 64}, {-450, -46, 64}, {-440, -45, 64}, {-430, -44, 64},
    {-420, -43, 64}, {-410, -42, 64}, {-400, -41, 64}, {-390, -40, 64}, {-380, -39, 64},
    {-370, -38, 64}, {-360, -37, 64}, {-350, -36, 64}, {-340, -35, 64}, {-330, -34, 64},
    {-320, -33, 64}, {-310, -32, 64}, {-300, -31, 64}, {-290, -30, 64}, {-280, -29, 64},
    {-270, -28, 64}, {-260, -27, 64}, {-250, -26, 64}, {-240, -25, 64}, {-230, -24, 64},
    {-220, -23, 64}, {-210, -22, 64}, {-200, -21, 64}, {-190, -20, 64}, {-180, -19, 64},
    {-170, -18, 64}, {-160, -17, 64}, {-150, -16, 64}, {-140, -15, 64}, {-130, -14, 64},
    {-120, -13, 64}, {-110, -12, 64}, {-100, -11, 64}, {-90, -10, 64}, {-80, -9, 64},
    {-70, -8, 64}, {-60, -7, 64}, {-50, -6, 64}, {-40, -5, 64}, {-30, -4, 64}, {-20, -3, 64},
    {-10, -2, 64}, {0, -1, 64}, {0, 0, 64},
};

} // namespace

// 0x007A00A0 RawTracks[14] {points, Jump, Entry, Cell}
RawTrackType const DriveLocomotionClass::RawTracks[14] = {
    {0, 0, 64, 0},
    {Track1, -1, 0, -1},
    {Track2, -1, 0, -1},
    {Track3, 37, 12, 22},
    {Track4, 26, 11, 19},
    {Track5, 45, 15, 31},
    {Track6, 44, 16, 27},
    {Track7, -1, 0, -1},
    {Track8, -1, 0, -1},
    {Track9, -1, 0, -1},
    {Track10, -1, 0, -1},
    {Track11, -1, 0, -1},
    {Track12, -1, 0, -1},
    {Track13, -1, 0, -1},
};

// 0x007A0180 TurnTrack[67] {Track, StartTrack, Facing, Flag}
TurnTrackType const DriveLocomotionClass::TurnTrack[67] = {
    {1, 0, 0, 0}, {3, 7, 32, 8}, {4, 9, 64, 8}, {0, 0, 96, 0}, {0, 0, 128, 0}, {0, 0, 160, 0},
    {4, 9, 192, 10}, {3, 7, 224, 10}, {6, 8, 0, 15}, {2, 0, 32, 0}, {6, 8, 64, 8},
    {5, 10, 96, 8}, {0, 0, 128, 0}, {0, 0, 160, 0}, {0, 0, 192, 0}, {5, 10, 224, 15},
    {4, 9, 0, 15}, {3, 7, 32, 15}, {1, 0, 64, 3}, {3, 7, 96, 11}, {4, 9, 128, 11},
    {0, 0, 160, 0}, {0, 0, 192, 0}, {0, 0, 224, 0}, {0, 0, 0, 0}, {5, 10, 32, 12},
    {6, 8, 64, 12}, {2, 0, 96, 4}, {6, 8, 128, 11}, {5, 10, 160, 11}, {0, 0, 192, 0},
    {0, 0, 224, 0}, {0, 0, 0, 0}, {0, 0, 32, 0}, {4, 9, 64, 12}, {3, 7, 96, 12}, {1, 0, 128, 4},
    {3, 7, 160, 14}, {4, 9, 192, 14}, {0, 0, 224, 0}, {0, 0, 0, 0}, {0, 0, 32, 0},
    {0, 0, 64, 0}, {5, 10, 96, 9}, {6, 8, 128, 9}, {2, 0, 160, 1}, {6, 8, 192, 14},
    {5, 10, 224, 14}, {4, 9, 0, 13}, {0, 0, 32, 0}, {0, 0, 64, 0}, {0, 0, 96, 0},
    {4, 9, 128, 9}, {3, 7, 160, 9}, {1, 0, 192, 1}, {3, 7, 224, 13}, {6, 8, 0, 13},
    {5, 10, 32, 13}, {0, 0, 64, 0}, {0, 0, 96, 0}, {0, 0, 128, 0}, {5, 10, 160, 10},
    {6, 8, 192, 10}, {2, 0, 224, 2}, {11, 11, 160, 0}, {12, 12, 160, 0}, {13, 13, 160, 0},
};

// ---------------------------------------------------------------------

// game.exe 0x0049F640
DriveLocomotionClass::DriveLocomotionClass(void) :
    CurrentRamp(0),
    PreviousRamp(0),
    SlopeTimerStart(Frame),
    SlopeTimerLeft(0),
    SlopeRate(0),
    DestinationCoord(Make_Coord(0, 0, 0)),
    HeadToCoord(Make_Coord(0, 0, 0)),
    SpeedAccum(0),
    TargetSpeed(0.0),
    TrackNumber(-1),
    TrackIndex(-1),
    IsOnShortTrack(false),
    IsTurretLockedDown(false),
    IsRotating(false),
    IsDriving(false),
    IsRocking(false),
    UnLocked(true),
    Piggybackee(0)
{
}

// game.exe 0x0049F6E0 (the piggybacked locomotor is released; none in
// the port).
DriveLocomotionClass::~DriveLocomotionClass(void)
{
}

// game.exe 0x0049FC70
bool DriveLocomotionClass::Is_Moving(void)
{
    if (!Is_Empty(DestinationCoord))
        return true;
    if (Is_Empty(HeadToCoord))
        return false;
    return !(HeadToCoord.X == Owner->Coord.X && HeadToCoord.Y == Owner->Coord.Y);
}

// game.exe 0x0049FD80
CoordStruct DriveLocomotionClass::Destination(void)
{
    return DestinationCoord;
}

// game.exe 0x0049FDB0
CoordStruct DriveLocomotionClass::Head_To_Coord(void)
{
    return Is_Empty(HeadToCoord) ? Owner->Coord : HeadToCoord;
}

// game.exe 0x004A0050. The fast path (no slope blend, no tilt): the key
// gets the ramp, then the base matrix. The ramp matrices (0x00AF8608,
// the slerp of 0x00718DF0) and the tilt are applied by the voxel drawer
// (Objdraw: Slope_Matrix) and not ported here.
Matrix3D DriveLocomotionClass::Draw_Matrix(int *key)
{
    if (key != 0 && *key != -1)
        *key = (*key << 6) + CurrentRamp;
    return LocomotionClass::Draw_Matrix(key);
}

// game.exe 0x004A0500 (as Draw_Matrix).
Matrix3D DriveLocomotionClass::Shadow_Matrix(int *key)
{
    if (key != 0 && *key != -1)
        *key = (*key << 6) + CurrentRamp;
    return LocomotionClass::Shadow_Matrix(key);
}

// game.exe 0x0049FE30. The busy tests of vtables +0x324, +0x328, +0x1BC
// and +0x1C0 (EMP, being carried; inferred) are false in the port.
void DriveLocomotionClass::Move_To(CoordStruct to)
{
    DestinationCoord = to;
    if (!Is_Empty(DestinationCoord) && Is_Bridge(Map[Coord_Cell(DestinationCoord)]))
        DestinationCoord.Z += BridgeHeight;
}

// game.exe 0x0049FEF0
void DriveLocomotionClass::Stop_Moving(void)
{
    TechnoTypeClass const *type = Owner->Techno_Type_Class();
    if (!Is_Empty(HeadToCoord) && type != 0 && type->IsTrain) {
        // Unit +0x5B8 (inferred: a car of another train) is not ported.
        Train_Cars(Owner, true, 0.0);
    }
    if (TargetSpeed > SlowFloor)
        TargetSpeed = SlowFloor;
    DestinationCoord = Make_Coord(0, 0, 0);
}

// game.exe 0x004A0FD0
void DriveLocomotionClass::Do_Turn(short dir)
{
    Owner->PrimaryFacing.Set_Desired(dir);
}

// game.exe 0x004A05C0
void DriveLocomotionClass::Unlimbo(void)
{
    Force_New_Slope(Map[Owner->Get_Cell()]->SlopeIndex);
}

// game.exe 0x0049FC30
void DriveLocomotionClass::Force_New_Slope(int ramp)
{
    CurrentRamp = ramp;
    PreviousRamp = ramp;
    SlopeTimerStart = Frame;
    SlopeTimerLeft = 0;
    SlopeRate = 0;
}

// game.exe 0x004A0D30
void DriveLocomotionClass::Force_Track(int track, CoordStruct coord)
{
    TrackNumber = track;
    TrackIndex = 0;
    if (!Is_Empty(coord) && Start_Driver(coord)) {
        DestinationCoord = coord;
        TargetSpeed = 1.0;
    }
}

// game.exe 0x0049FD10 (0x004A4C10 Is_Really_Moving_Now is the same body).
bool DriveLocomotionClass::Is_Moving_Now(void)
{
    if (Owner->PrimaryFacing.Is_Rotating())
        return true;
    return Is_Moving() && !Is_Empty(HeadToCoord) && Owner->Current_Speed() > 0;
}

bool DriveLocomotionClass::Is_Really_Moving_Now(void)
{
    return Is_Moving_Now();
}

// game.exe 0x004A4890
void DriveLocomotionClass::Mark_All_Occupation_Bits(int mark)
{
    if (!Is_Empty(HeadToCoord)) {
        CoordStruct headto = HeadToCoord;
        Mark_Track(headto, mark);
    }
}

// game.exe 0x004A48E0
bool DriveLocomotionClass::Is_Moving_Here(CoordStruct to)
{
    CoordStruct h = Head_To_Coord();
    if (Is_Empty(h))
        return false;
    CellStruct tocell = Coord_Cell(to);
    if (!IsOnShortTrack && TrackNumber != -1) {
        int t = TurnTrack[TrackNumber].Track;
        if (t != 0) {
            RawTrackType const &r = RawTracks[t];
            if (r.Cell >= 0 && TrackIndex < r.Cell) {
                CoordStruct p = Owner->Coord;
                int facing = r.Track[r.Cell].Facing;
                Smooth_Turn(p, r.Track[r.Cell], facing);
                if (Same_Cell(Coord_Cell(p), tocell) && abs(Owner->Coord.Z - to.Z) <= CELL_HEIGHT)
                    return true;
            }
        }
    }
    return Same_Cell(Coord_Cell(h), tocell) && abs(h.Z - to.Z) <= CELL_HEIGHT;
}

// game.exe 0x004A4AC0
bool DriveLocomotionClass::Will_Jump_Tracks(void)
{
    int pd = Owner->PathDirections[0];
    if (pd <= -2 || pd >= 9 || pd == PATH_TUBE || pd == PATH_END || TrackNumber < 0)
        return false;
    int cur = Dir8(TurnTrack[TrackNumber].Facing);
    if (cur == pd)
        return false;
    int t = Track_Of(TrackNumber);
    if (RawTracks[t].Jump != TrackIndex || TrackIndex == 0)
        return false;
    int nt = TurnTrack[pd + cur * 8].Track;
    return nt != 0 && RawTracks[nt].Entry != 0;
}

// game.exe 0x004A0BC0: the cell where the track crosses into its second
// cell (when not passed yet) and the track's end cell.
void DriveLocomotionClass::Mark_Track(CoordStruct const &headto, int mark)
{
    if (Is_Empty(headto))
        return;
    if (!IsOnShortTrack && TrackNumber != -1) {
        int t = TurnTrack[TrackNumber].Track;
        if (t != 0) {
            RawTrackType const &r = RawTracks[t];
            if (r.Cell >= 0 && TrackIndex < r.Cell) {
                CoordStruct p;
                int facing = r.Track[r.Cell].Facing;
                Smooth_Turn(p, r.Track[r.Cell], facing);
                p.Z = Owner->Coord.Z;
                if (mark == 0)
                    Owner->Clear_Occupation_Bits(p);
                else if (mark == 1 || mark == 3)
                    Owner->Mark_Occupation_Bits(p);
            }
        }
    }
    if (mark == 0)
        Owner->Clear_Occupation_Bits(headto);
    else if (mark == 1 || mark == 3)
        Owner->Mark_Occupation_Bits(headto);
}

// game.exe 0x004A4740 (RA1 Smooth_Turn). out.Z is left as it is.
void DriveLocomotionClass::Smooth_Turn(CoordStruct &out, TrackPoint const &point, int &facing) const
{
    int flags = TurnTrack[TrackNumber].Flag;
    int x = point.X;
    int y = point.Y;
    int d = facing;
    if (flags & TRACK_F_T) {
        int tmp = x;
        x = y;
        y = tmp;
        d = (-d - 0x40) & 0xFF;
    }
    if (flags & TRACK_F_X) {
        x = -x;
        d = (-d) & 0xFF;
    }
    if (flags & TRACK_F_Y) {
        y = -y;
        d = (-d - 0x80) & 0xFF;
    }
    facing = d;
    out.X = HeadToCoord.X + x;
    out.Y = HeadToCoord.Y + y;
}

// game.exe 0x004A0E90 (unlike RA1, the track's bits are not cleared here).
bool DriveLocomotionClass::Stop_Driver(void)
{
    if (Is_Empty(HeadToCoord))
        return false;
    HeadToCoord = Make_Coord(0, 0, 0);
    IsDriving = false;
    return true;
}

// game.exe 0x004A0EE0 (with CellClass::Collect_Crate 0x00476CC0, the
// crates: Crate.cpp).
bool DriveLocomotionClass::Start_Driver(CoordStruct const &headto)
{
    Stop_Driver();
    if (Is_Empty(headto))
        return false;
    HeadToCoord = headto;
    IsDriving = true;
    // Phase 5 finishing (skirmish-start): CellClass::Collect_Crate
    // (Crate.cpp) on the cell driven to.
    if (Cell_Collect_Crate(Map[Coord_Cell(headto)], Owner) && !Owner->IsInLimbo) {
        Mark_Track(headto, 1);
        return true;
    }
    if (Owner->IsActive) {
        HeadToCoord = Make_Coord(0, 0, 0);
        IsDriving = false;
    }
    return false;
}

// game.exe 0x004A4850 (inferred name Arrived)
void DriveLocomotionClass::Arrived(void)
{
    (void)Give_Up(Owner);
}

// ---------------------------------------------------------------------

// game.exe 0x004A05F0
bool DriveLocomotionClass::Process(void)
{
    Combat_Chop chop;
    FootClass *foot = Owner;

    int slope = Map[foot->Get_Cell()]->SlopeIndex;
    if (slope != CurrentRamp) {
        PreviousRamp = CurrentRamp;
        CurrentRamp = slope;
        SlopeTimerStart = Frame;
        SlopeTimerLeft = 3;
        SlopeRate = 3;
    }

    if (TrackNumber != -1 && IsDriving) {
        if (While_Moving(false) || !foot->IsActive)
            return false;
        // Unit +0x5B9 (inferred: held by a transport) is not ported.
        if (TrackNumber == -1 && (Is_Moving() || foot->PathDirections[0] != PATH_END)) {
            // A unit chasing infantry follows its coordinate.
            if (foot->What_Am_I() == RTTI_UNIT && foot->NavCom != 0 &&
                foot->NavCom->What_Am_I() == RTTI_INFANTRY) {
                CoordStruct c = foot->NavCom->Destination_Coord(foot);
                if (!(c == DestinationCoord))
                    Move_To(c);
            }
            bool out = false;
            Start_Of_Move(out, true, false);
            if (out || !foot->IsActive)
                return false;
            While_Moving(true);
            if (!foot->IsActive)
                return false;
        }
    } else {
        if (foot->NavCom != 0 && foot->NavCom->What_Am_I() == RTTI_CELL &&
            Same_Cell(foot->Get_Cell(), static_cast<CellClass *>(foot->NavCom)->MapCoords)) {
            Arrived();
            return false;
        }
        if (foot->Mission == MISSION_GUARD && !IsDriving && !Is_Empty(DestinationCoord) &&
            foot->Coord == DestinationCoord) {
            Arrived();
            return false;
        }
        if (foot->PrimaryFacing.Is_Rotating()) {
            IsRotating = true;
        } else {
            bool run = true;
            if (IsRotating) {
                IsRotating = false;
                foot->Per_Cell_Process(PCP_ROTATION);
                if (!foot->IsActive || foot->IsInLimbo || foot->IsFallingDown)
                    return false;
            }
            if (foot->Mission == MISSION_GUARD && !Is_Moving())
                run = false;
            else if (foot->Mission == (MissionType)0x10)   // Unload
                run = false;
            else if (!Is_Moving() && foot->PathDirections[0] == PATH_END) {
                if (foot->IsSinking) {
                    Stop_Driver();
                    TargetSpeed = 0.0;
                } else if (foot->NavCom != 0) {
                    Move_To(foot->NavCom->Destination_Coord(foot));
                }
                run = false;
            } else if (foot->IsWithinUsableArea && foot->Mission != MISSION_ENTER && Is_Moving() &&
                       !foot->Is_Destination_Reachable(DestinationCoord)) {
                Stop_Driver();
                Arrived();
                run = false;
            }
            if (run) {
                bool out = false;
                Start_Of_Move(out, true, false);
                if (out || !foot->IsActive)
                    return false;
                While_Moving(false);
                if (!foot->IsActive)
                    return false;
            }
        }
    }

    // The wake on water.
    if (Is_Moving_Now() && Frame % 10 == 0 && !foot->OnBridge &&
        Map[foot->Get_Cell()]->LandType == LAND_WATER && CombatRules.Wake != 0)
        new AnimClass(CombatRules.Wake, foot->Coord, 0, 1, 0x600, 0);
    if (Is_Empty(DestinationCoord) && Is_Empty(HeadToCoord) && foot->PathDirections[0] == PATH_END &&
        foot->SpeedPercentage > 0.0)
        foot->Set_Speed(0.0);
    return Is_Moving();
}

// AI attack pass: CellClass::ScatterContent (game.exe 0x00476920) as
// Start_Of_Move calls it for a cell taken by a standing own object that
// is not near the destination: coordinate 0 (any free cell), forced and
// "no kidding", so every object of the cell (of the bridge deck when the
// cell is a bridge cell, flag 0x100, and the mover is 3 levels or more
// off the cell's level) gets Scatter (vtable +0x15C). With `forced` the
// exe's per-object gate (PlayerScatter=, the SCATTER ability, [IQ]
// Scatter) always passes. Without it the AI's infantry stood in the
// refinery's dock lane and the harvesters waited for good.
// (Also the walker's MOVE_TEMP, WalkLocomotion.cpp.)
void Drive_Scatter_Cell(FootClass *foot, CellClass *cell)
{
    if (cell == 0)
        return;
    bool alt = (cell->Flags & 0x100) != 0 && abs(foot->Coord.Z / CELL_HEIGHT - cell->Level) >= 3;
    FootClass *list[16];
    int count = 0;
    for (ObjectClass *o = alt ? cell->AltOccupierPtr : cell->OccupierPtr; o != 0 && count < 16; o = o->Next) {
        RTTIType rtti = o->What_Am_I();
        if (o != foot && (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT))
            list[count++] = static_cast<FootClass *>(o);
    }
    for (int i = 0; i < count; i++)
        list[i]->Scatter(Make_Coord(0, 0, 0), true, true);
}

// The body-ahead test of Start_Of_Move's path handling: the cell in
// `dir` from the centre; MOVE_TEMP with an ally standing there while the
// destination is close stops the move (`true`, after the give-up).
// CellClass::FindTechnoNearestTo (0x00471660) is taken as the first
// techno of the cell; else its objects scatter (AI attack pass).
static bool Drive_Blocked_Ahead(FootClass *foot, int dir, CoordStruct const &dest, bool &result,
                                bool &stopped)
{
    stopped = false;
    if (dir < 0 || dir > 7)
        return false;
    CoordStruct center = foot->Center_Coord();
    CellStruct c = Coord_Cell(Make_Coord(center.X + AdjacentCoordX[dir], center.Y + AdjacentCoordY[dir], 0));
    if (!Map.Is_Within_Usable_Area(c, true))
        return false;
    CellClass *cell = Map[c];
    int r = foot->Can_Enter_Cell(cell, dir, Cell_Level(foot), 0, true);
    // MOVE_CLOSED_GATE: MakeTraversable (gates are not ported).
    if (r != MOVE_TEMP)
        return false;
    TechnoClass *nearest = 0;
    for (ObjectClass *obj = cell->OccupierPtr; obj != 0; obj = obj->Next) {
        RTTIType rtti = obj->What_Am_I();
        if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_BUILDING || rtti == RTTI_AIRCRAFT) {
            nearest = static_cast<TechnoClass *>(obj);
            break;
        }
    }
    if (nearest == 0 || foot->House == 0 || !foot->House->Is_Ally(nearest->Owner()))
        return false;
    if (foot->Techno_Type_Class()->IsTrain)
        return false;
    // RadioClass::HasAnyLink: no radio in the port.
    if (Distance(foot->Center_Coord(), dest) >= Rule.CloseEnough || abs(dest.Z - foot->Coord.Z) >= 2 * CELL_HEIGHT
        || Map[foot->Get_Cell()]->LandType == LAND_TUNNEL) {
        Drive_Scatter_Cell(foot, cell);  // AI attack pass (0x004A2DF0)
        return false;
    }
    stopped = true;
    result = Give_Up(foot);
    return true;
}

// game.exe 0x004A373B / 0x004A4234 (in Start_Of_Move): the next cell (or
// the second cell of a two-cell track) is taken by a standing object of
// the own side (MOVE_TEMP) and no retry is left. Within CloseEnough of
// the destination, at about its height and not in a tunnel, the foot
// stops here: the track's end is cleared and the destination given up
// (with a navigation queue the motion is aborted and the foot idles).
// `true`: Start_Of_Move returns `result` at once; `false`: on as after
// the case; outside CloseEnough the blocking cell's objects scatter
// (AI attack pass, `blocked`, 0x00476920).
bool DriveLocomotionClass::Close_Enough_Stop(bool &result, CellClass *blocked)
{
    FootClass *foot = Owner;
    if (Distance(foot->Center_Coord(), DestinationCoord) >= Rule.CloseEnough
        || abs(DestinationCoord.Z - foot->Coord.Z) >= 2 * CELL_HEIGHT
        || Map[foot->Get_Cell()]->LandType == LAND_TUNNEL) {
        // AI attack pass: the blocker scatters (0x004A43F0 / 0x004A32A2).
        Drive_Scatter_Cell(foot, blocked);
        return false;
    }
    if (!Is_Empty(HeadToCoord)) {
        HeadToCoord = Make_Coord(0, 0, 0);
        IsDriving = false;
    }
    if (foot->NavQueue.Count() == 0) {
        foot->Assign_Destination(0, true);
        return false;
    }
    foot->Abort_Motion();
    if (Enter_Idle(foot)) {
        result = true;
        return true;
    }
    return false;
}

// game.exe 0x004A2670 (RA1 Start_Of_Move). `out` set: the caller stops
// this frame; the return value: whether the move went on (a turn, a
// wait).
bool DriveLocomotionClass::Start_Of_Move(bool &out, bool retry, bool straight)
{
    FootClass *foot = Owner;
    TechnoTypeClass const *type = foot->Techno_Type_Class();
    int pd = foot->PathDirections[0];

    if (!Is_Moving() && pd == PATH_END) {
        IsTurretLockedDown = false;
        Stop_Driver();
        if (foot->Mission == MISSION_MOVE)
            out = Enter_Idle(foot);
        return false;
    }
    if (Is_Empty(DestinationCoord))
        return false;

    // Chasing a moving object: the path ends where the object is now.
    if (pd != PATH_END && foot->NavCom != 0) {
        RTTIType rtti = foot->NavCom->What_Am_I();
        if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY) {
            int n = Distance(foot->Center_Coord(), DestinationCoord) / 256;
            if (n < PATH_LENGTH)
                foot->PathDirections[n] = PATH_END;
            pd = foot->PathDirections[0];
        }
    }

    if (pd == PATH_END) {
        if (foot->PathDelayTimer.Remaining() != 0)
            return false;
        foot->PathDelayTimer.Set(Ftol_Int(Rule.PathDelay * 900.0));
        if (!foot->Update_Pathfinding(Coord_Cell(DestinationCoord), 0, 0)) {
            if (!foot->Is_Destination_Reachable(DestinationCoord)) {
                foot->Assign_Destination(0, true);
                return false;
            }
            if (Is_Empty(DestinationCoord))
                return false;
            bool giveup = false;
            if (foot->Mission != MISSION_ENTER &&
                Distance(foot->Center_Coord(), DestinationCoord) < Rule.CloseEnough &&
                (foot->Mission == MISSION_MOVE || foot->Mission == MISSION_AREA_GUARD)) {
                Stop_Driver();
                if (Give_Up(foot))
                    return true;
                if (!foot->IsActive)
                    return false;
                giveup = true;
            }
            if (!giveup) {
                bool result = false;
                bool stopped = false;
                Drive_Blocked_Ahead(foot, Dir8((unsigned short)foot->PrimaryFacing.Current() >> 8),
                                    DestinationCoord, result, stopped);
                if (stopped)
                    return result;
                if (foot->PathWaitTimes < 1) {
                    Stop_Driver();
                    (void)Give_Up(foot);
                    if (!foot->IsActive)
                        return false;
                    foot->ShouldScan = false;
                } else {
                    foot->PathWaitTimes--;
                }
            }
            // The exe's TarCom branch here (a standing unit facing its
            // target) comes with the attack missions.
            Stop_Driver();
            TrackNumber = -1;
            IsTurretLockedDown = false;
            return false;
        }
        if (foot->PathDirections[0] == PATH_TUBE)
            return false;
        bool result = false;
        bool stopped = false;
        Drive_Blocked_Ahead(foot, foot->PathDirections[0], DestinationCoord, result, stopped);
        if (stopped)
            return result;
        foot->PathWaitTimes = 10;
        pd = foot->PathDirections[0];
    }
    if (pd == PATH_TUBE)
        return false;

    CoordStruct dest = Make_Coord(foot->Coord.X + AdjacentCoordX[pd], foot->Coord.Y + AdjacentCoordY[pd],
                                  foot->Coord.Z);
    int level = Cell_Level(foot);
    CellClass *destcell = Map[Coord_Cell(dest)];
    if (Is_Bridge(destcell) != foot->OnBridge)
        foot->IsDeploying = true;
    if (!foot->Is_Allowed_To_Move())
        return true;
    // MakeTraversable (0x004D1A0, gates): true.

    // Turn first.
    if ((short)(foot->PrimaryFacing.Current() - (short)(pd << 13)) != 0) {
        Do_Turn((short)(pd << 13));
        return true;
    }

    foot->Mark(MARK_UP);
    int cando = Drive_Can_Enter(foot, destcell, pd, level);
    foot->Mark(MARK_DOWN);
    bool crush = false;
    if (cando == MOVE_OK)
        crush = Crushable_Overlay(destcell);

    if (cando != MOVE_OK) {
        switch (cando) {
        case MOVE_TEMP:
            if (!type->IsTrain) {
                if (retry) {
                    foot->PathDirections[0] = PATH_END;
                    foot->PathDelayTimer.Set(0);
                    return Start_Of_Move(out, false, false);
                }
                // skirmish AI pass: the close-enough stop.
                bool stop = false;
                if (Close_Enough_Stop(stop, destcell) && stop)
                    return true;
            }
            break;
        case MOVE_CLOAK:
            // Map[dest].Shimmer (not ported).
            if (retry) {
                foot->PathDirections[0] = PATH_END;
                return Start_Of_Move(out, false, false);
            }
            Stop_Driver();
            if (foot->NavQueue.Count() == 0) {
                foot->Assign_Destination(0, true);
                return false;
            }
            foot->Abort_Motion();
            return Enter_Idle(foot);
        default:
            // MOVE_CLOSED_GATE: MakeTraversable (not ported).
            break;
        }
        Stop_Driver();
        if (cando == MOVE_MOVING_BLOCK) {
            if (!foot->IsWaitingBlockagePath) {
                foot->IsWaitingBlockagePath = true;
                foot->BlockagePathTimer.Set(Rule.BlockagePathDelay);
            }
            if (foot->PathDelayTimer.Remaining() == 0) {
                int mode = (foot->IsWaitingBlockagePath && foot->BlockagePathTimer.Expired()) ? 1 : 0;
                if (foot->Update_Pathfinding(Coord_Cell(DestinationCoord), 0, mode + 1) ||
                    foot->Is_Destination_Reachable(DestinationCoord)) {
                    foot->PathDelayTimer.Set(Ftol_Int(Rule.PathDelay * 900.0));
                    return true;
                }
                foot->Assign_Destination(0, true);
                return false;
            }
            // The scold sound (not ported).
        } else if (cando == MOVE_FRIENDLY_DESTROYABLE || cando == MOVE_DESTROYABLE) {
            if (retry) {
                foot->PathDirections[0] = PATH_END;
                foot->PathDelayTimer.Set(0);
                return Start_Of_Move(out, false, false);
            }
            // 0x004A3B14: the enemy object or wall in the way is attacked
            // (Phase 5 finishing, combat; Foot.cpp).
            Foot_Attack_Obstacle(foot, destcell);
        }
        if (cando != MOVE_NO) {
            foot->ShouldScan = false;
            TrackNumber = -1;
            return true;
        }
        if (retry) {
            foot->PathDirections[0] = PATH_END;
            foot->PathDelayTimer.Set(0);
            return Start_Of_Move(out, false, false);
        }
        Stop_Driver();
        if (foot->NavQueue.Count() == 0) {
            foot->Assign_Destination(0, true);
            return false;
        }
        foot->Abort_Motion();
        return Enter_Idle(foot);
    }

    // The speed for the cell: land, slope, damage.
    int land = LAND_ROAD;
    int dlevel = level;
    if (abs(level - destcell->Level) < 2) {
        land = destcell->LandType;
        dlevel = destcell->Level;
    }
    double speed = (double)Rule.Land_Speed(land, type->SpeedType);
    if (foot->What_Am_I() == RTTI_UNIT) {
        int to = Map.Get_Cell_Floor_Height(Cell_Coord(Coord_Cell(dest)));
        int from = Map.Get_Cell_Floor_Height(foot->Coord);
        bool tracked = type->SpeedType == 1;
        if (from < to)
            speed *= tracked ? Rule.TrackedUphill : Rule.WheeledUphill;
        else if (to < from)
            speed *= tracked ? Rule.TrackedDownhill : Rule.WheeledDownhill;
    }
    if (speed == 0.0)
        speed = 0.5;
    if (foot->Health_Ratio() <= Rule.ConditionYellow)
        speed *= DamagedSpeed;
    if (TrackNumber < 0x40)
        TargetSpeed = speed;
    else if (speed != foot->SpeedPercentage)
        foot->Set_Speed(speed);
    foot->Overrun_Square(Coord_Cell(dest), true);

    // The next direction: a turn track when the path bends.
    int next = foot->PathDirections[1];
    if (next == PATH_END) {
        if (Distance(foot->Center_Coord(), DestinationCoord) > 0x200) {
            if (!foot->Update_Pathfinding(Coord_Cell(DestinationCoord), type->IsTrain ? 1 : 0, 0)) {
                if (!foot->Is_Destination_Reachable(DestinationCoord))
                    foot->Assign_Destination(0, true);
            }
            next = foot->PathDirections[1];
            if (next == PATH_TUBE)
                next = pd;
            if (next == PATH_END || straight)
                next = pd;
        } else {
            next = pd;
        }
    } else {
        if (next == PATH_TUBE)
            next = pd;
        if (next == PATH_END || straight)
            next = pd;
    }
    bool rock = crush;
    if (next != PATH_END) {
        CellStruct nc = Coord_Cell(dest);
        nc.X += (short)(AdjacentCoordX[next] / 256);
        nc.Y += (short)(AdjacentCoordY[next] / 256);
        if (Crushable_Overlay(Map[nc]))
            rock = true;
    }
    if (rock) {
        next = pd;
        IsRocking = true;
    } else {
        IsRocking = false;
    }

    // The track.
    TrackNumber = next + pd * 8;
    IsOnShortTrack = false;
    if (TurnTrack[TrackNumber].Track == 0)
        TrackNumber = pd * 9;
    if ((TurnTrack[TrackNumber].Flag & TRACK_F_D) == 0) {
        Shift_Path(foot, 1);
    } else {
        // A two-cell track: the second cell must be free too.
        // Phase 5 finishing (skirmish-start): 0x004A3F1F, the crate of
        // the first cell (Crate.cpp); refused there, the second cell
        // counts as MOVE_NO.
        int c2 = MOVE_NO;
        if (!Cell_Collect_Crate(Map[Coord_Cell(dest)], foot) && !foot->IsInLimbo) {
            if (!foot->IsActive)
                return false;
        } else {
            if (!foot->IsActive)
                return false;
            dest.X += AdjacentCoordX[next];
            dest.Y += AdjacentCoordY[next];
            c2 = Drive_Can_Enter(foot, Map[Coord_Cell(dest)], next, dlevel);
        }
        if (!foot->IsActive)
            return false;
        switch (c2) {
        case MOVE_OK:
            Shift_Path(foot, 2);
            foot->PathDirections[PATH_LENGTH - 2] = PATH_END;
            foot->IsDeploying = true;
            break;
        case MOVE_MOVING_BLOCK:
            return Start_Of_Move(out, retry, true);
        case MOVE_CLOAK:
            // Shimmer (not ported).
            if (retry) {
                foot->PathDirections[0] = PATH_END;
                return Start_Of_Move(out, false, false);
            }
            Stop_Driver();
            if (foot->NavQueue.Count() == 0) {
                foot->Assign_Destination(0, true);
                return false;
            }
            foot->Abort_Motion();
            return Enter_Idle(foot);
        case MOVE_NO:
            if (!retry) {
                Stop_Driver();
                if (foot->NavQueue.Count() != 0) {
                    foot->Abort_Motion();
                    return Enter_Idle(foot);
                }
                foot->Assign_Destination(0, true);
                return false;
            }
            foot->PathDirections[0] = PATH_END;
            foot->PathDelayTimer.Set(0);
            return Start_Of_Move(out, false, false);
        case MOVE_TEMP:
            if (!type->IsTrain) {
                if (retry) {
                    foot->PathDirections[0] = PATH_END;
                    foot->PathDelayTimer.Set(0);
                    return Start_Of_Move(out, false, false);
                }
                // skirmish AI pass: the close-enough stop.
                bool stop = false;
                if (Close_Enough_Stop(stop, Map[Coord_Cell(dest)]) && stop)
                    return true;
            }
            // fall through
        default:
            // MOVE_CLOSED_GATE: MakeTraversable (not ported).
            foot->PathDirections[0] = PATH_END;
            TrackNumber = -1;
            dest = Make_Coord(0, 0, 0);
            if (c2 == MOVE_FRIENDLY_DESTROYABLE || c2 == MOVE_DESTROYABLE)
                return Start_Of_Move(out, retry, true);
            break;
        }
    }

    // Start the track.
    foot->PathDirections[PATH_LENGTH - 1] = PATH_END;
    foot->CurrentMapCoords = Coord_Cell(dest);
    foot->ShouldScan = false;
    TrackIndex = 0;
    if (Start_Driver(dest))
        return false;
    TrackNumber = -1;
    foot->PathDirections[0] = PATH_END;
    foot->Set_Speed(0.0);
    return false;
}

// Set_Coord with the cell change of the track: Mark up/down and the
// bridge flags when the cell changes, else without the re-marking.
static void Drive_Step_To(FootClass *foot, CoordStruct const &to, CellStruct const &prev)
{
    if (Same_Cell(Coord_Cell(to), foot->Get_Cell())) {
        bool down = foot->IsDown;
        foot->IsDown = false;
        foot->Set_Coord(to);
        foot->IsDown = down;
        return;
    }
    foot->Mark(MARK_UP);
    foot->Set_Coord(to);
    CellClass *nc = Map[Coord_Cell(to)];
    CellClass *pc = Map[prev];
    if (nc->Level == pc->Level - 4 && Is_Bridge(nc))
        foot->OnBridge = true;
    else if (!Is_Bridge(nc) && Is_Bridge(pc))
        foot->OnBridge = false;
    foot->Mark(MARK_DOWN);
}

// game.exe 0x004A1000 (RA1 While_Moving). True when the foot went idle.
bool DriveLocomotionClass::While_Moving(bool nospeed)
{
    FootClass *foot = Owner;
    TechnoTypeClass const *type = foot->Techno_Type_Class();
    int pd = foot->PathDirections[0];

    if (((!IsDriving || TrackNumber == -1) && pd != PATH_TUBE) || (IsRotating && !type->Turret)) {
        SpeedAccum = 0;
        return false;
    }
    if (pd == PATH_TUBE && TrackNumber == -1) {
        // The tube entry (no RA2 map has tubes): the move ends.
        foot->Mark(MARK_UP);
        Stop_Driver();
        foot->PathDirections[0] = PATH_END;
        TrackNumber = -1;
        HeadToCoord = Make_Coord(0, 0, 0);
        return false;
    }

    // The speed: accelerate to TargetSpeed, slow down near the end.
    if (!type->Accelerates) {
        foot->Set_Speed(TargetSpeed);
    } else if (TrackNumber < 0x40 && !Is_Passive_Unit(foot)) {
        CoordStruct d = DestinationCoord;
        d.Z = Map.Get_Cell_Floor_Height(DestinationCoord) +
              (Is_Bridge(Map[Coord_Cell(DestinationCoord)]) ? BridgeHeight : 0);
        int dist = Distance(foot->Coord, d);
        double cur = foot->SpeedPercentage;
        double spd = (double)type->Speed;
        bool slowing = false;
        if (dist < type->SlowdownDistance) {
            slowing = true;
            cur -= spd * type->DeaccelerationFactor;
            if (cur < SlowFloor)
                cur = SlowFloor;
        } else if (foot->IsSinking) {
            cur -= spd * SinkRate;
            if (cur < SinkFloor)
                cur = SinkFloor;
            slowing = true;
        }
        if (foot->IsCrushing) {
            if (TargetSpeed > CrushSpeed)
                TargetSpeed = CrushSpeed;
            foot->Set_Speed(TargetSpeed);
        } else if (slowing) {
            foot->Set_Speed(cur);
        } else {
            double sp = foot->SpeedPercentage;
            if (sp < TargetSpeed) {
                sp += type->AccelerationFactor;
                foot->Set_Speed(sp < TargetSpeed ? sp : TargetSpeed);
            } else if (sp > TargetSpeed) {
                sp -= spd * type->DeaccelerationFactor;
                foot->Set_Speed(sp > TargetSpeed ? sp : TargetSpeed);
            }
        }
        Train_Cars(foot, false, foot->SpeedPercentage);
    }

    int accum = (nospeed ? 0 : foot->Current_Speed()) + SpeedAccum;
    int t = 0;
    TrackPoint const *track = 0;
    if (accum > 7) {
        t = Track_Of(TrackNumber);
        track = RawTracks[t].Track;
        if (pd < -1 || pd > 8) {
            foot->PathDirections[0] = PATH_END;
            return false;
        }
        if (track == 0) {
            // Track 0 has no points (never chosen by Start_Of_Move).
            TrackNumber = -1;
            return false;
        }
        int curdir = Dir8(TurnTrack[TrackNumber].Facing);
        bool jumpable = pd != PATH_TUBE && pd != PATH_END && curdir != pd;
        do {
            accum -= 7;
            TrackPoint const &pt = track[TrackIndex];
            if (pt.X == 0 && pt.Y == 0 && TrackIndex != 0) {
                // The end of the track: the leftover distance is refunded.
                int left = abs(HeadToCoord.X - foot->Coord.X) + abs(HeadToCoord.Y - foot->Coord.Y);
                accum += Ftol_Int((1.0 - (double)left * OneEleventh) * PointUnits);
                foot->MarksOccupation = true;
                foot->IsWaitingBlockagePath = false;
                CoordStruct headto = HeadToCoord;
                if (!Same_Cell(Coord_Cell(headto), foot->Get_Cell())) {
                    foot->Mark(MARK_UP);
                    foot->Set_Coord(headto);
                    foot->Set_Height(0);
                    foot->Mark(MARK_DOWN);
                } else {
                    bool down = foot->IsDown;
                    foot->IsDown = false;
                    foot->Set_Coord(headto);
                    foot->Set_Height(0);
                    foot->IsDown = down;
                }
                Stop_Driver();
                TrackNumber = -1;
                TrackIndex = 0;
                bool atnav = false;
                if (foot->NavCom != 0) {
                    CoordStruct nc = foot->NavCom->Destination_Coord(foot);
                    if (Same_Cell(Coord_Cell(nc), foot->Get_Cell()) &&
                        abs(nc.Z - DestinationCoord.Z) < 2 * CELL_HEIGHT)
                        atnav = true;
                }
                if (atnav) {
                    DestinationCoord = Make_Coord(0, 0, 0);
                    Stop_Driver();
                    IsDriving = false;
                }
                foot->Per_Cell_Process(PCP_END);
                if (!foot->IsActive || foot->IsInLimbo || foot->IsFallingDown)
                    return true;
                if (atnav) {
                    foot->Abort_Motion();
                    foot->PathDirections[0] = PATH_END;
                    if (foot->Mission == MISSION_MOVE && Enter_Idle(foot))
                        return true;
                }
                // vtable +0x490 (0x004CA2B0): idle when there is nothing to
                // do (the repair bay's radio case is not ported).
                if (foot->NavCom == 0 && foot->TarCom == 0 && Enter_Idle(foot))
                    return true;
                if (!foot->IsActive)
                    return false;
                break;
            }

            if (foot->Occupation_Marking()) {
                foot->Clear_Occupation_Bits(foot->Coord);
                foot->MarksOccupation = false;
                foot->IsWaitingBlockagePath = false;
            }
            CellStruct prev;
            if (TrackIndex == 0) {
                prev = foot->Get_Cell();
            } else {
                CoordStruct pp = Make_Coord(0, 0, 0);
                int pf = track[TrackIndex - 1].Facing;
                Smooth_Turn(pp, track[TrackIndex - 1], pf);
                prev = Coord_Cell(pp);
            }
            CoordStruct np = Make_Coord(0, 0, 0);
            int facing = pt.Facing;
            Smooth_Turn(np, pt, facing);
            if (Same_Cell(Coord_Cell(np), foot->Get_Cell())) {
                bool down = foot->IsDown;
                foot->IsDown = false;
                foot->Set_Coord(np);
                foot->IsDown = down;
            } else {
                foot->Mark(MARK_UP);
                foot->Set_Coord(np);
                CellClass *nc = Map[Coord_Cell(np)];
                CellClass *pc = Map[prev];
                if (nc->Level == pc->Level - 4 && Is_Bridge(nc))
                    foot->OnBridge = true;
                else if (!Is_Bridge(nc) && Is_Bridge(pc))
                    foot->OnBridge = false;
                // A train runs over what stands in the cell (C4 damage;
                // not ported: no trains yet).
                if (!foot->IsActive)
                    return false;
                foot->Mark(MARK_DOWN);
                OverlayTypeClass const *overlay = Overlay_Of(nc);
                if (overlay != 0 && IsRocking && type->Crusher && overlay->ArrayIndex == 0) {
                    foot->IsCrushing = true;
                    // TiltsWhenCrushes: TiltRate = -0.02f (the tilt is not ported).
                }
            }
            if (!foot->IsActive)
                return false;
            {
                bool down = foot->IsDown;
                foot->IsDown = false;
                foot->Set_Height(0);
                foot->IsDown = down;
            }
            foot->PrimaryFacing.Set((short)((facing & 0xFF) << 8));
            if (TrackIndex != 0 && RawTracks[t].Cell == TrackIndex)
                foot->Clear_Occupation_Bits(foot->Coord);

            // The jump into the next turn track before this one ends.
            if (jumpable && RawTracks[t].Jump == TrackIndex && TrackIndex != 0) {
                int nt = pd + curdir * 8;
                int ntrack = TurnTrack[nt].Track;
                if (ntrack != 0 && RawTracks[ntrack].Entry != 0) {
                    double saved = foot->SpeedPercentage;
                    CoordStruct next = Make_Coord(HeadToCoord.X + AdjacentCoordX[pd],
                                                  HeadToCoord.Y + AdjacentCoordY[pd], HeadToCoord.Z);
                    int r = foot->Can_Enter_Cell(Map[Coord_Cell(next)], pd, Cell_Level(foot), 0, true);
                    if ((r == MOVE_OK || r == MOVE_MOVING_BLOCK) &&
                        (foot->What_Am_I() != RTTI_UNIT || Is_Passive_Unit(foot))) {
                        IsOnShortTrack = false;
                        TrackNumber = nt;
                        t = ntrack;
                        track = RawTracks[t].Track;
                        TrackIndex = RawTracks[t].Entry - 1;
                        jumpable = false;
                        Stop_Driver();
                        IsDriving = true;
                        foot->Per_Cell_Process(PCP_END);
                        IsDriving = false;
                        if (!foot->IsActive || foot->IsInLimbo || foot->IsFallingDown)
                            return false;
                        if (Start_Driver(next)) {
                            foot->Set_Speed(saved);
                            Shift_Path(foot, 1);
                            foot->PathDirections[PATH_LENGTH - 1] = PATH_END;
                        }
                    }
                    // MOVE_CLOAK: Shimmer; MOVE_CLOSED_GATE:
                    // MakeTraversable; MOVE_TEMP: Scatter (not ported).
                }
            }
            TrackIndex++;
        } while (accum > 7);
    }

    SpeedAccum = accum;
    if (accum < 1 || TrackNumber < 0)
        return false;
    if (track == 0) {
        t = Track_Of(TrackNumber);
        track = RawTracks[t].Track;
        if (track == 0)
            return false;
    }
    TrackPoint const &pt = track[TrackIndex];
    if (pt.X == 0 && pt.Y == 0 && TrackIndex != 0)
        return false;

    // Between two points: the share SpeedAccum / 7 of the way to the next.
    CoordStruct tp = Make_Coord(0, 0, foot->Coord.Z);
    int facing = pt.Facing;
    Smooth_Turn(tp, pt, facing);
    float share = (float)((double)SpeedAccum * OneSeventh);
    int dx = tp.X - foot->Coord.X;
    int dy = tp.Y - foot->Coord.Y;
    CoordStruct cand = Make_Coord(foot->Coord.X + Ftol_Int((double)dx * (double)share),
                                  foot->Coord.Y + Ftol_Int((double)dy * (double)share), foot->Coord.Z);
    CellClass *candcell = Map[Coord_Cell(cand)];
    CoordStruct use;
    if (candcell == Map[Coord_Cell(tp)] || candcell == Map[foot->Get_Cell()])
        use = cand;
    else if (SpeedAccum > 3)
        use = tp;
    else
        use = foot->Coord;
    Drive_Step_To(foot, use, foot->Get_Cell());
    return false;
}

// ---- Phase 7 (m7.2): save games (Locomotion.cpp Locomotor_Persist) ----
// game.exe 0x0049F880 / 0x0049F900 (Ship 0x00675840 / 0x006758C0 the same layout): the image after LocomotionClass's part.

#include "TechnoPersist.h"

void DriveLocomotionClass::Persist(PersistImage &image)
{
    LocomotionClass::Persist(image);
    image.I32(0x1C, CurrentRamp);
    image.I32(0x20, PreviousRamp);
    image.I32(0x24, SlopeTimerStart);
    image.I32(0x2C, SlopeTimerLeft);
    image.I32(0x30, SlopeRate);
    image.Coord(0x34, DestinationCoord);
    image.Coord(0x40, HeadToCoord);
    image.I32(0x4C, SpeedAccum);
    image.Double(0x50, TargetSpeed);
    image.I32(0x58, TrackNumber);
    image.I32(0x5C, TrackIndex);
    image.Bool(0x60, IsOnShortTrack);
    image.Bool(0x61, IsTurretLockedDown);
    image.Bool(0x62, IsRotating);
    image.Bool(0x63, IsDriving);
    image.Bool(0x64, IsRocking);
    image.Bool(0x65, UnLocked);
    // +0x68 Piggybackee: the flag and the carried locomotor follow the image.
}
// ---- end Phase 7 ----
