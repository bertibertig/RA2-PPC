// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MissionClass of game.exe 1.006 (Mission.cpp; between ObjectClass and
// RadioClass): the object's current, suspended and queued mission and
// the mission state machine (Phase 5 m5.1): AI runs the handler of the
// current mission whenever its timer has run out and restarts the timer
// with the handler's answer (the frames until the next call).
// MissionControlClass (the rules' [<mission name>] sections) is in
// Mission.cpp as in the exe.

#ifndef RA2_MISSION_H
#define RA2_MISSION_H

#include "Ftimer.h"
#include "Object.h"

class CCINIClass;

// game.exe 0x00594DD0 (MissionControlClass, 0x20 bytes; the table at
// 0x00A403B0, one per mission, read by RulesClass::Load_Types through
// 0x00594E30).
class MissionControlClass
{
public:
    MissionControlClass(void);

    // game.exe 0x00594E30: the [<mission name>] section of the rules;
    // false when there is none. AARate= 0 (or none) takes Rate=.
    bool Read_INI(CCINIClass &ini);
    // The handlers' delay: (int)(Rate * 900.0) frames (0x0079B608 = 900.0;
    // the exe's ftol truncates). Rate is in minutes at 15 frames a second.
    int Normal_Delay(void) const;
    int AA_Delay(void) const;

    MissionType Mission;   // +0x00
    bool NoThreat;         // +0x04
    bool Zombie;           // +0x05
    bool Recruitable;      // +0x06 (1)
    bool Paralyzed;        // +0x07
    bool Retaliate;        // +0x08 (1)
    bool Scatter;          // +0x09 (1)
    double Rate;           // +0x10 (0.016)
    double AARate;         // +0x18 (0.016)
};

// 0x00A403B0: MissionControl[MISSION_COUNT].
extern MissionControlClass MissionControl[MISSION_COUNT];
// The end of RulesClass::LoadTypesFromINI (0x00652270): every entry's
// Mission and its section.
void Mission_Control_Read_INI(CCINIClass &ini);
// game.exe 0x00594DB0 (IsRecruitableMission, inferred name).
bool Is_Recruitable_Mission(MissionType mission);

class MissionClass : public ObjectClass
{
public:
    // game.exe 0x00594500: all missions none, the timer started at the
    // current frame with 0 left.
    MissionClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit MissionClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // vtable +0x5C (game.exe 0x00594790): ObjectClass::AI; when active,
    // the timer run out and Strength > 0, the current mission's handler
    // and the timer set to its answer.
    virtual void AI(void);

    // vtable +0x16C (game.exe 0x00594770): the mission, or the queued one
    // while there is none.
    virtual MissionType Get_Mission(void) const;
    // vtable +0x1D0 (game.exe 0x00594CB0, QueueMission): `mission` is
    // queued (not while the mission is Selling, or Wait for a Guard);
    // with `start` and Ready_To_Commence it begins at once.
    virtual void Queue_Mission(MissionType mission, bool start);
    // vtable +0x1D4 (game.exe 0x00594C50, NextMission / Commence): the
    // queued mission becomes the mission, the status and timer restart.
    // False without a queued mission.
    virtual bool Commence(void);
    // vtable +0x1D8 (game.exe 0x00594710, ForceMission; the port's
    // ObjectClass::Assign_Mission): the mission at once, the queue
    // cleared, the timer restarted (not Wait to Guard).
    virtual void Assign_Mission(MissionType mission);
    // vtable +0x1DC (game.exe 0x00594D20): the mission now, the old one
    // (or the queued one) kept as the suspended mission.
    virtual void Override_Mission(MissionType mission);
    // vtable +0x1E0 (game.exe 0x00594D80): back to the suspended mission.
    virtual bool Restore_Mission(void);
    // vtable +0x1E4 (game.exe 0x005950E0)
    bool Has_Suspended_Mission(void) const { return SuspendedMission != MISSION_NONE; }
    // vtable +0x1E8 (MissionClass 0x004CDDE0: always; units 0x00707A40,
    // infantry 0x00508770, buildings 0x0044F3B0).
    virtual bool Ready_To_Commence(void) const { return true; }

    // The handlers, vtable +0x1EC .. +0x250; each returns the frames until
    // the next call. MissionClass's all return 450 (0x1C2).
    virtual int Mission_Sleep(void);                // +0x1EC 0x00594570
    virtual int Mission_Harmless(void);             // +0x1F0 0x00594580
    virtual int Mission_Ambush(void);               // +0x1F4
    virtual int Mission_Attack(void);               // +0x1F8
    virtual int Mission_Capture(void);              // +0x1FC
    virtual int Mission_Eaten(void);                // +0x200
    virtual int Mission_Guard(void);                // +0x204 0x005945D0
    virtual int Mission_Area_Guard(void);           // +0x208 0x005945E0
    virtual int Mission_Harvest(void);              // +0x20C
    virtual int Mission_Hunt(void);                 // +0x210
    virtual int Mission_Move(void);                 // +0x214
    virtual int Mission_Retreat(void);              // +0x218
    virtual int Mission_Return(void);               // +0x21C
    virtual int Mission_Stop(void);                 // +0x220 0x00594640
    virtual int Mission_Unload(void);               // +0x224
    virtual int Mission_Enter(void);                // +0x228
    virtual int Mission_Construction(void);         // +0x22C
    virtual int Mission_Selling(void);              // +0x230
    virtual int Mission_Repair(void);               // +0x234
    virtual int Mission_Missile(void);              // +0x238
    virtual int Mission_Open(void);                 // +0x23C
    virtual int Mission_Rescue(void);               // +0x240
    virtual int Mission_Patrol(void);               // +0x244
    virtual int Mission_Paradrop_Approach(void);    // +0x248
    virtual int Mission_Paradrop_Overfly(void);     // +0x24C
    virtual int Mission_Wait(void);                 // +0x250

    // game.exe 0x005950D0: the mission's control entry.
    MissionControlClass const &Control(void) const;

    MissionType Mission;           // +0x98 the current mission
    MissionType SuspendedMission;  // +0x9C
    MissionType MissionQueue;      // +0xA0
    bool IsMissionChanged;         // +0xA4 (inferred name: cleared when the queue changes)
    int Status;                    // +0xA8 the handler's state (0 at Commence)
    int MissionStartFrame;         // +0xAC (the frame of the last Commence)
    CDTimerClass Timer;            // +0xB0 the handler's timer
};

#endif
