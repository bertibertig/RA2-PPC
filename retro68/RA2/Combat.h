// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Combat (Phase 5 m5.3): the damage functions of game.exe 1.006 that RA1
// kept in COMBAT.CPP and RA2 keeps in the map code (Modify_Damage
// 0x0047E1C0, Explosion_Damage 0x0047E2C0, Combat_Anim 0x0047F4D0, the
// ballistic solver 0x0047F8B0/0x0047F9B0), the combat rules values, the
// table math they use (Fast_Atan2 0x004BA600, Fast_Acos 0x004BA580, the
// direction <-> radian conversions) and the port's glue until the logic
// loop (m5.1) lands: the frame counter, the removal queue and the
// detach broadcast. docs/findings.md "Combat: weapons, damage, bullets,
// anims (m5.3)".

#ifndef RA2_COMBAT_H
#define RA2_COMBAT_H

#include "Coord.h"

class AbstractClass;
class AnimTypeClass;
class ObjectClass;
class TechnoClass;
class WarheadTypeClass;

// ReceiveDamage (vtable +0x158) results.
enum ResultType {
    RESULT_NONE = 0,
    RESULT_LIGHT = 1,       // a hit
    RESULT_HALF = 2,        // crossed half strength
    RESULT_MAJOR = 3,       // crossed ConditionRed
    RESULT_DESTROYED = 4,
    RESULT_GONE = 5         // the object went away while it was processed
};

// GetFireError (vtable +0x368) answers.
enum FireErrorType {
    FIRE_OK = 0,
    FIRE_AMMO = 1,
    FIRE_FACING = 2,
    FIRE_REARM = 3,
    FIRE_ROTATING = 4,
    FIRE_ILLEGAL = 5,
    FIRE_CANT = 6,
    FIRE_MOVING = 7,
    FIRE_RANGE = 8,
    FIRE_CLOAKED = 9,
    FIRE_BUSY = 10,
    FIRE_MUST_DEPLOY = 11
};

// The rules values combat reads (RulesClass offsets in the comments). The
// port's RulesClass keeps only the type references so far; these are read
// from RuleINI once per rules file (as Objdraw.cpp's DrawRules).
struct CombatRulesStruct {
    int Gravity;                // +0x1320 [AudioVisual] Gravity (6)
    double ConditionYellow;     // +0x1368 [AudioVisual] ConditionYellow
    double ConditionRed;        // +0x1370 [AudioVisual] ConditionRed
    int MaxDamage;              // +0x1330 [CombatDamage] MaxDamage
    int MinDamage;              // +0x132C (read, never used in 1.006)
    int BallisticScatter;       // +0x139C [CombatDamage] BallisticScatter (leptons)
    int Incoming;               // +0x1328 [CombatDamage] Incoming
    double VeteranCombat;       // +0x590 [General]
    double VeteranArmor;        // +0x5A8
    double VeteranROF;          // +0x5B0
    double CrewEscape;          // +0x4E0
    AnimTypeClass *InfantryExplode;   // +0xA4 [AudioVisual]
    AnimTypeClass *FlamingInfantry;   // +0xA8
    AnimTypeClass *InfantryHeadPop;   // +0xAC
    AnimTypeClass *InfantryNuked;     // +0xB0
    AnimTypeClass *Wake;              // +0x9C
};
extern CombatRulesStruct CombatRules;
void Read_Combat_Rules(void);

// ---- m5.3 finishing (combat) ----
// Rules [Easy]/[Normal]/[Difficult] (0x0064DB60 into Rules +0x1198, 0x50
// bytes each) and the [General] numbers the handicap and veterancy use.
struct DifficultyStruct {
    double Firepower, Groundspeed, Airspeed, Armor, ROF, Cost, BuildTime, RepairDelay, BuildDelay;
    bool BuildSlowdown, DestroyWalls, ContentScan;
};
struct CombatRules2Struct {
    DifficultyStruct Difficulty[3];
    double GameSpeedBias;   // +0x1080 [General]
    double VeteranRatio;    // +0x588 [General]
    double VeteranCap;      // +0x5B8 [General]
    int WindDirection;      // +0x6D4 [General] (a FacingType; the particles' wind)
};
extern CombatRules2Struct CombatRules2;
class HouseClass;
// game.exe 0x004E2E40's multipliers (HouseClass::Set_IQ calls it).
void Assign_Handicap(HouseClass *house, int difficulty);
// ---- end ----

// The game frame (0x00A40D2C, the exe's Frame), m5.1's counter that
// MainLoop advances.
extern int Frame;  // Conquer.cpp (m5.1 merge: the one frame counter)
inline int Combat_Frame(void) { return Frame; }

// The exe's ftol (0x0077F110, truncation toward zero).
inline int Ftol_Int(double value) { return (int)value; }

// 0x0079B620/0x0079B628/0x0079B630: the 16-bit direction (0 = north,
// clockwise; 0x4000 east) and the radians of the math (0 = east,
// counter-clockwise).
//   Dir_From_Rad(r) = (short)ftol((r - pi/2) * -10430.060040584269)
//   Rad_From_Dir(d) = (double)((short)d - 0x3FFF) * -9.587672516830327e-05
short Dir_From_Rad(double radians);
double Rad_From_Dir(int dir);

// game.exe 0x004BA600 (cdecl double y, double x): the table arc tangent
// (both arguments as floats, the table 0x00813DF4 of 0x1001 entries from
// RA2Voxel.dat, tools/make_voxeldata.py). 0x004BABA0 is the same with
// float arguments.
double Fast_Atan2(double y, double x);
// ---- m5.7-rocket ----
// game.exe 0x004BA5B0 (cdecl double x): the table arc tangent of x (the
// index ftol(x / step), its absolute value, pi/2 past the table; negated
// when x as a float is negative).
double Fast_Atan(double x);
// ---- end ----
// game.exe 0x004BA580: pi/2 - AsinTable[trunc((x + 1) * 2048)] (the arc
// sine table 0x0080BDD4, 4097 floats: the double asin(k / 2048 - 1)
// truncated to float, checked against every entry of the user's exe).
double Fast_Acos(double x);

// game.exe 0x0041B780 (the distance of a vector): ftol(Fast_Sqrt(x*x +
// y*y + z*z)), the squares summed in x87 from the ints.
int Coord_Length(int dx, int dy, int dz);
inline int Distance_3D(CoordStruct const &a, CoordStruct const &b)
{
    return Coord_Length(a.X - b.X, a.Y - b.Y, a.Z - b.Z);
}

// game.exe 0x00491750 (Coord_Scatter, inferred name; __fastcall in, dist
// + center): one Scen.Random() for the angle ((r & 0xFF) << 8), the point
// `distance` leptons away; the input back when the cell leaves the
// 512x512 range; `center` snaps to the cell centre.
CoordStruct Coord_Scatter(CoordStruct const &coord, int distance, bool center);

// game.exe 0x0047E1C0 (__fastcall damage, warhead; armor, distance): the
// damage after the spread fall-off (CellSpread, PercentAtMax as floats),
// the Verses of `armor` and the MaxDamage clamp. Healing (damage < 0)
// only within 8 leptons.
int Modify_Damage(int damage, WarheadTypeClass const *warhead, int armor, int distance);

// game.exe 0x0047E2C0 (__fastcall coord, damage; source, warhead,
// affects_tiberium): damage to every object in the cells within the
// warhead's CellSpread (ring order), through ReceiveDamage. Returns 0 when
// something was hit, 1 when nothing was, 2 for an iron-curtain nullify.
int Explosion_Damage(CoordStruct const &coord, int damage, TechnoClass *source,
                     WarheadTypeClass *warhead, bool affects_tiberium);

// game.exe 0x0047F4D0 (__fastcall damage, warhead; land, coord*): the
// explosion anim of a hit (the warhead's AnimList by damage / 25, the
// SplashList on water).
AnimTypeClass *Combat_Anim(int damage, WarheadTypeClass const *warhead, int land,
                           CoordStruct const &coord);

// game.exe 0x0047F8B0 (cl lob, edx speed; distance, dz, double gravity,
// short *pitch): the launch pitch of an arcing shot; false when the
// target cannot be reached at that speed.
bool Ballistic_Pitch(bool lob, int speed, int distance, int dz, double gravity, short &pitch);

// game.exe 0x0047FB70: ftol(Fast_Sqrt((double)distance * gravity * 1.2)),
// the speed of an arcing shot over `distance`.
int Ballistic_Speed(int distance, double gravity);

// Port glue (m5.1 owns the real paths; these are the named hooks):
// - Combat_Detach (AbstractClass::AnnounceExpiredPointer / the exe's
//   PointerExpired broadcast): every bullet, anim and techno target that
//   points to `object` lets go of it.
// - Combat_Remove (ObjectClass::UnInit 0x005D4E90 for the objects combat
//   removes): Detach, Limbo (off the map, out of its layer and the logic
//   list), inactive, queued for deletion at the end of the frame
//   (0x00AC0CD8, the exe's delete list).
// - Combat_Flush_Deletes: deletes the queued objects.
// - Combat_Unqueue (Phase 7): an object deleted by other means (the
//   scenario clear, a load's removal of the scenario's objects) leaves
//   the queue (~ObjectClass), so no flush deletes it a second time.
void Combat_Detach(AbstractClass *object);
void Combat_Remove(ObjectClass *object);
void Combat_Flush_Deletes(void);
void Combat_Unqueue(ObjectClass *object);

// The game's x87 control word: the exe's ftol (0x0077F110) loads 0x0E7F
// from 0x007D8964 on its first call and keeps it, so every float
// computation of the game after start-up runs with 53-bit precision and
// rounding toward zero (checked with Modify_Damage in the x86 oracle,
// tools/x86oracle/test_modify_damage.py: 20000 of 20000 equal with chop,
// about 2 % different with round-to-nearest). Combat_Chop sets the same
// rounding (FE_TOWARDZERO) for its scope; Logic_FPU_Enter (Logic.h) runs the whole
// combat frame under it. The combat files are compiled with
// -ffp-contract=off -frounding-math (and SSE2 doubles on the host).
class Combat_Chop
{
public:
    Combat_Chop(void);
    ~Combat_Chop(void);

private:
    int Old;
};

// The per-frame combat work is in LogicClass::AI (m5.1 merge): the
// bullets' and anims' AI in its objects loop, TechnoClass::AI's Combat_AI,
// and Logic_Combat_AI (Logic.h; defined in Combat.cpp) for the deferred
// deletes and the test harness.
// Port: RA2_COMBAT_TEST (see Combat.cpp) sets up a fight among the start
// units; called once after the scenario is loaded.
void Combat_Test_Setup(void);
bool Combat_Test_Active(void);

#endif
