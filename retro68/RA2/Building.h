// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BuildingClass of game.exe 1.006 (Building.cpp; 0x5E0 bytes) and the
// building vector. A building's coordinate is the centre of the top-left
// cell of its foundation; it occupies Foundation width x height cells.

#ifndef RA2_BUILDING_H
#define RA2_BUILDING_H

#include "Audio.h"  // m6.3
#include "Techno.h"
#include "Typelist.h"

class BuildingTypeClass;
class CCINIClass;

class BuildingClass : public TechnoClass
{
public:
    // game.exe 0x00438CE0: in limbo, in the building vector.
    BuildingClass(BuildingTypeClass *type, HouseClass *house);
    virtual ~BuildingClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit BuildingClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    virtual RTTIType What_Am_I(void) const { return RTTI_BUILDING; }
    virtual int Size_Of(void) const { return 0x5E0; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const;
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;

    // vtable +0xB4 (BuildingClass): ObjectClass's
    // Sort_Y (game.exe 0x00445380), +0x20 for a type with +0x135F set
    // (not read by the port's type yet), -0x10 with +0x1351 (Gate).
    virtual int Sort_Y(void) const;
    // vtable +0x100: the foundation's cells.
    virtual CellStruct const *Occupy_List(void) const;
    // vtable +0x194 (the parts an empty map needs): any foundation cell
    // with an occupier or land the type cannot be built on.
    virtual MoveType Can_Enter_Cell(CellClass *cell, int facing = -1, int level = -1,
                                    CellClass *from = 0, bool flag = true);
    // Cell occupation bit 0x40 on every foundation cell.
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);
    virtual bool Mark(MarkType mark);
    // game.exe 0x00453C70 (vtable +0xA8): the top left corner of the
    // foundation, Coord - (128, 128).
    virtual CoordStruct Render_Coord(void) const;
    // game.exe 0x0043A5E0 (Objdraw.cpp)
    virtual void Draw_It(Point2D const &point, Rect const &clip);

    // game.exe 0x0044AB80 (BuildingClass::Read_INI, inferred name):
    // [Structures] "house,type,strength,x,y,facing,tag,sellable,rebuild,
    // powered,upgrades,spotlight,upgrade1,upgrade2,upgrade3,
    // airepairable,nominal" (the player's house's entries are skipped in
    // multiplayer games).
    static void Read_INI(CCINIClass &ini);

    // ---- Phase 5 m5.1 ----
    // vtable +0x5C (game.exe 0x0043C930, partial): Commence when ready,
    // TechnoClass::AI, Commence again. The power, the animations, the
    // upgrades, the repair and the factory parts are not ported.
    virtual void AI(void);
    // vtable +0x1E8 (game.exe 0x0044F3B0): +0x5AD.
    virtual bool Ready_To_Commence(void) const { return IsReadyToCommence; }
    // vtable +0x204 (game.exe 0x00445620, partial): an unarmed building
    // (vtable +0x28C) answers Normal_Delay * 3 + Random_Ranged(0, 2)
    // (Normal_Delay + Random_Ranged(0, 2) with +0x1349); an armed one sets
    // +0x5AD and attacks its target (m5.3). The refinery and helipad
    // radio cases are not ported.
    virtual int Mission_Guard(void);
    // vtable +0x1F8 (game.exe 0x00446920, Mission_Attack): the mission
    // part; the firing stays in Firing_AI.
    virtual int Mission_Attack(void);
    // vtable +0x208 (game.exe 0x00445940): Mission_Guard.
    virtual int Mission_Area_Guard(void) { return Mission_Guard(); }

    bool IsReadyToCommence;     // +0x5AD (inferred name)
    // m6.3: +0x570, the buildup and packup sound (0x00445950, 0x00445B30).
    AudioController BuildSound;
    // ---- end m5.1 ----

    BuildingTypeClass *Type;    // +0x418
    bool IsAllowedToSell;       // [Structures] sellable
    bool IsToRebuild;           // rebuild
    bool IsPowered;             // powered (the exe keeps IsPowerOn)
    int Spotlight;              // spotlight
    bool AIRepairable;          // AIRepairable
    bool Nominal;               // Nominal

    // --- m5.3 combat (Building.cpp "m5.3 combat") ---
    // Mission_Attack 0x00446920's firing part (and the turret).
    virtual void Firing_AI(void);
    // 0x0043E270 (the destruction, partial): the destroy anims, removal.
    virtual void Destroyed(TechnoClass *killer);
    // --- end m5.3 ---

    // --- m5.4 production and economy (Building.cpp "m5.4") ---
    // The animation, mission and factory state (exe offsets); a struct
    // of its own so the constructor initialises it.
    struct BuildStateStruct {
        BuildStateStruct(void);
        int BState;            // +0x42C the anim control in use (0 buildup, 1 idle, 2 active; -1)
        int QueueBState;       // +0x430 the next one (-1)
        int Stage;             // +0xE0 the frame (ObjectClass's StageClass)
        int TimerStart;        // +0xE4 its timer
        int TimerLength;       // +0xEC
        int Rate;              // +0xF0 frames per stage (0: stopped)
        int Step;              // +0xF4 (1)
        bool IsReversed;       // the buildup backwards (selling; 0x0043BE20)
        int LastStrength;      // +0x43C the strength at the last power check
        bool IsPrimaryFactory; // +0x32B
        bool IsRepairing;      // +0x5C8 (inferred)
        int RepairTimerStart;  // the repair step timer (Rules RepairRate)
    } Build;
    // game.exe 0x004490B0 (vtable +0x414): idle (Guard, BState 1) while a
    // scenario is read or `initial` is not set; otherwise the buildup
    // (BState 0, MISSION_CONSTRUCTION).
    virtual void Enter_Idle_Mode(bool initial);
    // ---- campaign pass 2: vtable +0x378 (game.exe 0x00444660, partial;
    // Building.cpp) ----
    virtual bool Set_Owner(HouseClass *house, bool announce);
    // ---- end ----
    // game.exe 0x0043D3A0 (vf35, the production part): the house's power
    // and tech tree to recount, the factory queues.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // game.exe 0x00443D60 (Begin_Mode, inferred name): anim control
    // `bstate` (queued while another runs, applied by the AI).
    void Begin_Mode(int bstate);
    // game.exe 0x0044BD40 (UpdateAnimations, the stage part).
    void Animation_AI(void);
    // game.exe 0x0043C930 (vf17, the m5.4 parts AI calls): after the
    // missions the queued anim control, the power recount on damage, the
    // repair.
    void Production_AI(void);
    // game.exe 0x00445950 (vtable +0x22C, Mission_Construction): 1.
    virtual int Mission_Construction(void);
    // game.exe 0x00445B30 (vtable +0x230, Mission_Selling, partial: no
    // survivors, no undeploy into a unit): 1.
    virtual int Mission_Selling(void);
    // vtable +0x468 (Grand_Opening, inferred name): the FreeUnit.
    void Grand_Opening(void);
    // game.exe 0x00449D40 / 0x00449DD0: the power the building gives
    // (scaled by its health) and takes.
    int Power_Output(void) const;
    // vtable +0x30C (game.exe 0x00450360, inferred name Is_Powered_On):
    // the building works (fires, ...): switched on (+0x530), alive, and
    // a Powered= drainer with TogglePower= only while its house has full
    // power (Power_Fraction, a spy's blackout gives 0).
    bool Is_Powered_On(void) const;
    // vtable +0x368 (game.exe 0x004443B0): TechnoClass's fire test after
    // the building's own (unpowered: FIRE_CANT).
    virtual int Can_Fire(AbstractClass *target, int which, bool check_range) const;
    int Power_Drain(void) const;
    // vtable +0xF8 (Exit_Object, partial): a new unit out of the factory.
    // Port: put on the nearest free cell around the foundation (the
    // door and the drive out need m5.2's movement). 0 failed, 1 done.
    int Exit_Object(TechnoClass *object);
    // game.exe 0x006D5850 (vtable +0x29C): the money a sale gives.
    int Refund_Amount(void) const;
    // vtable +0x188 (Sell_Back; the SELL event passes -1): MISSION_SELLING.
    virtual void Sell_Back(int control);
    // The repair event: toggle repairing (Rules RepairStep/RepairPercent
    // every RepairRate minutes).
    void Toggle_Repair(void);
    // --- end m5.4 ---

    // --- m5.8 economy and factories (BuildingDock.cpp) ---
    // The m5.4 exit (the nearest free cell around the foundation) for the
    // factory kinds m5.8 does not port (aircraft, naval).
    int Exit_Object_Ring(TechnoClass *object);
    // vtable +0x17C (game.exe 0x004397F0): the refinery dock (DOCKING,
    // CAN_LOAD, IM_IN), the rest TechnoClass's.
    virtual RadioMessageType Receive_Message(RadioClass *from, RadioMessageType message, long &param);
    // vtable +0x460 (game.exe 0x0044A400, Find_Exit_Cell): the cell an
    // object leaves the building to (the barracks' fixed cells, then the
    // foundation's outside list); No_Cell() for none.
    CellStruct Find_Exit_Cell(TechnoClass *object);
    // vtable +0x224 (game.exe 0x00449290): the weapons factory's door
    // and the unit driving out; the gate part of other buildings queues
    // Guard.
    virtual int Mission_Unload(void);
    // vtable +0x2B0 (game.exe 0x0044C520): the survivors of a sale:
    // the refund over the side's SurvivorDivisor, 1..5; none for a type
    // that is not Crewed.
    int Survivor_Count(void) const;
    // vtable +0x2E0 (game.exe 0x00449FB0, then TechnoClass 0x006D30B0):
    // an Engineer for a quarter of the construction yards' survivors
    // (a Random_Ranged(0, 99) draw), else the side's crew (armed
    // buildings: a Technician for 15 of 100, another draw).
    class InfantryTypeClass *Survivor_Type(void);
    // game.exe 0x0044622F (Mission_Selling's survivors): each on a
    // random foundation cell (Random_Ranged(0, cells - 1)).
    void Spawn_Survivors(void);
    // --- end m5.8 ---

    // AI base pass: vtable +0xD0 (game.exe 0x00442060, the base area
    // part): Base_Area_Unmark (0x004513B0) when the building leaves the
    // map outside the scenario clearing (0x00A40774).
    virtual bool Limbo(void);
    // Port only: the building's area is marked (Base_Area_Mark), so that
    // Limbo and the destructor unmark it once.
    bool IsBaseMarked;

    // ---- Phase 7 m7.4: C4 (Building.cpp "C4") ----
    // Planted by a C4 infantry in MISSION_SABOTAGE (InfantryClass
    // Per_Cell_Process 0x0050185B): the flag, the timer (start frame,
    // ftol(Rules C4Delay * 900) frames) and the planter.
    bool IsGoingToBlow;         // +0x5AF
    int C4TimerStart;           // +0x420 (-1: none)
    int C4TimerLeft;            // +0x428
    TechnoClass *C4AppliedBy;   // +0x438
    // game.exe 0x0043C930's C4 part (0x0043CF20..0x0043D0C2): the timer
    // expired, the building takes its full strength of Rules C4Warhead
    // from the planter (forced). Bridge huts (type +0x1350, the bridge
    // destruction 0x00556520/0x00557090) are not ported.
    void C4_AI(void);
    // game.exe 0x00449E40 (vtable +0xA8 Detach, the C4 part): the planter
    // goes.
    virtual void Detach(AbstractClass *target, bool all);
    // ---- end ----

private:
    CellStruct OccupyCells[64];
};

// 0x00A40AFC (count 0x00A40B08): every building.
extern TypeList<BuildingClass *> Buildings;

// The width and height of a foundation (BSizeType, 0x007D19B8 names).
void Foundation_Size(int foundation, int &width, int &height);

// Phase 7 m7.4 (ALL05): game.exe 0x00452390 (BuildingClass, inferred name
// Infiltrate): a spy of `house` got into `building` (InfantryClass
// Per_Cell_Process 0x00500AA0). Partial, see Building.cpp.
void Building_Infiltrate(BuildingClass *building, HouseClass *house);

#endif
