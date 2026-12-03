// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BulletClass of game.exe 1.006 (Bullet.cpp; vtable 0x0079C374, 0x148
// bytes, heap 0x00A40CE8): a projectile in flight from a weapon to its
// target. Straight and arcing shots fall with Gravity and detonate in the
// target's cell or on the ground; Inviso shots (machine guns) detonate at
// the target at once; ROT shots (missiles) turn towards the target. The
// detonation deals the warhead's damage (Explosion_Damage) and starts the
// explosion anim (Combat_Anim). m5.3; docs/findings.md "Combat ...
// (m5.3)".

#ifndef RA2_BULLET_H
#define RA2_BULLET_H

#include "Object.h"
#include "Typelist.h"

class BulletTypeClass;
class WeaponTypeClass;

class BulletClass : public ObjectClass
{
public:
    // game.exe 0x0045F3B0 (+ Init 0x0045F4F0: type, target, owner,
    // damage, warhead, speed, bright).
    BulletClass(BulletTypeClass *type, AbstractClass *target, TechnoClass *owner, int damage,
                WarheadTypeClass *warhead, int speed, bool bright);
    virtual ~BulletClass(void);

    // The block pool (the exe uses operator new; the port keeps a free
    // list so a fight allocates nothing per frame once it is warm).
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    virtual RTTIType What_Am_I(void) const { return RTTI_BULLET; }
    virtual int Size_Of(void) const { return 0x148; }
    virtual ObjectTypeClass const *Class_Of(void) const;
    // Bullets never enter the cells' occupier lists.
    virtual bool Mark(MarkType mark);
    // vtable +0x74: Flat= bullets in the surface layer, else air.
    virtual LayerType In_Which_Layer(void) const;
    // 0x004610D0
    virtual void Draw_It(Point2D const &point, Rect const &clip);
    // The pointer part of PointerExpired: the owner or the target goes.
    virtual void Detach(AbstractClass *target, bool all);

    // vtable +0x130 (game.exe 0x004616B0, MoveTo): onto the map at
    // `coord` with `velocity`; false when it cannot be placed.
    bool Move_To(CoordStruct const &coord, double const velocity[3]);
    // game.exe 0x0045F710 (vtable +0x5C): one logic frame.
    void AI(void);
    // game.exe 0x00461DE0 (Explode): the position fix-ups and Cluster=,
    // then Detonate; `forced` from the AI's hit tests.
    void Explode(bool forced);
    // game.exe 0x00462110 (Detonate): the damage, the anim, the flash.
    void Detonate(CoordStruct const &coord);
    // Phase 7: Detonate's MindControl= branch (CaptureManager.h).
    void Mind_Control_Hit(void);

    BulletTypeClass *Type;      // +0x98
    TechnoClass *Owner;         // +0x9C
    bool IsInaccurate;          // +0xA0
    double Velocity[3];         // +0xD0 x, y, z (leptons per frame)
    AbstractClass *Target;      // +0xEC
    int Speed;                  // +0xF0
    WarheadTypeClass *Warhead;  // +0xF8
    WeaponTypeClass *Weapon;    // +0xFC (Fire sets it)
    bool IsBright;              // +0x100
    int ArmTimerStart;          // +0x108 (CDTimerClass)
    int ArmTimerLeft;
    CoordStruct SourceCoords;   // +0x114
    CoordStruct TargetCoords;   // +0x120
    CoordStruct DataLocation;   // +0x12C (ProximityData: the aim point)
    int DataDistance;           // +0x138 (its last distance)
    int DamageMultiplier;       // +0x13C (0x100: 1.0)
    bool ShouldExplode;         // +0x140 (the next AI detonates)

    // 0x00A40CE8: every bullet.
    static TypeList<BulletClass *> Array;
};

// game.exe 0x00463990 (BulletTypeClass::Create_Bullet): a bullet of
// `type` (0 without a type).
BulletClass *Create_Bullet(BulletTypeClass *type, AbstractClass *target, TechnoClass *owner,
                           int damage, WarheadTypeClass *warhead, int speed, bool bright);

#endif
