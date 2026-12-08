// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Combat (Phase 5 m5.3): see Combat.h. game.exe 1.006; the analysis is in
// docs/findings.md "Combat: weapons, damage, bullets, anims (m5.3)".

#include "Combat.h"
#include "CaptureManager.h"  // Phase 7 (mind control)
#include "Aircraft.h"  // m5.7

#include <windows.h>
#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Anim.h"
#include "Building.h"
#include "Bullet.h"
#include "Ccini.h"
#include "Rules.h"
#include "Hdata.h"
#include "Externs.h"
#include "House.h"
#include "Infantry.h"
#include "Layer.h"
#include "Logic.h"  // m5.1 merge: Logic_Combat_AI
#include "Map.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Scenario.h"
#include "Session.h"  // m5.3 finishing: SessionType
#include "Tactical.h"
#include "Type.h"
#include "Unit.h"
#include "Particle.h"  // m5.3 finishing
#include "Production.h"  // m5.3 finishing: Type_Create_One_Of
#include "Ebolt.h"  // m5.3 finishing
#include "Target.h"  // Combat_Detach: Is_Object_RTTI
#include "ra2_platform.h"
#include "ra2_prof.h"

CellStruct const *Ring_Offsets(int radius, int &count);  // Map.cpp

// (The frame is the game's Frame, Conquer.cpp; MainLoop advances it.)

/*
 * The rules values.
 */

CombatRulesStruct CombatRules = {6, 0.5, 0.25, 10000, 1, 256, 10, 1.0, 1.0, 1.0, 0.5,
                                 0, 0, 0, 0, 0};
static CCINIClass const *CombatRulesIni = 0;

// ---- m5.3 finishing (combat) ----
CombatRules2Struct CombatRules2;

namespace {

// game.exe 0x0064DB60 (RulesClass::Read_Difficulty): defaults 1.0,
// RepairDelay 0.02, BuildDelay 0.03, DestroyWalls yes.
void Read_Difficulty(CCINIClass &ini, char const *section, DifficultyStruct &d)
{
    d.Firepower = ini.Get_Double(section, "FirePower", 1.0);
    d.Groundspeed = ini.Get_Double(section, "Groundspeed", 1.0);
    d.Airspeed = ini.Get_Double(section, "Airspeed", 1.0);
    d.Armor = ini.Get_Double(section, "Armor", 1.0);
    d.ROF = ini.Get_Double(section, "ROF", 1.0);
    d.Cost = ini.Get_Double(section, "Cost", 1.0);
    d.RepairDelay = ini.Get_Double(section, "RepairDelay", 0.02);
    d.BuildDelay = ini.Get_Double(section, "BuildDelay", 0.03);
    d.BuildSlowdown = ini.Get_Bool(section, "BuildSlowdown", false);
    d.BuildTime = ini.Get_Double(section, "BuildTime", 1.0);
    d.DestroyWalls = ini.Get_Bool(section, "DestroyWalls", true);
    d.ContentScan = ini.Get_Bool(section, "ContentScan", false);
}

void Read_Combat_Rules2(CCINIClass &ini)
{
    CombatRules2Struct &r = CombatRules2;
    Read_Difficulty(ini, "Easy", r.Difficulty[0]);
    Read_Difficulty(ini, "Normal", r.Difficulty[1]);
    Read_Difficulty(ini, "Difficult", r.Difficulty[2]);
    r.GameSpeedBias = ini.Get_Double("General", "GameSpeedBias", 1.0);
    r.VeteranRatio = ini.Get_Double("General", "VeteranRatio", 3.0);
    r.VeteranCap = ini.Get_Double("General", "VeteranCap", 2.0);
    r.WindDirection = ini.Get_Int("General", "WindDirection", 1);
    RA2Log("Combat rules: difficulty firepower %g/%g/%g, ROF %g/%g/%g, VeteranRatio %g, VeteranCap %g",
           r.Difficulty[0].Firepower, r.Difficulty[1].Firepower, r.Difficulty[2].Firepower,
           r.Difficulty[0].ROF, r.Difficulty[1].ROF, r.Difficulty[2].ROF, r.VeteranRatio, r.VeteranCap);
}

}  // namespace

// game.exe 0x004E2E40 (the multiplier part): the difficulty's numbers,
// the speeds and the build time x GameSpeedBias; in a multiplayer game
// (session type != 0) each x the country's Firepower=, Groundspeed=,
// Airspeed=, Armor=, ROF=, Cost=, BuildTime=.
void Assign_Handicap(HouseClass *house, int difficulty)
{
    Read_Combat_Rules();
    if (difficulty < 0)
        difficulty = 0;
    if (difficulty > 2)
        difficulty = 2;
    DifficultyStruct const &d = CombatRules2.Difficulty[difficulty];
    double bias = CombatRules2.GameSpeedBias;
    HouseClass::HandicapStruct &h = house->Handicap;
    HouseTypeClass const *t = house->Type;
    if (SessionType == 0 || t == 0) {
        h.Firepower = d.Firepower;
        h.Groundspeed = d.Groundspeed * bias;
        h.Airspeed = d.Airspeed * bias;
        h.Armor = d.Armor;
        h.ROF = d.ROF;
        h.Cost = d.Cost;
        h.BuildTime = d.BuildTime * bias;
    } else {
        h.Firepower = d.Firepower * t->Firepower;
        h.Groundspeed = d.Groundspeed * bias * t->Groundspeed;
        h.Airspeed = d.Airspeed * bias * t->Airspeed;
        h.Armor = d.Armor * t->ArmorBias;
        h.ROF = d.ROF * t->ROF;
        h.Cost = d.Cost * t->CostBias;
        h.BuildTime = d.BuildTime * bias * t->BuildTime;
    }
    h.RepairDelay = d.RepairDelay;
    h.BuildDelay = d.BuildDelay;
}
// ---- end ----

void Read_Combat_Rules(void)
{
    static int CombatRulesIniGen = -1;  // campaign pass 2: the rules caches (Externs.h)
    if (RuleINI == 0 || (CombatRulesIni == RuleINI && CombatRulesIniGen == RulesGeneration))
        return;
    CombatRulesIni = RuleINI;
    CombatRulesIniGen = RulesGeneration;
    CCINIClass &ini = *RuleINI;
    Read_Combat_Rules2(ini);  // m5.3 finishing
    CombatRulesStruct &r = CombatRules;
    r.Gravity = ini.Get_Int("AudioVisual", "Gravity", r.Gravity);
    r.ConditionYellow = ini.Get_Double("AudioVisual", "ConditionYellow", r.ConditionYellow);
    r.ConditionRed = ini.Get_Double("AudioVisual", "ConditionRed", r.ConditionRed);
    r.MaxDamage = ini.Get_Int("CombatDamage", "MaxDamage", r.MaxDamage);
    r.MinDamage = ini.Get_Int("CombatDamage", "MinDamage", r.MinDamage);
    r.BallisticScatter = ini.Get_Lepton("CombatDamage", "BallisticScatter", r.BallisticScatter);
    r.Incoming = ini.Get_Int("CombatDamage", "Incoming", r.Incoming);
    r.VeteranCombat = ini.Get_Double("General", "VeteranCombat", r.VeteranCombat);
    r.VeteranArmor = ini.Get_Double("General", "VeteranArmor", r.VeteranArmor);
    r.VeteranROF = ini.Get_Double("General", "VeteranROF", r.VeteranROF);
    r.CrewEscape = ini.Get_Double("General", "CrewEscape", r.CrewEscape);
    char name[0x20];
    AnimTypeClass **anims[5] = {&r.Wake, &r.InfantryExplode, &r.FlamingInfantry,
                                &r.InfantryHeadPop, &r.InfantryNuked};
    char const *keys[5] = {"Wake", "InfantryExplode", "FlamingInfantry", "InfantryHeadPop",
                           "InfantryNuked"};
    for (int i = 0; i < 5; i++) {
        *anims[i] = 0;
        if (ini.Get_String("AudioVisual", keys[i], "", name, sizeof(name)) != 0)
            *anims[i] = AnimTypeClass::Find(name);
    }
    RA2Log("Combat rules: Gravity %d, ConditionYellow %g, ConditionRed %g, MaxDamage %d, "
           "BallisticScatter %d, VeteranCombat %g", r.Gravity, r.ConditionYellow, r.ConditionRed,
           r.MaxDamage, r.BallisticScatter, r.VeteranCombat);
}

/*
 * The table math.
 */

short Dir_From_Rad(double radians)
{
    return (short)Ftol_Int((radians - 1.5707963267948966) * -10430.060040584269);
}

double Rad_From_Dir(int dir)
{
    return (double)((short)dir - 0x3FFF) * -9.587672516830327e-05;
}

static float AtanTable[0x1001];
static float AtanStep = 0.024413354694843292f;
static float AsinTable[4097];
static bool TablesReady = false;

static float Truncate_Float(double value)
{
    // The double's 23 top mantissa bits (as Matrix3d.cpp's tables).
    union {
        double d;
        unsigned long long u;
    } in;
    in.d = value;
    if (value == 0.0)
        return 0.0f;
    unsigned long long b = in.u;
    unsigned sign = (unsigned)(b >> 63);
    int exponent = (int)((b >> 52) & 0x7FF) - 1023 + 127;
    unsigned mantissa = (unsigned)((b >> 29) & 0x7FFFFF);
    union {
        unsigned u;
        float f;
    } out;
    out.u = (sign << 31) | ((unsigned)exponent << 23) | mantissa;
    return out.f;
}

static void Make_Tables(void)
{
    if (TablesReady)
        return;
    TablesReady = true;
    Init_Fast_Math();
    for (int k = 0; k < 4097; k++)
        AsinTable[k] = Truncate_Float(asin(k / 2048.0 - 1.0));
    // The arc tangent table from RA2Voxel.dat (after the four normal sets:
    // "ATAN", f32 step, u32 count, count x f32).
    bool ok = false;
    FILE *file = RA2FOpen("RA2Voxel.dat", "rb");
    if (file != NULL) {
        unsigned char head[16];
        if (fread(head, 1, 16, file) == 16 && memcmp(head, "RA2VOX\0\0", 8) == 0) {
            bool good = true;
            for (int s = 0; s < 4 && good; s++) {
                unsigned char raw[4];
                if (fread(raw, 1, 4, file) != 4)
                    good = false;
                else
                    good = fseek(file, (long)RA2ReadLE32(raw) * 12, SEEK_CUR) == 0;
            }
            unsigned char tag[12];
            if (good && fread(tag, 1, 12, file) == 12 && memcmp(tag, "ATAN", 4) == 0 &&
                RA2ReadLE32(tag + 8) == 0x1001) {
                unsigned bits = RA2ReadLE32(tag + 4);
                memcpy(&AtanStep, &bits, 4);
                ok = true;
                for (int i = 0; i < 0x1001 && ok; i++) {
                    unsigned char v[4];
                    if (fread(v, 1, 4, file) != 4)
                        ok = false;
                    bits = RA2ReadLE32(v);
                    memcpy(&AtanTable[i], &bits, 4);
                }
            }
        }
        fclose(file);
    }
    if (!ok) {
        RA2LogAlways("combat: RA2Voxel.dat has no ATAN table (tools/make_voxeldata.py); "
                     "Fast_Atan2 uses atan(i * step), not the exe's values");
        for (int i = 0; i < 0x1001; i++)
            AtanTable[i] = (float)atan(i * (double)AtanStep);
    }
}

// game.exe 0x004BA600
double Fast_Atan2(double y, double x)
{
    Make_Tables();
    float fx = (float)x;
    float fy = (float)y;
    if (fx == 0.0f) {
        if (fy == 0.0f)
            return 0.0;
        return fy > 0.0f ? 1.5707963705062866 : -1.5707963705062866;  // 0x007A0F8C/90
    }
    int index = Ftol_Int((double)fy / (double)fx / (double)AtanStep);
    if (index < 0)
        index = -index;
    double r = index < 0x1001 ? AtanTable[index] : 1.5707963705062866;
    if (fx < 0.0f)
        r = 3.141592653589793 - r;
    if (fy < 0.0f)
        r = -r;
    return r;
}

// ---- m5.7-rocket ----
// game.exe 0x004BA5B0
double Fast_Atan(double x)
{
    Make_Tables();
    // The full x over the float step; the sign from x stored as a float.
    float fx = (float)x;
    int index = Ftol_Int(x / (double)AtanStep);
    if (index < 0)
        index = -index;
    double r = index < 0x1001 ? AtanTable[index] : 1.5707963705062866;  // 0x007A0F8C
    if (fx < 0.0f)
        r = -r;
    return r;
}
// ---- end ----

// game.exe 0x004BA580
double Fast_Acos(double x)
{
    Make_Tables();
    int index = -Ftol_Int((x + 1.0) * -2048.0);
    if (index < 0)
        index = 0;
    if (index > 4096)
        index = 4096;
    return 1.5707963267948966 - AsinTable[index];
}

// game.exe 0x0041B780
int Coord_Length(int dx, int dy, int dz)
{
    double sum = (double)dx * (double)dx + (double)dy * (double)dy + (double)dz * (double)dz;
    return Ftol_Int(Fast_Sqrt(sum));
}

// game.exe 0x00491750
CoordStruct Coord_Scatter(CoordStruct const &coord, int distance, bool center)
{
    int r = Scen.Random.Random();
    double angle = Rad_From_Dir((r & 0xFF) << 8);
    CoordStruct out = coord;
    out.Y = Ftol_Int((double)coord.Y - Fast_Sin(angle) * (double)distance);
    out.X = Ftol_Int(Fast_Cos(angle) * (double)distance + (double)coord.X);
    if ((unsigned)(out.X / 256) >= 512 || (unsigned)(out.Y / 256) >= 512)
        return coord;
    if (center) {
        out.X = (out.X & ~0xFF) + 0x80;
        out.Y = (out.Y & ~0xFF) + 0x80;
    }
    return out;
}

/*
 * Damage.
 */

// game.exe 0x0047E1C0. The exe keeps CellSpread and PercentAtMax as
// floats (the port's warhead reads them as doubles of the same float
// values) and works in x87 extended precision; the PowerPC's doubles give
// the same results for the values of RULES.INI (checked in the oracle,
// findings).
int Modify_Damage(int damage, WarheadTypeClass const *warhead, int armor, int distance)
{
    if (damage == 0 || warhead == 0)
        return 0;
    if (damage < 0)
        return distance < 8 ? damage : 0;
    float fdamage = (float)damage;
    float atmax = (float)((double)fdamage * (double)(float)warhead->PercentAtMax);
    int spread = Ftol_Int((double)((float)warhead->CellSpread * 256.0f));
    if (atmax != fdamage && spread != 0)
        damage = Ftol_Int(((double)fdamage - (double)atmax) * (double)(spread - distance) /
                          (double)spread + (double)atmax);
    int d = damage > 0 ? damage : 0;
    if (armor < 0 || armor >= WarheadTypeClass::ARMOR_COUNT)
        armor = 0;
    int r = Ftol_Int((double)d * warhead->Verses[armor]);
    Read_Combat_Rules();
    return r >= CombatRules.MaxDamage ? CombatRules.MaxDamage : r;
}

// The level height in leptons (0x00850CE8, static initialiser; 104).
enum { LEVEL_HEIGHT = 104, BRIDGE_HEIGHT = 4 * LEVEL_HEIGHT };

// game.exe 0x0047E2C0. Ported: the cells of the rings within CellSpread,
// their objects (the bridge deck's list over a bridge), the distances and
// ReceiveDamage in the exe's list order. Not ported (named in the
// findings): aircraft (the AircraftTracker pass), iron curtain, the
// tiberium on the cells, tiberium chain reactions, Rocker, bridges, exploding overlays
// (barrels), the warhead's Particle system.
namespace {

struct AirHit {
    ObjectClass *Object;
    int Distance;
};

template <class T>
void Air_Candidates_Of(TypeList<T *> &vector, CoordStruct const &coord, int spread, AirHit *list,
                       int &count, int max)
{
    for (int i = 0; i < vector.Count(); i++) {
        T *t = vector[i];
        if (!t->IsDown || !t->IsActive || t->Strength <= 0 || t->IsInLimbo)
            continue;
        if (t->In_Which_Layer() < LAYER_AIR)
            continue;
        int d = Distance_3D(coord, t->Target_Coord());
        if (d > spread || count >= max)
            continue;
        list[count].Object = t;
        list[count].Distance = d;
        count++;
    }
}

void Air_Damage_Candidates(CoordStruct const &coord, int spread, AirHit *list, int &count, int max)
{
    Air_Candidates_Of(Aircraft, coord, spread, list, count, max);
    Air_Candidates_Of(Units, coord, spread, list, count, max);
    Air_Candidates_Of(Infantry, coord, spread, list, count, max);
}

}  // namespace

int Explosion_Damage(CoordStruct const &coord, int damage, TechnoClass *source,
                     WarheadTypeClass *warhead, bool affects_tiberium)
{
    (void)affects_tiberium;
    if (damage == 0 || warhead == 0)
        return 1;
    int spread = Ftol_Int((double)((float)warhead->CellSpread * 256.0f));
    CellStruct center = Coord_Cell(coord);
    CellClass *ccell = Map[center];
    if (ccell == 0)
        return 1;
    bool on_bridge = (ccell->Flags & 0x100) != 0 &&
                     coord.Z > Map.Get_Cell_Floor_Height(coord) + BRIDGE_HEIGHT / 2;

    // The list of (object, distance); the exe's is a DynamicVectorClass on
    // the stack (growth 10); the port keeps one static buffer.
    typedef AirHit Hit;
    static Hit list[512];
    int count = 0;

    // m7.4: 0x0047E3A0..0x0047E57E: above the cell floor the objects in
    // the air (AircraftTrackerClass::FillCurrentVector around the cell,
    // 0x00839EA0) come first: on the map (+0x74), active (+0x7D), alive,
    // within CellSpread of the explosion. The tracker holds what flies
    // (aircraft, jumpjets off the ground); the port takes the technos
    // outside the ground layer. The +0x32C test with small warheads (the
    // "hit a flier" flag) is not ported.
    if (coord.Z > Map.Get_Cell_Floor_Height(coord))
        Air_Damage_Candidates(coord, spread, list, count, (int)(sizeof(list) / sizeof(list[0])));
    int air_count = count;

    int cells = 0;
    CellStruct const *offsets =
        Ring_Offsets(Ftol_Int((double)(float)warhead->CellSpread + 0.99), cells);
    for (int i = 0; i < cells; i++) {
        CellStruct c = Make_Cell(center.X + offsets[i].X, center.Y + offsets[i].Y);
        CellClass *cell = Map[c];
        if (cell == 0)
            continue;
        // skirmish AI pass (0x0047E62D..0x0047E6D1): a wall here takes the
        // damage (Wall= or Wood= against a wood wall, armor 6) or goes at
        // once (WallAbsoluteDestroyer=); whoever targeted a wall that went
        // drops the target. The tiberium part before it is not ported.
        if (cell->OverlayTypeIndex != -1) {
            OverlayTypeClass const *otype = cell->OverlayTypeIndex < OverlayTypeClass::Array.Count() ?
                                                OverlayTypeClass::Array[cell->OverlayTypeIndex] : 0;
            if (otype != 0 && otype->Wall) {
                if (warhead->WallAbsoluteDestroyer)
                    cell->Damage_Wall(-1);
                else if (warhead->Wall || (warhead->Wood && otype->Armor == 6))
                    cell->Damage_Wall(damage);
            }
            if (cell->OverlayTypeIndex == -1)
                Technos_Lose_Target(cell);
        }
        for (ObjectClass *o = on_bridge ? cell->AltOccupierPtr : cell->OccupierPtr; o != 0;
             o = o->Next) {
            if (o == (ObjectClass *)source || !o->IsActive)
                continue;
            bool listed = false;
            for (int k = 0; k < air_count && !listed; k++)
                listed = list[k].Object == o;
            if (listed)
                continue;
            // The harvester truce (Scen.Special 0x800) is not ported.
            int d;
            if (o->What_Am_I() == RTTI_BUILDING) {
                CoordStruct cc = Cell_Coord(c);
                cc.Z = Map.Get_Cell_Floor_Height(cc);
                if (i == 0)
                    d = coord.Z - cc.Z > 2 * LEVEL_HEIGHT ?
                            Distance_3D(coord, cc) - 2 * LEVEL_HEIGHT : 0;
                else
                    d = Distance_3D(coord, cc);
            } else {
                d = Distance_3D(coord, o->Target_Coord());
            }
            if (count < (int)(sizeof(list) / sizeof(list[0]))) {
                list[count].Object = o;
                list[count].Distance = d;
                count++;
            }
        }
    }

    bool hit = false;
    for (int i = 0; i < count; i++) {
        ObjectClass *o = list[i].Object;
        int d = list[i].Distance;
        if (!o->IsActive)
            continue;
        if (o->Strength > 0 && o->IsDown && !o->IsInLimbo && d <= spread) {
            int dmg = damage;
            o->Take_Damage(dmg, d, warhead, source, false, false);
            hit = true;
        }
    }
    // m5.3 finishing: 0x0047F408 the warhead's Particle= system.
    if (warhead->Particle != 0)
        Particle_Warhead_Explosion(warhead->Particle, coord);
    return hit ? 0 : 1;
}

// game.exe 0x0047F4D0
AnimTypeClass *Combat_Anim(int damage, WarheadTypeClass const *warhead, int land,
                           CoordStruct const &coord)
{
    if (damage == 0 || warhead == 0)
        return 0;
    if (land == LAND_WATER && warhead->Conventional) {
        CellClass *cell = Map[Coord_Cell(coord)];
        if (cell != 0 && (cell->Flags & 0x100) == 0 &&
            coord.Z < Map.Get_Cell_Floor_Height(coord) + 2 * LEVEL_HEIGHT) {
            TypeList<AnimTypeClass *> const &splash = Rule.SplashList;
            int n = splash.Count();
            if (n == 0)
                return 0;
            int i = damage < n * 35 - 1 ? damage : n * 35 - 1;
            return splash[i / 35];
        }
    }
    // Rules +0x1408 LightningWarhead -> WeatherConBoltExplosion: weather
    // storms are not ported.
    int n = warhead->AnimList.Count();
    if (n == 0)
        return 0;
    if (warhead->EMEffect)
        return warhead->AnimList[Scen.Random.Random_Ranged(0, n - 1)];
    int i = damage < n * 25 - 1 ? damage : n * 25 - 1;
    return warhead->AnimList[i / 25];
}

// game.exe 0x0047F9B0 (cl lob, edx speed; x, y, double g, double *out)
static bool Ballistic_Angle(bool lob, int speed, int x, int y, double g, double &out)
{
    if (y > 0) {
        out = 0.7853981633974483;
        return true;
    }
    double dx = (double)x;
    double dy = (double)y;
    double v = (double)speed;
    double v2 = v * v;
    double a = v2 - g * dy;
    double disc = ((v2 * v) * v - ((v2 * dy) * g) * 2.0) - (g * g) * (dx * dx);
    double b = ((dy * dy) / (dx * dx) + 1.0) * 2.0;
    if (disc < 0.0 || b == 0.0)
        return false;
    double t = (lob ? a - Fast_Sqrt(disc) : Fast_Sqrt(disc) + a) / b;
    if (t < 0.0)
        return false;
    out = Fast_Acos(Fast_Sqrt(t) / v);
    return true;
}

// game.exe 0x0047F8B0
bool Ballistic_Pitch(bool lob, int speed, int distance, int dz, double gravity, short &pitch)
{
    double a;
    if (!Ballistic_Angle(lob, speed, distance, dz, gravity, a))
        return false;
    if (lob) {
        pitch = Dir_From_Rad(a);
        return true;
    }
    double a2 = a;
    if (!Ballistic_Angle(false, speed, distance + 1, dz, gravity, a2))
        a2 = a;
    pitch = Dir_From_Rad(a2 < a ? -a : a);
    return true;
}

// game.exe 0x0047FB70
int Ballistic_Speed(int distance, double gravity)
{
    return Ftol_Int(Fast_Sqrt((double)distance * gravity * 1.2));
}

/*
 * Removal (the port's stand-in for UnInit and the delete list).
 */

static ObjectClass *DeleteQueue[1024];
static int DeleteCount = 0;

void Combat_Detach(AbstractClass *object)
{
    if (object == 0)
        return;
    // ObjectClass::Detach (0x005D3BD0) clears a cell occupier link (+0x30)
    // that points at the detached object. The exe detaches an object
    // after it left the map; the port detaches it at its death while it
    // is still in its cell (a dying soldier for its whole death sequence),
    // which cut the occupier list behind the object in front of it: the
    // occupiers after it were no longer in the cell and explosions there
    // never reached them (an untouchable GI on seed 0x017E9022). The links
    // to a dying object still on the map are kept; Mark(MARK_UP) removes
    // it from the list properly.
    enum { MAX_LINKS = 16 };
    ObjectClass *links[MAX_LINKS];
    int links_count = 0;
    if (Is_Object_RTTI(object->What_Am_I()) && static_cast<ObjectClass *>(object)->IsDown) {
        for (int i = 0; i < Units.Count() && links_count < MAX_LINKS; i++)
            if (Units[i]->Next == object)
                links[links_count++] = Units[i];
        for (int i = 0; i < Infantry.Count() && links_count < MAX_LINKS; i++)
            if (Infantry[i]->Next == object)
                links[links_count++] = Infantry[i];
        for (int i = 0; i < Buildings.Count() && links_count < MAX_LINKS; i++)
            if (Buildings[i]->Next == object)
                links[links_count++] = Buildings[i];
        for (int i = 0; i < Aircraft.Count() && links_count < MAX_LINKS; i++)
            if (Aircraft[i]->Next == object)
                links[links_count++] = Aircraft[i];
    }
    for (int i = 0; i < BulletClass::Array.Count(); i++)
        BulletClass::Array[i]->Detach(object, true);
    for (int i = 0; i < AnimClass::Array.Count(); i++)
        AnimClass::Array[i]->Detach(object, true);
    for (int i = 0; i < Units.Count(); i++)
        Units[i]->Detach(object, true);
    for (int i = 0; i < Infantry.Count(); i++)
        Infantry[i]->Detach(object, true);
    for (int i = 0; i < Buildings.Count(); i++)
        Buildings[i]->Detach(object, true);
    for (int i = 0; i < Aircraft.Count(); i++)  // m5.7
        Aircraft[i]->Detach(object, true);
    for (int i = 0; i < ParticleSystemClass::Array.Count(); i++)  // m5.3 finishing
        ParticleSystemClass::Array[i]->Detach(object, true);
    for (int i = 0; i < links_count; i++)
        links[i]->Next = static_cast<ObjectClass *>(object);
}

void Combat_Remove(ObjectClass *object)
{
    if (object == 0)
        return;
    for (int i = 0; i < DeleteCount; i++)
        if (DeleteQueue[i] == object)
            return;
    // ---- Phase 7: mind control ----
    // FootClass::UnInit (vtable +0xF0, 0x004CCE40): a controller's victim
    // goes back to its original house (CaptureManagerClass::Free_All
    // 0x004681E0) before the object leaves.
    RTTIType kind = object->What_Am_I();
#if RA2_YURI
    // m9.3: a building controller frees its victims too (gamemd.exe
    // BuildingClass::Take_Damage 0x00442230, the sale 0x004549B0).
    if (kind == RTTI_UNIT || kind == RTTI_INFANTRY || kind == RTTI_AIRCRAFT || kind == RTTI_BUILDING) {
#else
    if (kind == RTTI_UNIT || kind == RTTI_INFANTRY || kind == RTTI_AIRCRAFT) {
#endif
        TechnoClass *techno = static_cast<TechnoClass *>(object);
        if (techno->CaptureManager != 0)
            techno->CaptureManager->Free_All();
    }
    // ---- end ----
    Combat_Detach(object);
    // m5.2: a foot leaves its neighbours' +0x122 counts (FootClass::Limbo).
    if (object->What_Am_I() == RTTI_UNIT || object->What_Am_I() == RTTI_INFANTRY
        || object->What_Am_I() == RTTI_AIRCRAFT)  // m5.7
        static_cast<FootClass *>(object)->Limbo_Movement();
    if (object->IsDown)
        object->Mark(MARK_UP);
    Remove_From_Layer(object);
    Logic.Remove(object);
    object->IsInLimbo = true;
    object->IsActive = false;
    if (DeleteCount < (int)(sizeof(DeleteQueue) / sizeof(DeleteQueue[0])))
        DeleteQueue[DeleteCount++] = object;
}

void Combat_Unqueue(ObjectClass *object)
{
    for (int i = DeleteCount - 1; i >= 0; i--) {
        if (DeleteQueue[i] == object) {
            DeleteQueue[i] = DeleteQueue[--DeleteCount];
            return;
        }
    }
}

void Combat_Flush_Deletes(void)
{
    // Deleting can queue more (an anim's end); take them all.
    while (DeleteCount > 0) {
        ObjectClass *object = DeleteQueue[--DeleteCount];
        delete object;
    }
}

/*
 * The harness: RA2_COMBAT_TEST.
 *
 *   RA2_COMBAT_TEST=1      every human player's start unit attacks the
 *                          nearest techno of a house it is not allied with
 *                          (the neutral map buildings included).
 *   RA2_COMBAT_TEST=fight  the first computer house's start units are put
 *                          next to the player's (3 cells east; Limbo and
 *                          Unlimbo, so this draws Scen.Random for the
 *                          infantry spots: a test only), then everybody
 *                          attacks the nearest enemy (a busy fight for the
 *                          time per frame).
 *   RA2_COMBAT_TARGET=x,y  (with 1) the target is the object in cell x,y.
 *
 * LogicClass::AI runs the combat objects every frame (m5.1 merge: the
 * objects' AI, TechnoClass::AI's Combat_AI and Logic_Combat_AI).
 */

static int CombatTestMode = -1;

bool Combat_Test_Active(void)
{
    if (CombatTestMode < 0) {
        char const *v = RA2GetEnv("RA2_COMBAT_TEST");
        CombatTestMode = 0;
        if (v != 0 && *v != 0 && strcmp(v, "0") != 0)
            CombatTestMode = strcmp(v, "fight") == 0 ? 2 : 1;
    }
    return CombatTestMode > 0;
}

static bool Is_Enemy(TechnoClass const *a, TechnoClass const *b)
{
    if (a->House == 0 || b->House == 0)
        return false;
    return a->House != b->House && !a->House->Is_Ally(b->House);
}

static void For_All_Technos(void (*fn)(TechnoClass *, void *), void *data)
{
    for (int i = 0; i < Units.Count(); i++)
        fn(Units[i], data);
    for (int i = 0; i < Infantry.Count(); i++)
        fn(Infantry[i], data);
    for (int i = 0; i < Buildings.Count(); i++)
        fn(Buildings[i], data);
}

struct NearestSearch {
    TechnoClass *From;
    TechnoClass *Best;
    int BestDistance;
};

static void Nearest_Fn(TechnoClass *t, void *data)
{
    NearestSearch &s = *(NearestSearch *)data;
    if (t == s.From || !t->IsActive || t->IsInLimbo || t->Strength <= 0 || !Is_Enemy(s.From, t))
        return;
    int d = Distance_3D(s.From->Center_Coord(), t->Center_Coord());
    if (s.Best == 0 || d < s.BestDistance) {
        s.Best = t;
        s.BestDistance = d;
    }
}

static TechnoClass *Nearest_Enemy(TechnoClass *from)
{
    NearestSearch s = {from, 0, 0};
    For_All_Technos(Nearest_Fn, &s);
    return s.Best;
}

static void Assign_Test_Target(TechnoClass *t, bool all)
{
    // m5.3 finishing: in the fight (all) armed buildings take part too.
    if (!t->IsActive || t->IsInLimbo || (t->What_Am_I() == RTTI_BUILDING && !all))
        return;
    if (!all && (t->House == 0 || !t->House->IsHuman))
        return;
    if (t->Get_Weapon(0) == 0 || t->Get_Weapon(0)->WeaponType == 0)
        return;
    // RA2_COMBAT_FROM=x,y: only the techno in that cell attacks.
    char const *from = RA2GetEnv("RA2_COMBAT_FROM");
    int fx = 0, fy = 0;
    if (!all && from != 0 && sscanf(from, "%d,%d", &fx, &fy) == 2 &&
        (t->Get_Cell().X != fx || t->Get_Cell().Y != fy))
        return;
    TechnoClass *target = 0;
    char const *cell = RA2GetEnv("RA2_COMBAT_TARGET");
    if (cell != 0 && !all) {
        int x = 0, y = 0;
        if (sscanf(cell, "%d,%d", &x, &y) == 2) {
            CellClass *c = Map[Make_Cell(x, y)];
            for (ObjectClass *o = c != 0 ? c->OccupierPtr : 0; o != 0; o = o->Next)
                if (o->Is_Techno() && o != t)
                    target = (TechnoClass *)o;
        }
    } else {
        target = Nearest_Enemy(t);
    }
    t->Assign_Target(target);
    if (target != 0)
        RA2Log("Combat test: %s %ld at %d,%d -> %s %ld at %d,%d", t->Name(), t->UniqueID,
               t->Get_Cell().X, t->Get_Cell().Y, target->Name(), target->UniqueID,
               target->Get_Cell().X, target->Get_Cell().Y);
}

void Combat_Test_Setup(void)
{
    if (!Combat_Test_Active())
        return;
    Read_Combat_Rules();
    // Where the technos are on the screen (to give the reference the same
    // clicks).
    for (int i = 0; i < Units.Count() + Infantry.Count(); i++) {
        TechnoClass *t = i < Units.Count() ? (TechnoClass *)Units[i]
                                           : (TechnoClass *)Infantry[i - Units.Count()];
        Point2D p = {0, 0};
        if (TacticalMap != 0 && t->House != 0 && t->House->IsHuman &&
            TacticalMap->Coords_To_Client(t->Center_Coord(), p))
            RA2Log("Combat test: %s at %d,%d is on the screen at %d,%d", t->Name(), t->Get_Cell().X,
                   t->Get_Cell().Y, p.X, p.Y);
    }
    if (CombatTestMode == 2) {
        // The player's start: the first human house's first unit.
        TechnoClass *anchor = 0;
        HouseClass *enemy = 0;
        for (int i = 0; i < Units.Count() && anchor == 0; i++)
            if (Units[i]->House != 0 && Units[i]->House->IsHuman)
                anchor = Units[i];
        for (int i = 0; i < Houses.Count() && enemy == 0; i++)
            if (!Houses[i]->IsHuman && anchor != 0 && !Houses[i]->Is_Ally(anchor->House) &&
                Houses[i]->Type != 0 && !Houses[i]->Type->MultiplayPassive)
                enemy = Houses[i];
        if (anchor != 0 && enemy != 0) {
            CellStruct base = anchor->Get_Cell();
            base.X += 3;
            int placed = 0;
            TypeList<FootClass *> movers;
            for (int i = 0; i < Units.Count(); i++)
                if (Units[i]->House == enemy && Units[i]->Type != 0 &&
                    Units[i]->Type->Weapons[0].WeaponType != 0)
                    movers.Add(Units[i]);
            for (int i = 0; i < Infantry.Count(); i++)
                if (Infantry[i]->House == enemy)
                    movers.Add(Infantry[i]);
            for (int i = 0; i < movers.Count(); i++) {
                FootClass *f = movers[i];
                f->Limbo_Movement();  // m5.2
                if (f->IsDown)
                    f->Mark(MARK_UP);
                Remove_From_Layer(f);
                Logic.Remove(f);
                f->IsInLimbo = true;
                for (int r = 0; r < 40; r++) {
                    CellStruct c = Make_Cell(base.X + (r % 5), base.Y - 3 + (r / 5));
                    CellClass *cell = Map[c];
                    if (cell == 0 || cell->OccupierPtr != 0 || f->Can_Enter_Cell(cell) != MOVE_OK)
                        continue;
                    if (f->Unlimbo(Cell_Coord(c), 0xC0)) {
                        placed++;
                        break;
                    }
                }
            }
            RA2Log("Combat test: %d of %s's units placed next to the player's at %d,%d", placed,
                   enemy->Type != 0 ? enemy->Type->ID : "?", base.X, base.Y);
            // m5.3 finishing: RA2_COMBAT_PLACE="TYPE:dx,dy;..." makes more
            // of the enemy's technos (buildings too: a Tesla coil, a Prism
            // tower) at those offsets from the fight's base cell.
            char const *place = RA2GetEnv("RA2_COMBAT_PLACE");
            char list[512];
            if (place != 0 && strlen(place) < sizeof(list)) {
                strcpy(list, place);
                // m9.3: no strtok (a type's creation may use it: the
                // capture rules, the building's art).
                for (char *item = list, *next = 0; item != 0 && *item != 0; item = next) {
                    next = strchr(item, ';');
                    if (next != 0)
                        *next++ = 0;
                    char name[32];
                    int dx = 0, dy = 0;
                    if (sscanf(item, "%31[^:]:%d,%d", name, &dx, &dy) != 3)
                        continue;
                    TechnoTypeClass const *type = 0;
                    if ((type = BuildingTypeClass::Find(name)) == 0 && (type = UnitTypeClass::Find(name)) == 0)
                        type = InfantryTypeClass::Find(name);
                    TechnoClass *t = type != 0 ? Type_Create_One_Of(type, enemy) : 0;
                    if (t == 0)
                        continue;
                    CellStruct c = Make_Cell(base.X + dx, base.Y + dy);
                    bool ok = t->Unlimbo(Cell_Coord(c), 0xC0);
                    // m9.3: a building tries the cells up to 3 away too.
                    for (int r = 1; !ok && r <= 3 && t->What_Am_I() == RTTI_BUILDING; r++)
                        for (int k = 0; !ok && k < 8; k++) {
                            static int const ox[8] = {1, -1, 0, 0, 1, -1, 1, -1};
                            static int const oy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
                            CellStruct n = Make_Cell(c.X + ox[k] * r, c.Y + oy[k] * r);
                            if (t->Unlimbo(Cell_Coord(n), 0xC0))
                                ok = true, c = n;
                        }
                    if (!ok)
                        delete t;
                    RA2Log("Combat test: placed %s at %d,%d: %s", name, c.X, c.Y, ok ? "yes" : "no");
                }
                enemy->Production.IsRecalcNeeded = true;
            }
        }
    }
    for (int i = 0; i < Units.Count(); i++)
        Assign_Test_Target(Units[i], CombatTestMode == 2);
    for (int i = 0; i < Infantry.Count(); i++)
        Assign_Test_Target(Infantry[i], CombatTestMode == 2);
    for (int i = 0; i < Buildings.Count() && CombatTestMode == 2; i++)  // m5.3 finishing
        Assign_Test_Target(Buildings[i], true);
}

// One logic frame of the combat objects, in the logic list's order
// (LogicClass::AI 0x0055B0F0's order: the objects as they joined).
Combat_Chop::Combat_Chop(void) : Old(fegetround())
{
    fesetround(FE_TOWARDZERO);
}

Combat_Chop::~Combat_Chop(void)
{
    fesetround(Old);
}

// Logic.h's m5.3 call site in LogicClass::AI (after the objects' AI;
// the m5.1 merge). The bullets' and anims' AI run in the logic loop
// itself (they are logic objects, as in the exe) and the technos' combat
// part in TechnoClass::AI (Combat_AI); left here: the test harness's
// re-targeting, the deferred deletes and the time report. The rounding
// is the logic's (Logic_FPU_Enter: chop, as Combat_Chop).
void Logic_Combat_AI(void)
{
    DWORD start = GetTickCount();
    if (CombatTestMode == 2 && (Frame % 16) == 0) {
        static ObjectClass *snapshot[4096];
        int n = Logic.Count();
        if (n > (int)(sizeof(snapshot) / sizeof(snapshot[0])))
            n = (int)(sizeof(snapshot) / sizeof(snapshot[0]));
        for (int i = 0; i < n; i++)
            snapshot[i] = Logic[i];
        for (int i = 0; i < n; i++) {
            ObjectClass *o = snapshot[i];
            if (!o->IsActive || o->IsInLimbo)
                continue;
            RTTIType rtti = o->What_Am_I();
            if (rtti != RTTI_UNIT && rtti != RTTI_INFANTRY && rtti != RTTI_BUILDING)  // m5.3 finishing
                continue;
            // The test re-targets the next enemy when the target is gone.
            TechnoClass *t = (TechnoClass *)o;
            if (t->TarCom == 0)
                Assign_Test_Target(t, true);
        }
    }
    Beam_AI();  // m5.3 finishing
    Infantry_Dying_AI();  // m5.3 finishing: the Die1/Die2 sequences
    Combat_Flush_Deletes();
    if (!Combat_Test_Active())
        return;
    // The host's time per frame of this part (the test's report).
    static DWORD total = 0;
    static DWORD worst = 0;
    static int frames = 0;
    DWORD took = GetTickCount() - start;
    total += took;
    if (took > worst)
        worst = took;
    if (++frames == 300) {
        RA2LogAlways("Combat: frames %d..%d logic %lu ms total, worst %lu ms; bullets %d, anims %d, "
                     "particles %d, systems %d",  // m5.3 finishing
                     Frame - 299, Frame, (unsigned long)total, (unsigned long)worst,
                     BulletClass::Array.Count(), AnimClass::Array.Count(),
                     ParticleClass::Array.Count(), ParticleSystemClass::Array.Count());
        total = 0;
        worst = 0;
        frames = 0;
    }
}
