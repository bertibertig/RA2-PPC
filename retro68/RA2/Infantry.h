// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// InfantryClass of game.exe 1.006 (Infantry.CPP; 0x5D8 bytes) and the
// infantry vector. Up to four infantry share a cell, each on a spot
// (sub-cell): spot 0 the centre (128,128), 1 (64,64)... see
// Spot_Coord; the cell's occupation bits 1 << spot mark the taken ones.

#ifndef RA2_INFANTRY_H
#define RA2_INFANTRY_H

#include "Foot.h"
#include "Typelist.h"

class InfantryTypeClass;
class CCINIClass;

class InfantryClass : public FootClass
{
public:
    // game.exe 0x004FF640: in limbo, in the infantry vector.
    InfantryClass(InfantryTypeClass *type, HouseClass *house);
    virtual ~InfantryClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit InfantryClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    virtual RTTIType What_Am_I(void) const { return RTTI_INFANTRY; }
    virtual int Size_Of(void) const { return 0x5D8; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const;
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;

    // vtable +0xD4 (game.exe 0x00504FD0): outside the map load the spot
    // comes from CellClass::Find_Infantry_Spot (one Random_Ranged(0, 3) for
    // a cell centre); during the load (or outside the usable area) the
    // coordinate's own spot is kept. Then FootClass::Unlimbo and the
    // spot's bit.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x194 (game.exe 0x00503190): whether the infantry can walk
    // into `cell` (MoveType; m5.2). Tubes, bridges, walls, gates, laser
    // fences and the special missions' targets are partial (see the code).
    virtual MoveType Can_Enter_Cell(CellClass *cell, int facing = -1, int level = -1,
                                    CellClass *from = 0, bool flag = true);
    // vtable +0xE8 (game.exe 0x00508410) / +0xEC (0x005084A0): the spot's
    // bit and the cell's infantry house.
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);
    // game.exe 0x00500550 (Objdraw.cpp)
    virtual void Draw_It(Point2D const &point, Rect const &clip);

    // --- m5.2 movement (Infantry.cpp "m5.2 movement") ---
    // MapClass::Place_Down/Pick_Up leave infantry's bits alone (the walk
    // locomotor marks the spots itself).
    virtual bool Occupation_Marking(void) const { return false; }
    // vtable +0x410 (game.exe 0x00501CE0): the deploy-sequence lock, the
    // re-plan of a walker, PathDirections cleared, FootClass's.
    virtual void Assign_Destination(AbstractClass *target, bool flag = true);
    // vtable +0x174 (game.exe 0x00500AA0): the end-of-cell idle check,
    // the sight, then FootClass's.
    virtual void Per_Cell_Process(PCPType why);
    // vtable +0x4BC (game.exe 0x00508980): FootClass's, prone faster or
    // slower.
    virtual int Current_Speed(void);
    // vtable +0x4CC (game.exe 0x00508730) / +0x4D0 (0x00508750).
    virtual void Walk_Blocked(void);
    virtual void Walk_Stopped(void);
    // TechnoClass::AI 0x006C74C0's stage clock / the movement parts of
    // 0x005078B0 and 0x00507B90 (InfantryClass::AI 0x00502D20).
    virtual void Pre_Movement_AI(void);
    virtual void Post_Movement_AI(void);
    // vtable +0x4DC (game.exe 0x00504740, Do_Action): the sequence `seq`
    // (DoType); `force` interrupts an uninterruptible one, `randomstart`
    // starts at a random stage (Scen.Random); false when unchanged.
    virtual bool Do_Action(int seq, bool force = false, bool randomstart = false);
    // ---- campaign pass 2: vtable +0x330 / +0x334 (game.exe 0x00509670 /
    // 0x005096B0, inferred names Can_Cheer / Cheer): guarding (mission 5
    // or 11) and standing (sequence 0, 9, 10 or 0x20) infantry cheers
    // (DoType 0x20). ----
    virtual bool Can_Cheer(void);
    virtual void Cheer(void);
    // vtable +0x49C (game.exe 0x00508820, inferred name Panic): 300
    // frames of panic unless the type is Fearless (team script 19).
    virtual void Panic(void);
    // ---- end ----
    // m5.7: vtable +0xE0 (game.exe 0x005083B0): ObjectClass's, then Hunt
    // for a computer house, Guard for a human one, and the paradrop
    // sequence (0x21).
    virtual bool Spawn_Parachuted(CoordStruct const &coord);
    // game.exe 0x00500350 (inferred name Shape_Number): the SHP frame of
    // the sequence, stage and facing.
    int Shape_Number(void) const;
    // game.exe 0x005078B0 / 0x00507B90 (inferred names): the sequence end
    // and the walk/stand choice.
    void Sequence_End_AI(void);
    void Walk_Sequence_AI(void);

    // TechnoClass +0xE0..+0xF4 in the exe (the shape's StageClass; here
    // until TechnoClass gets them).
    int Stage;                  // +0xE0
    CDTimerClass StageTimer;    // +0xE4 ({Frame, -, 0})
    int Rate;                   // +0xF0 (0: the stage stands)
    int Step;                   // +0xF4 (1)
    int Sequence;               // +0x5AC DoType (-1)
    int PanicDurationLeft;      // +0x5BC
    bool IsProne;               // +0x5C3 (crawling; inferred name)
    bool CheckNavCell;          // +0x5C4 (0x00507B90's Can_Enter_Cell test; inferred)
    bool DeployPending;         // +0x5CC (0x00508750; inferred)
    int WaterState;             // +0x5D0 (2; 0/1 the water sequences)
    // --- end m5.2 ---

    // game.exe 0x00506960 (InfantryClass::Read_INI, inferred name):
    // [Infantry] "house,type,strength,x,y,spot,mission,facing,tag,
    // veterancy,group,onbridge,autocreateno,autocreateyes".
    static void Read_INI(CCINIClass &ini);

    // ---- Phase 5 m5.1 ----
    // vtable +0x5C (game.exe 0x00502D20, partial): Commence when ready
    // (idle mode first without any mission), FootClass::AI, Commence
    // again. The parachute, the gas, the sequences (0x00506F30 ..) and
    // the tiberium damage are not ported.
    virtual void AI(void);
    // vtable +0x1E8 (game.exe 0x00508770): not while Sticky or Rescue or
    // falling; while moving only for Guard, Hunt or an Attack without a
    // target; the sequence's interrupt flag (0x007A3474) is ready at
    // rest.
    virtual bool Ready_To_Commence(void) const;
    // vtable +0x204 / +0x208 (game.exe 0x00506470 / 0x00506490): the
    // deployer cases (0x00507F70; not ported: no Deployer= yet), then
    // FootClass's.
    virtual int Mission_Guard(void);
    virtual int Mission_Area_Guard(void);
    // ---- end m5.1 ----
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x00522E70 (YR vtable +0x224, the slave's
    // Mission_Harvest; SlaveManager.cpp): one bale of the cell's ore per
    // HarvestRate= frames until full, then Guard.
    virtual int Mission_Harvest(void);
#endif

    InfantryTypeClass *Type;    // +0x5A8

    // --- m5.3 combat (Infantry.cpp "m5.3 combat") ---
    // Firing_AI 0x00507530: face the target at once, fire when ready
    // (the FireUp/FireProne frame wait of the sequence: not ported).
    virtual void Firing_AI(void);
    // 0x004FFB70's death part: the warhead's InfDeath anim (or the
    // type's DeathAnims), removal (the DIE1/DIE2 sequences: not ported).
    virtual void Destroyed(TechnoClass *killer);
    // 0x004FFB70: ProneDamage (prone infantry: not ported, never prone),
    // the warhead kept for the death anim.
    virtual int Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                            TechnoClass *source, bool forced, bool no_escape);
    WarheadTypeClass *LastWarhead;  // port: the warhead of the killing hit
    // --- end m5.3 ---
    // ---- Phase 7 m7.4 (ALL05): the spy ----
    // vtable +0x3FC (game.exe 0x005092B0): only an infantry target; its
    // disguise when it is disguised itself, else its type and house.
    virtual void Disguise_As(AbstractClass *target);
    // vtable +0xC8 / +0xCC (0x00509200 / 0x00509270) with `raw` true:
    // the disguise, else the default disguise for the player's side
    // (Rules AlliedDisguise / SovietDisguise); the house, else the player.
    // (Without `raw` the player's allies see the real type and house.)
    ObjectTypeClass const *Get_Disguise(bool raw) const;
    HouseClass *Get_Disguise_House(bool raw) const;
    // vtable +0xC4 (game.exe 0x00509390; Techno.h).
    virtual bool Is_Disguised_To(HouseClass const *house) const;
    // Per_Cell_Process's spy branch (0x00500AA0 -> BuildingClass
    // 0x00452390): Building.cpp's Building_Infiltrate.
    // ---- end ----

    // ---- m5.7-transport (Infantry.cpp "m5.7-transport"; FootCargo.cpp) ----
    using FootClass::Scatter;
    // vtable +0x15C (game.exe 0x00504120): an undeploy first ("no
    // kidding"), not while moving unless forced, the mission's Scatter=,
    // a Fraidycat= one even with a target, an interruptible sequence;
    // the player's own infantry only in a team or with PlayerScatter=.
    // Away from `threat` with Random_Ranged(0, 4) - 2 around it; an empty
    // threat: a nearby cell (MapClass::NearByLocation, the draw made
    // anyway), else the neighbour search from the sub-cell's direction.
    virtual void Scatter(CoordStruct const &threat, bool forced, bool nokidding);
    // The entering part of Per_Cell_Process (game.exe 0x00500AA0, from
    // 0x005014BA): on MISSION_ENTER in the cell of the transport it is
    // heading for, ask CAN_LOAD and go into its PassengersClass (limbo),
    // else give up (Guard, Scatter). True when it did either (the exe
    // returns without the rest). Buildings (Occupier, Infiltrate) are not
    // ported.
    bool Per_Cell_Enter(void);
    // ---- end ----
    // Phase 7 m7.4: the building part of 0x00500AA0 for MISSION_CAPTURE
    // (and the exe's 0xB/0x19): in the cell of the target building, its
    // tag springs ENTERED_BY; an engineer captures a capturable enemy
    // building (Set_Owner) or repairs an allied damaged one; then it is
    // gone (own tag event 0x30, UnInit). True when it did that.
    bool Per_Cell_Capture(void);
    // Phase 7 m7.4: the C4 part of 0x00500AA0 (MISSION_SABOTAGE, C4=yes):
    // C4 on the NavCom building, then away (Infantry.cpp).
    bool Per_Cell_Sabotage(void);
};

// 0x00A35E4C (count 0x00A35E58): every infantry.
extern TypeList<InfantryClass *> Infantry;

// game.exe 0x00483390 (inferred name): the offset of a spot in its cell
// (0x00850E50, x/y/z per spot).
CoordStruct Spot_Coord(int spot);
// The spot of a coordinate (the quadrant of its offset in the cell, 0 at
// the centre).
int Coord_Spot(CoordStruct const &coord);
// game.exe 0x004764B0 (CellClass::FindInfantrySubposition): the spot's
// coordinate (on the floor, the bridge deck with `bridge`) in `cell` for
// infantry that wants `coord`; empty (0,0,0) when no spot is free.
CoordStruct Find_Infantry_Subposition(CellClass *cell, CoordStruct const &coord, bool force,
                                      bool bridge);
// m5.3 finishing: one logic frame of the dying soldiers (their Die1/Die2
// stages, then the removal); Logic_Combat_AI calls it.
void Infantry_Dying_AI(void);

#endif
