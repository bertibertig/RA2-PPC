// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WalkLocomotionClass of game.exe 1.006 (WalkLocomotion.cpp; 0x3C bytes;
// vtables 0x007AEBA0 IPersistStream, 0x007AEAD8 ILocomotion, 0x007AEAB4
// IPiggyback; CLSID {4A582744-9839-11D1-B709-00A024DDAFD1}): the infantry
// locomotor. It walks from infantry spot to infantry spot along the
// owner's PathDirections (FootClass, filled by the path finder): Movement_AI
// takes the next path step, reserves a spot in the next cell (Set_Head_To,
// CellClass::FindInfantrySubposition) and then moves the owner straight at
// it, Current_Speed() leptons a frame along the direction from its centre
// (Fast_ArcTan2, Fast_Sin/Fast_Cos), until it is closer than 17 leptons;
// there it snaps onto the spot, shifts the path and calls Per_Cell_Process.
// The owner's facing is set (not turned) to that direction every frame.
//
// Not ported: tubes (dir 8, no RA2 map uses them; the exe's failure branch
// is taken), bridges (the deck level and the Move_To height term), crates,
// gates, the scatter of a blocking friend (CellClass::Scatter_Content),
// cloak reveal, attacking a wall or object in the way, the scold sound,
// IPiggyback and IPersistStream (save games, Phase 7).

#ifndef RA2_WALKLOCOMOTION_H
#define RA2_WALKLOCOMOTION_H

#include "Locomotion.h"

class WalkLocomotionClass : public LocomotionClass
{
public:
    // game.exe 0x0071DE00 / 0x0071DE70
    WalkLocomotionClass(void);
    virtual ~WalkLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_WALK; }

    // ---- Phase 7 (m7.2): the image (Locomotion.h) ----
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // Slot 4 (0x0071DEA0)
    virtual bool Is_Moving(void) { return IsMoving; }
    // Slot 5 (0x0071DF10): the destination while moving, else empty.
    virtual CoordStruct Destination(void);
    // Slot 6 (0x0071DF70): the spot walked to, else the owner's coordinate.
    virtual CoordStruct Head_To_Coord(void);
    // Slot 16 (0x0071DFF0): one frame of Movement_AI; true while moving.
    virtual bool Process(void);
    // Slot 17 (0x0071E020)
    virtual void Move_To(CoordStruct to);
    // Slot 18 (0x0071E110)
    virtual void Stop_Moving(void);
    // Slot 19 (0x0071E170): the owner's body facing set to `dir`.
    virtual void Do_Turn(short dir);
    // Slot 29 (0x0071FAA0)
    virtual LayerType In_Which_Layer(void) { return LAYER_GROUND; }
    // Slot 30 (0x0071E1A0)
    virtual void Force_Immediate_Destination(CoordStruct coord);
    // Slot 32 (0x0071DEB0)
    virtual bool Is_Moving_Now(void);
    // Slot 39 (0x0071FCE0): `mark` 0 clears the owner's spot bit at the
    // head-to coordinate; marking does nothing.
    virtual void Mark_All_Occupation_Bits(int mark);
    // Slot 40 (0x0071FD30)
    virtual bool Is_Moving_Here(CoordStruct to);
    // Slot 42 (0x0071FDD0) / 43 (0x0071FE20)
    virtual bool Is_Really_Moving_Now(void) { return IsReallyMoving; }
    virtual void Stop_Movement_Animation(void) { IsReallyMoving = false; }

    CoordStruct DestinationCoord;   // +0x1C
    CoordStruct HeadToCoord;        // +0x28 the spot walked to (empty when none)
    bool IsMoving;                  // +0x34
    bool IsInProcess;               // +0x35
    bool IsReallyMoving;            // +0x36
    // +0x38 Piggybackee (IPiggyback): not ported.

private:
    // game.exe 0x0071E220 (inferred name): the movement of one frame;
    // `retry` false on the re-entry after a blocked step restarted the path.
    void Movement_AI(bool retry);
    // game.exe 0x0071F590 (inferred name): moves the owner's spot
    // reservation to a free spot in the cell of `want` (empty: back to the
    // owner's coordinate); false when there is none.
    bool Set_Head_To(CoordStruct const &want);
    // The exe's inline path restart of a blocked step (three places).
    void Restart_Path(void);
};

// game.exe 0x004BA600 (Fast_ArcTan2, the math module of Fast_Sin; kept here
// with its only user so far): atan2(y, x) from the 4097-entry table
// 0x00813DF4, in float precision except for the pi - r of x < 0 (double).
// Call it under the game's chop rounding (Combat_Chop).
double Fast_ArcTan2(double y, double x);

#endif
