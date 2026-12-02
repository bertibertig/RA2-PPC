// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass of game.exe 1.006 (Foot.cpp, 0x004C2930..0x004CDEB0; the
// moving technos: units, infantry, aircraft; vtable 0x007A12A0). The
// movement itself is the locomotor's (Locomotion.h: the COM object of the
// type's Locomotor= CLSID, at +0x564); FootClass keeps the destination
// (NavCom), the path (PathDirections, filled by the path finder,
// AStar.cpp via UpdatePathfinding), the path and blockage timers and the
// per-cell processing.
//
// m5.2 (movement). The logic loop, the mission state machine and the
// events are m5.1's (Logic.cpp, Mission.cpp, Event.cpp): LogicClass::AI
// runs Unit/InfantryClass::AI, which call FootClass::AI (TechnoClass::AI,
// then the locomotor's Process, then the class's firing); MissionClass::AI
// dispatches Mission_Move (+0x214); MISSION_QMOVE goes to Mission_Sleep
// in 1.006. The player's move order arrives as a MEGAMISSION event
// (Event.cpp) that calls Assign_Destination.

#ifndef RA2_FOOT_H
#define RA2_FOOT_H

#include "Techno.h"
#include "Audio.h"  // m6.3
#include "Ftimer.h"
#include "Typelist.h"

class LocomotionClass;
class CellClass;
class BuildingClass;      // m5.8
class BuildingTypeClass;  // m5.8

// Per_Cell_Process (vtable +0x174) reasons.
enum PCPType {
    PCP_ROTATION = 0,   // turned in place
    PCP_DURING = 1,     // inside the cell
    PCP_END = 2         // reached the cell's centre
};

// PathDirections: 0..7 FacingType (0 north = -Y, clockwise), 8 a tube,
// -1 the end.
enum {
    PATH_LENGTH = 24,
    PATH_END = -1,
    PATH_TUBE = 8
};

class FootClass : public TechnoClass
{
public:
    // game.exe 0x004C2930 (the foot part of the constructors).
    explicit FootClass(HouseClass *house);
    // m5.6: out of its team (the exe's AnnounceExpiredPointer). The
    // derived destructors call Leave_Teams while their vtable still
    // answers Techno_Type_Class.
    virtual ~FootClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit FootClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----
    void Leave_Teams(void);

    // vtable +0xD4 (game.exe 0x004C5E40): TechnoClass::Unlimbo, then the
    // locomotor's Unlimbo, LastMapCoords and the neighbour cells' +0x122
    // counters.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x74 (game.exe 0x004CA130): the locomotor's layer.
    virtual LayerType In_Which_Layer(void) const;
    // vtable +0x11C (game.exe 0x004C2E60): MARK_CHANGE does nothing for a
    // foot; else TechnoClass's (ObjectClass::Mark 0x005D4160).
    virtual bool Mark(MarkType mark);
    // vtable +0xBC (game.exe 0x0041B470): MarksOccupation (+0x5A0).
    virtual bool Occupation_Marking(void) const;
    // vtable +0x194 (game.exe 0x004C86E0): the locomotor's answer when
    // `flag`, else MOVE_OK. Units and infantry override it.
    virtual MoveType Can_Enter_Cell(CellClass *cell, int facing = -1, int level = -1,
                                    CellClass *from = 0, bool flag = true);
    // vtable +0x198 (game.exe 0x004C8730, inferred name Check_Level): the
    // level/bridge test of Can_Enter_Cell. `level` (the mover's level, -1
    // none) may become a bridge deck's level; `alt` is set when the step
    // goes down four levels onto a deck.
    virtual MoveType Check_Level(CellClass *cell, int facing, int &level, bool &alt, CellClass *from);
    // vtable +0x19C (game.exe 0x004CA160): the coordinate (Mark up/down
    // around it while the object is down).
    virtual void Set_Coord(CoordStruct const &coord);

    // vtable +0x5C (game.exe 0x004C8FF0, partial): TechnoClass::AI, then
    // the movement (Movement_AI), then the class's firing (Combat_AI;
    // Unit::AI 0x006FB100 and Infantry::AI 0x00502D20 fire after
    // FootClass::AI).
    virtual void AI(void);
    // vtable +0x28: NavCom too.
    virtual void Detach(AbstractClass *target, bool all);
    // vtable +0x410 Assign_Destination (game.exe 0x004C8030; declared in
    // TechnoClass by m5.1). TechnoClass::Destination mirrors NavCom.
    virtual void Assign_Destination(AbstractClass *target, bool flag = true);
    // m5.6's cell destination: the cell object (cells are AbstractClass).
    virtual void Assign_Destination_Cell(CellStruct const &cell, bool flag = true);
    // m5.1 hooks: the locomotor's Is_Moving (ILocomotion +0x80);
    // 0x004C8C90 (the destination queue +0x49C cleared).
    virtual bool Is_Locomotor_Moving(void) const;
    virtual void Clear_Navigation(void);
    // vtable +0x174 Per_Cell_Process (game.exe 0x004C7220).
    virtual void Per_Cell_Process(PCPType why);
    // ---- campaign pass: 0x004B65C0's MEGAMISSION (a foot with a team,
    // any mission but UNLOAD) calls TeamClass::Liberate_Member(this, -1,
    // 1): an order of the player takes the object out of its team.
    virtual void Liberate_From_Team(void);
    // ---- end ----
    // vtable +0x4BC (game.exe 0x004C9B10, inferred name Current_Speed):
    // the current maximum speed in leptons per frame (track units).
    virtual int Current_Speed(void);
    // vtable +0x4C8 (game.exe 0x004C2DF0, Set_Speed): SpeedPercentage,
    // clamped to 0..1.
    virtual void Set_Speed(double percentage);
    // vtable +0x4B8 (Overrun_Square, Unit 0x00705160): crush what stands
    // in the cell; nothing for a foot.
    virtual void Overrun_Square(CellStruct const &cell, bool threaten) {}
    // vtable +0x27C (Unit 0x00707950: can move now); true.
    virtual bool Is_Allowed_To_Move(void) { return true; }
    // vtable +0x2AC (game.exe 0x004C2EF0, inferred name
    // Is_Destination_Reachable): the zone test of a destination.
    virtual bool Is_Destination_Reachable(CoordStruct const &coord);
    // vtable +0x48C (game.exe 0x004C4B60, inferred name Stop_Driver):
    // the locomotor stops.
    virtual void Stop_Driver(void);

    // MissionClass +0x214 Mission_Move (game.exe 0x004C38D0): the delay
    // to the next call. (Mission_Guard is m5.1's, below.)
    virtual int Mission_Move(void);

    // m5.2-W: the callbacks WalkLocomotionClass (and the other ground
    // locomotors) make on the foot; Foot's are empty (0x004CA330,
    // 0x004CA340, 0x0041B480), InfantryClass overrides them.
    // vtable +0x4CC: a step is blocked or waits for its path (Infantry
    // 0x00508730: the walk sequence ends).
    virtual void Walk_Blocked(void) {}
    // vtable +0x4D0: the locomotor stopped (Infantry 0x00508750: a
    // deferred deploy).
    virtual void Walk_Stopped(void) {}
    // vtable +0x480 (Foot 0x004CA880, Infantry 0x005089D0): no path found
    // although the destination is reachable (a hunting foot retargets;
    // not ported).
    virtual void Path_Failed(void) {}
    // vtable +0x484 (Foot 0x0041B480 false, Infantry 0x00508AB0: jumpjet
    // infantry): true stops the locomotor's frame after a new path.
    virtual bool Path_Found(void) { return false; }
    // The class's per-frame AI around the locomotor's Process:
    // Pre_Movement_AI is TechnoClass::AI's part
    // before it (the infantry stage clock), Post_Movement_AI the class AI
    // after FootClass::AI (Infantry 0x005078B0, 0x00507B90).
    virtual void Pre_Movement_AI(void) {}
    virtual void Post_Movement_AI(void) {}
    // m5.2-W end

    // ---- m5.7-teleport ----
    // The warp part at the head of Unit::AI (game.exe 0x006FB100) and
    // Infantry::AI (0x00502D20): every 24 frames of a warp a
    // ChronoSparkle1 anim; while warping out (a teleport's frozen time) or
    // held by a chrono weapon the locomotor's Process runs here. True when
    // the class AI stops (the object went away, or a chrono weapon holds
    // it: Infantry drops its target and destination).
    bool Chrono_Warp_AI(void);
    // ---- end ----

    // The movement part of FootClass::AI (game.exe 0x004C8FF0, after
    // TechnoClass::AI): the locomotor's Process and the stage clock.
    void Movement_AI(void);
    // Port: the RA2_MOVE_TRACE line of this frame (Foot.cpp).
    void Move_Trace(void);
    // The movement part of FootClass::Limbo (game.exe 0x004C9BD0; the
    // port has no Limbo chain yet, Combat_Remove calls it): the
    // neighbour cells' +0x122 counters around LastMapCoords, the
    // locomotor stopped.
    void Limbo_Movement(void);
    // game.exe 0x004CD9B0 (AbortMotion): the locomotor stops, NavCom and
    // +0x490 cleared.
    void Abort_Motion(void);

    // The path (FootPath.cpp; Foot.cpp in the exe):
    // game.exe 0x004C3000 (UpdatePathfinding): a path to `dest` into
    // PathDirections, keeping its first `keep` entries; `mode` for the
    // path finder. False when there is none (then the failure handling:
    // PathDelayTimer, Assign_Destination(0), the idle mission).
    bool Update_Pathfinding(CellStruct dest, int keep, int mode);
    // game.exe 0x004BB350 (FootClass::FindPath, inferred): the path
    // finder from the object's cell to `dest`.
    struct PathType *Find_Path(CellStruct dest, int *buffer, int maxsteps, int unused, int keep,
                               int mode);

    LocomotionClass *Locomotor;     // +0x564 (an ILocomotion* in the exe)

    int PlanningPathIdx;            // +0x418 (-1)
    CellStruct WaypointNearbyDelta; // +0x41C
    CellStruct WaypointCell;        // +0x420
    double ThreatAvoidanceCoefficient;  // +0x428 (Unlimbo: the type's)
    int WalkedFramesSoFar;          // +0x430 the animation stage clock
    bool IsMoveSoundPlaying;        // +0x434
    int MoveSoundDelay;             // +0x438
    CellStruct CurrentMapCoords;    // +0x450 (the cell the locomotor heads for)
    CellStruct LastMapCoords;       // +0x454 the cell counted in the neighbours' +0x122
    CellStruct LastFlightMapCoords; // +0x458
    CoordStruct TubeCoord;          // +0x45C
    double SpeedPercentage;         // +0x468 (0)
    double SpeedMultiplier;         // +0x470 (1)
    TypeList<AbstractClass *> NavQueue;          // +0x478
    AbstractClass *Unknown490;      // +0x490 (cleared by Assign_Destination)
    AbstractClass *NavCom;          // +0x494 the destination (a cell or an object)
    AbstractClass *LastDestination; // +0x498
    TypeList<AbstractClass *> DestinationQueue;  // +0x49C (bridges, trains)
    int PathDirections[PATH_LENGTH];  // +0x4D0
    CDTimerClass PathDelayTimer;    // +0x530
    int PathWaitTimes;              // +0x53C (10)
    CDTimerClass Timer540;          // +0x540
    CDTimerClass SightTimer;        // +0x54C
    CDTimerClass BlockagePathTimer; // +0x558
    CoordStruct Coord568;           // +0x568
    signed char TubeIndex;          // +0x574 (-1)
    signed char TubeFaceIndex;      // +0x575
    signed char WaypointIndex;      // +0x576
    bool ShouldScatter;             // +0x577
    bool IsScanLimited;             // +0x578
    bool IsInitiated;               // +0x579
    bool ShouldScan;                // +0x57A
    // ---- m6.3: the move sound (0x004C93F7..0x004C9770) ----
    AudioController MoveSoundController;  // +0x43C
    // One frame of it (FootClass::AI).
    void Move_Sound_AI(void);
    // ---- m6.3 end ----
    bool IsDeploying;               // +0x57B
    bool Unknown57C;                // +0x57C
    bool IsFiring;                  // +0x57D
    bool Unknown57E;                // +0x57E
    bool SkipNextMoveTo;            // +0x598 (Assign_Destination swallows one Move_To)
    bool TurretRotating;            // +0x599 (Unit Rotation_AI latch)
    bool Unknown59A;                // +0x59A
    bool Unknown59C;                // +0x59C
    bool InIdleMode;                // +0x59D (Enter_Idle_Mode re-entry lock)
    bool Unknown59E;                // +0x59E
    bool IsCrushing;                // +0x59F
    bool MarksOccupation;           // +0x5A0 (1)
    bool IsWaitingBlockagePath;     // +0x5A1

    // Techno/Object fields the movement reads (m5.2 block; the exe's
    // offsets).
    bool IsSinking;                 // Techno +0x325
    // m5.7: IsFallingDown (+0x7A) moved to ObjectClass (Spawn_Parachuted).
    CDTimerClass GuardScanTimer;    // Techno +0x244 (Unit Per_Cell_Process: the guard re-scan delay)
    bool WasNavigating;             // port: the "Move: ... arrived" log line (FootClass::AI)
    int ArrivalFrame;               // port: RA2_MOVE_TRACE keeps tracing two frames after it

    // ---- Phase 5 m5.1 (FootMission.cpp; the rest of Foot.cpp is m5.2's) ----
    // vtable +0x204 (game.exe 0x004C4660): Guard. Without a target the
    // look round (Guard_Look; the gate-cell scan for a weapon with a
    // +0x155 projectile is not ported); AI infantry with a sabotage
    // ability next to an enemy building queue Sabotage (not ported: no
    // such type flags yet). The answer: the +0x244 timer's remainder
    // while it runs, else Normal_Delay + Random_Ranged(0, 2) (a
    // Scen.Random draw), 0 for a type with +0x5CF and +0x3B8 > 0.
    virtual int Mission_Guard(void);
    // vtable +0x208 (game.exe 0x004C5900): Area Guard. A harvester goes
    // to Harvest; without an archive target and a queued mission the
    // own cell becomes the archive; a target too far from it is dropped
    // (Area_Guard_Scan, Guard_Look); the answer Normal_Delay (twice for
    // aircraft) + Random_Ranged(1, 5). The team waypoint branch (AI with
    // +0x4AC > 0) and the gate scan are not ported.
    virtual int Mission_Area_Guard(void);
    // ---- end m5.1 ----

    // ---- finishing pass (skirmish-ai, FootMission.cpp) ----
    // TechnoClass vtable +0x36C (Greatest_Threat) / +0x344 (the threat
    // scan), simplified: the enemy techno within `range` leptons (-1: the
    // whole map) this object can fire at, the nearest first with armed
    // targets counted at half their distance; buildings only when
    // `buildings`. The exe's threat values (ThreatPosed, cost, the zone
    // test) are not ported.
    TechnoClass *Threat_Scan(int range, bool buildings);
    // vtable +0x408 / Area Guard's scan: a threat within the guard range
    // becomes the target (Combat_AI fires when it is in range).
    virtual bool Guard_Look(void);
    virtual void Area_Guard_Scan(void);
    // vtable +0x1F8 (Attack): drive towards the target until a weapon
    // reaches it, then stop and let Combat_AI fire; no target: idle.
    virtual int Combat_Mission_Attack(void);
    // vtable +0x210 (game.exe 0x004C48E0, Hunt): without a target the
    // greatest threat on the map (Threat_Scan), then Attack; none: the
    // look round. Normal_Delay + Random_Ranged(0, 2).
    virtual int Combat_Mission_Hunt(void);
    // ---- end ----

    // ---- m5.7-jumpjet ----
    // Techno +0x37D (inferred name IsCrashing): set by the crash (vtable
    // +0x380, FootClass 0x004CD4B0, from the death of a flying object;
    // not ported, m5.3's death path must set it); the jumpjet locomotor
    // then drops the object (State 5).
    bool IsCrashing;
    // The radio message 0x117C (RadioClass vtable slot 0 on +0x08) the
    // jumpjet locomotor sends when a crashing object reached the ground
    // (game.exe 0x00530940). UnitClass 0x00709890 answers with
    // Set_Height(0) and the explosion or the death weapon; not ported:
    // the owner of the death path (m5.3) provides it. The default logs once.
    virtual void Jumpjet_Crash_Landed(void);
    // ---- end ----

    // ---- m5.7-transport ----
    // Transports, passengers and Scatter (FootCargo.cpp; the class parts
    // in the "m5.7-transport" blocks of Unit.cpp and Infantry.cpp).
    // vtable +0x228 (game.exe 0x004C7E10, Mission_Enter): ask radio
    // contact 0 (else the ArchiveTarget techno) "may I enter?" (DOCKING);
    // NEGATIVE ends the contact and the mission (idle). Without either the
    // queued enter target (Queue_Up_To_Enter_AI) or idle. Answer:
    // Normal_Delay + Random_Ranged(0, 2).
    virtual int Mission_Enter(void);
    // vtable +0x17C (game.exe 0x004C7B30): ENTERING, COME_HERE (move to the
    // transport, IN_PLACE when already in its cell), ARE_YOU_FREE,
    // RUN_AWAY, REPAIR; the building case 0x23 is not ported. The rest is
    // TechnoClass's (UnitHarvest.cpp, m5.8, holds the definition).
    virtual RadioMessageType Receive_Message(RadioClass *from, RadioMessageType message, long &param);
    // m5.1's SCATTER hook (Event.cpp): vtable +0x15C with the empty
    // coordinate (0x00855B60), `forced`, not "no kidding".
    virtual void Scatter(bool forced);
    // vtable +0x15C (Scatter; Unit 0x007072D0, Infantry 0x00504120):
    // move a cell away from `threat` (empty: from the own position).
    virtual void Scatter(CoordStruct const &threat, bool forced, bool nokidding) {}
    // The neighbour-cell search both Scatter versions have inline: from
    // direction `start` the first of the eight neighbours of the
    // head-to cell that is in the usable area, enterable
    // (Can_Enter_Cell MOVE_OK) and shown on screen in front (0x006A6A50)
    // without a bridge; else the first enterable one. Then Queue_Mission
    // (MOVE) and the destination. False when there is none.
    bool Scatter_To_Neighbour(int start);
    // game.exe 0x004CCE80 (inferred name Add_Passenger): `foot` into the
    // passengers (PassengersClass::Add); the EnterTransportSound and the
    // gunner's weapon change (vtable +0x460) are not ported.
    void Add_Passenger(FootClass *foot);
    // game.exe 0x004CCFC0 (inferred name Remove_First_Passenger): the
    // first passenger out of the list; LeaveTransportSound and the
    // gunner's weapon reset (vtable +0x464) are not ported.
    FootClass *Remove_First_Passenger(void);
    // game.exe 0x006D8080 (TechnoClass; inferred name): with a queued
    // enter target (+0x3F8) move to a cell near it (Queue_Mission MOVE);
    // true then. A target that left the map is dropped.
    bool Queue_Up_To_Enter_AI(void);
    // game.exe 0x006D7F70 (TechnoClass; inferred name): FootClass::AI asks
    // the queued enter target HELLO and CAN_LOAD each frame; with both
    // ROGER the passenger queues Enter towards it.
    bool Enter_Queue_AI(void);
    // game.exe 0x004CC4B0 (vtable +0xB8, inferred name Is_On_Bridge):
    // outside a tube ObjectClass 0x005D52F0 (OnBridge, corrected by the
    // floor heights of the own and the `docker` destination coordinate).
    bool Is_On_Bridge(TechnoClass const *docker) const;
    // game.exe 0x005D47D0 (ObjectClass::GetCellLevel): the cell's level,
    // 4 more on a bridge.
    int Cell_Level(void) const;
    // game.exe 0x006C12D0 (TechnoClass vtable +0x26C, inferred name
    // Is_Able_To_Move_On_Mission): the mission is not Sleep, Sticky or
    // Unload and the type is no train.
    bool Can_Move_On_Mission(void) const;
    // The FootClass vtable +0x4C coordinate (0x004CA6F0, Destination_Coord):
    // the locomotor's head-to coordinate, else the centre (no tubes).
    CoordStruct Head_To_Coord(void) const;
    // TechnoClass vtable +0x114 (game.exe 0x006C2520, inferred name):
    // a computer house's object forgets that the player saw it
    // (IsDiscoveredByPlayer) when it goes into a transport.
    void Clear_Discovered(void);
    TechnoClass *QueueUpToEnter;    // Techno +0x3F8 (inferred name): the transport to enter once it is free
    // ---- end ----

    bool AutocreateNo;          // +0x379 [Units]/[Infantry]/[Aircraft] AutocreateNo
    bool AutocreateYes;         // +0x37A

    // --- m5.8 economy (UnitHarvest.cpp) ---
    // Receive_Message (vtable +0x17C, 0x004C7B30: the move-here,
    // need-to-move and run-away cases, the rest TechnoClass's; defined in
    // UnitHarvest.cpp) and Mission_Enter (vtable +0x228, 0x004C7E10;
    // FootCargo.cpp) are declared in the m5.7-transport block above.
    // game.exe 0x004CB6D0 (inferred name Can_Harvest_Cell): on the map,
    // not shrouded for the player's campaign units, same zone, Tiberium
    // land, enterable.
    bool Can_Harvest_Cell(CellStruct const &cell);
    // game.exe 0x004CB8F0 (inferred name Search_For_Tiberium): the own
    // cell when it is Tiberium, else the richest harvestable cell of the
    // first ring (1 .. radius-1) that has one; No_Cell() for none.
    CellStruct Search_For_Tiberium(int radius);
    // game.exe 0x004CB830 (inferred name Goto_Tiberium): true when the
    // object stands on the cell found; else it heads there (false).
    bool Goto_Tiberium(int radius);
    // vtable +0x4AC (game.exe 0x004CD920, Find_Docking_Bay): the nearest
    // building of the dock types that answers CAN_LOAD (a primary one
    // wins); `ignore_busy` (+0x4B0's third argument) also takes one whose
    // radio is busy.
    BuildingClass *Find_Docking_Bay(TypeList<BuildingTypeClass *> const &types, bool ignore_busy);
    // vtable +0x4B0 (game.exe 0x004CD760): the same for one type.
    BuildingClass *Find_Docking_Bay_Of(BuildingTypeClass const *type, bool ignore_busy, int &best);
    // --- end m5.8 ---
};

// 0x00865F38: every foot object.
extern TypeList<FootClass *> Foots;

// Phase 5 finishing (combat): Start_Of_Move's attack on the enemy object
// or wall in the next cell (Drive and Walk, MOVE_DESTROYABLE on the
// second pass; Foot.cpp).
void Foot_Attack_Obstacle(FootClass *foot, class CellClass *cell);

#endif
