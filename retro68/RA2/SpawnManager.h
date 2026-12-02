// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SpawnManagerClass of game.exe 1.006 (SpawnManager.cpp; 0x74 bytes, an
// AbstractClass in the exe) and the KamikazeControl list (the exe keeps
// it at 0x00A6E418 in JumpjetLocomotion.cpp's module). Phase 5 m5.7.
//
// A techno whose type has Spawns= (the V3 launcher: one V3ROCKET; the
// Dreadnought: two DMISL; the carrier: three HORNET) owns a spawn manager
// (TechnoClass +0x238, made by TechnoClass::Init 0x006C1C50). It keeps
// SpawnsNumber slots, each with an aircraft of the Spawns= type in limbo
// (made at once, so each one draws its Scen.Random and takes a UniqueID
// when the launcher is built or loaded with the map). Firing the
// launcher's Spawner= weapon fires no bullet: it gives the manager the
// target (Set_Target). Every 10 frames the manager's AI:
//   - an idle slot with a target unlimbos its aircraft at the weapon's
//     fire coordinate and sends it at the target (missiles: the rocket
//     locomotor's Move_To);
//   - once every slot is prepared, a missile is handed to KamikazeControl
//     (it attacks its target cell every 30 frames) and its slot waits
//     PauseFrames + TiltFrames, then forgets it (Detach);
//   - a lost slot (dead, kamikaze or a missile) builds a new aircraft
//     after SpawnRegenRate frames;
//   - aircraft (the carrier's hornets) attack, return and reload after
//     SpawnReloadRate frames. The hornets' own flight (the Fly locomotor
//     and the aircraft missions) is not this milestone's: the manager's
//     side is here, the aircraft do not move yet.
//
// Not ported: the ion storm test of the launch, the radar and shroud
// parts of the launcher's Fire. Phase 7: an AbstractClass as in the exe
// (save games: Load 0x0068A7D0 / Save 0x0068A970).

#ifndef RA2_SPAWNMANAGER_H
#define RA2_SPAWNMANAGER_H

#include "Abstract.h"
#include "Ftimer.h"

class AircraftClass;
class AircraftTypeClass;
class CellClass;
class TechnoClass;

// The state of a slot (SpawnControl +0x04).
enum SpawnNodeStatus {
    SPAWN_IDLE = 0,       // in limbo on the launcher, ready
    SPAWN_TAKEOFF = 1,    // a missile launched (the slot waits for the take-off)
    SPAWN_PREPARING = 2,  // unlimboed, moving off
    SPAWN_ATTACKING = 3,
    SPAWN_RETURNING = 4,
    SPAWN_RELOADING = 6,  // back in limbo, SpawnReloadRate frames
    SPAWN_DEAD = 7        // lost; a new one after SpawnRegenRate frames
};

// The manager's state (+0x70).
enum SpawnManagerStatus {
    SPAWNMAN_IDLE = 0,
    SPAWNMAN_LAUNCHING = 1,
    SPAWNMAN_COOLDOWN = 2
};

// SpawnControl (0x18 bytes, one per slot).
struct SpawnNodeStruct {
    AircraftClass *Unit;  // +0x00
    int Status;           // +0x04 SpawnNodeStatus
    CDTimerClass Timer;   // +0x08 the reload, regen and take-off timer
    bool IsSpawnMissile;  // +0x14 the type is the V3 or Dreadnought rocket
};

class SpawnManagerClass : public AbstractClass
{
public:
    // ---- Phase 7: save games (Persist.h; SpawnManager.cpp) ----
    virtual RTTIType What_Am_I(void) const { return RTTI_SPAWNMANAGER; }
    virtual int Size_Of(void) const { return 0x74; }
    explicit SpawnManagerClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // The SpawnControl vector (+0x38): u32 count, 0x18 bytes each.
    virtual bool Persist_Extra(PersistStream &stream);
    // ---- end Phase 7 ----
    enum { MAX_SPAWNS = 8 };

    // game.exe 0x00689710 (owner, type, count, regen, reload)
    SpawnManagerClass(TechnoClass *owner, AircraftTypeClass *type, int count, int regen, int reload);
    // game.exe 0x00689A80
    ~SpawnManagerClass(void);

    // game.exe 0x00689C90
    void AI(void);
    // game.exe 0x0068A490 (inferred name Set_Target): the launcher's
    // Spawner= weapon fired at `target` (taken on the next AI).
    void Set_Target(AbstractClass *target);
    // game.exe 0x0068A4B0 (inferred name Abandon): the prepared missiles
    // go kamikaze; no target any more.
    void Abandon(void);
    // game.exe 0x0068A560 (the AbstractClass Detach of the manager)
    void Detach(AbstractClass *object);
    using AbstractClass::Detach;  // Phase 7: the base's (target, all) stays visible
    // game.exe 0x0068A630: the slots not dead.
    int Count_Alive(void) const;
    // game.exe 0x0068A650: the slots idle or reloading (on the launcher).
    int Count_Docked(void) const;
    // game.exe 0x0068A680: the slots taking off.
    int Count_Launching(void) const;
    // game.exe 0x00689B70 (inferred name Kill_Nodes): the owner is gone:
    // the docked spawns are removed, the flying ones go kamikaze.
    void Kill_Nodes(void);

    TechnoClass *Owner;            // +0x24
    AircraftTypeClass *SpawnType;  // +0x28
    int Count;                     // +0x2C
    int RegenRate;                 // +0x30
    int ReloadRate;                // +0x34
    SpawnNodeStruct Nodes[MAX_SPAWNS];  // +0x38 (a vector of SpawnControl * in the exe)
    int NodeCount;
    CDTimerClass UpdateTimer;      // +0x50 the AI runs every 10 frames
    CDTimerClass SpawnTimer;       // +0x5C between two launches
    AbstractClass *Target;         // +0x68
    AbstractClass *NewTarget;      // +0x6C
    int Status;                    // +0x70 SpawnManagerStatus

private:
    // A new aircraft of SpawnType for `node` (in limbo, SpawnOwner set).
    void Make_Spawn(SpawnNodeStruct &node);
    // The spawn of a slot sent home (the exe's inlined return order).
    void Return_Home(SpawnNodeStruct &node);
};

// KamikazeControl (0x00A6E418): the launched missiles and the cells they
// attack.
// game.exe 0x005316A0: a missile spawn to its target's cell (or the cell
// ahead of it); IsKamikaze and Ammo 1.
void Kamikaze_Add(AircraftClass *unit, AbstractClass *target);
// game.exe 0x00531880: `object` gone (a unit leaves the list, a target
// cell is taken again).
void Kamikaze_Detach(AbstractClass *object);
// The timer 0x00A6E418 (+0): the AI runs when it expires; the launches
// set it to 2 frames.
void Kamikaze_Set_Timer(int frames);

// Port: RA2_ROCKET_TEST (RocketTest.cpp): a V3 or Dreadnought fires at a
// target on MP06T2 (Conquer.cpp calls it after the map load).
void Rocket_Test_Setup(void);

#endif
