// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParticleClass and ParticleSystemClass of game.exe 1.006 (see Particle.h).
// m5.3 finishing.
//
// Ported after the exe's logic, not draw for draw: the behaviours (Gas
// 0x00608BB0, Smoke 0x006093A0, Fire 0x00609970, Spark 0x00609540), the
// moves (0x0060A0E0, 0x0060A230, the fire step), the damage of gas and
// fire to the objects of their cell, the systems' spawning (Smoke
// 0x0060BB70, Gas 0x0060B4E0, Fire 0x0060C7C0, Spark 0x0060B670) and
// the draw (0x00609D10). Simplified (docs/todo.md, final phase): the
// gas/smoke bounces off terrain, bridges and buildings, the fire stream's
// spread table (0x00AF91E4, filled at run time: a fixed wave here), the
// rotating-turret retarget of the flame, the spark's spotlight and the
// systems' lights, the laser and railgun systems, DamageSmokeOffset=.

#include "Dirtyrec.h"  // port (Phase 8): render_dirty
#include "Particle.h"

#include <stdlib.h>
#include <string.h>

#include "Anim.h"
#include "Cell.h"
#include "Combat.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Layer.h"
#include "Map.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Persist.h"  // Phase 7
#include "TechnoPersist.h"
#include "Objdraw.h"
#include "Options.h"
#include "Production.h"
#include "Scenario.h"
#include "Shape.h"
#include "Tactical.h"
#include "Techno.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<ParticleClass *> ParticleClass::Array;
TypeList<ParticleSystemClass *> ParticleSystemClass::Array;

namespace {

struct FreeBlock {
    FreeBlock *Next;
};
FreeBlock *ParticleFree = 0;

// 0x00A40D20: the scenario's one gas system (every gas warhead's cloud).
ParticleSystemClass *GasSystem = 0;

// The wind of the gas (0x007EB7E4/0x007EB804) and the smoke (0x007EB824/
// 0x007EB844) by Rules WindDirection (a FacingType).
int const GasWindX[8] = {0, 2, 2, 1, 0, -2, -2, -2};
int const GasWindY[8] = {-2, -2, 0, 2, 2, 2, 0, -2};
int const SmokeWindX[8] = {0, 2, 2, 2, 0, -2, -2, -2};
int const SmokeWindY[8] = {-2, -2, 0, 2, 2, 2, 0, -2};
// 0x007EB884/0x007EB8A4: the flame's spread across the facing.
int const FireSpreadX[8] = {1, 1, 0, -1, -1, -1, 0, 1};
int const FireSpreadY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

CoordStruct const ZeroCoord = {0, 0, 0};

// Scen.Random_Ranged(0, 0x7FFFFFFE) * 4.656612875e-10: a fraction [0, 1).
double Random_Fraction(void)
{
    return (double)Scen.Random.Random_Ranged(0, 0x7FFFFFFE) * 4.656612875e-10;
}

int Wind_Direction(void)
{
    Read_Combat_Rules();
    return CombatRules2.WindDirection & 7;
}

// The facing (0..7, north first) from `from` to `to`.
int Facing8(CoordStruct const &from, CoordStruct const &to)
{
    int dx = to.X - from.X;
    int dy = to.Y - from.Y;
    if (dx == 0 && dy == 0)
        return 0;
    double a = Fast_Atan2((double)-dy, (double)dx);  // 0 = east, counter-clockwise
    int octant = (int)((a + 3.14159265358979 * 2.0 + 3.14159265358979 / 8.0) / (3.14159265358979 / 4.0)) & 7;
    // octant 0 east, 2 north, 4 west, 6 south -> facing 0 north, 2 east.
    return (2 - octant) & 7;
}

unsigned short Pixel_Color(unsigned char const rgb[3])
{
    return (unsigned short)(((rgb[0] >> DSurface_RedRight) << DSurface_RedLeft)
                            | ((rgb[1] >> DSurface_GreenRight) << DSurface_GreenLeft)
                            | ((rgb[2] >> DSurface_BlueRight) << DSurface_BlueLeft));
}

}  // namespace

/*
 * ParticleClass
 */

void *ParticleClass::operator new(size_t size)
{
    if (ParticleFree != 0 && size <= sizeof(ParticleClass)) {
        FreeBlock *block = ParticleFree;
        ParticleFree = block->Next;
        return block;
    }
    return ::operator new(sizeof(ParticleClass) > size ? sizeof(ParticleClass) : size);
}

void ParticleClass::operator delete(void *pointer)
{
    if (pointer == 0)
        return;
    FreeBlock *block = (FreeBlock *)pointer;
    block->Next = ParticleFree;
    ParticleFree = block;
}

// game.exe 0x00608440
ParticleClass::ParticleClass(ParticleTypeClass *type, CoordStruct const &coord,
                             CoordStruct const &target, ParticleSystemClass *system) :
    Type(type),
    ColorIndex(0),
    ColorFraction(0.0),
    Velocity(type != 0 ? type->Velocity : 0.0f),
    Target(target),
    Start(coord),
    System(system),
    RemainingEC(0),
    RemainingDC(0),
    StateAdvance(4),
    State(0),
    Translucency(0),
    IsDone(false)
{
    memset(Color, 0, sizeof(Color));
    for (int i = 0; i < 3; i++) {
        Drift[i] = 0;
        Vel[i] = 0.0f;
        Step[i] = 0;
        Dir[i] = 0.0f;
    }
    Vel[2] = -1.0f;
    Pos[0] = (float)coord.X;
    Pos[1] = (float)coord.Y;
    Pos[2] = (float)coord.Z;
    Array.Add(this);
    IsActive = true;
    if (Type == 0) {
        IsDone = true;
        return;
    }
    if (Type->BehavesLike == ParticleTypeClass::BEHAVES_SMOKE)
        Velocity += (float)(Scen.Random.Random() % 2);
    // The normalised direction to the target (Fast_Sqrt).
    double dx = (double)(target.X - coord.X);
    double dy = (double)(target.Y - coord.Y);
    double dz = (double)(target.Z - coord.Z);
    double len = (double)Fast_Sqrt(dx * dx + dy * dy + dz * dz);
    if (len > 0.0) {
        Dir[0] = (float)(dx / len);
        Dir[1] = (float)(dy / len);
        Dir[2] = (float)(dz / len);
    }
    int ec = Type->MaxEC;
    if (ec > 0) {
        int r = Scen.Random.Random() % (Type->BehavesLike == ParticleTypeClass::BEHAVES_RAILGUN ? 10 : ec);
        RemainingEC = (short)(ec + abs(r));
    }
    RemainingDC = (short)Type->MaxDC;
    StateAdvance = Type->StateAIAdvance;
    if (Type->Normalized) {
        int a = Anim_Normalize_Rate(StateAdvance);
        StateAdvance = (unsigned char)(a < 1 ? 1 : a);
    }
    State = Type->StartStateAI;
    Translucency = (unsigned char)Type->Translucency;
    // The colour: the first of the list, or one between the start colours.
    if (Type->ColorCount > 0) {
        bool zero = true;
        for (int i = 0; i < 3; i++)
            if (Type->StartColor1[i] != 0 || Type->StartColor2[i] != 0)
                zero = false;
        if (zero) {
            memcpy(Color, Type->ColorList[0], 3);
        } else {
            double f = Random_Fraction();
            for (int i = 0; i < 3; i++)
                Color[i] = (unsigned char)(Type->StartColor1[i]
                                           + Ftol_Int((Type->StartColor2[i] - Type->StartColor1[i]) * f));
        }
    }
    CoordStruct c = coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (c.Z < floor) {
        c.Z = floor;
        Pos[2] = (float)floor;
    }
    Unlimbo(c, 0);
}

ParticleClass::~ParticleClass(void)
{
    Array.Remove(this);
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. The load constructor adds nothing to the
// particle vector (Get_All lists the loaded particles) and draws no
// random number.
ParticleClass::ParticleClass(NoInitClass const &x) :
    ObjectClass(x),
    Type(0),
    ColorIndex(0),
    ColorFraction(0.0),
    Velocity(0.0f),
    Target(ZeroCoord),
    Start(ZeroCoord),
    System(0),
    RemainingEC(0),
    RemainingDC(0),
    StateAdvance(4),
    State(0),
    Translucency(0),
    IsDone(false)
{
    memset(Color, 0, sizeof(Color));
    for (int i = 0; i < 3; i++) {
        Drift[i] = 0;
        Vel[i] = 0.0f;
        Step[i] = 0;
        Dir[i] = 0.0f;
        Pos[i] = 0.0f;
    }
}

// The image (0x128 bytes) at the exe's offsets (the constructor
// 0x00608440 fills each one). +0xC8..+0xD0 (zero from the constructor)
// and +0x11D are not kept; +0x120, which only Save sets (to 1, after
// writing the image) and nothing in 1.006 reads, neither. No sample save
// holds a particle: checked by the port's round trip only.
void ParticleClass::Persist(PersistImage &image)
{
    ObjectClass::Persist(image);
    image.Ptr(0x98, Type);
    for (int i = 0; i < 3; i++)
        image.U8(0x9C + i, Color[i]);
    image.I32(0xA0, ColorIndex);
    image.Double(0xA8, ColorFraction);
    for (int i = 0; i < 3; i++) {
        image.I32(0xB0 + 4 * i, Drift[i]);
        image.Float(0xBC + 4 * i, Vel[i]);
        image.I32(0xF0 + 4 * i, Step[i]);
        image.Float(0xFC + 4 * i, Dir[i]);
        image.Float(0x108 + 4 * i, Pos[i]);
    }
    image.Float(0xD4, Velocity);
    image.Coord(0xD8, Target);
    image.Coord(0xE4, Start);
    image.Ptr(0x114, System);
    image.I16(0x118, RemainingEC);
    image.I16(0x11A, RemainingDC);
    image.U8(0x11C, StateAdvance);
    image.U8(0x11E, State);
    image.U8(0x11F, Translucency);
    image.Bool(0x121, IsDone);
}

PERSIST_FACTORY(ParticleClass, RTTI_PARTICLE);

ObjectTypeClass const *ParticleClass::Class_Of(void) const
{
    return Type;
}

bool ParticleClass::Mark(MarkType mark)
{
    if (mark == MARK_DOWN) {
        if (IsDown)
            return false;
        IsDown = true;
        return true;
    }
    if (mark == MARK_UP) {
        if (!IsDown)
            return false;
        IsDown = false;
        return true;
    }
    return IsDown;
}

void ParticleClass::Remove(void)
{
    Remove_From_Layer(this);
    IsDown = false;
    IsInLimbo = true;
    IsActive = false;
    delete this;
}

// The state step of the gas, smoke and fire behaviours: every
// (Random & 1) + StateAIAdvance frames of the particle's age; the fire's
// translucency at Translucent25State/Translucent50State; at EndStateAI
// the end (DeleteOnStateLimit) or the loop.
void ParticleClass::Advance_State(bool fire)
{
    int div = (Scen.Random.Random() & 1) + StateAdvance;
    if (div <= 0)
        div = 1;
    int age = Frame + Type->MaxEC - RemainingEC;
    if (age < 0)
        age = -age;
    if (age % div != 0)
        return;
    State++;
    if (fire) {
        if (State == Type->Translucent25State)
            Translucency = 25;
        if (State == Type->Translucent50State)
            Translucency = 50;
    }
    if (State >= Type->EndStateAI) {
        if (Type->DeleteOnStateLimit)
            IsDone = true;
        else
            State = 0;
    }
}

// Damage to the objects of the particle's cell (the bridge deck's list
// above a bridge); the fire spares its system's owner and gives the
// distance / 10.
void ParticleClass::Damage_Cell(int damage, bool fire)
{
    if (damage == 0 || Type->Warhead == 0)
        return;
    CellClass *cell = Map[Coord_Cell(Coord)];
    if (cell == 0)
        return;
    bool high = (cell->Flags & 0x100) != 0 && Coord.Z > Map.Get_Cell_Floor_Height(Coord) + 208;
    TechnoClass *owner = System != 0 ? System->Owner : 0;
    ObjectClass *list[16];
    int count = 0;
    for (ObjectClass *o = high ? cell->AltOccupierPtr : cell->OccupierPtr; o != 0 && count < 16; o = o->Next) {
        if (fire && o == (ObjectClass *)owner)
            continue;
        list[count++] = o;
    }
    for (int i = 0; i < count; i++) {
        ObjectClass *o = list[i];
        if (!o->IsActive || o->IsInLimbo || o->Strength <= 0)
            continue;
        int d = 0;
        if (fire)
            d = Distance_3D(Coord, o->Center_Coord()) / 10;
        int dmg = damage;
        o->Take_Damage(dmg, d, Type->Warhead, owner, false, false);
    }
}

// game.exe 0x00608BB0 (Gas): on even frames a one in eight wander of the
// drift (+-1 on X or Y, within +-5), the damage every MaxDC frames, the
// state.
void ParticleClass::Gas_AI(void)
{
    if ((Frame & 1) == 0 && (Scen.Random.Random() & 7) == 0) {
        int r = Scen.Random.Random();
        int axis = r & 1;
        int d = Drift[axis] + ((r & 2) != 0 ? 1 : -1);
        Drift[axis] = d < -5 ? -5 : d > 5 ? 5 : d;
    }
    if (Type->MaxDC > 0 && --RemainingDC <= 0) {
        RemainingDC = (short)Type->MaxDC;
        Damage_Cell(Type->Damage, false);
    }
    Advance_State(false);
}

// game.exe 0x006093A0 (Smoke): on odd frames the drift wanders, the
// state, the rise slows by Deacc.
void ParticleClass::Smoke_AI(void)
{
    if ((Frame & 1) != 0) {
        int r = Scen.Random.Random() & 3;
        int axis = r >> 1;
        int d = Drift[axis] + ((r & 1) != 0 ? 1 : -1);
        Drift[axis] = d < -2 ? -2 : d > 2 ? 2 : d;
        Drift[2] = 0;
    }
    Advance_State(false);
    if (Velocity > 0.0f) {
        Velocity -= Type->Deacc;
        if (Velocity < 0.0f)
            Velocity = 0.0f;
    }
}

// game.exe 0x00609970 (Fire): the step along the direction at the
// velocity (+-10 % per frame), the state and translucency, the slowing,
// the damage every MaxDC frames up to FinalDamageState.
void ParticleClass::Fire_AI(void)
{
    if (Velocity <= 0.0f) {
        IsDone = true;
        return;
    }
    float f = ((float)(Scen.Random.Random() % 10 - 5) * 0.02f + 1.0f) * Velocity;
    for (int i = 0; i < 3; i++)
        Step[i] = Ftol_Int((double)(Dir[i] * f));
    Advance_State(true);
    Velocity -= Type->Deacc;
    if (Type->MaxDC > 0 && --RemainingDC <= 0) {
        RemainingDC = (short)Type->MaxDC;
        if (State <= Type->FinalDamageState)
            Damage_Cell(Type->Damage, true);
    }
}

// game.exe 0x00609540 (Spark): gravity, the move, the end on the ground,
// the colour along the list (ColorSpeed plus a little chance).
void ParticleClass::Spark_AI(void)
{
    Read_Combat_Rules();
    Vel[2] -= (float)CombatRules.Gravity;
    for (int i = 0; i < 3; i++)
        Pos[i] += Vel[i];
    Coord.X = Ftol_Int(Pos[0]);
    Coord.Y = Ftol_Int(Pos[1]);
    Coord.Z = Ftol_Int(Pos[2]);
    if (Coord.Z <= Map.Get_Cell_Floor_Height(Coord)) {
        IsDone = true;
        return;
    }
    ColorFraction += Random_Fraction() * 0.05 + Type->ColorSpeed;
    while (ColorFraction >= 1.0) {
        ColorFraction -= 1.0;
        ColorIndex++;
    }
    if (ColorIndex >= Type->ColorCount - 1)
        IsDone = true;
}

// game.exe 0x00609C90
void ParticleClass::Behaviour_AI(void)
{
    if (Type == 0) {
        IsDone = true;
        return;
    }
    switch (Type->BehavesLike) {
    case ParticleTypeClass::BEHAVES_GAS:
        Gas_AI();
        break;
    case ParticleTypeClass::BEHAVES_SMOKE:
        Smoke_AI();
        break;
    case ParticleTypeClass::BEHAVES_FIRE:
        Fire_AI();
        break;
    case ParticleTypeClass::BEHAVES_SPARK:
        Spark_AI();
        break;
    default:
        IsDone = true;
        break;
    }
    if (--RemainingEC <= 0)
        IsDone = true;
}

// game.exe 0x0060A420 (0x0060A0E0 gas, 0x0060A230 smoke, the fire's step)
void ParticleClass::Position_AI(void)
{
    if (Type == 0)
        return;
    switch (Type->BehavesLike) {
    case ParticleTypeClass::BEHAVES_GAS: {
        int w = Type->WindEffect;
        if (w > 0 && Frame % (10 / w > 0 ? 10 / w : 1) == 0) {
            int dir = Wind_Direction();
            Pos[0] += (float)GasWindX[dir];
            Pos[1] += (float)GasWindY[dir];
        }
        if ((Frame & 1) != 0) {
            float floor = (float)(Map.Get_Cell_Floor_Height(Coord) + 5);
            if (Pos[2] > floor) {
                float d = Pos[2] - floor;
                Pos[2] -= d > 2.0f ? 2.0f : d;
            }
            Pos[0] += (float)Drift[0];
            Pos[1] += (float)Drift[1];
        }
        break;
    }
    case ParticleTypeClass::BEHAVES_SMOKE: {
        int w = Type->WindEffect;
        if (w != 0) {
            int dir = Wind_Direction();
            Pos[0] += (float)(SmokeWindX[dir] * w);
            Pos[1] += (float)(SmokeWindY[dir] * w);
        }
        Pos[0] += (float)Drift[0];
        Pos[1] += (float)Drift[1];
        Pos[2] += (float)(Ftol_Int(Velocity) + Drift[2]);
        break;
    }
    case ParticleTypeClass::BEHAVES_FIRE:
        for (int i = 0; i < 3; i++)
            Pos[i] += (float)Step[i];
        break;
    default:
        return;
    }
    Coord.X = Ftol_Int(Pos[0]);
    Coord.Y = Ftol_Int(Pos[1]);
    Coord.Z = Ftol_Int(Pos[2]);
    if (Type->BehavesLike == ParticleTypeClass::BEHAVES_FIRE && Coord.Z < Map.Get_Cell_Floor_Height(Coord))
        IsDone = true;
}

// game.exe 0x00609D10: sparks one pixel of their colour, the others a
// frame of the type's SHP (Z read, alpha, centred) with the translucency
// at detail level 2.
void ParticleClass::Draw_It(Point2D const &point, Rect const &clip)
{
    if (Type == 0 || TempSurface == 0)
        return;
    if (Type->BehavesLike == ParticleTypeClass::BEHAVES_SPARK
        || Type->BehavesLike == ParticleTypeClass::BEHAVES_RAILGUN) {
        int x = clip.X + point.X;
        int y = clip.Y + point.Y;
        if (point.X < 0 || point.Y < 0 || point.X >= clip.Width || point.Y >= clip.Height)
            return;
        if (x < 0 || y < 0 || x >= TempSurface->Get_Width() || y >= TempSurface->Get_Height())
            return;
        if (TempSurface->Get_Bytes_Per_Pixel() != 2)
            return;
        unsigned char const *rgb = Color;
        if (Type->ColorCount > 0)
            rgb = Type->ColorList[ColorIndex < Type->ColorCount ? ColorIndex : Type->ColorCount - 1];
        unsigned short *base = (unsigned short *)TempSurface->Lock(0, 0);
        if (base == 0)
            return;
        base[y * (TempSurface->Get_Pitch() / 2) + x] = Pixel_Color(rgb);
        TempSurface->Unlock();
        Dirty_Note(TempSurface, x, y, 1, 1);  // port (render_dirty)
        return;
    }
    if (Type->Get_Image() == 0 && !Type->ImageLoaded) {
        Type->ImageLoaded = true;
        Type->Load_Image();
    }
    SHPStruct const *shape = Type->Get_Image();
    if (shape == 0)
        return;
    int count = SHP_Get_Frame_Count(shape);
    if (count <= 0)
        return;
    int frame = Type->StartFrame + State;
    if (frame >= count)
        frame = count - 1;
    unsigned flags = 0x2E00;
    if (Options.DetailLevel >= 2) {
        if (Translucency > 74)
            flags |= 6;
        else if (Translucency >= 50)
            flags |= 4;
        else if (Translucency >= 25)
            flags |= 2;
    }
    Object_Draw_Shape(*TempSurface, Anim_Convert(), shape, frame, point, clip, flags,
                      -15 - TacticalClass::Adjust_For_Z(Coord.Z), 0, 1000);
}

/*
 * ParticleSystemClass
 */

// game.exe 0x0060AA70
ParticleSystemClass::ParticleSystemClass(ParticleSystemTypeClass *type, CoordStruct const &coord,
                                         ObjectClass *target, TechnoClass *owner,
                                         CoordStruct const &target_coord) :
    Type(type),
    Offset(ZeroCoord),
    TargetCoord(target_coord),
    Owner(owner),
    Target(target),
    SpawnFrames(type != 0 ? (float)type->SpawnFrames : 1.0f),
    Lifetime(type != 0 ? type->Lifetime : -1),
    SparkSpawnFrames(type != 0 ? type->SparkSpawnFrames : 0),
    IsAboutToDelete(false)
{
    Array.Add(this);
    IsActive = true;
    if (owner != 0) {
        CoordStruct c = owner->Center_Coord();
        Offset = Make_Coord(coord.X - c.X, coord.Y - c.Y, coord.Z - c.Z);
    }
    if (target != 0 && target_coord.X == 0 && target_coord.Y == 0 && target_coord.Z == 0)
        TargetCoord = target->Center_Coord();
    Unlimbo(coord, 0);
}

ParticleSystemClass::~ParticleSystemClass(void)
{
    for (int i = Particles.Count() - 1; i >= 0; i--)
        Particles[i]->Remove();
    Particles.Clear();
    Clear_Owner_Pointer();
    if (GasSystem == this)
        GasSystem = 0;
    Array.Remove(this);
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. The load constructor (0x0060CD30's
// NoInitClass part: an empty particle vector) adds nothing to the
// system vector.
ParticleSystemClass::ParticleSystemClass(NoInitClass const &x) :
    ObjectClass(x),
    Type(0),
    Offset(ZeroCoord),
    TargetCoord(ZeroCoord),
    Owner(0),
    Target(0),
    SpawnFrames(1.0f),
    Lifetime(-1),
    SparkSpawnFrames(0),
    IsAboutToDelete(false)
{
}

// The image (0xE8 bytes): ObjectClass's part, the type +0x98, the offset
// from the owner +0x9C, the particle vector's object +0xA8..+0xBF (its
// contents are the extras), the target coordinate +0xC0, the owner +0xCC,
// the target +0xD0, the spawn counters +0xD4..+0xDC, +0xE4. Verified on
// the one system of each sample save (the gas system: type GasSys
// announced, lifetime -1, spawn frames 1.0, no particles). Not kept: the
// spotlight radius +0xE0 (no particle lights in the port).
void ParticleSystemClass::Persist(PersistImage &image)
{
    ObjectClass::Persist(image);
    image.Ptr(0x98, Type);
    image.Coord(0x9C, Offset);
    image.Coord(0xC0, TargetCoord);
    image.Ptr(0xCC, Owner);
    image.Ptr(0xD0, Target);
    image.Float(0xD4, SpawnFrames);
    image.I32(0xD8, Lifetime);
    image.I32(0xDC, SparkSpawnFrames);
    image.Bool(0xE4, IsAboutToDelete);
    if (!image.Loading) {
        image.Put32(0xB8, (unsigned)Particles.Count());  // the vector's count
        image.Put32(0xBC, 10);                            // and growth step
    }
}

bool ParticleSystemClass::Persist_Extra(PersistStream &stream)
{
    return Persist_Pointer_Vector(stream, Particles);
}

PERSIST_FACTORY(ParticleSystemClass, RTTI_PARTICLESYSTEM);

ParticleSystemClass *&Particle_Gas_System(void)
{
    return GasSystem;
}

ObjectTypeClass const *ParticleSystemClass::Class_Of(void) const
{
    return Type;
}

bool ParticleSystemClass::Mark(MarkType mark)
{
    if (mark == MARK_DOWN) {
        if (IsDown)
            return false;
        IsDown = true;
        return true;
    }
    if (mark == MARK_UP) {
        if (!IsDown)
            return false;
        IsDown = false;
        return true;
    }
    return IsDown;
}

void ParticleSystemClass::Detach(AbstractClass *target, bool all)
{
    ObjectClass::Detach(target, all);
    if (target == 0)
        return;
    if (target == (AbstractClass *)Owner) {
        Clear_Owner_Pointer();
        Owner = 0;
    }
    if (target == (AbstractClass *)Target)
        Target = 0;
}

void ParticleSystemClass::Clear_Owner_Pointer(void)
{
    if (Owner == 0)
        return;
    if (Owner->FireParticleSystem == this)
        Owner->FireParticleSystem = 0;
    if (Owner->SparkParticleSystem == this)
        Owner->SparkParticleSystem = 0;
    if (Owner->DamageParticleSystem == this)
        Owner->DamageParticleSystem = 0;
}

void ParticleSystemClass::UnInit(void)
{
    IsAboutToDelete = true;
    Clear_Owner_Pointer();
}

// game.exe 0x0060B190
ParticleClass *ParticleSystemClass::Spawn_Held_Particle(CoordStruct const &coord, CoordStruct const &target)
{
    if (Type == 0 || Type->HoldsWhat == 0)
        return 0;
    ParticleClass *p = new ParticleClass(Type->HoldsWhat, coord, target, this);
    Particles.Add(p);
    return p;
}

// game.exe 0x0060BB70 (Smoke): the system follows its (moving) owner;
// the particles; a dead one with NextParticle= leaves two; a new particle
// every ftol(SpawnFrames) frames (SpawnRadius, 10 up), slower and more
// translucent as SpawnFrames grows by Slowdown towards SpawnCutoff.
void ParticleSystemClass::Smoke_AI(void)
{
    if (Owner != 0 && Owner->IsActive && !Owner->IsInLimbo && Owner->What_Am_I() != RTTI_BUILDING) {
        CoordStruct c = Owner->Center_Coord();
        Coord = Make_Coord(c.X + Offset.X, c.Y + Offset.Y, c.Z + Offset.Z);
    }
    for (int i = Particles.Count() - 1; i >= 0; i--) {
        ParticleClass *p = Particles[i];
        p->Behaviour_AI();
        if (!p->IsDone) {
            p->Position_AI();
            continue;
        }
        ParticleTypeClass *next = p->Type != 0 ? p->Type->NextParticle : 0;
        if (next != 0) {
            int r = p->Type->Radius >> 3;
            for (int k = 0; k < 2; k++) {
                CoordStruct c = p->Coord;
                if (r > 0) {
                    c.X += Scen.Random.Random() % r;
                    c.Y += Scen.Random.Random() % r;
                }
                ParticleClass *n = new ParticleClass(next, c, c, this);
                n->Velocity = p->Velocity;
                if (Scen.Random.Random() % 6 != 0)
                    n->Translucency = (unsigned char)(n->Translucency + 25);
                Particles.Add(n);
            }
        }
        Particles.Delete(i);
        p->Remove();
    }
    if (!IsAboutToDelete && IsActive && Particles.Count() < Type->ParticleCap) {
        int frames = Ftol_Int(SpawnFrames);
        if (frames < 1)
            frames = 1;
        if (Frame % frames == 0) {
            int r = Type->SpawnRadius + 1;
            CoordStruct c = Coord;
            c.X += Scen.Random.Random() % r;
            c.Y += Scen.Random.Random() % r;
            c.Z += 10;
            ParticleClass *p = Spawn_Held_Particle(c, c);
            if (p != 0) {
                p->Velocity -= (SpawnFrames - (float)Type->SpawnFrames) * 0.35f;
                if (p->Velocity < 2.0f)
                    p->Velocity = 2.0f;
                if (Type->SpawnTranslucencyCutoff < SpawnFrames)
                    p->Translucency = (unsigned char)(p->Translucency + 25);
            }
        }
    }
    SpawnFrames += Type->Slowdown;
    if (SpawnFrames > Type->SpawnCutoff)
        IsAboutToDelete = true;
}

// game.exe 0x0060B4E0 (Gas): the particles; a dead one becomes its
// NextParticle= at NextParticleOffset= with its velocity and drift.
void ParticleSystemClass::Gas_AI(void)
{
    for (int i = Particles.Count() - 1; i >= 0; i--) {
        ParticleClass *p = Particles[i];
        p->Behaviour_AI();
        if (!p->IsDone) {
            p->Position_AI();
            continue;
        }
        ParticleTypeClass *next = p->Type != 0 ? p->Type->NextParticle : 0;
        if (next != 0) {
            int const *o = p->Type->NextParticleOffset;
            CoordStruct c = Make_Coord(p->Coord.X + o[0], p->Coord.Y + o[1], p->Coord.Z + o[2]);
            ParticleClass *n = new ParticleClass(next, c, p->Coord, this);
            n->Velocity = p->Velocity;
            for (int k = 0; k < 3; k++)
                n->Drift[k] = p->Drift[k];
            Particles.Add(n);
        }
        Particles.Delete(i);
        p->Remove();
    }
}

// game.exe 0x0060C7C0 (Fire): without its owner the system ends; the
// particles; every SpawnFrames frames a flame from one up at the system
// towards the target, spread across the line by distance.
void ParticleSystemClass::Fire_AI(void)
{
    if (Owner == 0 && !IsAboutToDelete)
        UnInit();
    for (int i = Particles.Count() - 1; i >= 0; i--) {
        ParticleClass *p = Particles[i];
        p->Behaviour_AI();
        if (!p->IsDone) {
            p->Position_AI();
            continue;
        }
        Particles.Delete(i);
        p->Remove();
    }
    if (IsAboutToDelete)
        return;
    int frames = Type->SpawnFrames > 0 ? Type->SpawnFrames : 1;
    if (Frame % frames != 0)
        return;
    int dx = Coord.X - TargetCoord.X;
    int dy = Coord.Y - TargetCoord.Y;
    int dz = Coord.Z - TargetCoord.Z;
    double dist = (double)Fast_Sqrt((double)(dx * dx + dy * dy + dz * dz));
    int factor = dist < 200.0 ? 3 : 1;
    // The spread table (0x00AF91E4) is made at run time; a wave of the
    // same period (500 frames) stands in for it.
    int t = Frame % 500;
    int wave = (t % 32) < 16 ? (t % 16) - 8 : 8 - (t % 16);
    int spread = Ftol_Int((double)(wave * 12) / ((double)factor * 3.0));
    int dir = Facing8(Coord, TargetCoord);
    CoordStruct to = Make_Coord(TargetCoord.X + FireSpreadX[dir] * spread,
                                TargetCoord.Y + FireSpreadY[dir] * spread, TargetCoord.Z);
    CoordStruct from = Make_Coord(Coord.X, Coord.Y, Coord.Z + 1);
    Spawn_Held_Particle(from, to);
}

// game.exe 0x0060B670 (Spark): for SparkSpawnFrames frames (each after the
// first by the chance SpawnSparkPercentage) a burst of ParticleCap / 2 ..
// ParticleCap sparks at random velocities (XVelocity, YVelocity,
// MinZVelocity + ZVelocityRange) bent by SpawnDirection; the particles.
void ParticleSystemClass::Spark_AI(void)
{
    for (int i = Particles.Count() - 1; i >= 0; i--) {
        ParticleClass *p = Particles[i];
        p->Behaviour_AI();
        if (!p->IsDone)
            continue;
        Particles.Delete(i);
        p->Remove();
    }
    if (IsAboutToDelete)
        return;
    if (SparkSpawnFrames <= 0) {
        IsAboutToDelete = true;
        return;
    }
    if (SparkSpawnFrames == 1 || Random_Fraction() < Type->SpawnSparkPercentage) {
        int half = Type->ParticleCap / 2;
        int n = half + (half > 0 ? abs(Scen.Random.Random()) % half : 0);
        for (int k = 0; k < n; k++) {
            ParticleClass *p = Spawn_Held_Particle(Coord, Coord);
            if (p == 0)
                break;
            ParticleTypeClass const *pt = p->Type;
            float v[3];
            v[0] = (float)(pt->XVelocity != 0 ? Scen.Random.Random() % pt->XVelocity : 0);
            v[1] = (float)(pt->YVelocity != 0 ? Scen.Random.Random() % pt->YVelocity : 0);
            v[2] = (float)(pt->MinZVelocity
                           + (pt->ZVelocityRange != 0 ? abs(Scen.Random.Random() % pt->ZVelocityRange) : 0));
            float len0 = Fast_Sqrt((double)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
            for (int j = 0; j < 3; j++)
                v[j] += Type->SpawnDirection[j];
            float len = Fast_Sqrt((double)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
            for (int j = 0; j < 3; j++)
                p->Vel[j] = len > 0.0f ? v[j] / len * len0 : 0.0f;
        }
    }
    if (--SparkSpawnFrames < 1)
        IsAboutToDelete = true;
}

// game.exe 0x0060CB70
void ParticleSystemClass::AI(void)
{
    if (Type == 0) {
        Combat_Remove(this);
        return;
    }
    switch (Type->BehavesLike) {
    case ParticleSystemTypeClass::BEHAVES_SMOKE:
        Smoke_AI();
        break;
    case ParticleSystemTypeClass::BEHAVES_GAS:
        Gas_AI();
        break;
    case ParticleSystemTypeClass::BEHAVES_FIRE:
        Fire_AI();
        break;
    case ParticleSystemTypeClass::BEHAVES_SPARK:
        Spark_AI();
        break;
    default:
        // Railgun (and none): not ported; the system ends.
        if (!IsAboutToDelete)
            UnInit();
        break;
    }
    if (Lifetime-- == 0)
        UnInit();
    if (IsAboutToDelete && Particles.Count() == 0)
        Combat_Remove(this);
}

/*
 * The hooks.
 */

void Particle_Warhead_Explosion(ParticleSystemTypeClass *type, CoordStruct const &coord)
{
    if (type == 0)
        return;
    if (type->BehavesLike == ParticleSystemTypeClass::BEHAVES_GAS) {
        if (GasSystem == 0)
            GasSystem = new ParticleSystemClass(type, coord, 0, 0, ZeroCoord);
        GasSystem->Spawn_Held_Particle(coord, coord);
        return;
    }
    ParticleSystemClass *system = new ParticleSystemClass(type, coord, 0, 0, ZeroCoord);
    system->Spawn_Held_Particle(coord, coord);
}

void Particle_Damage_Smoke(TechnoClass *techno, int result)
{
    if (techno == 0)
        return;
    TechnoTypeClass const *type = techno->Techno_Type_Class();
    if (type == 0)
        return;
    Read_Combat_Rules();
    if (techno->Health_Ratio() > CombatRules.ConditionYellow) {
        if (techno->DamageParticleSystem != 0)
            techno->DamageParticleSystem->UnInit();
        return;
    }
    if (result != RESULT_HALF && result != RESULT_MAJOR)
        return;
    ParticleSystemTypeClass *smoke[16];
    int n = 0;
    for (int i = 0; i < type->DamageParticleSystems.Count() && n < 16; i++) {
        ParticleSystemTypeClass *t = type->DamageParticleSystems[i];
        if (t != 0 && t->BehavesLike == ParticleSystemTypeClass::BEHAVES_SMOKE)
            smoke[n++] = t;
    }
    if (n == 0 || techno->DamageParticleSystem != 0 || techno->Height() <= -10)
        return;
    int pick = Scen.Random.Random_Ranged(0, n - 1);
    techno->DamageParticleSystem =
        new ParticleSystemClass(smoke[pick], techno->Center_Coord(), 0, techno, ZeroCoord);
    RA2Log("Particle: frame %d %s smokes (%s)", Frame, techno->Name(), smoke[pick]->ID);
}

void Particle_Weapon_Fire(TechnoClass *techno, bool fire, bool spark, ParticleSystemTypeClass *type,
                          CoordStruct const &coord, ObjectClass *target)
{
    if (techno == 0 || type == 0)
        return;
    if (fire && techno->FireParticleSystem == 0)
        techno->FireParticleSystem = new ParticleSystemClass(type, coord, target, techno, ZeroCoord);
    if (spark && techno->SparkParticleSystem == 0)
        techno->SparkParticleSystem = new ParticleSystemClass(type, coord, target, techno, ZeroCoord);
}

void Particle_Destroy_System(TechnoClass *techno)
{
    TechnoTypeClass const *type = techno != 0 ? techno->Techno_Type_Class() : 0;
    if (type == 0 || type->DestroyParticleSystems.Count() == 0)
        return;
    int n = type->DestroyParticleSystems.Count();
    ParticleSystemTypeClass *t = type->DestroyParticleSystems[Scen.Random.Random_Ranged(0, n - 1)];
    if (t != 0)
        new ParticleSystemClass(t, techno->Center_Coord(), 0, techno, ZeroCoord);
}

int Particle_Count(void)
{
    return ParticleClass::Array.Count();
}
