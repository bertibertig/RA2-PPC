// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SlaveManagerClass of gamemd.exe 1.001 (Yuri's Revenge; RTTI
// .?AVSlaveManagerClass@@, vtable 0x007F31C8, 0x64 bytes, an
// AbstractClass, RTTI 0x48). Phase 9 m9.3: Yuri's economy. Only in the
// RA2_YURI build; game.exe has no such class.
//
// A techno whose type has Enslaves= (the slave miner SMIN and its
// deployed form YAREFN) owns a slave manager (TechnoClass +0x2D8, made by
// TechnoClass::Init 0x006F3F40). It keeps SlavesNumber= nodes, each with
// an infantry of the Enslaves= type (SLAV) whose +0x2DC names the master.
// Every 10 frames (AI 0x006AF5F0) the manager runs
//   - the slaves (0x006AF6C0): a ready slave is let out at the master's
//     dock cell (0x006B04C0) when the master is deployed; it scans for ore
//     within SlaveMinerSlaveScan=, walks there, harvests (its own
//     Mission_Harvest 0x00522E70, one bale per HarvestRate= frames), goes
//     back to the dock cell when full or out of ore, unloads the bales
//     into the master's house (0x00522D50, the purifier bonus included)
//     and waits in the master for SlaveReloadRate= frames; a lost slave is
//     rebuilt after SlaveRegenRate= frames (0x006AF650);
//   - the master (0x006AFD60): an undeployed miner searches ore within
//     SlaveMinerLongScan=, drives to a spot its DeploysInto= building fits
//     next to it (0x006B0300) and deploys; the deployed miner undeploys
//     when ore SlaveMinerScanCorrection= cells closer can be had.
// The master's death frees the slaves to the killer's house, else to the
// Civilian side's house (0x006B0AE0); a slave's death or removal empties
// its node (0x006B0A20).
//
// Save games (m9.4): Load 0x006B1170 / Save 0x006B1300 (PersistYR).
// Not ported: the build-down anim of the deployed
// miner's undeploy (BuildingClass Mission_Selling with UndeploysInto=:
// the port swaps building and unit at once, Undeploy), the player's own
// undeploy order, the master's capture by mind control or a chrono
// erasure (0x007187A0, 0x0054CA90, TemporalClass).

#ifndef RA2_SLAVEMANAGER_H
#define RA2_SLAVEMANAGER_H

#if RA2_YURI

#include "Abstract.h"
#include "Ftimer.h"
#include "Typelist.h"

class CellClass;
class HouseClass;
class InfantryClass;
class InfantryTypeClass;
class TechnoClass;

// SlaveControl +0x04: the state of a slave.
enum SlaveControlStatus {
    SLAVE_READY = 0,       // in the master (limbo), to be let out
    SLAVE_SCANNING = 1,    // looking for ore
    SLAVE_MOVING = 2,      // walking to the ore
    SLAVE_HARVESTING = 3,  // in Mission_Harvest on the ore
    SLAVE_RETURNING = 4,   // walking back to the master's dock cell
    SLAVE_RELOADING = 5,   // unloaded, in the master for SlaveReloadRate=
    SLAVE_DEAD = 6         // lost; a new one after SlaveRegenRate=
};

// +0x5C: the state of the master.
enum SlaveManagerStatus {
    SLAVEMAN_READY = 0,         // nothing to do (stamp +0x60 = the frame)
    SLAVEMAN_SCANNING = 1,      // the undeployed miner looks for ore
    SLAVEMAN_MOVING = 2,        // driving to the deploy spot
    SLAVEMAN_DEPLOY_RETRY = 3,  // the deploy failed: 30 frames, then again
    SLAVEMAN_DEPLOYING = 4,     // the building's buildup
    SLAVEMAN_DEPLOYED = 5,      // the slaves work
    SLAVEMAN_UNDEPLOYING = 6    // the building turns back into the miner
};

// SlaveControl (0x14 bytes, one per slave).
struct SlaveNodeStruct {
    InfantryClass *Slave;  // +0x00
    int State;             // +0x04 SlaveControlStatus
    CDTimerClass Timer;    // +0x08 the regen and reload timer
};

// The [General] numbers the manager reads (RulesClass 0x0066D530; the
// scans are leptons as read by Get_Lepton, the code uses cells).
struct SlaveRulesStruct {
    int SlaveMinerShortScan;       // Rules +0x1780
    int SlaveMinerSlaveScan;       // Rules +0x1784
    int SlaveMinerLongScan;        // Rules +0x1788
    int SlaveMinerScanCorrection;  // Rules +0x178C
    int SlaveMinerKickFrameDelay;  // Rules +0x1790
    int ApproachTargetResetMultiplier;  // Rules +0xDF8 (read as an integer)
    int SlavesFreeSound;           // Rules +0x234
    int AIVirtualPurifiers[3];     // Rules +0x1320 (the per-difficulty list)
    int AISlaveMinerNumber[3];     // Rules +0x133C
};
extern SlaveRulesStruct SlaveRules;
void Read_Slave_Rules(void);

class SlaveManagerClass : public AbstractClass
{
public:
    enum { MAX_SLAVES = 16 };

    virtual RTTIType What_Am_I(void) const { return RTTI_SLAVEMANAGER; }  // 0x006B1380: 0x48
    virtual int Size_Of(void) const { return 0x64; }                      // 0x006B1370

    // ---- m9.4: save games (Persist.h) ----
    // The factory's constructor (the loader adds the object to Array).
    explicit SlaveManagerClass(NoInitClass const &x);
    // gamemd.exe 0x006B1170 / 0x006B1300: the image at gamemd.exe's
    // offsets (this class has no game.exe layout), then the nodes: u32
    // count and 0x14 bytes each (+0x00 the slave, swizzled; +0x04 the
    // state; +0x08 the timer). Load swizzles +0x24 and +0x28.
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    // The slaves' masters (TechnoClass +0x2DC) come with the technos.
    virtual void Persist_Loaded(void);
    // ---- end m9.4 ----

    // gamemd.exe 0x006AF1A0 (owner, slave type, count, regen, reload):
    // the slaves are made at once, in limbo; into the vector 0x00B0B5F0.
    SlaveManagerClass(TechnoClass *owner, InfantryTypeClass *type, int count, int regen, int reload);
    // gamemd.exe 0x006AF4A0 (the destructor; the vector entry goes).
    ~SlaveManagerClass(void);

    // gamemd.exe 0x006AF5F0 (vtable +0x5C): every 10 frames, with an
    // owner, the slaves and then the master.
    void AI(void);
    // gamemd.exe 0x006AF580 (inferred name Transfer): a deploy or an
    // undeploy hands the manager to the new object (a manager the new
    // object had frees its slaves and goes).
    void Transfer(TechnoClass *to);
    // gamemd.exe 0x006B0880 (inferred name Is_Dock_Cell): `cell` is the
    // master's dock cell (or, for a building, the cell north of it) and
    // `slave` is one of ours. Walking and scattering let a slave in.
    bool Is_Dock_Cell(InfantryClass const *slave, CellClass const *cell) const;
    // gamemd.exe 0x006B0A20 (inferred name Lost_Slave): `slave` died or
    // was removed: its node waits SlaveRegenRate= for a new one.
    void Lost_Slave(TechnoClass *slave);
    // gamemd.exe 0x006B0AE0 (inferred name Free_Slaves): the master is
    // gone: each slave in the field goes to `killer`'s house, else to
    // `house`, else to the Civilian side's house (else it dies); those
    // in the master are removed. SlavesFreeSound= at the first.
    void Free_Slaves(TechnoClass *killer, HouseClass *house);
    // gamemd.exe 0x006B0C80 (inferred name Reset): READY, the slaves
    // stop (the miner was given an order).
    void Reset(void);
    // gamemd.exe 0x006B0CC0 (inferred name Resume): READY -> SCANNING.
    void Resume(void);
    // gamemd.exe 0x006B0D60 / 0x006B0D10 (two copies; inferred name
    // Deploying): READY -> DEPLOYING, the slaves stop (a YAREFN placed or
    // a miner deploying).
    void Deploying(void);
    // gamemd.exe 0x006B0DB0 (inferred name Harvest_Order): the miner's
    // Mission_Harvest: drive to a deploy spot near its destination's
    // ore (MOVING), or Guard (READY).
    void Harvest_Order(void);
    // gamemd.exe 0x006B1020 (inferred name Should_Wake): a READY miner
    // in Guard goes looking again (the computer's always; the player's
    // on ore, or after SlaveMinerKickFrameDelay= with ore near).
    bool Should_Wake(void) const;

    TechnoClass *Owner;           // +0x24
    InfantryTypeClass *SlaveType; // +0x28
    int Count;                    // +0x2C
    int RegenRate;                // +0x30
    int ReloadRate;               // +0x34
    SlaveNodeStruct Nodes[MAX_SLAVES];  // +0x38 (a vector of SlaveControl * in the exe)
    int NodeCount;                // +0x48 (the vector's count)
    CDTimerClass UpdateTimer;     // +0x50 the AI runs every 10 frames
    int State;                    // +0x5C SlaveManagerStatus
    int StateFrame;               // +0x60 the frame READY was set (0x7FFFFFFF otherwise)

    // The managers (0x00B0B5F0).
    static TypeList<SlaveManagerClass *> Array;

private:
    // gamemd.exe 0x006AF650 (inferred name Make_Slave): a new slave of
    // the master's house, in limbo, READY.
    void Make_Slave(SlaveNodeStruct &node);
    // gamemd.exe 0x006AF6C0 (inferred name Slaves_AI).
    void Slaves_AI(void);
    // gamemd.exe 0x006AFD60 (inferred name Master_AI).
    void Master_AI(void);
    // gamemd.exe 0x006B0300 (inferred name Deploy_Spot): the cell the
    // miner can deploy at next to `ore` (MapClass::NearByLocation with
    // the DeploysInto= foundation, +1 for sides over 2); 0,0 when none.
    CellStruct Deploy_Spot(CellStruct const &ore) const;
    // gamemd.exe 0x00449C30's undeploy part, done at once (see the .cpp):
    // the deployed miner becomes its unit again and drives to `to`.
    bool Undeploy(CellStruct const &to);
    // gamemd.exe 0x006B0490 (inferred name Stop_Slaves): every slave in
    // the field stops (vtable +0x3D0).
    void Stop_Slaves(void);
    // gamemd.exe 0x006B04C0 (inferred name Launch_Slaves): the ready
    // slaves come out at the dock cell and scatter.
    void Launch_Slaves(void);
    // gamemd.exe 0x006B0690 and the inlined copies (inferred name
    // Dock_Cell): a unit's own cell; a building's cell + (width - 1,
    // height / 2).
    CellStruct Dock_Cell(void) const;
};

// The searches of the YR vtable +0x338 (gamemd.exe FootClass 0x004DD0A0,
// TechnoClass 0x0070F8F0 for the deployed miner): the ore cell with the
// most value in the first ring that has one, within `radius` cells; 0,0
// when none.
CellStruct Slave_Search_Tiberium(TechnoClass *techno, int radius);

#endif  // RA2_YURI

#endif
