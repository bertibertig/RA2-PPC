// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FlyLocomotionClass of game.exe 1.006 (FlyLocomotion.h). Compiled with
// -ffp-contract=off -frounding-math; the logic runs in the exe's FPU
// mode (Logic_FPU_Enter, round toward zero), so the doubles below round
// as the exe's x87 code does (53-bit precision control).

#include "FlyLocomotion.h"

#include "Aircraft.h"
#include "Cell.h"
#include "Combat.h"
#include "Externs.h"
#include "Foot.h"
#include "House.h"
#include "Layer.h"
#include "Map.h"
#include "Mouse.h"
#include "Matrix3d.h"
#include "Random.h"
#include "Rules.h"
#include "Scenario.h"
#include "Type.h"
#include "WalkLocomotion.h"

#include "ra2_platform.h"
#include "Locomotion.h"  // m5.7 (Loco_Trace_Once)

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;
static bool LocoTraceOnce1 = false;

namespace {

double const DirToRadians = -9.587672516830327e-05;  // 0x0079B620
double const RadiansToDir = -10430.060040584269;     // 0x0079B628
double const HalfPi = 1.5707963267948966;           // 0x0079B630
int const BridgeHeight = 4 * CELL_HEIGHT;            // 0x00865E20 (416)

inline int Ftol(double value)
{
    return (int)(long long)value;
}

inline bool Empty(CoordStruct const &c)
{
    return c.X == 0 && c.Y == 0 && c.Z == 0;
}

inline CoordStruct Empty_Coord(void)
{
    return Make_Coord(0, 0, 0);
}

inline bool Same_Cell(CellStruct const &a, CellStruct const &b)
{
    return a.X == b.X && a.Y == b.Y;
}

// The exe's inline direction from `from` to `to` (0x00423EF0 and its
// copies): Fast_ArcTan2(from.Y - to.Y, to.X - from.X) as a DirStruct.
short Dir_From(CoordStruct const &from, CoordStruct const &to)
{
    double y = (double)from.Y - (double)to.Y;
    double x = (double)to.X - (double)from.X;
    double r = Fast_ArcTan2(y, x);
    return (short)Ftol((r - HalfPi) * RadiansToDir);
}

// game.exe 0x0047D060: ftol(Fast_Sqrt(x*x + y*y)) of a 2D difference
// (y squared first).
int Length2D(int x, int y)
{
    return Ftol(Fast_Sqrt((double)y * (double)y + (double)x * (double)x));
}

// The exe's "cell has a bridge deck" test (CellClass +0x140 bit 8).
bool Has_Bridge(CoordStruct const &coord)
{
    return (Map[Coord_Cell(coord)]->Flags & 0x100) != 0;
}

} // namespace

// game.exe 0x004BC110
FlyLocomotionClass::FlyLocomotionClass(void) :
    AirportBound(false),
    DestinationCoord(Empty_Coord()),
    Coord28(Empty_Coord()),
    IsMoving(false),
    TargetHeight(0),
    TargetSpeed(0.0),
    CurrentSpeed(0.0),
    IsTakingOff(false),
    IsLanding(false),
    LandingAnimDone(false),
    IsCrashing(false),
    CrashRate(0),
    FallAccum(0),
    NoLanding(false)
{
}

FlyLocomotionClass::~FlyLocomotionClass(void)
{
}

AircraftClass *FlyLocomotionClass::Aircraft(void) const
{
    if (Owner != 0 && Owner->What_Am_I() == RTTI_AIRCRAFT)
        return static_cast<AircraftClass *>(Owner);
    return 0;
}

// game.exe 0x004BC190
void FlyLocomotionClass::Link_To_Object(FootClass *object)
{
    LocomotionClass::Link_To_Object(object);
    AircraftClass *air = Aircraft();
    AirportBound = air != 0 && air->Type->AirportBound;
}

// game.exe 0x004BF3E0
bool FlyLocomotionClass::Is_Moving(void)
{
    return IsMoving || (Owner != 0 && Owner->AngleRotatedForwards > 0.0f);
}

// game.exe 0x004BF410
CoordStruct FlyLocomotionClass::Destination(void)
{
    return DestinationCoord;
}

// game.exe 0x004BF3C0
void FlyLocomotionClass::Do_Turn(short dir)
{
    Owner->PrimaryFacing.Set_Desired(dir);
}

// game.exe 0x004BF470
LayerType FlyLocomotionClass::In_Which_Layer(void)
{
    return Owner->Height() > 0 ? LAYER_TOP : LAYER_GROUND;
}

// game.exe 0x004BF5A0: ftol(type Speed (+0x5A0) * the speed fraction).
int FlyLocomotionClass::Apparent_Speed(void)
{
    TechnoTypeClass const *type = Owner->Techno_Type_Class();
    return Ftol((double)type->Speed * CurrentSpeed);
}

// game.exe 0x004BF5D0
int FlyLocomotionClass::Get_Status(void)
{
    if (IsLanding)
        return 1;
    if (IsTakingOff)
        return 0;
    return Is_Moving() ? 2 : 3;
}

// game.exe 0x004BF060
Point2D FlyLocomotionClass::Shadow_Point(void)
{
    Point2D p = {0, 0};
    return p;
}

// game.exe 0x004BEFB0
Point2D FlyLocomotionClass::Draw_Point(void)
{
    int bob = 0;
    AircraftClass *air = Aircraft();
    int altitude = air != 0 ? air->Fly_Landing_Altitude() : 0;
    if (!Owner->Techno_Type_Class()->IsDropship && !IsLanding && !IsTakingOff &&
        altitude < Owner->Height()) {
        // [0x007A1100] pi/10.
        bob = Ftol((double)Fast_Sin((double)(Frame % 20) * 0.3141592653589793));
    }
    Point2D p = {0, bob};
    return p;
}

// game.exe 0x004BED90. The crash branch (owner +0x37D, the falling roll
// +0x280/+0x284) is not ported.
Matrix3D FlyLocomotionClass::Draw_Matrix(int *key)
{
    Matrix3D m;
    m.Make_Identity();
    int f32 = (((unsigned short)Owner->PrimaryFacing.Current() >> 10) + 1) >> 1 & 0x1F;
    if (key != 0)
        *key |= f32 << 3;
    m.Rotate_Z((float)(f32 - 8) * -0.19634954f);
    if (Owner->Height() > 0) {
        TechnoTypeClass const *type = Owner->Techno_Type_Class();
        if (type->PitchSpeed < CurrentSpeed) {
            if (type->PitchAngle != 0.0) {
                if (key != 0)
                    *key |= 4;
                m.Rotate_Y((float)type->PitchAngle);
            }
            if (type->RollAngle != 0.0) {
                FacingClass const &f = Owner->PrimaryFacing;
                short turn = (short)(f.Desired - f.Start);
                if (f.Is_Rotating() && turn > 0) {
                    if (key != 0)
                        *key |= 1;
                    m.Rotate_X((float)type->RollAngle);
                } else if (f.Is_Rotating() && turn < 0) {
                    if (key != 0)
                        *key |= 2;
                    m.Rotate_X(-(float)type->RollAngle);
                }
            }
        }
    }
    return m;
}

// game.exe 0x004BC2B0
bool FlyLocomotionClass::Process(void)
{
    if (!IsLanding && !IsTakingOff && TargetSpeed >= 1.0 && TargetHeight == 0)
        TargetHeight = Owner->Techno_Type_Class()->Flight_Level();
    if (Owner->Strength > 0 && !IsLanding && !IsTakingOff) {
        if (Owner->Ready_To_Commence())
            Owner->Commence();
    }
    Crash_AI();
    Movement_AI();
    if (!Is_Powered())
        return false;
    if (!Owner->IsActive)
        return false;
    if (Owner->Strength > 0 && !Empty(DestinationCoord) && !IsLanding && !IsTakingOff &&
        Owner->Height() > 0) {
        Fly_To(true, DestinationCoord);
    }
    if (Owner->Strength > 0)
        Layer_Change();
    if (Leave_Map())
        return false;
    return Is_Moving();
}

// game.exe 0x004BC3E0. vtable +0x324/+0x328/+0x1BC/+0x1C0 (warping,
// being carried) are never true in the port.
void FlyLocomotionClass::Move_To(CoordStruct to)
{
    if (Same_Cell(Coord_Cell(to), Coord_Cell(DestinationCoord)) && IsLanding)
        return;
    if (!Is_Powered())
        return;
    AircraftClass *air = Aircraft();
    if (Empty(to)) {
        if ((Owner->Height() < 1 && !IsTakingOff) || IsLanding) {
            DestinationCoord = Empty_Coord();
        } else {
            DestinationCoord = Owner->Coord;
            Start_Landing();
        }
        NoLanding = false;
        return;
    }
    DestinationCoord = to;
    if (Owner->TarCom != 0 && Owner->Ammo != 0) {
        DestinationCoord.Z = Map.Get_Cell_Floor_Height(DestinationCoord) +
                             Owner->Techno_Type_Class()->Flight_Level();
    }
    IsMoving = true;
    if (Owner->Strength > 0 && !IsTakingOff && (IsLanding || Owner->Height() < 1))
        Takeoff();
    bool noland;
    if (Map.Get_Cell_Floor_Height(DestinationCoord) + 0x78 < DestinationCoord.Z)
        noland = true;
    else if (Owner->TarCom != 0 && Owner->Ammo != 0)
        noland = true;
    else
        noland = air != 0 && air->Fly_Is_Locked();
    NoLanding = noland;
    if (air != 0 && !air->Type->Landable)
        NoLanding = true;
}

// game.exe 0x004BC730 (partial): the aircraft lands where it is. The
// exe's NearByLocation search for a free cell (aircraft that must not
// land in their cell) and the airfield pick (0x004185B0) follow with the
// docking; the port lands in the current cell.
void FlyLocomotionClass::Stop_Moving(void)
{
    if (!Is_Moving())
        return;
    AircraftClass *air = Aircraft();
    CellStruct cell = Owner->Get_Cell();
    if (air != 0 && air->Get_Mission() == MISSION_ATTACK) {
        // 0x004198B0: the attack run's landing cell (not ported).
    }
    Owner->Assign_Destination(Map[cell], true);
    (void)air;
}

// game.exe 0x004BF0D0
void FlyLocomotionClass::Takeoff(void)
{
    IsLanding = false;
    IsTakingOff = true;
    // AircraftTracker::Add for a free-flying aircraft: not ported.
    TargetHeight = Owner->Techno_Type_Class()->Flight_Level();
    if (Owner->Height() == 0)
        Owner->PrimaryFacing.Set(Owner->PrimaryFacing.Desired);
    // The type's TakeOff sound (vtable +0x80 type +0x...) at the coordinate:
    // the sound follows with the aircraft sounds.
}

// game.exe 0x004BF1F0
void FlyLocomotionClass::Start_Landing(void)
{
    AircraftClass *air = Aircraft();
    // Outside MISSION_ENTER the exe first asks 0x00615360 (TechnoClass, a
    // wait for the object of 0x006D1430, which queues MISSION_WAIT); no
    // RA2 1.006 aircraft has that object, so it is always false here.
    if (air != 0 && air->Type->AirportBound) {
        CellClass *cell = Map[Coord_Cell(DestinationCoord)];
        ObjectClass *building = cell->Find_Object(RTTI_BUILDING);
        if (building == 0 || !air->Is_In_Contact_With(building)) {
            air->Enter_Idle_Mode(false);
            return;
        }
    }
    IsTakingOff = false;
    IsLanding = true;
    LandingAnimDone = false;
    TargetHeight = 0;
}

// game.exe 0x004BDD10: the roll of a crashing (powered-off) aircraft.
void FlyLocomotionClass::Crash_AI(void)
{
    if (!IsCrashing || Owner->Strength <= 0)
        return;
    if (!Is_Powered()) {
        Owner->PrimaryFacing.Set((short)(Owner->PrimaryFacing.Current() + CrashRate));
        int step = CrashRate < 0 ? -CrashRate : CrashRate;
        if (step > 0)
            step = 1;
        if (CrashRate < 0)
            CrashRate += step;
        else
            CrashRate -= step;
        return;
    }
    IsCrashing = false;
}

// game.exe 0x004BF8F0
bool FlyLocomotionClass::Should_Slow_Down(void)
{
    AircraftClass *air = Aircraft();
    if (air != 0 && air->Fly_Is_Locked())
        return false;
    if (IsLanding || !NoLanding)
        return true;
    if (air != 0 && !air->Fly_Weapon_Run() && !air->Fly_Is_Fighter())
        return true;
    return Owner->Ammo == 0;
}

// game.exe 0x004BCD50
void FlyLocomotionClass::Movement_AI(void)
{
    FootClass *foot = Owner;
    AircraftClass *air = Aircraft();
    CellStruct cell = foot->Get_Cell();
    if (!Same_Cell(cell, foot->LastFlightMapCoords) && Is_Moving_Now())
        foot->LastFlightMapCoords = cell;   // AircraftTracker::Update
    if (foot->Get_Mission() == MISSION_ENTER && NoLanding)
        NoLanding = false;

    if (!Is_Powered() || foot->Strength == 0) {
        if (foot->Height() != 0) {
            // The crash fall (0x004BCDF6..): faster while alive.
            FallAccum += foot->Strength == 0 ? 1 : 3;
            CoordStruct c = foot->Coord;
            c.Z -= FallAccum;
            if (Map.Coordinates_Legal(Coord_Cell(c))) {
                Remove_From_Layer(foot);
                foot->Mark(MARK_UP);
                foot->Set_Coord(c);
                foot->Mark(MARK_DOWN);
                Submit_To_Layer(foot);
            }
            if (foot->Height() < 1) {
                foot->Set_Height(0);
                if (foot->Strength != 0) {
                    int damage = foot->Strength;
                    foot->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
                    return;
                }
                if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Fly: %s crashed (death weapon and debris not ported)",
                       foot->Techno_Type_Class()->ID);
                Combat_Remove(foot);
            }
            return;
        }
    } else if (foot->Strength > 0 && foot->NavCom != 0 &&
               foot->Get_Mission() == MISSION_GUARD &&
               foot->MissionQueue == MISSION_NONE && !AirportBound) {
        foot->Queue_Mission(MISSION_MOVE, false);
    }

    if (!Is_Moving())
        return;

    TechnoTypeClass const *type = foot->Techno_Type_Class();
    bool dropship = type->IsDropship;
    foot->Mark(MARK_UP);
    CoordStruct coord = foot->Coord;
    CoordStruct next = coord;
    short facing = foot->PrimaryFacing.Current();
    int speed = Apparent_Speed();
    if (speed > 0) {
        double angle = (double)((int)facing - 0x3FFF) * DirToRadians;
        next.Y = Ftol((double)coord.Y - (double)Fast_Sin(angle) * (double)speed);
        next.X = Ftol((double)Fast_Cos(angle) * (double)speed + (double)coord.X);
    }
    if (!Map.Coordinates_Legal(Coord_Cell(next)) && air != 0 && air->Is_Leaving_Map()) {
        // The push back into the map (0x004BD3A0..0x004BD410): not ported,
        // the aircraft holds its place this frame.
    } else {
        foot->Set_Coord(next);
    }

    // The height.
    int bridge = 0;
    int height = foot->Height();
    if (!foot->OnBridge && height >= BridgeHeight && Has_Bridge(foot->Coord)) {
        height -= BridgeHeight;
        bridge = BridgeHeight;
    }
    int dist = Length2D(DestinationCoord.X - foot->Coord.X, DestinationCoord.Y - foot->Coord.Y);

    if (height < TargetHeight && foot->Strength > 0) {
        bool loaded = air != 0 && air->Fly_Is_Loaded();
        int step = TargetHeight - height;
        int max = dropship ? 16 : (loaded ? 10 : 20);
        if (step > max)
            step = max;
        foot->Set_Height(height + step + bridge);
        foot->OnBridge = false;
    }
    if (TargetHeight < height || foot->Strength == 0) {
        int diff = height - TargetHeight;
        int step;
        if (dropship) {
            if (IsLanding) {
                int s = diff / 20 + 10;
                int cap = s > 0x2F ? 0x30 : s;
                step = diff;
                if (cap < diff)
                    step = s < 0x30 ? s : 0x30;
            } else if (TargetHeight == type->Flight_Level()) {
                step = height < 0x11 ? height : 0x10;
            } else {
                step = height < 7 ? height : 6;
            }
        } else {
            step = diff;
            if (diff / 20 < diff)
                step = diff / 20;
            if (step >= 0x32)
                step = 0x32;
            else if (step <= 0x14)
                step = 0x14;
        }
        int h = height - step;
        if (foot->Strength == 0 && h <= 1) {
            h = 1;
        } else if (h <= 0) {
            h = 0;
            if (bridge > 0) {
                foot->OnBridge = true;
                bridge = 0;
            }
        }
        foot->Set_Height(h + bridge);
        if (foot->Strength > 0 && !Empty(DestinationCoord)) {
            bool skip = false;
            if (foot->Get_Mission() == MISSION_ENTER && foot->NavCom != 0 &&
                foot->NavCom->What_Am_I() == RTTI_BUILDING) {
                // BuildingType +0x1365 (a dock that takes the aircraft in
                // itself, inferred): no RA2 1.006 type sets it.
            }
            if (!skip) {
                // Drift 5 leptons toward the destination cell's centre.
                CellStruct dcell = Coord_Cell(DestinationCoord);
                CoordStruct centre = Make_Coord(dcell.X * 256 + 0x80, dcell.Y * 256 + 0x80, 0);
                CoordStruct at = foot->Coord;
                short dir = Dir_From(at, centre);
                double angle = (double)((int)dir - 0x3FFF) * DirToRadians;
                CoordStruct n;
                n.Y = Ftol((double)at.Y - (double)Fast_Sin(angle) * 5.0);
                n.X = Ftol((double)Fast_Cos(angle) * 5.0 + (double)at.X);
                n.Z = at.Z;
                foot->Set_Coord(n);
            }
        }
    }

    // The target speed.
    if (foot->Strength > 0 && !IsLanding &&
        (!IsTakingOff || foot->Height() >= TargetHeight / 2) && !Empty(DestinationCoord)) {
        if (!Should_Slow_Down()) {
            TargetSpeed = 1.0;
        } else {
            double frac = (double)dist / (double)type->SlowdownDistance;
            if (1.0 < frac)
                frac = 1.0;
            TargetSpeed = frac;
            if (frac < 0.1) {
                if (dist > 0x55) {
                    TargetSpeed = 0.1;
                } else {
                    CurrentSpeed = CurrentSpeed * 0.5;
                    TargetSpeed = 0.0;
                }
            }
            if ((double)dist < CurrentSpeed)
                CurrentSpeed = (double)dist;
            if (TargetSpeed == 0.0 && CurrentSpeed == 0.0 && dist > 0)
                CurrentSpeed = 0.05;
        }
    }

    // A dropship's nose-up pitch while it slows down.
    if (dropship && foot->Strength > 0 && 0.0 < CurrentSpeed && !IsTakingOff) {
        int slow = type->SlowdownDistance;
        if (dist < slow) {
            double r = 1.0 - ((double)dist - (double)slow * 0.6) / ((double)slow * 0.4);
            double pitch = type->PitchAngle;
            double p = r * type->PitchAngle;
            foot->AngleRotatedForwards = (float)(pitch < p ? pitch : p);
        }
    }

    // Landing at the destination cell.
    if (!NoLanding && foot->Strength > 0 && !IsLanding && !IsTakingOff) {
        CellStruct dcell = Coord_Cell(DestinationCoord);
        if (Same_Cell(dcell, foot->Get_Cell()) && TargetSpeed == 0.0 &&
            (foot->TarCom == 0 || foot->Ammo == 0)) {
            Start_Landing();
        }
    }

    // The speed ramp, 0.1 a frame.
    if (foot->Strength > 0) {
        if (CurrentSpeed < TargetSpeed) {
            double s = CurrentSpeed + 0.1;
            CurrentSpeed = s < TargetSpeed ? s : TargetSpeed;
        } else if (TargetSpeed < CurrentSpeed) {
            double s = CurrentSpeed - 0.1;
            CurrentSpeed = s > TargetSpeed ? s : TargetSpeed;
        }
    }
    foot->Mark(MARK_DOWN);
}

// game.exe 0x004BE720
int FlyLocomotionClass::Fly_To(bool adjust, CoordStruct coord)
{
    FootClass *foot = Owner;
    AircraftClass *air = Aircraft();
    CellClass *cell = Map[Coord_Cell(coord)];
    ObjectClass *building = cell->Find_Object(RTTI_BUILDING);
    if (building != 0 && air != 0) {
        if (air->Is_In_Contact_With(building)) {
            // vtable +0xA4 of the building: its docking coordinate
            // (the pad's centre in the port).
            coord = building->Center_Coord();
        } else {
            // 0x004185B0 (another free pad of the same kind): not ported.
            coord = Empty_Coord();
        }
    }
    CoordStruct centre = foot->Center_Coord();
    int dist = Length2D(centre.X - coord.X, centre.Y - coord.Y);
    bool locked = air != 0 && air->Fly_Is_Locked();

    if (!locked) {
        bool turn = true;
        short dir = Dir_From(centre, coord);
        if (air != 0 && air->Fly_Weapon_Run()) {
            int d2 = Length2D(centre.X - coord.X, centre.Y - coord.Y);
            if (d2 <= 0x300) {
                short diff = (short)(dir - foot->PrimaryFacing.Current());
                int a = diff < 0 ? -diff : diff;
                if (a > 0x2000)
                    turn = false;
            }
        }
        if (turn)
            foot->PrimaryFacing.Set_Desired(Dir_From(centre, coord));
    }
    if (dist < 0x100 && adjust) {
        // The turret facing (+0x2F8) at the landing direction or the target.
        bool run = air != 0 && air->Fly_Weapon_Run();
        if (foot->TarCom != 0 && foot->Ammo != 0 && !run) {
            if (!locked)
                foot->TurretFacing.Set_Desired(foot->Direction_To(foot->TarCom));
        } else {
            short dir = 0;
            if (air != 0)
                dir = (short)(air->Fly_Landing_Direction() << 13);
            if (!locked)
                foot->TurretFacing.Set_Desired(dir);
        }
    } else if (!locked) {
        foot->PrimaryFacing.Set_Desired(Dir_From(foot->Center_Coord(), coord));
    }

    TechnoTypeClass const *type = foot->Techno_Type_Class();
    if (!NoLanding || dist > 0x2FF) {
        if (type->IsDropship && dist < type->SlowdownDistance) {
            float frac = (float)(dist / type->SlowdownDistance);
            int level = type->Flight_Level();
            float part = (1.0f - frac) * (float)(level / 3);
            TargetHeight = Ftol((double)((float)level * frac) + (double)part);
        } else {
            TargetHeight = type->Flight_Level();
        }
    } else {
        TargetHeight = DestinationCoord.Z - Map.Get_Cell_Floor_Height(DestinationCoord);
    }

    if (Should_Slow_Down()) {
        if (dist < 0x80) {
            if (adjust)
                TargetSpeed = 0.0;
            if (!NoLanding && CurrentSpeed < 0.05)
                Start_Landing();
        } else if (dist < 0x200) {
            if (adjust)
                TargetSpeed = 0.5;
        } else if (dist < 0x300 && adjust) {
            TargetSpeed = 0.75;
        }
    }
    // An enemy aircraft over the shroud drops its selection: not needed
    // (only the player's objects are selectable in the port).
    return dist;
}

// game.exe 0x004BCA00
void FlyLocomotionClass::Layer_Change(void)
{
    AircraftClass *air = Aircraft();
    if (air != 0 && !air->Type->Landable) {
        NoLanding = true;
        IsLanding = false;
        IsTakingOff = false;
        TargetHeight = Owner->Techno_Type_Class()->Flight_Level();
        return;
    }
    if (Owner->Strength < 1 || (!IsLanding && !IsTakingOff))
        return;
    LayerType before = Owner->In_Which_Layer();
    Owner->Mark(MARK_UP);
    Remove_From_Layer(Owner);
    if (IsLanding)
        Landing_AI();
    if (IsTakingOff)
        Takeoff_AI();
    LayerType after = Owner->In_Which_Layer();
    if (before != after) {
        bool done = false;
        if (after == LAYER_GROUND && !IsTakingOff && air != 0 &&
            !air->Can_Land_In(Owner->Get_Cell())) {
            IsTakingOff = true;
            Owner->OnBridge = false;
            Owner->Mark(MARK_UP);
            Owner->Set_Height(Owner->Height() + 10);
            Owner->Mark(MARK_DOWN);
            done = true;
        }
        if (!done) {
            if (Owner->In_Which_Layer() == LAYER_GROUND) {
                Owner->Assign_Destination(0, true);
                Owner->Transmit_Message((RadioMessageType)0x18);
                // vtable +0x41C / +0x418 (clear the queues) and the reveal
                // around the landing cell: the queues are empty here.
            } else {
                Owner->Transmit_Message((RadioMessageType)0x19);
                if (Owner->Has_Any_Link() && Owner->NavCom != 0 &&
                    Owner->NavCom != Owner->Contact(0)) {
                    Owner->Transmit_Message(RADIO_OVER_OUT);
                }
            }
        }
    }
    Submit_To_Layer(Owner);
    Owner->Mark(MARK_DOWN);
}

// game.exe 0x004BCC60
bool FlyLocomotionClass::Leave_Map(void)
{
    AircraftClass *air = Aircraft();
    if (air == 0)
        return false;
    if (Map.Is_Within_Usable_Area(Owner->Get_Cell(), true)) {
        Owner->IsWithinUsableArea = true;
        return false;
    }
    if (Owner->Get_Mission() != MISSION_RETREAT)
        return false;
    while (air->Passengers.First != 0) {
        FootClass *p = air->Passengers.Remove_First();
        // The passenger's house +0x141 / team +0x81 flags (a lost unit
        // does not count as a loss): the statistics follow.
        Combat_Remove(p);
    }
    if (Loco_Trace_Once(LocoTraceOnce1)) RA2Log("Fly: %s left the map", Owner->Techno_Type_Class()->ID);
    // vtable +0x348 (the team's loss bookkeeping) and +0xF0 (delete).
    Combat_Remove(air);
    return true;
}

// game.exe 0x004BDDF0
void FlyLocomotionClass::Takeoff_AI(void)
{
    int height = Owner->Height();
    if (!Owner->OnBridge && Has_Bridge(Owner->Coord) && height >= BridgeHeight)
        height -= BridgeHeight;
    AircraftClass *air = Aircraft();
    int altitude = air != 0 ? air->Fly_Landing_Altitude() : 0;
    int target = TargetHeight - altitude;
    IsTakingOff = false;
    IsLanding = false;
    if (height - altitude > target - target / 3) {
        Owner->TurretFacing.Set_Desired(Owner->PrimaryFacing.Desired);
    } else if (height - altitude > target / 2) {
        CoordStruct c = Owner->Center_Coord();
        Owner->PrimaryFacing.Set_Desired(Dir_From(c, DestinationCoord));
        TargetSpeed = 1.0;
    }
}

// game.exe 0x004BDFB0 (partial: the pad landing's dock coordinate, the
// landing anim of dropships and carryalls and the sound follow with the
// docking).
void FlyLocomotionClass::Landing_AI(void)
{
    if (!IsLanding)
        return;
    int height = Owner->Height();
    if (Has_Bridge(Owner->Coord) && height >= BridgeHeight)
        height -= BridgeHeight;
    TechnoTypeClass const *type = Owner->Techno_Type_Class();
    if (type->IsDropship && height == 0 && 0.0f < Owner->AngleRotatedForwards) {
        float a = Owner->AngleRotatedForwards - 0.02f;
        Owner->AngleRotatedForwards = a < 0.0f ? 0.0f : a;
    }
    TargetSpeed = 0.0;
    AircraftClass *air = Aircraft();
    int altitude = air != 0 ? air->Fly_Landing_Altitude() : 0;
    CellStruct dcell = Coord_Cell(DestinationCoord);
    bool pad = false;
    if (AirportBound) {
        ObjectClass *building = Map[dcell]->Find_Object(RTTI_BUILDING);
        pad = building != 0 && air != 0 && air->Is_In_Contact_With(building);
    }
    if (!pad && Owner->Can_Enter_Cell(Map[dcell], -1, -1, 0, true) != MOVE_OK) {
        // The cell is taken: take off again (the exe looks for a free cell
        // nearby with NearByLocation; not ported).
        Takeoff();
        return;
    }
    if (!LandingAnimDone && height < 300)
        LandingAnimDone = true;
    if (height <= altitude && Owner->AngleRotatedForwards <= 0.0f) {
        Owner->Set_Height(altitude);
        IsLanding = false;
        IsTakingOff = false;
        Owner->Set_Speed(0.0);
        CurrentSpeed = 0.0;
        TargetSpeed = 0.0;
        Owner->LastMapCoords = Owner->Get_Cell();
        CellStruct at = Owner->Get_Cell();
        if (Same_Cell(at, dcell)) {
            IsMoving = false;
            DestinationCoord = Empty_Coord();
            Owner->Assign_Destination(0, true);
        }
    }
}

// ---- Phase 7 (m7.2): save games (Locomotion.cpp Locomotor_Persist) ----
// game.exe 0x004BF440 / 0x0053D360: the image after LocomotionClass's part.

#include "TechnoPersist.h"

void FlyLocomotionClass::Persist(PersistImage &image)
{
    LocomotionClass::Persist(image);
    image.Bool(0x18, AirportBound);
    image.Coord(0x1C, DestinationCoord);
    image.Coord(0x28, Coord28);
    image.Bool(0x34, IsMoving);
    image.I32(0x38, TargetHeight);
    image.Double(0x40, TargetSpeed);
    image.Double(0x48, CurrentSpeed);
    image.Bool(0x50, IsTakingOff);
    image.Bool(0x51, IsLanding);
    image.Bool(0x52, LandingAnimDone);
    image.Bool(0x53, IsCrashing);
    image.I32(0x54, CrashRate);
    image.I32(0x58, FallAccum);
    image.Bool(0x5C, NoLanding);
}
// ---- end Phase 7 ----
