// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// UnitClass of game.exe 1.006 (Unit.cpp; the vehicles, 2000 bytes) and
// the unit vector.

#ifndef RA2_UNIT_H
#define RA2_UNIT_H

#include "Foot.h"
#include "Typelist.h"

class UnitTypeClass;
class CCINIClass;

class UnitClass : public FootClass
{
public:
    // game.exe 0x006FA400: a unit of `type` for `house`, in limbo, in the
    // unit vector.
    UnitClass(UnitTypeClass *type, HouseClass *house);
    virtual ~UnitClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit UnitClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    virtual RTTIType What_Am_I(void) const { return RTTI_UNIT; }
    virtual int Size_Of(void) const { return 2000; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const;
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;

    // vtable +0xD4 (game.exe 0x006FC940): FootClass::Unlimbo; the
    // visceroids draw their animation start (Random_Ranged(0, 29)).
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x194 (game.exe 0x00703040; m5.2-D: the MoveType of the
    // occupation, overlay and land tests, Unit.cpp).
    virtual MoveType Can_Enter_Cell(CellClass *cell, int facing = -1, int level = -1,
                                    CellClass *from = 0, bool flag = true);
    // vtable +0xE8 (game.exe 0x00707980): cell occupation bit 0x20.
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);
    // m5.2-D movement: vtable +0x410 (game.exe 0x007053F0), +0x174
    // (0x006FE610) and Rotation_AI (0x006FB890: the turret to the target
    // or the NavCom; Firing_AI calls it until m5.1's Unit::AI does).
    virtual void Assign_Destination(AbstractClass *target, bool flag = true);
    virtual void Per_Cell_Process(PCPType why);
    void Rotation_AI(void);
    // m5.2-D end
    // game.exe 0x00700E70 (Objdraw.cpp)
    virtual void Draw_It(Point2D const &point, Rect const &clip);

    // game.exe 0x00706AE0 (UnitClass::Read_INI, inferred name): [Units]
    // "house,type,strength,x,y,facing,mission,tag,veterancy,group,
    // onbridge,follows,autocreateno,autocreateyes".
    static void Read_INI(CCINIClass &ini);

    // ---- Phase 5 m5.1 ----
    // vtable +0x5C (game.exe 0x006FB100, partial): the AI MCV's Hunt
    // (an AI house's base unit with nothing built yet), Commence when
    // ready, FootClass::AI, Commence again. The parasite, the
    // deployed-gun and harvester parts, the crash and the sounds are not
    // ported.
    virtual void AI(void);
    // vtable +0x1E8 (game.exe 0x00707A40): not while Sticky or Rescue;
    // not while the locomotor moves (unless guarding, attacking without
    // a target, or the queue changed); the refinery-dock cases are not
    // ported.
    virtual bool Ready_To_Commence(void) const;
    // vtable +0x204 (game.exe 0x00704440): the harvester cases (not
    // ported: Harvester= is not read), an AI house's MCV queues Unload,
    // then FootClass::Mission_Guard.
    virtual int Mission_Guard(void);
#if RA2_YURI
    // Phase 9 m9.3 (Unit.cpp): gamemd.exe 0x00744100, the slave miner's
    // kick before FootClass's Area Guard; the kick itself.
    virtual int Mission_Area_Guard(void);
    bool Slave_Miner_Kick(void);
#endif
    // ---- end m5.1 ----
    // --- m5.5: vtable +0x210 (game.exe 0x00702F60): an MCV of a
    // computer house finds its deploy spot and deploys; else
    // FootClass::Mission_Hunt ---
    virtual int Mission_Hunt(void);

    UnitTypeClass *Type;        // +0x5AC
    UnitClass *FollowerCar;     // +0x5B0 [Units] follows (trains)
    int Animation;              // +0xE0 the visceroids' start frame
    int FlagHouse;              // +0x5B4 the house whose flag it carries (-1; m5.2: halves the speed)

    // --- m5.3 combat (Unit.cpp "m5.3 combat") ---
    // vtable +0x368 (0x00704C00): TechnoClass's answer, then the facing of
    // the turret (or body) against the target's direction.
    virtual int Can_Fire(AbstractClass *target, int which, bool check_range) const;
    // Firing_AI 0x006FBC90 (then Rotation_AI, m5.2-D).
    virtual void Firing_AI(void);
    // 0x006FD3A0 (the unit's death): Explosion=, DestroyAnim=, removal.
    virtual void Destroyed(TechnoClass *killer);
    // --- end m5.3 ---

    // --- m5.4 production (Unit.cpp "m5.4"): the MCV deploy ---
    // game.exe 0x00701580 (vtable +0x224, Mission_Unload; the
    // DeploysInto part; the transport unloading is not ported).
    virtual int Mission_Unload(void);
    // game.exe 0x006FDFC0 (Try_To_Deploy, inferred name): turn to the
    // deploy facing (IsDeploying), then the DeploysInto building on the
    // cell (-1, -1) from the unit's, the unit removed. True while the
    // deploy goes on or once it is done.
    bool Try_To_Deploy(void);
    // game.exe 0x00703BD0 (vtable +0x70, What_Action on an object;
    // partial): ACTION_SELF stays for a deployer whose building fits
    // (ACTION_NODEPLOY when not) and for a transport with passengers;
    // another unit's ACTION_SELF is nothing. The rest is TechnoClass's.
    virtual int What_Action(ObjectClass *object);
    virtual int What_Action(CellStruct const &cell) { return TechnoClass::What_Action(cell); }
    // game.exe 0x006FD5A0 (vtable +0x138): no order on the unit itself
    // for NOMOVE/ATTACK, else FootClass's (the port's TechnoClass).
    virtual bool Active_Click_With(int action, ObjectClass *object);
    virtual bool Active_Click_With(int action, CellStruct const &cell) { return TechnoClass::Active_Click_With(action, cell); }
    bool IsDeploying;           // +0x57C (inferred name)
    // --- end m5.4 ---

    // ---- m5.7-transport (Unit.cpp "m5.7-transport"; FootCargo.cpp) ----
    using FootClass::Scatter;
    // vtable +0x15C (game.exe 0x007072D0): not on Sleep/Sticky/Unload, not
    // with the teleport locomotor, while the body turns or (without
    // `nokidding`) while driving. An empty `threat`: a nearby cell
    // (MapClass::NearByLocation). Else away from the threat (a
    // Scen.Random draw for a target and !forced: 1 in 4 goes; then
    // Random_Ranged(0, 2) to the direction), Scatter_To_Neighbour.
    virtual void Scatter(CoordStruct const &threat, bool forced, bool nokidding);
    // The transport cases of Receive_Message (game.exe 0x006FC1F0, partial):
    // OVER_OUT, DOCKING ("may I enter?": the capacity, a transport in
    // another zone or on water drives to the passenger, then ARE_YOU_FREE
    // and COME_HERE) and CAN_LOAD; called first by Receive_Message
    // (UnitHarvest.cpp); `handled` false: not a transport case.
    RadioMessageType Transport_Receive_Message(RadioClass *from, RadioMessageType message, long &param,
                                               bool &handled);
    // game.exe 0x00701580 (Mission_Unload), the transport part
    // (Passengers= > 0): status 0 turns to the unload facing (on water an
    // amphibious transport first drives to land), 1 waits for the turret,
    // 3 puts one passenger out per call, 4 Guard.
    int Transport_Unload(void);
    // game.exe 0x00704730 (vtable +0x2D8, inferred name
    // Desired_Unload_Facing), the form without an object: the best
    // neighbour cell to unload to (free, passable for Foot, no enemy;
    // nearest the rear) into `cell` (empty when none is good) and the
    // body facing (0..7) that puts the rear there.
    int Desired_Unload_Facing(CellStruct &cell);
    int UnloadKeep;             // +0x5CC the passengers that stay (a TurretCount= type keeps one of several)
    // ---- end ----
    // --- m5.8 economy (UnitHarvest.cpp) ---
    // vtable +0x20C (game.exe 0x007025A0, Mission_Harvest): status 0 find
    // ore, 1 harvest, 2 find a refinery, 3 enter it, 4 no ore found.
    virtual int Mission_Harvest(void);
    // game.exe 0x007013A0 (inferred name Harvesting): one bale from the
    // cell each HarvesterLoadRate stage; false when nothing was taken.
    bool Harvesting(void);
    // The harvester part of Mission_Unload (0x00701580 from 0x00701BB0):
    // turn to 0x4000, dump each tiberium into the house (credits), back
    // to Harvest.
    int Mission_Unload_Harvester(void);
    // vtable +0x294 (game.exe 0x00705030).
    virtual double Tiberium_Load(void) const;
    // vtable +0x17C (game.exe 0x006FC1F0): the harvester dock cases.
    virtual RadioMessageType Receive_Message(RadioClass *from, RadioMessageType message, long &param);
    // vtable +0x414 (game.exe 0x006FD630, the harvester part).
    virtual void Enter_Idle_Mode(bool initial);
    // Mission_Guard's harvester part (0x00704445): true when it queued
    // Harvest.
    bool Guard_Harvester(void);
    bool IsHarvesting;          // +0x5BA
    bool IsUnloading;           // +0x5B9
    bool NoOreFound;            // +0x328 (status 4's first pass)
    // --- end m5.8 ---
};

// 0x0086619C (count 0x008661A8): every unit.
extern TypeList<UnitClass *> Units;

#endif
