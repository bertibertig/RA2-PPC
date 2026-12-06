// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BulletClass of game.exe 1.006 (Bullet.cpp; see Bullet.h). m5.3.
//
// Ported: creation, MoveTo, the ballistic flight (Gravity; Floater half
// of it), the Inviso shots, the target-cell, techno, ground and off-map
// tests of the AI, the detonation (Explosion_Damage, Combat_Anim, the
// Bright flash as a plain anim), Cluster=, the trailer anim, drawing
// (Rotates frames, shadow).
// Phase 7 m7.4 (SOV07): FlakScatter= of Inviso shots and the exe's
// "slower than 8 leptons per frame: detonate" test, so flak bursts at a
// hovering jumpjet's height.
// Partial: ROT> 0 (missiles) fly straight at the target's current
// position at Speed instead of the exe's turn-rate steering
// (0x0045F8FF.., CourseLockDuration); the proximity test is the
// distance to the aim point only.
// Not ported: the cliff, wall, bridge and building-height tests
// (Impact_Check 0x00461C10, SubjectToCliffs/Elevation/Walls), the water
// impact of falling shells, AirburstWeapon/ShrapnelWeapon, Degenerates,
// Bouncy, Vertical, Dropping, the particle systems, the Inviso line
// obstacle test (0x00569FB0).

#include "Bullet.h"

#include <math.h>

#include "Anim.h"
#include "Combat.h"
#include "Dsurface.h"
#include "Externs.h"
#include "House.h"
#include "Layer.h"
#include "Map.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Objdraw.h"
#include "Persist.h"  // Phase 7
#include "Rules.h"
#include "Scenario.h"
#include "Shape.h"
#include "Tactical.h"
#include "Techno.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Super.h"  // m5.9
#include "CaptureManager.h"  // Phase 7 (mind control)
#include "Tag.h"
#include "Target.h"
#include "TEvent.h"
#include "Vocclass.h"

TypeList<BulletClass *> BulletClass::Array;

// m5.9: the aim point of a target. A cell (the nukes' and the storm's
// targets, a shot at the ground) is no ObjectClass: its Center_Coord
// (AbstractClass vtable) is the point; objects give Target_Coord.
static CoordStruct Bullet_Target_Coord(AbstractClass const *target)
{
    if (target->What_Am_I() == RTTI_CELL)
        return target->Center_Coord();
    return ((ObjectClass const *)target)->Target_Coord();
}

namespace {

struct FreeBlock {
    FreeBlock *Next;
};
FreeBlock *BulletFree = 0;

enum {
    LEVEL_HEIGHT = 104,
    MAP_LEPTONS = 512 * 256
};

bool Is_Enemy_Techno(ObjectClass *object, TechnoClass *owner)
{
    if (object == 0 || !object->Is_Techno() || object->Strength <= 0)
        return false;
    if (owner == 0)
        return true;
    if (object == owner)
        return false;
    HouseClass *a = owner->House;
    HouseClass *b = ((TechnoClass *)object)->House;
    if (a == 0 || b == 0)
        return true;
    return a != b && !a->Is_Ally(b);
}

}  // namespace

void *BulletClass::operator new(size_t size)
{
    if (BulletFree != 0 && size <= sizeof(BulletClass)) {
        FreeBlock *block = BulletFree;
        BulletFree = block->Next;
        return block;
    }
    return ::operator new(sizeof(BulletClass) > size ? sizeof(BulletClass) : size);
}

void BulletClass::operator delete(void *pointer)
{
    if (pointer == 0)
        return;
    FreeBlock *block = (FreeBlock *)pointer;
    block->Next = BulletFree;
    BulletFree = block;
}

// game.exe 0x0045F3B0 + 0x0045F4F0 (Init)
BulletClass::BulletClass(BulletTypeClass *type, AbstractClass *target, TechnoClass *owner,
                         int damage, WarheadTypeClass *warhead, int speed, bool bright) :
    Type(type),
    Owner(owner),
    IsInaccurate(false),
    ArmTimerStart(-1),
    ArmTimerLeft(0),
    DataDistance(0),
    IsBright(bright),
    Target(target),
    Speed(speed),
    Warhead(warhead),
    Weapon(0),
    DamageMultiplier(0x100),
    ShouldExplode(false)
{
    Velocity[0] = Velocity[1] = Velocity[2] = 0.0;
    SourceCoords = Make_Coord(0, 0, 0);
    TargetCoords = Make_Coord(0, 0, 0);
    DataLocation = Make_Coord(0, 0, 0);
    Strength = damage;
    IsInaccurate = type != 0 && type->Inaccurate;
    Array.Add(this);
}

BulletClass::~BulletClass(void)
{
    Array.Remove(this);
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. The load constructor adds nothing to the
// bullet vector (Get_All lists the loaded bullets).
BulletClass::BulletClass(NoInitClass const &x) :
    ObjectClass(x),
    Type(0),
    Owner(0),
    IsInaccurate(false),
    ArmTimerStart(-1),
    ArmTimerLeft(0),
    DataDistance(0),
    IsBright(false),
    Target(0),
    Speed(0),
    Warhead(0),
    Weapon(0),
    DamageMultiplier(0x100),
    ShouldExplode(false)
{
    Velocity[0] = Velocity[1] = Velocity[2] = 0.0;
    SourceCoords = Make_Coord(0, 0, 0);
    TargetCoords = Make_Coord(0, 0, 0);
    DataLocation = Make_Coord(0, 0, 0);
}

// The image (0x148 bytes) at the exe's offsets (Bullet.h). Not kept:
// the anim +0x13C a bullet waits for (the port's bullets start none;
// written 0, so no bullet joins the waiting list 0x00AC0BF8), the
// course lock +0xEC..+0xF0, the colour +0xFC, the anim frame and rate
// +0x114/+0x115, the last cell +0x134 and the range +0x144. The four
// sample saves hold no bullet: checked by the port's round trip only.
void BulletClass::Persist(PersistImage &image)
{
    ObjectClass::Persist(image);
    image.Ptr(0x98, Type);
    image.Ptr(0x9C, Owner);
    image.Bool(0xA0, IsInaccurate);
    image.I32(0xB0, ArmTimerStart);
    image.I32(0xB8, ArmTimerLeft);
    image.Coord(0xBC, DataLocation);
    image.I32(0xC8, DataDistance);
    image.Bool(0xCC, IsBright);
    for (int i = 0; i < 3; i++)
        image.Double(0xD0 + 8 * i, Velocity[i]);
    image.Ptr(0xF4, Target);
    image.I32(0xF8, Speed);
    image.Ptr(0x110, Warhead);
    image.Ptr(0x118, Weapon);
    image.Coord(0x11C, SourceCoords);
    image.Coord(0x128, TargetCoords);
    image.I32(0x138, DamageMultiplier);
    image.Bool(0x140, ShouldExplode);
    if (!image.Loading) {
        image.Put16(0x134, 0xFFFF);  // the constructor's last cell (-1, -1)
        image.Put16(0x136, 0xFFFF);
        image.Put32(0xFC, 0xFFFFFFFFu);
    }
}

PERSIST_FACTORY(BulletClass, RTTI_BULLET);

BulletClass *Create_Bullet(BulletTypeClass *type, AbstractClass *target, TechnoClass *owner,
                           int damage, WarheadTypeClass *warhead, int speed, bool bright)
{
    if (type == 0)
        return 0;
    return new BulletClass(type, target, owner, damage, warhead, speed, bright);
}

ObjectTypeClass const *BulletClass::Class_Of(void) const
{
    return Type;
}

bool BulletClass::Mark(MarkType mark)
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

LayerType BulletClass::In_Which_Layer(void) const
{
    return Type != 0 && Type->Flat ? LAYER_SURFACE : LAYER_AIR;
}

void BulletClass::Detach(AbstractClass *target, bool all)
{
    ObjectClass::Detach(target, all);  // m5.1: the object part (vtable +0x28 chain)
    if (target == 0)
        return;
    if (Owner == target)
        Owner = 0;
    if (Target == target) {
        // The exe keeps flying at the last TargetCoords.
        Target = 0;
    }
}

// game.exe 0x004616B0
bool BulletClass::Move_To(CoordStruct const &coord, double const velocity[3])
{
    SourceCoords = coord;
    if (!Unlimbo(coord, 0))
        return false;
    Velocity[0] = velocity[0];
    Velocity[1] = velocity[1];
    Velocity[2] = velocity[2];
    if (Target != 0) {
        TargetCoords = Bullet_Target_Coord(Target);  // m5.9: cells too
    }
    CoordStruct aim = TargetCoords;
    // SOV07 (0x004617A0..0x004618E5): FlakScatter= (type +0x273) on an
    // Inviso= (+0x26E) shot scatters the burst point around the target
    // in X/Y; the height stays the target's. Radius Random_Ranged(0,
    // 2 x BallisticScatter) x the 3D distance (float, truncated) / the
    // weapon's Range (+0x118 -> +0xB4), angle from Random_Ranged(0,
    // 0x7FFFFFFE) as a direction; Y - Fast_Sin x r, X + Fast_Cos x r.
    if (Type->FlakScatter && Type->Inviso && Weapon != 0 && Weapon->Range != 0) {
        float fx = (float)(coord.X - aim.X);
        float fy = (float)(aim.Y - coord.Y);
        float fz = (float)(coord.Z - aim.Z);
        float dist = (float)Fast_Sqrt((double)fz * fz + (double)fy * fy + (double)fx * fx);
        int r = Scen.Random.Random_Ranged(0, CombatRules.BallisticScatter * 2);
        r = r * Ftol_Int(dist) / Weapon->Range;
        int a = Scen.Random.Random_Ranged(0, 0x7FFFFFFE);
        short dir = (short)Ftol_Int(((double)a * 4.656612877414201e-10 * 6.283185307179586 -
                                     1.5707963267948966) * -10430.060040584269);
        double angle = Rad_From_Dir(dir);
        aim.Y = Ftol_Int((double)aim.Y - (double)Fast_Sin(angle) * (double)r);
        aim.X = Ftol_Int((double)Fast_Cos(angle) * (double)r + (double)aim.X);
    }
    if (Type->Inviso) {
        // 0x004618E9: the shot appears at the (scattered) aim point with
        // no velocity (scaled by 0.0 / |v|); BulletClass::AI detonates a
        // shot slower than 8 leptons per frame on its next frame.
        Set_Coord(aim);
        Speed = 0;
        Velocity[0] = Velocity[1] = Velocity[2] = 0.0;
    }
    ArmTimerStart = Combat_Frame();
    ArmTimerLeft = Type->Arm;
    DataLocation = TargetCoords;
    DataDistance = Distance_3D(Coord, TargetCoords);
    if (Type->ROT > 0) {
        double len = sqrt(Velocity[0] * Velocity[0] + Velocity[1] * Velocity[1] +
                          Velocity[2] * Velocity[2]);
        if (len != 0.0) {
            Velocity[0] /= len;
            Velocity[1] /= len;
            Velocity[2] /= len;
        }
    }
    return true;
}

// game.exe 0x0045F710
void BulletClass::AI(void)
{
    if (!IsActive || Type == 0)
        return;
    if (ShouldExplode) {
        ShouldExplode = false;
        Explode(false);
        return;
    }
    // The trailer (art Trailer=, SpawnDelay=).
    if (Type->Trailer != 0) {
        int delay = Type->SpawnDelay;
        if (delay != 0 && Combat_Frame() % delay == 0)
            new AnimClass(Type->Trailer, Coord, 1, 1, 0x600, 0);
    }

    // m5.9: the Vertical= branch (the nuke missiles, Super.cpp).
    if (Type->Vertical && Bullet_Vertical_AI(this))
        return;
    CoordStruct next = Coord;
    bool detonate = false;
    if (Type->ROT > 0) {
        // Partial (see the file comment): straight at the aim point.
        if (Target != 0)
            TargetCoords = Bullet_Target_Coord(Target);  // m5.9: cells too
        int dx = TargetCoords.X - Coord.X;
        int dy = TargetCoords.Y - Coord.Y;
        int dz = TargetCoords.Z - Coord.Z;
        int d = Coord_Length(dx, dy, dz);
        int speed = Speed > 0 ? Speed : 1;
        if (d <= speed) {
            next = TargetCoords;
            detonate = true;
        } else {
            Velocity[0] = (double)dx / d;
            Velocity[1] = (double)dy / d;
            Velocity[2] = (double)dz / d;
            next.X += Ftol_Int(Velocity[0] * speed);
            next.Y += Ftol_Int(Velocity[1] * speed);
            next.Z += Ftol_Int(Velocity[2] * speed);
        }
        DataDistance = d;
    } else {
        // 0x0046002F..0x00460117: a shot slower than 8 leptons per frame
        // (before gravity) detonates this frame (the Inviso shots, whose
        // velocity Move_To zeroed; flak bursts at the hovering target's
        // height, SOV07).
        if (Fast_Sqrt(Velocity[0] * Velocity[0] + Velocity[1] * Velocity[1] +
                      Velocity[2] * Velocity[2]) < 8.0)
            detonate = true;
        double g = (double)CombatRules.Gravity;
        if (Type->Floater)
            g *= 0.5;
        Velocity[2] -= g;
        next.X += Ftol_Int(Velocity[0]);
        next.Y += Ftol_Int(Velocity[1]);
        next.Z += Ftol_Int(Velocity[2]);
    }

    if (next.X < 0 || next.Y < 0 || next.X >= MAP_LEPTONS || next.Y >= MAP_LEPTONS) {
        // Off the map: gone without a detonation.
        Combat_Remove(this);
        return;
    }
    int floor = Map.Get_Cell_Floor_Height(next);
    CellStruct cell = Coord_Cell(next);
    if (!detonate && next.Z <= floor) {
        next.Z = floor;
        detonate = true;
    }
    if (!detonate && cell.X == Coord_Cell(TargetCoords).X && cell.Y == Coord_Cell(TargetCoords).Y &&
        next.Z - floor < 2 * LEVEL_HEIGHT && Type->ROT <= 0 && Velocity[2] < 0.0)
        detonate = true;
    if (!detonate && Type->ROT <= 0) {
        CellClass *c = Map[cell];
        for (ObjectClass *o = c != 0 ? c->OccupierPtr : 0; o != 0; o = o->Next) {
            if (o == (ObjectClass *)Target || Is_Enemy_Techno(o, Owner)) {
                if (Distance_3D(o->Center_Coord(), next) < 128 && Velocity[2] < 0.0) {
                    detonate = true;
                    break;
                }
            }
        }
    }
    if (!detonate && Speed < 10 && next.Z - floor < 10)
        detonate = true;
    Set_Coord(next);
    if (detonate)
        Explode(true);
}

// game.exe 0x00461DE0
void BulletClass::Explode(bool forced)
{
    (void)forced;
    CoordStruct at = Coord;
    // An accurate shot that reached its target's cell hits the aim point.
    if (!IsInaccurate && Target != 0) {
        CoordStruct tc = Bullet_Target_Coord(Target);  // m5.9: cells too
        if (Distance_3D(tc, at) < 128)
            at = tc;
    }
    int cluster = Type->Cluster;
    Detonate(at);
    for (int i = 1; i < cluster; i++) {
        int d = Scen.Random.Random_Ranged(256, 512);
        Detonate(Coord_Scatter(at, d, false));
    }
    Combat_Remove(this);
}

// game.exe 0x00462110
void BulletClass::Detonate(CoordStruct const &coord)
{
    // Phase 7 m7.4 (0x00462110's warhead chain): MakesDisguise= (+0x161)
    // makes no damage; the owner disguises as the target (vtable +0x3FC).
    if (Warhead != 0 && Warhead->MindControl) {
        Mind_Control_Hit();
    } else if (Warhead != 0 && Warhead->MakesDisguise) {
        if (Owner != 0)
            Owner->Disguise_As(Target);
    } else {
        int damage = (DamageMultiplier * Strength) >> 8;
        Explosion_Damage(coord, damage, Owner, Warhead, true);
    }
    CoordStruct apos = Type->Inviso ? Coord_Scatter(coord, 32, false) : coord;
    int land = LAND_CLEAR;
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell != 0 && coord.Z - Map.Get_Cell_Floor_Height(coord) < 2 * LEVEL_HEIGHT)
        land = cell->LandType;
    AnimTypeClass *anim = Combat_Anim(Strength, Warhead, land, coord);
    // Bright=: the flash (0x0048A620 the lighting flash is not ported).
    if (anim != 0)
        new AnimClass(anim, apos, 0, 1, 0x2600, -15);
}

// ---- Phase 7: mind control ----
// game.exe 0x00462110's MindControl= branch (Warhead +0x153; 0x00462227..
// 0x004622F8): no damage. When the shooter (+0x9C) has a capture manager
// (+0x230): the target's tag, if it is active (+0x7D) and has one
// (+0x34), springs "attacked by anybody" (6) and "attacked by house"
// (0x2C) with the shooter as the attacker; then the manager captures it
// (0x00467FF0) and, with Rules YuriMindControlSound (+0x20C) set, plays
// that at the target when the player owns the shooter or owned the target.
// Without a manager nothing happens. The other special warheads (the
// branches before the damage: +0x154 .. +0x162, Temporal, Parasite, the
// Ivan bomb, EMP) are not ported: they take the damage path.
void BulletClass::Mind_Control_Hit(void)
{
    if (Owner == 0 || Owner->CaptureManager == 0)
        return;
    AbstractClass *target = Target;
    ObjectClass *object = target != 0 && Is_Object_RTTI(target->What_Am_I()) ? (ObjectClass *)target : 0;
    bool players = false;
    if (target != 0 && Is_Techno_RTTI(target->What_Am_I())) {
        TechnoClass *techno = static_cast<TechnoClass *>(target);
        players = techno->House != 0 && techno->House == PlayerPtr;  // IsControlledByCurrentPlayer
    }
    if (object != 0 && object->IsActive && object->AttachedTag != 0) {
        object->AttachedTag->Spring(TEVENT_ATTACKED_BY_ANYBODY, object, No_Cell(), false, Owner);
        if (object->AttachedTag != 0)
            object->AttachedTag->Spring(TEVENT_ATTACKED_BY_HOUSE, object, No_Cell(), false, Owner);
    }
    if (!Owner->CaptureManager->Capture(target))
        return;
    if (Rules_Sound(0x20C) != -1 && object != 0 && (Owner->House == PlayerPtr || players))
        VocClass::Play_At(Rules_Sound(0x20C), object->Coord);
}
// ---- end ----

// game.exe 0x004610D0
void BulletClass::Draw_It(Point2D const &point, Rect const &clip)
{
    if (Type == 0 || Type->Inviso || TempSurface == 0)
        return;
    SHPStruct const *shape = Type->Get_Image();
    if (shape == 0)
        return;
    int frames = SHP_Get_Frame_Count(shape);
    int frame = 0;
    if (Type->Rotates) {
        short dir = Dir_From_Rad(Fast_Atan2(-Velocity[1], Velocity[0]));
        int d32 = ((((unsigned short)dir >> 10) + 1) >> 1) & 31;
        frame = (28 - d32) & 31;
    } else if (Type->AnimHigh > Type->AnimLow && Type->AnimRate > 0) {
        frame = Type->AnimLow + (Combat_Frame() / Type->AnimRate) % (Type->AnimHigh - Type->AnimLow + 1);
    }
    int shadow_frames = Type->Shadow ? frames / 2 : frames;
    if (shadow_frames <= 0)
        return;
    if (frame >= shadow_frames)
        frame %= shadow_frames;
    ConvertClass *convert = Anim_Convert();
    int floor = Map.Get_Cell_Floor_Height(Coord);
    int h = Coord.Z - floor;
    if (h > 0 && Type->Shadow) {
        Point2D sp = {point.X, point.Y + TacticalClass::Adjust_For_Z(Coord.Z) -
                                   TacticalClass::Adjust_For_Z(floor)};
        Object_Draw_Shape(*TempSurface, convert, shape, frame + frames / 2, sp, clip, 0x2601,
                          -10 - TacticalClass::Adjust_For_Z(floor), 0, 1000);
    }
    Object_Draw_Shape(*TempSurface, convert, shape, frame, point, clip, 0x2E00,
                      -30 - TacticalClass::Adjust_For_Z(Coord.Z), 0, 1000);
}
