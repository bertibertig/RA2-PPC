// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// m5.7-jumpjet: JumpjetLocomotionClass of game.exe 1.006
// (JumpjetLocomotion.cpp, 0x0052ECA0..0x005329A0; 0x90 bytes; vtables
// 0x007A52A4 ILocomotion, 0x007A536C IPersistStream; CLSID
// {92612C46-F71F-11D1-AC9F-006008055BB5}): the locomotor of the
// Rocketeer (JUMPJET), the Kirov (ZEP), the Nighthawk (SHAD) and the
// Hind (HIND).
//
// A state machine (State): on the ground (0) a move order lifts the
// object off (1, ascending to JumpjetHeight at JumpjetClimb leptons a
// frame); once a quarter (a balloon unit: half) of the height is reached
// it accelerates (JumpjetAccel) towards JumpjetSpeed and turns
// (JumpjetTurnRate) towards the destination; cruising (3) slows down
// near the destination and in sharp turns, follows the ground ahead
// (the cell's floor, buildings, 0x55 over a techno) and wobbles
// (JumpjetWobbles, JumpjetDeviation) unless JumpjetNoWobbles. Within 20
// leptons it snaps onto the destination and hovers (2), holding the cell
// (CellClass +0xE0) against other jumpjets (a held cell sends it to a
// random neighbour, a Scen.Random draw), or, without a target and not a
// balloon, descends (4) and lands (back to 0). A crashing owner (Techno
// +0x37D) drops by JumpjetCrash a frame, spinning (5), and ends on the
// ground (6).
//
// The layer: ground at height 0, top at or above JumpjetHeight, air in
// between (the owner moves between the layers when it changes). The
// draw and shadow matrices and points are LocomotionClass's (the exe's
// vtable keeps 0x0053D030 and 0x0053D1C0).
//
// Not ported: the aircraft tracker (AircraftTrackerClass 0x00839EA0,
// Add/Update/Remove; nothing reads it yet), the radio message to the
// factory that built the object (0x117B), the AI script event
// 0x00615360 (owner +0x408), the shroud/discovery updates of the move,
// the building in the way (0x00450CB0, laser fences), TechnoClass
// 0x006D5E90 after landing, the ion storm (HouseClass
// 0x0051FC80 is always false in 1.006, so the branches are dead), the
// destruction of an object that cannot find a cell to land in
// (Stop_Moving), the 0x117C crash message (FootClass::Jumpjet_Crash_Landed
// hook), IPersistStream (save games, Phase 7).

#ifndef RA2_JUMPJETLOCOMOTION_H
#define RA2_JUMPJETLOCOMOTION_H

#include "Facing.h"
#include "Locomotion.h"

class JumpjetLocomotionClass : public LocomotionClass
{
public:
    enum JumpjetState {
        JJ_GROUNDED = 0,
        JJ_ASCENDING = 1,
        JJ_HOVERING = 2,
        JJ_CRUISING = 3,
        JJ_DESCENDING = 4,
        JJ_CRASHING = 5,
        JJ_CRASHED = 6
    };

    // game.exe 0x0052F160
    JumpjetLocomotionClass(void);
    virtual ~JumpjetLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_JUMPJET; }

    // ---- Phase 7 (m7.2): the image (Locomotion.h) ----
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // Slot 3 (0x0052F230): the type's Jumpjet* values.
    virtual void Link_To_Object(FootClass *object);
    // Slot 4 (0x0052F350)
    virtual bool Is_Moving(void) { return IsMoving; }
    // Slot 5 (0x0052F360)
    virtual CoordStruct Destination(void);
    // Slot 6 (0x005312D0): the owner's coordinate on the ground, else the
    // destination.
    virtual CoordStruct Head_To_Coord(void);
    // Slot 16 (0x0052F3C0)
    virtual bool Process(void);
    // Slot 17 (0x0052F600)
    virtual void Move_To(CoordStruct to);
    // Slot 18 (0x0052F960): a jumpjet in flight does not stop; it heads
    // for the nearest cell it can be in.
    virtual void Stop_Moving(void);
    // Slot 19 (0x0052FB70)
    virtual void Do_Turn(short dir);
    // Slot 29 (0x0052FC10)
    virtual LayerType In_Which_Layer(void);
    // Slot 32 (0x00530AE0): not on the ground and not hovering.
    virtual bool Is_Moving_Now(void);
    // Slot 39 (0x00531250)
    virtual void Mark_All_Occupation_Bits(int mark);

    // Port: the state for the trace and the logs.
    int Get_State(void) const { return State; }

    int TurnRate;               // +0x18
    int Speed;                  // +0x1C
    float Climb;                // +0x20
    float Crash;                // +0x24
    int Height;                 // +0x28 at least two levels (208)
    float Accel;                // +0x2C
    float Wobbles;              // +0x30
    int Deviation;              // +0x34
    bool NoWobbles;             // +0x38
    CoordStruct DestinationCoord;   // +0x3C
    bool IsMoving;              // +0x48
    int State;                  // +0x4C JumpjetState
    FacingClass Facing;         // +0x50 (a FacingClass* in the exe's Link)
    double CurrentSpeed;        // +0x68
    double TargetSpeed;         // +0x70
    int TargetHeight;           // +0x78
    double WobblePhase;         // +0x80
    bool Reserved;              // +0x88 the occupation bits at the landing spot are marked

private:
    // game.exe 0x0052FCA0 / 0x0052FD50 / 0x0052FFF0 / 0x00530180 /
    // 0x00530550 / 0x00530940 (inferred names): the states.
    void Process_Grounded(void);
    void Process_Ascending(void);
    void Process_Hovering(void);
    void Process_Cruising(void);
    void Process_Descending(void);
    void Process_Crashing(void);
    // game.exe 0x00530B00 (inferred name Movement_AI): speed, height and
    // position of one frame.
    void Movement_AI(void);
    // game.exe 0x00531140 (inferred name Ground_Ahead): the height to fly
    // over at and ahead of the owner.
    int Ground_Ahead(void);
    // The owner's height above the floor without the bridge deck it may
    // be below (the inline test of the states).
    int Height_Over_Ground(void);
    // The inline retarget of a jumpjet whose cell is held: a random
    // neighbour (Scen.Random) of `cell` (the owner's).
    void Move_To_Neighbour(CellStruct const &cell);
    // Port: the state change log ("Jumpjet: ...").
    void Set_State(int state);
};

#endif
