// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ParticleClass (vtable 0x007A7D5C, 0x128 bytes) and ParticleSystemClass
// (0xE8 bytes) of game.exe 1.006 (file name inferred): the smoke of
// damaged vehicles and buildings, gas clouds, flame streams and sparks
// (m5.3 finishing; docs/findings.md "Combat finishing (m5.3, finishing
// pass)").
//
// A system is an object in the logic list; it owns its particles and runs
// their behaviour (BehavesLike= of the system: Smoke, Gas, Fire, Spark;
// Railgun is not ported). A particle is an object in the air layer only
// (no logic, no cell lists); it is drawn as one pixel (sparks) or a frame
// of its type's SHP with the type's translucency.
//
// Performance (the G3): the particles come from a free list of blocks,
// leave the map without the full Combat_Remove (nothing points at a
// particle but its system) and do a few integer/float steps per frame.

#ifndef RA2_PARTICLE_H
#define RA2_PARTICLE_H

#include "Object.h"
#include "Typelist.h"

class ParticleSystemClass;
class ParticleTypeClass;
class ParticleSystemTypeClass;
class TechnoClass;

class ParticleClass : public ObjectClass
{
public:
    // game.exe 0x00608440 (type, coord, target coord, system)
    ParticleClass(ParticleTypeClass *type, CoordStruct const &coord, CoordStruct const &target,
                  ParticleSystemClass *system);
    virtual ~ParticleClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h) ----
    // Load 0x0060A5E0 (ObjectClass's; +0x98 and +0x114 swizzled), Save
    // 0x0060A650 (AbstractClass's, then +0x120 = 1 in memory); no extras.
    explicit ParticleClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    virtual RTTIType What_Am_I(void) const { return RTTI_PARTICLE; }
    virtual int Size_Of(void) const { return 0x128; }
    virtual ObjectTypeClass const *Class_Of(void) const;
    // 0x0060A5B0: the air layer.
    virtual LayerType In_Which_Layer(void) const { return LAYER_AIR; }
    // Particles never enter the cells' occupier lists.
    virtual bool Mark(MarkType mark);
    // game.exe 0x00609D10
    virtual void Draw_It(Point2D const &point, Rect const &clip);

    // game.exe 0x00609C90: the behaviour of one frame (Gas, Smoke, Fire,
    // Spark), the lifetime count; sets IsDone.
    void Behaviour_AI(void);
    // game.exe 0x0060A420: the move of one frame (Gas, Smoke, Fire; the
    // spark moves in its behaviour).
    void Position_AI(void);
    // Port: off the map and back to the free list (the exe's UnInit
    // through the delete list).
    void Remove(void);

    ParticleTypeClass *Type;    // +0x98
    unsigned char Color[3];     // +0x9C
    int ColorIndex;             // +0xA0
    double ColorFraction;       // +0xA8
    int Drift[3];               // +0xB0
    float Vel[3];               // +0xBC (the spark's velocity)
    float Velocity;             // +0xD4
    CoordStruct Target;         // +0xD8
    CoordStruct Start;          // +0xE4
    int Step[3];                // +0xF0 (the fire's step)
    float Dir[3];               // +0xFC (normalised target - start)
    float Pos[3];               // +0x108
    ParticleSystemClass *System;  // +0x114
    short RemainingEC;          // +0x118
    short RemainingDC;          // +0x11A
    unsigned char StateAdvance; // +0x11C
    unsigned char State;        // +0x11E
    unsigned char Translucency; // +0x11F
    bool IsDone;                // +0x121

    // 0x00A35E2C: every particle.
    static TypeList<ParticleClass *> Array;

private:
    void Advance_State(bool fire);
    void Damage_Cell(int damage, bool fire);
    void Gas_AI(void);
    void Smoke_AI(void);
    void Fire_AI(void);
    void Spark_AI(void);
};

class ParticleSystemClass : public ObjectClass
{
public:
    // game.exe 0x0060AA70 (type, coord, target object, owner, target
    // coord)
    ParticleSystemClass(ParticleSystemTypeClass *type, CoordStruct const &coord,
                        ObjectClass *target, TechnoClass *owner, CoordStruct const &target_coord);
    virtual ~ParticleSystemClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h) ----
    // Load 0x0060CD30 (ObjectClass's; +0x98, +0xCC, +0xD0 swizzled; then
    // the particle vector: u32 count + the particles' swizzle IDs), Save
    // 0x0060CEA0 (AbstractClass's, then the same vector).
    explicit ParticleSystemClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    // ---- end Phase 7 ----

    virtual RTTIType What_Am_I(void) const { return RTTI_PARTICLESYSTEM; }
    virtual int Size_Of(void) const { return 0xE8; }
    virtual ObjectTypeClass const *Class_Of(void) const;
    // Port: no layer (the systems draw nothing; the laser systems are
    // not ported).
    virtual LayerType In_Which_Layer(void) const { return LAYER_NONE; }
    virtual bool Mark(MarkType mark);
    virtual void Detach(AbstractClass *target, bool all);

    // game.exe 0x0060CB70 (vtable +0x5C)
    void AI(void);
    // vtable +0xF0: no more spawning; the system goes when its last
    // particle has; the owner's pointer to it is cleared.
    void UnInit(void);
    // game.exe 0x0060B190: a particle of HoldsWhat at `coord` towards
    // `target`, into the list.
    ParticleClass *Spawn_Held_Particle(CoordStruct const &coord, CoordStruct const &target);

    ParticleSystemTypeClass *Type;  // +0x98
    CoordStruct Offset;             // +0x9C the offset from the owner
    TypeList<ParticleClass *> Particles;  // +0xA8
    CoordStruct TargetCoord;        // +0xC0
    TechnoClass *Owner;             // +0xCC
    ObjectClass *Target;            // +0xD0
    float SpawnFrames;              // +0xD4
    int Lifetime;                   // +0xD8
    int SparkSpawnFrames;           // +0xDC
    bool IsAboutToDelete;           // +0xE4

    // 0x00AC0D64: every particle system.
    static TypeList<ParticleSystemClass *> Array;

private:
    void Smoke_AI(void);
    void Gas_AI(void);
    void Fire_AI(void);
    void Spark_AI(void);
    void Clear_Owner_Pointer(void);
};

// game.exe 0x0047F408 (the end of Explosion_Damage): the warhead's
// Particle= system at the explosion (a Gas one through the scenario's one
// gas system 0x00A40D20).
void Particle_Warhead_Explosion(ParticleSystemTypeClass *type, CoordStruct const &coord);
// game.exe 0x006CDC40's damage smoke: below ConditionYellow (a HALF/MAJOR
// result) one of the type's DamageParticleSystems of Smoke behaviour;
// above it the smoke stops.
void Particle_Damage_Smoke(TechnoClass *techno, int result);
// game.exe 0x006CB841: the weapon's UseFireParticles/UseSparkParticles
// systems of a shot.
void Particle_Weapon_Fire(TechnoClass *techno, bool fire, bool spark,
                          ParticleSystemTypeClass *type, CoordStruct const &coord,
                          ObjectClass *target);
// game.exe 0x0043EB1A: a building's death system, one of its
// DestroyParticleSystems= (RandomRanged).
void Particle_Destroy_System(TechnoClass *techno);
// Port: the counts for the logs (Logic: line).
int Particle_Count(void);
// Phase 7: 0x00A40D20, the scenario's one gas system (Particle.cpp's;
// Put_All/Get_All's globals block saves it as a pointer).
ParticleSystemClass *&Particle_Gas_System(void);

#endif
