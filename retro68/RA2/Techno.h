// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TechnoClass of game.exe 1.006 (Techno.CPP; the base of units,
// infantry, buildings and aircraft): owner, facings, sight. Techno.cpp
// holds TechnoTypeClass (Type.h) as well, as in the exe.

#ifndef RA2_TECHNO_H
#define RA2_TECHNO_H

#include "Facing.h"
#include "Radio.h"

class EventClass;  // m5.1

class TechnoClass : public RadioClass
{
public:
    // game.exe 0x006C0CD0 (the shared part of the techno constructors):
    // the owner; one Scen.Random() draw, its low 16 bits kept at +0x320.
    explicit TechnoClass(HouseClass *house);
    virtual ~TechnoClass(void);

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
    // +0x373 discovered ones; the exe checks MainWindow too); the select
    // voice (+0x310) and the trigger event 0x21 are not ported.
    virtual bool Select(void);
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
    // MEGAMISSION event into the OutList (the acknowledgement voice draws
    // from the non-critical generator; not ported). Planning mode
    // (0x00614840) is not ported.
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
    // m5.3: the targeting timer ran out (TechnoClass::AI 0x006C7AC0:
    // vtable +0x450 or the threat scan +0x344 for Move, Harvest and Guard).
    virtual void AI_Targeting(void) {}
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
    // (+0x154), 0 .. 0x1000 (mode 2: 0x700 .. 0x1000). The port's
    // default is the upper limit until the weapons are read (m5.3).
    virtual int Guard_Range(int mode) { return mode == -1 ? -1 : 0x1000; }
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
    // ==== end m5.1 ====

    HouseClass *House;          // +0x1B4 the owner
    int Group;                  // +0x1AC [Units] group (-1)
    int LastSightRange;         // +0x1F4 the sight of the last Look
    unsigned short RandomValue; // +0x320 (the constructor's draw)
    bool IsWithinUsableArea;    // +0x32D (Unlimbo: the cell is in the map's local area)
    int Veterancy;              // [Units] veterancy (VeterancyStruct at +0x150 in the exe; percent here)
    FacingClass PrimaryFacing;  // the body
    FacingClass TurretFacing;   // the turret (or the body again)
};

// The Scen.Random draws since the seed (the check mode tags every techno
// with its constructor's draw).
int Random_Draws(void);

#endif
