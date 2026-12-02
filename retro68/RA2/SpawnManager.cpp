// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SpawnManagerClass and KamikazeControl of game.exe 1.006 (see
// SpawnManager.h). Phase 5 m5.7.

#include "SpawnManager.h"

#include "Aircraft.h"
#include "Cell.h"
#include "Combat.h"
#include "Foot.h"
#include "Layer.h"
#include "Logic.h"
#include "Map.h"
#include "Mouse.h"
#include "RocketLocomotion.h"
#include "Scenario.h"
#include "Techno.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"

namespace {

// The eight neighbours of a cell (FacingType 0 north, clockwise).
short const AdjacentX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
short const AdjacentY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// game.exe 0x00476AC0 (CellClass::Adjacent_Cell): the neighbour of `cell`
// in direction `dir` (0..7).
CellClass *Adjacent_Cell(CellStruct const &cell, int dir)
{
    return Map[Make_Cell(cell.X + AdjacentX[dir & 7], cell.Y + AdjacentY[dir & 7])];
}

// The cell ahead of `unit` along its body facing (Facing 0x004B8BE0,
// ((facing >> 12) + 1) >> 1 & 7).
CellClass *Cell_Ahead(AircraftClass *unit)
{
    int dir = ((((unsigned short)unit->PrimaryFacing.Current() >> 12) + 1) >> 1) & 7;
    return Adjacent_Cell(unit->Get_Cell(), dir);
}

bool Is_Foot(TechnoClass const *techno)
{
    RTTIType rtti = techno->What_Am_I();
    return rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
}

bool Trace_Enabled(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        char const *v = RA2GetEnv("RA2_ROCKET_TRACE");
        enabled = v != 0 && v[0] == '1';
    }
    return enabled != 0;
}

// The spawn back into limbo (ObjectClass::Limbo vtable +0xD0 for a
// returned hornet): off the map, out of its layer and the logic list.
void Limbo_Spawn(AircraftClass *unit)
{
    unit->Limbo_Movement();
    if (unit->IsDown)
        unit->Mark(MARK_UP);
    Remove_From_Layer(unit);
    Logic.Remove(unit);
    unit->IsInLimbo = true;
    unit->IsActive = false;
}

// ---------------------------------------------------------------------
// KamikazeControl (0x00A6E418: a CDTimerClass, then the vector of nodes
// {unit, cell}).

struct KamikazeNode {
    AircraftClass *Unit;
    CellClass *Cell;
};

enum { MAX_KAMIKAZE = 64 };
KamikazeNode KamikazeNodes[MAX_KAMIKAZE];
int KamikazeCount = 0;
CDTimerClass KamikazeTimer;
bool KamikazeHooked = false;

void Kamikaze_Detach_Hook(AbstractClass *target, bool)
{
    Kamikaze_Detach(target);
}

}  // namespace

// game.exe 0x005316A0
void Kamikaze_Add(AircraftClass *unit, AbstractClass *target)
{
    if (unit == 0)
        return;
    TechnoTypeClass const *type = unit->Techno_Type_Class();
    if (type == 0 || !type->MissileSpawn) {
        // vtable +0x380 (0) of a non-missile spawn: not analysed (the
        // hornets are not launched as kamikazes).
        RA2Log("unported: KamikazeControl Add of a non-missile spawn %s", unit->Name());
        return;
    }
    if (!KamikazeHooked) {
        KamikazeHooked = true;
        Register_Detach_Hook(Kamikaze_Detach_Hook);
    }
    CellClass *cell;
    if (target != 0)
        cell = Map[Coord_Cell(target->Center_Coord())];
    else
        cell = Cell_Ahead(unit);
    unit->IsKamikaze = true;
    unit->Ammo = 1;
    if (KamikazeCount >= MAX_KAMIKAZE) {
        RA2Log("KamikazeControl: more than %d missiles, %s dropped", MAX_KAMIKAZE, unit->Name());
        return;
    }
    KamikazeNodes[KamikazeCount].Unit = unit;
    KamikazeNodes[KamikazeCount].Cell = cell;
    KamikazeCount++;
}

// game.exe 0x00531880
void Kamikaze_Detach(AbstractClass *object)
{
    for (int i = KamikazeCount - 1; i >= 0; i--) {
        KamikazeNode &node = KamikazeNodes[i];
        if ((AbstractClass *)node.Unit == object) {
            for (int j = i + 1; j < KamikazeCount; j++)
                KamikazeNodes[j - 1] = KamikazeNodes[j];
            KamikazeCount--;
            return;
        }
        if ((AbstractClass *)node.Cell == object) {
            CellClass *cell = Map[Coord_Cell(object->Center_Coord())];
            node.Unit->Assign_Target(cell);
            node.Unit->Queue_Mission(MISSION_ATTACK, false);
            node.Cell = cell;
            return;
        }
    }
}

void Kamikaze_Set_Timer(int frames)
{
    KamikazeTimer.Set(frames);
}

// game.exe 0x005317C0 (LogicClass::AI step 6)
void Logic_Kamikaze_AI(void)
{
    if (KamikazeTimer.Remaining() != 0)
        return;
    KamikazeTimer.Set(30);
    for (int i = 0; i < KamikazeCount; i++) {
        AircraftClass *unit = KamikazeNodes[i].Unit;
        unit->Ammo = 1;
        CellClass *cell = KamikazeNodes[i].Cell;
        if (cell == 0)
            cell = Cell_Ahead(unit);
        unit->Assign_Target(cell);
        unit->Queue_Mission(MISSION_ATTACK, false);
    }
}

// ---------------------------------------------------------------------

// game.exe 0x006C1C50 (the spawn part of TechnoClass::Init)
void TechnoClass::Init_Spawn_Manager(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0 || type->Spawns == 0)
        return;
    SpawnManager = new SpawnManagerClass(this, type->Spawns, type->SpawnsNumber,
                                         type->SpawnRegenRate, type->SpawnReloadRate);
}

void SpawnManagerClass::Make_Spawn(SpawnNodeStruct &node)
{
    // 0x00689710 / the regen: SpawnType Create_One_Of with the owner's
    // house (the AircraftClass constructor: Scen.Random, a UniqueID).
    AircraftClass *unit = new AircraftClass(SpawnType, Owner->House);
    node.Unit = unit;
    node.IsSpawnMissile = SpawnType == RocketRules[ROCKET_V3].Type ||
                          SpawnType == RocketRules[ROCKET_DMISL].Type;
    unit->SpawnOwner = Owner;
    node.Status = SPAWN_IDLE;
}

// game.exe 0x00689710
SpawnManagerClass::SpawnManagerClass(TechnoClass *owner, AircraftTypeClass *type, int count,
                                     int regen, int reload) :
    AbstractClass(NoInitClass()),  // Phase 7: 0x0040FF10, no unique ID
    Owner(owner),
    SpawnType(type),
    Count(count),
    RegenRate(regen),
    ReloadRate(reload),
    NodeCount(0),
    Target(0),
    NewTarget(0),
    Status(SPAWNMAN_IDLE)
{
    for (int i = 0; i < MAX_SPAWNS; i++) {
        Nodes[i].Unit = 0;
        Nodes[i].Status = SPAWN_DEAD;
        Nodes[i].Timer.Set(0);
        Nodes[i].IsSpawnMissile = false;
    }
    if (count > MAX_SPAWNS) {
        RA2Log("SpawnManager: %s SpawnsNumber %d > %d", owner->Name(), count, (int)MAX_SPAWNS);
        count = MAX_SPAWNS;
    }
    for (int i = 0; i < count; i++) {
        Make_Spawn(Nodes[i]);
        Nodes[i].Timer.Set(0);
        NodeCount++;
    }
    UpdateTimer.Set(20);
    SpawnTimer.Set(0);
    if (Trace_Enabled())
        RA2Log("SpawnManager: %s %ld made %d x %s regen %d reload %d", owner->Name(),
               owner->UniqueID, NodeCount, SpawnType != 0 ? SpawnType->ID : "-", regen, reload);
}

// game.exe 0x00689A80
// ---- Phase 7: save games (Persist.h) ----

SpawnManagerClass::SpawnManagerClass(NoInitClass const &x) :
    AbstractClass(x),
    Owner(0),
    SpawnType(0),
    Count(0),
    RegenRate(0),
    ReloadRate(0),
    NodeCount(0),
    Target(0),
    NewTarget(0),
    Status(SPAWNMAN_IDLE)
{
    for (int i = 0; i < MAX_SPAWNS; i++) {
        Nodes[i].Unit = 0;
        Nodes[i].Status = SPAWN_DEAD;
        Nodes[i].IsSpawnMissile = false;
    }
}

PERSIST_FACTORY(SpawnManagerClass, RTTI_SPAWNMANAGER);

// Load 0x0068A7D0 / Save 0x0068A970: the image (the SpawnControl vector
// +0x38 holds pointers; its items follow in Persist_Extra).
void SpawnManagerClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Owner);
    image.Ptr(0x28, SpawnType);
    image.I32(0x2C, Count);
    image.I32(0x30, RegenRate);
    image.I32(0x34, ReloadRate);
    if (!image.Loading)
        image.I32(0x48, NodeCount);
    Persist_Timer(image, 0x50, UpdateTimer);
    Persist_Timer(image, 0x5C, SpawnTimer);
    image.Ptr(0x68, Target);
    image.Ptr(0x6C, NewTarget);
    image.I32(0x70, Status);
}

// The slots: u32 count, then each SpawnControl (0x18 bytes: +0x00 the
// aircraft, +0x04 status, +0x08 the timer, +0x14 IsSpawnMissile).
bool SpawnManagerClass::Persist_Extra(PersistStream &stream)
{
    int count = NodeCount;
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        if (count < 0 || count > 0x100) {
            Persist_Log("SpawnManager: %d slots", count);
            stream.Failed = true;
            return false;
        }
        NodeCount = count < MAX_SPAWNS ? count : MAX_SPAWNS;
        if (count > MAX_SPAWNS)
            Persist_Log("SpawnManager: %d slots, the port keeps %d", count, (int)MAX_SPAWNS);
    }
    for (int i = 0; i < count; i++) {
        if (i >= MAX_SPAWNS) {
            stream.Skip(0x18);
            continue;
        }
        SpawnNodeStruct &node = Nodes[i];
        unsigned char missile[4] = {node.IsSpawnMissile ? (unsigned char)1 : (unsigned char)0, 0, 0, 0};
        stream.Ptr(node.Unit);
        stream.I32(node.Status);
        stream.I32(node.Timer.StartFrame);
        stream.I32(node.Timer.Unused);
        stream.I32(node.Timer.TimeLeft);
        stream.Bytes(missile, 4);
        node.IsSpawnMissile = missile[0] != 0;
    }
    return !stream.Failed;
}

// ---- end Phase 7 ----

SpawnManagerClass::~SpawnManagerClass(void)
{
    // The exe kills the nodes while the game runs; the scenario's clear
    // deletes the aircraft itself (its vector), so the port skips them
    // there.
    if (ScenarioLoading == 0)
        Kill_Nodes();
}

// game.exe 0x00689B70
void SpawnManagerClass::Kill_Nodes(void)
{
    for (int i = NodeCount - 1; i >= 0; i--) {
        SpawnNodeStruct &node = Nodes[i];
        switch (node.Status) {
        case SPAWN_DEAD:
            continue;
        case SPAWN_IDLE:
        case SPAWN_RELOADING:
            node.Status = SPAWN_DEAD;
            Combat_Remove(node.Unit);
            break;
        case SPAWN_TAKEOFF:
            Kamikaze_Detach(node.Unit);
            node.Status = SPAWN_DEAD;
            Combat_Remove(node.Unit);
            break;
        default:
            node.Status = SPAWN_DEAD;
            Kamikaze_Add(node.Unit, Target);
            break;
        }
        node.Unit = 0;
        node.Timer.Set(RegenRate);
    }
}

// game.exe 0x0068A490
void SpawnManagerClass::Set_Target(AbstractClass *target)
{
    if (target != Target)
        NewTarget = target;
}

// game.exe 0x0068A4B0
void SpawnManagerClass::Abandon(void)
{
    for (int i = 0; i < NodeCount; i++) {
        SpawnNodeStruct &node = Nodes[i];
        if (node.Status != SPAWN_PREPARING)
            continue;
        TechnoTypeClass const *type = node.Unit->Techno_Type_Class();
        if (type == 0 || !type->MissileSpawn)
            continue;
        AircraftClass *unit = node.Unit;
        Kamikaze_Add(unit, Target);
        Kamikaze_Set_Timer(2);
        Detach(unit);
    }
    Status = SPAWNMAN_IDLE;
    NewTarget = 0;
    Target = 0;
}

// game.exe 0x0068A560
void SpawnManagerClass::Detach(AbstractClass *object)
{
    if (object == 0)
        return;
    if (object == Target) {
        Target = 0;
        if (NewTarget == 0)
            Abandon();
        return;
    }
    if (object == NewTarget) {
        NewTarget = 0;
        return;
    }
    for (int i = 0; i < NodeCount; i++) {
        SpawnNodeStruct &node = Nodes[i];
        if ((AbstractClass *)node.Unit != object)
            continue;
        if (node.Unit->Strength < 1 || node.Unit->IsKamikaze || node.IsSpawnMissile) {
            node.Unit = 0;
            node.Status = SPAWN_DEAD;
            node.Timer.Set(RegenRate);
        }
        return;
    }
    if (object == (AbstractClass *)Owner) {
        Kill_Nodes();
        Abandon();
    }
}

// game.exe 0x0068A630
int SpawnManagerClass::Count_Alive(void) const
{
    int n = 0;
    for (int i = 0; i < NodeCount; i++)
        if (Nodes[i].Status != SPAWN_DEAD)
            n++;
    return n;
}

// game.exe 0x0068A650
int SpawnManagerClass::Count_Docked(void) const
{
    int n = 0;
    for (int i = 0; i < NodeCount; i++)
        if (Nodes[i].Status == SPAWN_RELOADING || Nodes[i].Status == SPAWN_IDLE)
            n++;
    return n;
}

// game.exe 0x0068A680
int SpawnManagerClass::Count_Launching(void) const
{
    int n = 0;
    for (int i = 0; i < NodeCount; i++)
        if (Nodes[i].Status == SPAWN_TAKEOFF)
            n++;
    return n;
}

void SpawnManagerClass::Return_Home(SpawnNodeStruct &node)
{
    node.Unit->Assign_Destination(Owner, true);
    node.Unit->Assign_Target(0);
    node.Unit->Queue_Mission(MISSION_MOVE, false);
    node.Status = SPAWN_RETURNING;
}

// game.exe 0x00689C90
void SpawnManagerClass::AI(void)
{
    if (UpdateTimer.Remaining() != 0)
        return;
    UpdateTimer.Set(10);

    for (int i = 0; i < NodeCount; i++) {
        SpawnNodeStruct &node = Nodes[i];
        AircraftClass *unit = node.Unit;
        switch (node.Status) {
        case SPAWN_IDLE: {
            // The ion storm test (HouseClass +0x?): no storms.
            if (Target == 0 || SpawnTimer.Remaining() != 0 || Status == SPAWNMAN_COOLDOWN)
                break;
            if (node.IsSpawnMissile && Is_Foot(Owner)) {
                LocomotionClass *loco = static_cast<FootClass *>(Owner)->Locomotor;
                if (loco != 0 && (loco->Is_Moving() || loco->Is_Moving_Now()))
                    break;
            }
            TechnoTypeClass const *otype = Owner->Techno_Type_Class();
            SpawnTimer.Set(otype != 0 && otype->MissileSpawn ? 9 : 20);
            bool burst = false;
            if (node.IsSpawnMissile) {
                WeaponStruct const *w = Owner->Get_Weapon(0);
                if (w != 0 && w->WeaponType != 0 && w->WeaponType->Burst > 1) {
                    Owner->BurstIndex = i & 1;
                    burst = true;
                }
            }
            node.Status = SPAWN_PREPARING;
            CoordStruct at = Owner->Fire_Coord(0);
            at.Z += 10;
            int dir = ((((unsigned short)Owner->PrimaryFacing.Current() >> 7) + 1) >> 1) & 0xFF;
            unit->Unlimbo(at, dir);
            if (burst)
                Owner->BurstIndex = 0;
            if (Trace_Enabled())
                RA2Log("SpawnManager: frame %d %s slot %d launches %s %ld at (%d,%d,%d) dir %d", Frame,
                       Owner->Name(), i, unit->Name(), unit->UniqueID, at.X, at.Y, at.Z, dir);
            if (node.IsSpawnMissile) {
                if (NewTarget != 0) {
                    Target = NewTarget;
                    NewTarget = 0;
                }
                unit->Assign_Destination(Target, true);
                unit->Queue_Mission(MISSION_MOVE, false);
            } else {
                unit->Assign_Destination(Adjacent_Cell(Owner->Get_Cell(), 0), true);
                unit->Queue_Mission(MISSION_MOVE, false);
            }
            break;
        }

        case SPAWN_TAKEOFF:
            if (node.Timer.Expired())
                Detach(unit);
            break;

        case SPAWN_PREPARING:
            if (node.IsSpawnMissile)
                break;
            if (NewTarget != 0) {
                Target = NewTarget;
                NewTarget = 0;
            }
            if (Target == 0) {
                Return_Home(node);
            } else {
                unit->Assign_Destination(Adjacent_Cell(Owner->Get_Cell(), 4), true);
                unit->Queue_Mission(MISSION_MOVE, false);
            }
            break;

        case SPAWN_ATTACKING:
            if (NewTarget != 0) {
                Target = NewTarget;
                NewTarget = 0;
            }
            if (unit->Ammo == 0 || Target == 0) {
                Return_Home(node);
            } else {
                unit->Assign_Target(Target);
                unit->Queue_Mission(MISSION_ATTACK, false);
            }
            break;

        case SPAWN_RETURNING:
            if (NewTarget != 0) {
                Target = NewTarget;
                NewTarget = 0;
            }
            if (unit->Ammo < 1 || Target == 0) {
                CellStruct uc = unit->Get_Cell();
                CellStruct oc = Owner->Get_Cell();
                if (uc.X == oc.X && uc.Y == oc.Y && unit->Coord.Z - Owner->Coord.Z < 20) {
                    Limbo_Spawn(unit);
                    node.Status = SPAWN_RELOADING;
                    node.Timer.Set(ReloadRate);
                } else {
                    Return_Home(node);
                }
            } else {
                node.Status = SPAWN_ATTACKING;
                unit->Assign_Target(Target);
                unit->Queue_Mission(MISSION_ATTACK, false);
            }
            break;

        case SPAWN_RELOADING:
            if (node.Timer.Expired()) {
                node.Status = SPAWN_IDLE;
                TechnoTypeClass const *type = unit->Techno_Type_Class();
                unit->Ammo = type->Ammo;
                unit->Strength = type->Strength;
            }
            break;

        case SPAWN_DEAD:
            if (node.Timer.Expired()) {
                Make_Spawn(node);
                if (Trace_Enabled())
                    RA2Log("SpawnManager: frame %d %s slot %d rebuilt %s %ld", Frame, Owner->Name(),
                           i, node.Unit->Name(), node.Unit->UniqueID);
            }
            break;

        default:
            break;
        }
    }

    switch (Status) {
    case SPAWNMAN_IDLE:
        if (NewTarget != 0) {
            Target = NewTarget;
            NewTarget = 0;
        }
        if (Target != 0) {
            if (!Owner->In_Range(Target, Owner->Select_Weapon(Target))) {
                Abandon();
                return;
            }
            Status = SPAWNMAN_LAUNCHING;
        }
        break;

    case SPAWNMAN_LAUNCHING: {
        if (Target == 0) {
            Abandon();
            return;
        }
        for (int i = 0; i < NodeCount; i++)
            if (Nodes[i].Status != SPAWN_PREPARING && Nodes[i].Status != SPAWN_DEAD)
                return;
        bool kamikaze = false;
        for (int i = 0; i < NodeCount; i++) {
            SpawnNodeStruct &node = Nodes[i];
            if (node.Status != SPAWN_PREPARING)
                continue;
            AircraftClass *unit = node.Unit;
            TechnoTypeClass const *type = unit->Techno_Type_Class();
            if (type == 0 || !type->MissileSpawn) {
                node.Status = SPAWN_ATTACKING;
                unit->Assign_Target(Target);
                unit->Queue_Mission(MISSION_ATTACK, false);
                continue;
            }
            kamikaze = true;
            Kamikaze_Add(unit, Target);
            Kamikaze_Set_Timer(2);
            if (node.IsSpawnMissile) {
                node.Status = SPAWN_TAKEOFF;
                RocketRulesStruct const &r = SpawnType == RocketRules[ROCKET_V3].Type
                                                 ? RocketRules[ROCKET_V3]
                                                 : RocketRules[ROCKET_DMISL];
                node.Timer.Set(r.PauseFrames + r.TiltFrames);
            } else {
                Detach(unit);
            }
        }
        if (kamikaze)
            Abandon();
        Status = SPAWNMAN_COOLDOWN;
        break;
    }

    case SPAWNMAN_COOLDOWN: {
        for (int i = 0; i < NodeCount; i++)
            if (Nodes[i].Status == SPAWN_ATTACKING || Nodes[i].Status == SPAWN_RETURNING)
                return;
        Status = SPAWNMAN_IDLE;
        break;
    }

    default:
        break;
    }
}
