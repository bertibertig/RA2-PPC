// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TechnoClass of game.exe 1.006 (Techno.CPP; the base of units,
// infantry, buildings and aircraft): owner, facings, sight. Techno.cpp
// holds TechnoTypeClass (Type.h) as well, as in the exe.

#ifndef RA2_TECHNO_H
#define RA2_TECHNO_H

#include "Facing.h"
#include "Radio.h"
#if RA2_YURI
#include "Audio.h"  // m9.3: the gattling sound's controller
#endif

class EventClass;        // m5.1
class BulletClass;       // m5.3
class ParticleSystemClass;  // m5.3 finishing
struct WeaponStruct;     // m5.3
class SpawnManagerClass;  // m5.7-rocket
class CaptureManagerClass;  // Phase 7 (mind control)
#if RA2_YURI
class SlaveManagerClass;  // Phase 9 m9.3 (the slave miner)
class AnimClass;
class AbstractClass;
// m9.3 (TechnoYR.cpp): `anim` is `target` (Detach's test of the ring).
bool Anim_Is(AnimClass const *anim, AbstractClass const *target);
#endif

class TechnoClass : public RadioClass
{
public:
    // game.exe 0x006C0CD0 (the shared part of the techno constructors):
    // the owner; one Scen.Random() draw, its low 16 bits kept at +0x320.
    explicit TechnoClass(HouseClass *house);
    virtual ~TechnoClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit TechnoClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    virtual HouseClass *Owner(void) const { return House; }
    virtual bool Is_Techno(void) const { return true; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const = 0;
    virtual ObjectTypeClass const *Class_Of(void) const;

    // vtable +0xD4 (game.exe 0x006C4610): ObjectClass::Unlimbo, then the
    // sight (Look), the facings (dir << 8; the turret too) and idle mode.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x418 (Look, inferred name): the owner sees the cells
    // within Sight= (Map.Sight_From); the range is kept at +0x1F4.
    virtual void Look(void);
    // vtable +0x414 (Enter_Idle_Mode, inferred name; the [Units] reader
    // calls it for computer houses): the mission at rest (Guard).
    virtual void Enter_Idle_Mode(bool initial);

    // ==== Phase 5 m5.1: logic, missions, targets, orders ====
    // The interface the other Phase 5 milestones build on. Hooks marked
    // "m5.N" are empty here and belong to that milestone.

    // vtable +0x5C (game.exe 0x006C74C0, partial): the techno's frame.
    // Ported: the target check every 16 frames (an invalid TarCom is
    // dropped), MissionClass::AI, the targeting timer's call site
    // (AI_Targeting) and the active check. The health bar ramp (+0x70),
    // the sounds, cloaking, recoil, self-healing, the damage particles,
    // the spawn manager and the flashing are not ported.
    virtual void AI(void);
    // vtable +0x28: TarCom, SuspendedTarCom, ArchiveTarget and the
    // Destination drop `target`; then RadioClass::Detach.
    virtual void Detach(AbstractClass *target, bool all);
    // vtable +0x140 (game.exe 0x006C91C0): only the player's objects (or
    // +0x373 discovered ones; the exe checks MainWindow too); the tag
    // event 0x21 springs (m5.6), then the select voice (m6.3).
    virtual bool Select(void);
    // m6.3: vtable +0x310 / +0x314 / +0x318 (game.exe 0x006D3FA0 /
    // 0x006D4000 / 0x006D4060; no class overrides them): with AllowVoice
    // one of VoiceSelect= / VoiceMove= / VoiceAttack= (audio random) as a
    // global sound, centre pan, full volume.
    void Response_Select(void);
    void Response_Move(void);
    void Response_Attack(void);
    // vtable +0x6C / +0x70 (TechnoClass 0x006CCCE0 / 0x006CC5D0, the
    // foot and building overrides; partial): Move on a cell for an own
    // foot object, Attack on an enemy object when the type has a weapon,
    // Select on an own selectable object.
    virtual int What_Action(CellStruct const &cell);
    virtual int What_Action(ObjectClass *object);
    // vtable +0x134 / +0x138 (FootClass 0x004C69F0 / 0x004C61A0, the
    // parts for Move and Attack; the port keeps them in TechnoClass so
    // that FootClass (m5.2) can take them over): the order as
    // Player_Assign_Mission. The move flash anim (Rules +0xA74) is m5.3's.
    virtual bool Active_Click_With(int action, CellStruct const &cell);
    virtual bool Active_Click_With(int action, ObjectClass *object);
    // vtable +0x320 (game.exe 0x006CC2A0): the player's order as a
    // MEGAMISSION event into the OutList, after the acknowledgement voice
    // (m6.3; audio generator). Planning mode (0x00614840) is not ported.
    virtual void Player_Assign_Mission(MissionType mission, AbstractClass *target,
                                       AbstractClass *destination, AbstractClass *follow);
    // vtable +0x31C (game.exe 0x006CC510): an event of `type` about this
    // object (IDLE, SCATTER, DEPLOY, SELL, ...) into the OutList.
    bool Queue_Event(int type);
    // vtable +0x370 (game.exe 0x006C9AF0, partial): the target. Itself
    // becomes its own cell; an object that is not active or has no
    // strength is no target. The spawn manager and +0x310 are not ported.
    virtual void Assign_Target(AbstractClass *target);
    // vtable +0x410 (TechnoClass 0x006D48E0 is empty in the exe; the foot
    // override 0x004C8030 is the NavCom, m5.2): the port's default keeps
    // it in Destination. `bool` is the exe's second argument (1 for an
    // order; Execute's IDLE passes 1 too).
    virtual void Assign_Destination(AbstractClass *target, bool = true);
    // m5.6: a cell destination (the port's cells are no AbstractClass):
    // the teams' scripts give one; m5.2 moves the object there.
    virtual void Assign_Destination_Cell(CellStruct const &cell, bool = true) { (void)cell; }
    // vtable +0x40C (TechnoClass 0x006D48D0 empty; foot 0x004C8020):
    // the object to follow (MEGAMISSION's Follow).
    virtual void Assign_Follow(AbstractClass *target) {}
    // vtable +0x430 (TechnoClass 0x006D8EB0; foot 0x004CD9C0 adds the
    // attack-move case, m5.2): the mission an event asks for.
    virtual MissionType Mission_From_Event(EventClass const &event);
    // game.exe 0x006C... (TechnoClass::SetArchiveTarget, inferred name):
    // the place to return to (+0x1B0).
    void Set_Archive_Target(AbstractClass *target) { ArchiveTarget = target; }

    // Hooks for the other milestones (empty here):
    // m5.2: the locomotor is moving (Locomotor vtable +0x80; units and
    // infantry don't commence a queued mission while moving).
    virtual bool Is_Locomotor_Moving(void) const { return false; }
    // m5.2: 0x004C8C90 (FootClass: the navigation queue cleared; Execute
    // calls it before a new MEGAMISSION).
    virtual void Clear_Navigation(void) {}
    // m5.2: IDLE's stop (the locomotor's Stop, +0x5? of +0x49C, and the
    // path cleared).
    virtual void Stop_Driver(void) {}
    // m5.2: SCATTER (vtable +0x15C with the 0x00855B60 cell, 1, 0).
    virtual void Scatter(bool forced) {}
    // ---- Phase 7 m7.4: auto-targeting (Techno.cpp "auto-targeting") ----
    // The targeting timer's part of TechnoClass::AI (game.exe 0x006C7AC0):
    // when the timer at +0x148 has run out, vtable +0x450 (FootClass
    // 0x004CDBD0: +0x4B4 == 0x1D; not ported, false) or, in Move, Harvest
    // and Guard, Should_Auto_Target, then Target_And_Estimate from the
    // object's own coordinate with THREAT_RANGE. A target found that way
    // sets +0x404. This is how every techno (buildings too) picks targets
    // of its own; Mission_Guard's vtable +0x408 does not scan (TechnoClass
    // 0x0041B440 returns 0, InfantryClass 0x00503E00 is the idle
    // animation). Was an empty m5.3 hook.
    void AI_Targeting(void);
    // game.exe 0x006D40C0 (inferred name Can_Passive_Acquire): the type's
    // CanPassiveAquire=, armed, not controlling others (+0x230), not a
    // human's engineer (vtable +0x304), a garrisonable building with
    // occupants (+0x564; not ported: no occupants), not frozen by a
    // temporal weapon (+0x208; not ported).
    bool Can_Passive_Acquire(void);
    // game.exe 0x006D4180 (inferred name Should_Auto_Target): the AI's
    // Aggressive non-Suicide team members moving; Can_Passive_Acquire;
    // without OpportunityFire= only in Guard. The BalloonHover move case
    // (+0xB1A, rocketeers on the move) is not ported.
    bool Should_Auto_Target(void);
    // game.exe 0x006D46D0 (vtable +0x344, TargetAndEstimateDamage in
    // YRpp): restarts the timer (GuardAreaTargetingDelay in Area Guard,
    // else NormalTargetingDelay, + Random_Ranged(0, 2)); an auto-acquired
    // target that can no longer be fired at (ILLEGAL, RANGE) is dropped;
    // without a target, Greatest_Threat(method & 3, coord) becomes it. The
    // DistributedFire= bookkeeping and the damage estimate (target +0x70)
    // are not ported. Answers whether there is a target now.
    bool Target_And_Estimate(CoordStruct const &coord, int method);
    // vtable +0x36C (TechnoClass 0x006C6530, Foot 0x004C8420, Infantry
    // 0x00505120, Unit 0x00706A10, Building 0x00442650), simplified: the
    // scan radius as the exe's (THREAT_RANGE 1: Guard_Range(0), else the
    // longer weapon range + 1 cell + AirRangeBonus=; THREAT_AREA 2:
    // Guard_Range(1)), the pick by Threat_Scan (the exe's
    // Evaluate_Object 0x006C5570 values are not ported). NoAutoFire= of a
    // human's techno: none.
    TechnoClass *Greatest_Threat(int method, CoordStruct const &coord);
    // The nearest enemy techno within `range` leptons of `from` (-1: the
    // whole map) this object can fire at, armed targets counted at half
    // their distance; buildings only armed ones unless `buildings` (was
    // FootClass::Threat_Scan, finishing pass (skirmish-ai)).
    TechnoClass *Threat_Scan(int range, bool buildings);
    TechnoClass *Threat_Scan(CoordStruct const &from, int range, bool buildings);
    bool Targeting_Timer_Expired(void) const;
    // +0x148 the targeting timer (CDTimerClass: start, +0x150 duration;
    // the constructor 0x006C0CD0 starts it with 45 frames).
    int TargetingStart;
    int TargetingLeft;
    // +0x3F4: the frame of the last auto-targeting scan.
    int LastTargetFrame;
    // +0x404: TarCom was picked by the auto-targeting (Assign_Target
    // 0x006C9AF0 clears it; TechnoClass::AI drops such a target in the
    // missions that must not keep one).
    // +0x404: one byte, tested for nonzero; the exe never clears it in
    // the constructor, so Windows saves hold leftover heap bytes (0x40 ...)
    // there. Kept raw so saves write back the same byte.
    unsigned char IsTargetAutoAcquired;
    // ---- end ----
    // m5.3: Mission_Attack's and Mission_Hunt's work (the default is
    // MissionClass's 450).
    virtual int Combat_Mission_Attack(void) { return 450; }
    virtual int Combat_Mission_Hunt(void) { return 450; }
    // m5.3: vtable +0x408 (TechnoClass 0x0041B440 returns 0; infantry
    // 0x00503E00): Mission_Guard's look round when there is no target.
    virtual bool Guard_Look(void) { return false; }
    // m5.3: Area Guard's scan when there is no target (0x006D40C0,
    // 0x006D9710, then vtable +0x344).
    virtual void Area_Guard_Scan(void) {}
    // m5.3: vtable +0x2F0 (game.exe 0x006D31E0): the guard range, the
    // type's GuardRange= (+0x504) or twice the longer weapon range
    // (+0x154), 0 .. 0x1000 (mode 2: 0x700 .. 0x1000). Mode 0: the
    // type's GuardRange= or 0. Finishing pass (skirmish-ai): as the exe
    // (Techno.cpp); was the upper limit for every mode.
    virtual int Guard_Range(int mode);
    // m5.4: SELL (BuildingClass vtable +0x188(-1)); DEPLOY's unload work is
    // Mission_Unload (MissionClass's 450 here).
    virtual void Sell_Back(int control) {}
    // m5.6: TeamClass::LiberateMember (a MEGAMISSION takes the object out
    // of its team).
    virtual void Liberate_From_Team(void) {}

    virtual int Mission_Attack(void) { return Combat_Mission_Attack(); }
    virtual int Mission_Hunt(void) { return Combat_Mission_Hunt(); }

    AbstractClass *TarCom;          // +0x228 the target
    AbstractClass *SuspendedTarCom; // +0x22C (Execute clears it)
    AbstractClass *ArchiveTarget;   // +0x1B0 where to return to
    AbstractClass *Destination;     // port: Assign_Destination's default (foot NavCom +0x494)
    bool IsTethered;                // +0x370 (inferred name: in radio contact with a building it belongs to)
    bool IsDiscoveredByPlayer;      // +0x373 (inferred name; Select)
    // ---- Phase 7 m7.4 (ALL05): the disguise (the spy) ----
    bool IsDisguised;               // +0x170 (vtable +0xC0 answers it, 0x0041B410)
    int DisguiseFrame;              // +0x174 the frame of the disguise
    class ObjectTypeClass *Disguise;  // +0x40C what it looks like (0: none)
    HouseClass *DisguisedAsHouse;   // +0x410 whose it looks like (0: none)
    // vtable +0x3FC (TechnoClass 0x006D8680, inferred name Disguise_As):
    // +0x170 set and +0x174 = Frame unless `target` is 0, then vtable
    // +0x428 (not ported). InfantryClass 0x005092B0 and UnitClass
    // 0x00709C70 pick the look first (the unit's is not ported).
    virtual void Disguise_As(AbstractClass *target);
    // vtable +0xC4 (TechnoClass 0x0041B420, inferred name
    // Is_Disguised_To): the object looks like someone else to `house`'s
    // eyes; the techno answers +0x170, InfantryClass 0x00509390 more.
    virtual bool Is_Disguised_To(HouseClass const *house) const { (void)house; return IsDisguised; }
    // ---- end ----
    // ==== end m5.1 ====

    HouseClass *House;          // +0x1B4 the owner
    int Group;                  // +0x1AC [Units] group (-1)
    int LastSightRange;         // +0x1F4 the sight of the last Look
    unsigned short RandomValue; // +0x320 (the constructor's draw)
    bool IsWithinUsableArea;    // +0x32D (Unlimbo: the cell is in the map's local area)
    // --- m5.7 aircraft and transports ---
    // The passengers (PassengersClass at +0xF8: the count, the first; the
    // rest are linked through ObjectClass::Next).
    struct PassengersClass {
        int NumPassengers;      // +0xF8
        class FootClass *First; // +0xFC
        // game.exe 0x00468960 (PassengersClass::Add): `foot` into limbo
        // (only it; a chain it heads comes along unchanged), its chain in
        // front of the passengers, the count recounted.
        void Add(class FootClass *foot);
        // game.exe 0x004689F0 (RemoveFirstPassenger)
        class FootClass *Remove_First(void);
    } Passengers;
    float AngleRotatedForwards; // +0x240 the forward pitch of a flying object (radians)
    bool SpawnedInAir;          // +0x32C (inferred name: an aircraft that starts at flight level)
    // --- m5.7 end ---
    // m5.3 finishing (combat): VeterancyStruct +0x118, a double: 0 rookie,
    // 1.0 veteran, 2.0 elite (0x007133A0/0x00713420); [Units] percent x
    // 0.01 (0x00713590); kills add victim cost / (own cost x VeteranRatio)
    // up to VeteranCap (0x00713360).
    double Veterancy;
    // m6.3: +0x110, the rank the AI saw last (0 elite, 1 veteran, 2
    // rookie; -1 before the first AI): a change plays the promotion.
    int LastRank;
    // m5.3 finishing (combat, Particle.h): the systems of the weapon's
    // UseFireParticles (+0x25C) and UseSparkParticles (+0x260) and the
    // damage smoke (+0x268); a system clears its pointer when it ends.
    ParticleSystemClass *FireParticleSystem;
    ParticleSystemClass *SparkParticleSystem;
    ParticleSystemClass *DamageParticleSystem;
    FacingClass PrimaryFacing;  // the body
    FacingClass TurretFacing;   // the turret (or the body again)

    // --- m5.3 combat (Techno.cpp "m5.3 combat"; Combat.h) ---
    // vtable +0x39C (0x006D8540): the weapon slot (the elite ones when
    // elite and set); 0 for -1.
    virtual WeaponStruct const *Get_Weapon(int which) const;
    // vtable +0x2B8 (0x006C1380): primary (0) or secondary (1) against
    // `target` (the Verses of their warheads against its armor).
    virtual int Select_Weapon(AbstractClass *target) const;
    // vtable +0x154 (0x006CD810): the weapon's Range= (leptons).
    virtual int Weapon_Range(int which) const;
    // vtable +0x350 (0x006C50A0 -> 0x006C4BB0, IsCloseEnough): `target`
    // within the weapon's range (MinimumRange, the arc for Arcing shots,
    // the foundation for buildings, the elevation bonus).
    virtual bool In_Range(AbstractClass *target, int which) const;
    // vtable +0x368 (0x006C9260, GetFireError): why the weapon cannot fire
    // at `target` now (FireErrorType, Combat.h).
    virtual int Can_Fire(AbstractClass *target, int which, bool check_range) const;
    // vtable +0x2EC (0x006C9C00): the frames until the next shot (the
    // Burst delays, ROF with Scen.Random_Ranged(0, 2)).
    virtual int Get_ROF(int which);
    // vtable +0xAC (0x006C1830, the fire coordinate): the FLH of the
    // weapon turned by the turret (or body) facing, from the render
    // coordinate.
    virtual CoordStruct Fire_Coord(int which) const;
    // vtable +0x288: the facing the weapon points along (units: the
    // turret, else the body). vtable +0x2DC: the facing a shot leaves at.
    virtual short Weapon_Facing(void) const;
    virtual short Firing_Facing(void) const { return Weapon_Facing(); }
    // vtable +0x374 (0x006CA890, Fire): one shot at `target`; the bullet
    // or 0.
    virtual BulletClass *Fire_At(AbstractClass *target, int which);
    // vtable +0x370 (SetTarCom, 0x006C9AF0): Assign_Target in the m5.1
    // block above.
    // The per-frame firing of the object's class (Unit Firing_AI
    // 0x006FBC90 + Rotation_AI 0x006FB890, Infantry 0x00507530, Building
    // Mission_Attack 0x00446920's firing part); m5.1's AI and missions
    // call Combat_AI.
    virtual void Firing_AI(void) {}
    // TechnoClass::AI 0x006C74C0's combat part (the target check every
    // 16 frames, the range check), then Firing_AI.
    void Combat_AI(void);
    // vtable +0x360 (Destroyed): the class's death (anims, removal).
    virtual void Destroyed(TechnoClass *killer) {}
    // ---- campaign pass: vtable +0xDC, the tag events of a death ----
    // TechnoClass 0x006CED90 / UnitClass 0x00707ED0 (partial: the tag
    // events; the kill score is Score_Record_Kill's).
    virtual void Record_The_Kill(TechnoClass *source);
    // ---- end ----
    // ---- campaign pass 2: vtable +0x378 (TechnoClass 0x006CD940,
    // BuildingClass 0x00444660; inferred name Set_Owner): the object
    // changes hands (trigger action 14, capture). False when `house`
    // owns it already. Partial, see Techno.cpp.
    virtual bool Set_Owner(HouseClass *house, bool announce);
    // ---- end ----
    virtual int Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                            TechnoClass *source, bool forced, bool no_escape);
    // (The target's Detach is the m5.1 block's Detach(target, all).)
    // 0x007133A0 / 0x00713420 (VeterancyStruct: 1.0 <= v < 2.0 veteran,
    // v >= 2.0 elite).
    bool Is_Veteran(void) const { return Veterancy >= 1.0 && Veterancy < 2.0; }
    bool Is_Elite(void) const { return Veterancy >= 2.0; }
    // m5.3 finishing: the test the exe inlines everywhere: a veteran has
    // the type's VeteranAbilities, an elite those and its EliteAbilities.
    bool Has_Ability(int ability) const;
    // 0x00713360 (VeterancyStruct::Add): + victim / (own x VeteranRatio),
    // at most VeteranCap.
    void Add_Experience(int own_cost, int victim_cost);
    // 0x005D2730 (DirTo, inferred name): the facing from this object's
    // centre to `target`'s.
    short Direction_To(AbstractClass *target) const;

    // (TarCom +0x228 is in the m5.1 block above.)
    int ROFTimerStart;         // +0x244 the ROF timer (CDTimerClass)
    int ROFTimerLeft;           // +0x24C
    int LastROF;                // +0x250
    int Ammo;                   // +0x254 (-1 unlimited)
    int BurstIndex;             // +0x310
    double ArmorBias;           // +0x120 (1.0)
    double FirepowerBias;       // +0x128 (1.0)
    int ROF_Left(void) const;
    // --- end m5.3 ---

    // ---- m5.7-rocket ----
    // +0x238: the spawn manager of a type with Spawns= (V3, Dreadnought;
    // TechnoClass::Init 0x006C1C50 makes it, SpawnManager.cpp).
    SpawnManagerClass *SpawnManager;
    // +0x23C: the launcher of a spawned object (its veterancy chooses the
    // rocket's elite warhead; Detach clears it).
    TechnoClass *SpawnOwner;
    // game.exe 0x006C1C50 (TechnoClass::Init, the spawn part): the spawn
    // manager when the type has Spawns= (the derived constructors call it
    // after the house tracking).
    void Init_Spawn_Manager(void);
    // ---- Phase 7: mind control (CaptureManager.h) ----
    // +0x230: the capture manager of a techno whose primary weapon's
    // warhead has MindControl= (TechnoClass::Init 0x006C1C50).
    CaptureManagerClass *CaptureManager;
    // +0x234: the controller of a mind-controlled techno (0 when free).
    TechnoClass *MindControlledBy;
    // game.exe 0x006C1C50 (the capture part of TechnoClass::Init): the
    // manager when Get_Weapon(0)'s warhead has MindControl= (+0x153).
    void Init_Capture_Manager(void);
    // ---- end ----
#if RA2_YURI
    // ---- Phase 9 m9.3: the slave miner (SlaveManager.h) ----
    // +0x2D8: the slave manager of a type with Enslaves= (SMIN, YAREFN;
    // gamemd.exe TechnoClass::Init 0x006F3F40 makes it).
    SlaveManagerClass *SlaveManager;
    // +0x2DC: a slave's master (0 when free).
    TechnoClass *SlaveOwner;
    // gamemd.exe 0x006F3F40 (the slave part of TechnoClass::Init): the
    // manager when the type has Enslaves= (SlaveManager.cpp).
    void Init_Slave_Manager(void);
    // ---- end ----
#endif
    // ---- m5.7-teleport ----
    // The chrono state (TeleportLocomotion.cpp; facts from YRpp's
    // TechnoClass layout, behaviour from game.exe). vtable +0x1BC / +0x1C0
    // (Is_Being_Warped_Out / Is_Warping_Out) return the two bytes.
    bool BeingWarpedOut;        // +0x204 a chrono weapon or the chronosphere holds it
    bool WarpingOut;            // +0x205 a teleport's frozen time after the jump
    bool IsImmobilized;         // +0x210 (chrono legionnaire victim, chronosphere)
    int ChronoState;            // +0x214 the chronosphere's state handed to the locomotor (inferred)
    int ChronoLockRemaining;    // +0x218
    CoordStruct ChronoDestCoords;  // +0x21C the chronosphere's target
    // ---- end ----
    // --- m5.8 economy (UnitHarvest.cpp; docs/findings.md "Economy ...
    // (m5.8)") ---
    // StorageClass at +0x294: the bales per tiberium (4 floats).
    float Storage[4];
    // game.exe 0x0069AE10 (GetTotalAmount): the sum, truncated after
    // every addition.
    int Storage_Total(void) const;
    // game.exe 0x0069AE50 (AddAmount) / 0x0069AE70 (RemoveAmount: at most
    // what is there; the amount removed) / 0x0069AFE0 (the first
    // non-empty index, -1).
    void Storage_Add(float amount, int index);
    float Storage_Remove(float amount, int index);
    int Storage_First(void) const;
    // vtable +0x294 (Unit 0x00705030, Tiberium_Load): the fill ratio;
    // 0 for the rest.
    virtual double Tiberium_Load(void) const { return 0.0; }
    // The exe's ObjectClass StageClass (+0xE0 stage, +0xE4 timer start,
    // +0xEC timer length, +0xF0 rate, +0xF4 step) as the harvester and
    // the refinery dock use it; TechnoClass::AI steps it for non-buildings
    // after the mission (0x006C7E40).
    int HarvStage;
    int HarvStageStart;
    int HarvStageLength;
    int HarvStageRate;
    void Set_Harv_Stage_Rate(int rate);
    void Harv_Stage_AI(void);
    // vtable +0x17C: TechnoClass::Receive_Message (game.exe 0x006C2590,
    // the tether, OVER_OUT and unload cases).
    virtual RadioMessageType Receive_Message(RadioClass *from, RadioMessageType message, long &param);
    // --- end m5.8 ---
    // --- m5.9 the iron curtain (Super.cpp) ---
    struct IronCurtainStruct {
        IronCurtainStruct(void) : Start(-1), Left(0), State(0) {}
        int Start;              // +0x154 (CDTimerClass start, -1 stopped)
        int Left;               // +0x15C
        int State;              // +0x16C (the curtain's fade state; not drawn yet)
    } IronCurtain;
    // --- end m5.9 ---
#if RA2_YURI
    // ---- Phase 9 m9.3: gamemd.exe's additions (TechnoYR.cpp; the
    // offsets are gamemd.exe's TechnoClass) ----
    // The constructors' part (both constructors call it).
    void Init_YR(void);
    int LastFireFrame;          // +0x120 Fire (0x006FDD50) sets it to Frame
    // Gattling (IsGattling=): the stage (weapons stage*2 and stage*2+1)
    // and the spin value that RateUp/RateDown move.
    int CurrentGattlingStage;   // +0x140
    int GattlingValue;          // +0x144
    AudioController GattlingAudio;  // +0x4A4 the stage's looping Report
    bool GattlingAudioPlayed;   // +0x4B8
    int GattlingFrame;          // port: the frame of the building's last rate change (+0xC4)
    // game.exe 0x0070DE70 / 0x0070E000 (inferred names Gattling_Rate_Up /
    // Gattling_Rate_Down): `count` frames of firing / of rest.
    void Gattling_Rate_Up(int count);
    void Gattling_Rate_Down(int count);
    // The building's rest decay of BuildingClass::AI (0x0043FEE3).
    void Gattling_Building_Decay(void);
    // The building missions' count (+0xC4: the frames since the last
    // change; port: from GattlingFrame).
    int Gattling_Mission_Count(void);
    // ---- mind control (CaptureManager.cpp) ----
    class AnimClass *MindControlRingAnim;  // +0x2C8 the ring over a victim
    // ---- the grinder (Grinding=) ----
    // gamemd.exe FootClass vtable +0x33C (0x004DFA70): to the house's
    // nearest grinder, mission Eaten. False for a building or without one.
    bool Go_To_Grinder(void);
    // gamemd.exe TechnoClass vtable +0x2BC (0x0070ADA0, the type's
    // vtable +0xB8 0x00711F60 with the house): what the grinder pays.
    int Grinder_Refund(void) const;
    // ---- end m9.3 ----
#endif
};


// The Scen.Random draws since the seed (the check mode tags every techno
// with its constructor's draw).
int Random_Draws(void);

// m5.3: a dying techno's Explosion= and DestroyAnim= anims (one
// Scen.Random() each, Techno.cpp).
void Techno_Death_Anims(TechnoClass *techno);

// game.exe 0x006D7C80 (TeleportLocomotion.cpp): every techno targeting
// `object` drops it and goes back to its suspended mission.
void Technos_Lose_Target(AbstractClass *object);

// m6.3: game.exe 0x004F52B0 (HouseClass::IsControlledByCurrentPlayer),
// the check of the player's voices (Techno.cpp).
bool Techno_Is_Players(HouseClass const *house);

#endif
