// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RocketLocomotionClass of game.exe 1.006 (see RocketLocomotion.h).
// Phase 5 m5.7.
//
// Exactness: the flight runs under the game's x87 mode (53-bit precision,
// rounding toward zero; Logic_FPU_Enter). The exe keeps the speed as a
// double and the pitch as a float; every sum and product below follows
// its x87 order (the float rules values widened to double, ints through
// fild/fiadd), every store to the pitch is a float store and every
// coordinate an ftol (truncation).

#include "RocketLocomotion.h"

#include <stdlib.h>
#include <string.h>

#include "Aircraft.h"
#include "Anim.h"
#include "Cell.h"
#include "Ccini.h"
#include "Combat.h"
#include "Foot.h"
#include "Map.h"
#include "Mouse.h"
#include "Matrix3d.h"
#include "Type.h"
#include "Vocclass.h"  // m6.3
#include "ra2_platform.h"

RocketRulesStruct RocketRules[2] = {
    // RulesClass's constructor values are overwritten by RULES.INI.
    {0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, 0, 0, false, 0, 0, 0},
    {0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0, 0, 0, false, 0, 0, 0},
};

namespace {

// 0x0079B630 pi/2, 0x007A8FD0 -pi/2, 0x0079D090 -pi/16 (doubles).
double const HalfPi = 1.5707963267948966;
double const MinusHalfPi = -1.5707963267948966;
double const MinusPi16 = -0.19634954084936207;

// 0x00AB68B0: the height of a bridge deck above its cell (4 levels).
int const BridgeHeight = 4 * CELL_HEIGHT;

bool Is_Empty(CoordStruct const &c)
{
    return c.X == 0 && c.Y == 0 && c.Z == 0;
}

// Port: RA2_ROCKET_TRACE=1 logs every frame of every rocket.
bool Trace_Enabled(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        char const *v = RA2GetEnv("RA2_ROCKET_TRACE");
        enabled = v != 0 && v[0] == '1';
    }
    return enabled != 0;
}

void Read_Set(CCINIClass &ini, char const *prefix, RocketRulesStruct &r)
{
    char key[0x40];
    char text[0x40];
    // The exe's order (0x00647F40): the ints with ReadInteger, the floats
    // with ReadDouble stored as floats, LazyCurve with ReadBool, Type by
    // name (AircraftTypeClass Find_Or_Make).
    sprintf(key, "%sPauseFrames", prefix);
    r.PauseFrames = ini.Get_Int("General", key, r.PauseFrames);
    sprintf(key, "%sTiltFrames", prefix);
    r.TiltFrames = ini.Get_Int("General", key, r.TiltFrames);
    sprintf(key, "%sPitchInitial", prefix);
    r.PitchInitial = (float)ini.Get_Double("General", key, r.PitchInitial);
    sprintf(key, "%sPitchFinal", prefix);
    r.PitchFinal = (float)ini.Get_Double("General", key, r.PitchFinal);
    sprintf(key, "%sTurnRate", prefix);
    r.TurnRate = (float)ini.Get_Double("General", key, r.TurnRate);
    sprintf(key, "%sAcceleration", prefix);
    r.Acceleration = (float)ini.Get_Double("General", key, r.Acceleration);
    sprintf(key, "%sAltitude", prefix);
    r.Altitude = ini.Get_Int("General", key, r.Altitude);
    sprintf(key, "%sDamage", prefix);
    r.Damage = ini.Get_Int("General", key, r.Damage);
    sprintf(key, "%sEliteDamage", prefix);
    r.EliteDamage = ini.Get_Int("General", key, r.EliteDamage);
    sprintf(key, "%sBodyLength", prefix);
    r.BodyLength = ini.Get_Int("General", key, r.BodyLength);
    sprintf(key, "%sLazyCurve", prefix);
    r.LazyCurve = ini.Get_Bool("General", key, r.LazyCurve);
    sprintf(key, "%sType", prefix);
    if (ini.Get_String("General", key, "", text, sizeof(text)) != 0)
        r.Type = AircraftTypeClass::Find_Or_Make(text);
}

void Read_Warhead(CCINIClass &ini, char const *key, WarheadTypeClass *&warhead)
{
    char text[0x40];
    if (ini.Get_String("CombatDamage", key, "", text, sizeof(text)) != 0)
        warhead = WarheadTypeClass::Find_Or_Make(text);
}

}  // namespace

void Read_Rocket_Rules(CCINIClass &ini)
{
    Read_Set(ini, "V3Rocket", RocketRules[ROCKET_V3]);
    Read_Set(ini, "DMisl", RocketRules[ROCKET_DMISL]);
    // 0x00646C60 (Combat_Damage): RulesClass +0xC78 V3Warhead, +0xC7C
    // DMislWarhead, +0xC80 V3EliteWarhead, +0xC84 DMislEliteWarhead.
    Read_Warhead(ini, "V3Warhead", RocketRules[ROCKET_V3].Warhead);
    Read_Warhead(ini, "DMislWarhead", RocketRules[ROCKET_DMISL].Warhead);
    Read_Warhead(ini, "V3EliteWarhead", RocketRules[ROCKET_V3].EliteWarhead);
    Read_Warhead(ini, "DMislEliteWarhead", RocketRules[ROCKET_DMISL].EliteWarhead);
    RocketRulesStruct const &v = RocketRules[ROCKET_V3];
    RocketRulesStruct const &d = RocketRules[ROCKET_DMISL];
    RA2Log("Rocket rules: V3 pause %d tilt %d pitch %g..%g turn %g accel %g altitude %d damage %d/%d "
           "body %d lazy %d; DMisl pause %d tilt %d pitch %g..%g turn %g accel %g altitude %d "
           "damage %d/%d body %d lazy %d",
           v.PauseFrames, v.TiltFrames, (double)v.PitchInitial, (double)v.PitchFinal,
           (double)v.TurnRate, (double)v.Acceleration, v.Altitude, v.Damage, v.EliteDamage,
           v.BodyLength, (int)v.LazyCurve, d.PauseFrames, d.TiltFrames, (double)d.PitchInitial,
           (double)d.PitchFinal, (double)d.TurnRate, (double)d.Acceleration, d.Altitude, d.Damage,
           d.EliteDamage, d.BodyLength, (int)d.LazyCurve);
}

// game.exe 0x0063DAC0
RocketLocomotionClass::RocketLocomotionClass(void) :
    DestinationCoord(Make_Coord(0, 0, 0)),
    MissionDuration(0),
    State(0),
    Speed(0.0),
    Pitch(0.0f),
    ApogeeDistance(0)
{
    MissionTimer.Set(0);
    TrailerTimer.Set(0);
}

// game.exe 0x0063DB30
RocketLocomotionClass::~RocketLocomotionClass(void)
{
}

RocketRulesStruct const &RocketLocomotionClass::Rules(void) const
{
    // The owner's type (+0x5AC) against RulesClass +0x434 (V3RocketType).
    if (Owner != 0 && Owner->Techno_Type_Class() == (TechnoTypeClass const *)RocketRules[ROCKET_V3].Type)
        return RocketRules[ROCKET_V3];
    return RocketRules[ROCKET_DMISL];
}

// game.exe 0x0063DB50
bool RocketLocomotionClass::Is_Moving(void)
{
    return !Is_Empty(DestinationCoord);
}

// game.exe 0x0063DBE0
CoordStruct RocketLocomotionClass::Nose_Coord(int length) const
{
    CoordStruct c = Owner->Coord;
    double len = (double)length;
    int horizontal = Ftol_Int((double)Fast_Cos((double)Pitch) * len);
    double dir = Rad_From_Dir(Owner->PrimaryFacing.Current());
    double h = (double)horizontal;
    int y = Ftol_Int((double)c.Y - (double)Fast_Sin(dir) * h);
    int x = Ftol_Int((double)Fast_Cos(dir) * h + (double)c.X);
    int z = Ftol_Int((double)Fast_Sin((double)Pitch) * len + (double)c.Z);
    return Make_Coord(x, y, z);
}

// game.exe 0x0063DCF0. The exe also computes the nose's cos(pitch) and
// the facing's sine and cosine here and drops them (no state).
bool RocketLocomotionClass::Check_Impact(RocketRulesStruct const &rules)
{
    int nose = Ftol_Int((double)Fast_Sin((double)Pitch) * (double)rules.BodyLength +
                        (double)Owner->Coord.Z);
    if (nose <= DestinationCoord.Z) {
        Explode();
        return true;
    }
    // vtable +0x1A4: the owner's cell; on a bridge cell whose floor is the
    // target height, the deck counts.
    CellClass *cell = Map[Owner->Get_Cell()];
    if (cell != 0 && (cell->Flags & 0x100) != 0) {
        int deck = DestinationCoord.Z;
        if (cell->Center_Coord().Z == deck && nose <= deck + BridgeHeight) {
            Explode();
            return true;
        }
    }
    return false;
}

// game.exe 0x0063DE10 (inlined twice in Process).
double RocketLocomotionClass::Target_Pitch(void) const
{
    CoordStruct const &c = Owner->Coord;
    int dx = DestinationCoord.X - c.X;
    int dy = DestinationCoord.Y - c.Y;
    int dz = DestinationCoord.Z - c.Z;
    // The squares as ints (imul), the root as the exe's table float.
    double s = (double)Fast_Sqrt((double)(dy * dy + dx * dx));
    if (s > 0.0)
        return Fast_Atan((double)dz / s);
    return MinusHalfPi;
}

// game.exe 0x0063DE90
bool RocketLocomotionClass::Process(void)
{
    RocketRulesStruct const &r = Rules();
    switch (State) {
    case 1:
        // The pause on the launcher.
        Speed = 0.0;
        if (MissionDuration != 0 && MissionTimer.Remaining() != 0)
            break;
        State = 2;
        MissionTimer.Set(r.TiltFrames);
        MissionDuration = r.TiltFrames;
        break;

    case 2:
        // The tilt: (final - initial) * done + initial, in double.
        Speed = 0.0;
        if (MissionDuration != 0 && MissionTimer.Remaining() != 0) {
            double initial = (double)r.PitchInitial * HalfPi;
            double final_ = (double)r.PitchFinal * HalfPi;
            double done = (double)(MissionDuration - MissionTimer.Remaining()) / (double)MissionDuration;
            Pitch = (float)((final_ - initial) * done + initial);
            break;
        }
        Pitch = (float)((double)r.PitchFinal * HalfPi);
        State = 3;
        // vtable +0x2C8 at the empty cell: AircraftTrackerClass::Add (not
        // ported). The take-off smoke (the anim class's 0x0063E028:
        // "V3TAKOFF", delay 2, z -10) and the launch sound (m6.3:
        // 0x0063E05D, the type's AuxSound1= at the rocket).
        {
            AnimTypeClass *smoke = AnimTypeClass::Find("V3TAKOFF");
            if (smoke != 0)
                new AnimClass(smoke, Owner->Coord, 2, 1, 0x600, -10);
            TechnoTypeClass const *type = Owner->Techno_Type_Class();
            if (type != 0)
                VocClass::Play_At(type->AuxSound1, Owner->Coord);
        }
        break;

    case 3: {
        // The raise.
        Speed = (double)r.Acceleration + Speed;
        TechnoTypeClass const *type = Owner->Techno_Type_Class();
        if ((double)type->Speed < Speed)
            Speed = (double)type->Speed;
        if (Owner->Height() >= r.Altitude) {
            State = 4;
            CoordStruct c = Owner->Center_Coord();
            double dx = (double)(c.X - DestinationCoord.X);
            double dy = (double)(c.Y - DestinationCoord.Y);
            ApogeeDistance = Ftol_Int(Fast_Sqrt(dx * dx + dy * dy));
        }
        break;
    }

    case 4: {
        // The cruise.
        Speed = (double)r.Acceleration + Speed;
        TechnoTypeClass const *type = Owner->Techno_Type_Class();
        if ((double)type->Speed < Speed)
            Speed = (double)type->Speed;
        if (r.LazyCurve && ApogeeDistance != 0) {
            if (Check_Impact(r))
                return false;
            CoordStruct c = Owner->Center_Coord();
            double dx = (double)(c.X - DestinationCoord.X);
            double dy = (double)(c.Y - DestinationCoord.Y);
            int distance = Ftol_Int(Fast_Sqrt(dx * dx + dy * dy));
            double flown = (double)distance / (double)ApogeeDistance;
            double left = 1.0 - flown;
            double target = Target_Pitch();
            Pitch = (float)((double)r.PitchFinal * flown * HalfPi + target * left);
        } else {
            // Level off, then dive when the target is no farther than the
            // height above it.
            if (Pitch > 0.0f) {
                double p = (double)Pitch - (double)r.TurnRate;
                Pitch = (float)p;
                if (p < 0.0)
                    Pitch = 0.0f;
            }
            int above = Owner->Coord.Z - DestinationCoord.Z;
            CoordStruct c = Owner->Center_Coord();
            if (Coord_Length(c.X - DestinationCoord.X, c.Y - DestinationCoord.Y,
                             c.Z - Owner->Coord.Z) <= above)
                State = 5;
        }
        // The body turns to the target.
        CoordStruct c = Owner->Center_Coord();
        short dir = Dir_From_Rad(Fast_Atan2((double)c.Y - (double)DestinationCoord.Y,
                                            (double)DestinationCoord.X - (double)c.X));
        Owner->PrimaryFacing.Set_Desired(dir);
        break;
    }

    case 5: {
        // The dive: TurnRate a frame towards the line to the target.
        if (Check_Impact(r))
            return false;
        double diff = Target_Pitch() - (double)Pitch;
        double size = diff < 0.0 ? -diff : diff;
        if (size <= (double)r.TurnRate)
            Pitch = (float)((double)Pitch + diff);
        else if (diff >= 0.0)
            Pitch = (float)((double)r.TurnRate + (double)Pitch);
        else
            Pitch = (float)((double)Pitch - (double)r.TurnRate);
        break;
    }

    default:
        break;
    }

    // The exhaust trail every 3 frames while flying ("V3TRAIL").
    if (Is_Moving_Now() && TrailerTimer.Expired()) {
        AnimTypeClass *trail = AnimTypeClass::Find("V3TRAIL");
        if (trail != 0)
            new AnimClass(trail, Owner->Coord, 0, 1, 0x600, 0);
        TrailerTimer.Set(3);
    }

    if (Speed > 0.0) {
        // ftol(Speed) leptons along the pitch and the body facing.
        CoordStruct c = Owner->Coord;
        double step = (double)Ftol_Int(Speed);
        int horizontal = Ftol_Int((double)Fast_Cos((double)Pitch) * step);
        double dir = Rad_From_Dir(Owner->PrimaryFacing.Current());
        double h = (double)horizontal;
        int y = Ftol_Int((double)c.Y - (double)Fast_Sin(dir) * h);
        int x = Ftol_Int((double)Fast_Cos(dir) * h + (double)c.X);
        int z = Ftol_Int((double)Fast_Sin((double)Pitch) * step + (double)c.Z);
        Owner->Set_Coord(Make_Coord(x, y, z));
        // The aircraft tracker's cell update (0x00413600): not ported.
        if (Trace_Enabled())
            RA2Log("Rocket: frame %d %s %ld state %d coord (%d,%d,%d) height %d pitch %.6f "
                   "speed %.4f facing %d",
                   Frame, Owner->Name(), Owner->UniqueID, State, x, y, z, Owner->Height(), (double)Pitch, Speed,
                   (int)(unsigned short)Owner->PrimaryFacing.Current());
        if (Owner->Strength <= 0)
            Explode();
    } else if (Trace_Enabled() && State != 0) {
        RA2Log("Rocket: frame %d %s %ld state %d on the launcher pitch %.6f", Frame,
               Owner->Name(), Owner->UniqueID, State, (double)Pitch);
    }
    return Is_Moving();
}

// game.exe 0x0063EA80
void RocketLocomotionClass::Move_To(CoordStruct to)
{
    if (!Is_Empty(DestinationCoord))
        return;
    RocketRulesStruct const &r = Rules();
    if (r.PauseFrames != 0) {
        State = 1;
        MissionTimer.Set(r.PauseFrames);
        MissionDuration = r.PauseFrames;
    } else {
        State = 2;
        MissionTimer.Set(r.TiltFrames);
        MissionDuration = r.TiltFrames;
    }
    Pitch = (float)((double)r.PitchInitial * HalfPi);
    DestinationCoord = to;
    if (Trace_Enabled())
        RA2Log("Rocket: frame %d %s %ld launched at (%d,%d,%d) to (%d,%d,%d) state %d", Frame,
               Owner != 0 ? Owner->Name() : "-", Owner != 0 ? Owner->UniqueID : 0L, Owner != 0 ? Owner->Coord.X : 0,
               Owner != 0 ? Owner->Coord.Y : 0, Owner != 0 ? Owner->Coord.Z : 0, to.X, to.Y, to.Z,
               State);
}

// game.exe 0x0063EC00. The cache key: 0x20 at the initial pitch, 0x40
// at the final one, else -1 (no caching), OR'd with the 32-step body
// facing. The exe compares the initial pitch in double precision (never
// equal to the stored float unless it is exact) and the final one as a
// float.
Matrix3D RocketLocomotionClass::Draw_Matrix(int *key)
{
    Matrix3D m;
    m.Make_Identity();
    int f32 = 0;
    if (Owner != 0)
        f32 = (((unsigned short)Owner->PrimaryFacing.Current() >> 10) + 1) >> 1 & 0x1F;
    m.Rotate_Z((float)((double)(f32 - 8) * MinusPi16));
    if (Pitch != 0.0f) {
        m.Rotate_Y(-Pitch);
        if (key != 0) {
            RocketRulesStruct const &r = Rules();
            float final_ = (float)((double)r.PitchFinal * HalfPi);
            if ((double)r.PitchInitial * HalfPi == (double)Pitch)
                *key |= 0x20;
            else if (Pitch == final_)
                *key |= 0x40;
            else
                *key = -1;
        }
    }
    if (key != 0)
        *key |= f32;
    return m;
}

// game.exe 0x0063E7D0
void RocketLocomotionClass::Explode(void)
{
    // AircraftTrackerClass::Remove (0x00413310): not ported.
    // The launcher's veterancy (+0x23C SpawnOwner, its +0x118 elite).
    bool elite = Owner->SpawnOwner != 0 && Owner->SpawnOwner->Is_Elite();
    RocketRulesStruct const &r = Rules();
    WarheadTypeClass *warhead = elite ? r.EliteWarhead : r.Warhead;
    CoordStruct at = Nose_Coord(r.BodyLength);
    // The cell by signed division (cdq; and 0xFF; sar 8).
    CellStruct cell = Make_Cell(at.X / LEPTONS_PER_CELL, at.Y / LEPTONS_PER_CELL);
    int damage = elite ? r.EliteDamage : r.Damage;
    // The explosion anim of the warhead (Combat_Anim) at the nose, z
    // 0x0047FCC0 (-15).
    CellClass *c = Map[cell];
    int land = c != 0 ? c->LandType : LAND_CLEAR;
    AnimTypeClass *anim = Combat_Anim(damage, warhead, land, at);
    if (anim != 0)
        new AnimClass(anim, at, 0, 1, 0x2600, -15);
    // 0x0047F600: the Bright= flash (SpotlightClass): not ported.
    struct Before {
        TechnoClass *Techno;
        int Strength;
    };
    static Before before[64];
    int seen = 0;
    bool trace = Trace_Enabled();
    if (trace) {
        // Port: the strengths around the nose, to log the damage dealt.
        for (int y = -3; y <= 3; y++)
            for (int x = -3; x <= 3; x++) {
                CellClass *around = Map[Make_Cell(cell.X + x, cell.Y + y)];
                for (ObjectClass *o = around != 0 ? around->OccupierPtr : 0; o != 0 && seen < 64;
                     o = o->Next)
                    if (o->Is_Techno()) {
                        before[seen].Techno = (TechnoClass *)o;
                        before[seen].Strength = o->Strength;
                        seen++;
                    }
            }
    }
    Explosion_Damage(at, damage, Owner, warhead, true);
    if (trace) {
        RA2Log("Rocket: frame %d %s %ld explodes at (%d,%d,%d) cell %d,%d damage %d warhead %s%s",
               Frame, Owner->Name(), Owner->UniqueID, at.X, at.Y, at.Z, cell.X, cell.Y, damage,
               warhead != 0 ? warhead->ID : "-", elite ? " (elite)" : "");
        for (int i = 0; i < seen; i++)
            if (before[i].Techno->Strength != before[i].Strength)
                RA2Log("Rocket: frame %d hit %s %ld strength %d -> %d", Frame,
                       before[i].Techno->Name(), before[i].Techno->UniqueID, before[i].Strength,
                       before[i].Techno->Strength);
    }
    // vtable +0xF0 (UnInit): off the map, deleted at the end of the frame.
    Combat_Remove(Owner);
}

// ---- Phase 7 (m7.2): save games (Locomotion.cpp Locomotor_Persist) ----
// game.exe 0x0063EBA0 / 0x0053D360 (the rules set comes from the owner's type, Rules()): the image after LocomotionClass's part.

#include "TechnoPersist.h"

void RocketLocomotionClass::Persist(PersistImage &image)
{
    LocomotionClass::Persist(image);
    image.Coord(0x18, DestinationCoord);
    Persist_Timer(image, 0x24, MissionTimer);
    image.I32(0x30, MissionDuration);
    Persist_Timer(image, 0x34, TrailerTimer);
    image.I32(0x40, State);
    image.Double(0x48, Speed);
    image.Float(0x50, Pitch);
    image.I32(0x54, ApogeeDistance);
}
// ---- end Phase 7 ----
