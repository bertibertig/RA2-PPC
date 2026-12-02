// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TeleportLocomotionClass of game.exe 1.006 (TeleportLocomotion.cpp,
// 0x006DFBB0..0x006E1E00; vtables 0x007AD1A8 ILocomotion, 0x007AD270
// IPersistStream, 0x007AD184 IPiggyback at object +0x18; CLSID
// {4A582747-9839-11D1-B709-00A024DDAFD1}): the chrono units (CLEG,
// CCOMAND, CIVAN infantry; CMIN, CMON vehicles). A move order picks a
// free cell at the target (Pick_Destination) and the next Process jumps
// there at once: a WarpOut anim at both ends, then the unit stays frozen
// (TechnoClass WarpingOut: no firing, no new moves) for the distance
// divided by [General] ChronoDistanceFactor frames, at least
// ChronoMinimumDelay.
//
// The locomotor's states 1..7 run the chronosphere's and the chrono
// weapon's warp (TechnoClass IsImmobilized and +0x214); the port has
// neither yet: state 1, 6 and 7 are reconstructed, 2..5 (the placement
// at ChronoDestCoords, the water test) are logged as not ported.
//
// `this` of the exe's ILocomotion methods is the object + 4; the field
// comments give the object offsets. The IPiggyback interface (no
// teleporter carries another locomotor in 1.006's rules) and the save
// stream are not ported.

#ifndef RA2_TELEPORTLOCOMOTION_H
#define RA2_TELEPORTLOCOMOTION_H

#include "Ftimer.h"
#include "Locomotion.h"

class TeleportLocomotionClass : public LocomotionClass
{
public:
    // game.exe 0x006DFCA0 (constructor)
    TeleportLocomotionClass(void);
    virtual ~TeleportLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_TELEPORT; }

    // ---- Phase 7 (m7.2): the image (Locomotion.h) ----
    virtual void Persist(PersistImage &image);
    virtual LocomotionClass **Piggyback_Slot(void) { return &Piggybackee; }
    // ---- end Phase 7 ----

    // ILocomotion (slot numbers in Locomotion.h)
    virtual bool Is_Moving(void);                        // 0x006DFD20
    virtual CoordStruct Destination(void);               // 0x006DFD40
    virtual bool Process(void);                          // 0x006E0E10
    virtual void Move_To(CoordStruct to);                // 0x006DFDA0
    virtual void Stop_Moving(void);                      // 0x006DFED0
    virtual void Do_Turn(short dir);                     // 0x006E0DE0
    virtual LayerType In_Which_Layer(void) { return LAYER_GROUND; }  // 0x006E18F0
    virtual bool Is_Moving_Now(void) { return Is_Moving(); }        // 0x004A6590
    virtual void Mark_All_Occupation_Bits(int mark);     // 0x006E1B50

private:
    // game.exe 0x006E06B0 (inferred name Pick_Destination): the cell (a
    // free infantry spot) the jump lands on, into Target; false when
    // there is none.
    bool Pick_Destination(CoordStruct const &to);
    // game.exe 0x006E16F0 (inferred name Timer_Check, primary vtable
    // +0x28): the frozen time over: WarpingOut cleared, the chrono state
    // advanced.
    void Timer_Check(void);
    // The jump itself (Process, state 0 with a move).
    void Teleport(void);

    CoordStruct MovingTo;       // +0x1C the move's target (Destination while moving)
    CoordStruct Target;         // +0x28 the picked landing coordinate
    bool IsMoving;              // +0x34
    bool Unknown35;             // +0x35
    bool Unknown36;             // +0x36 (cleared by Stop_Moving)
    int State;                  // +0x38 0 normal, 1..7 the chronosphere's warp
    CDTimerClass Timer;         // +0x3C the frozen time (Timer_Check)
    LocomotionClass *Piggybackee;  // +0x48 (IPiggyback; never set in the port)
};

#endif
