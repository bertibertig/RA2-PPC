// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HoverLocomotionClass of game.exe 1.006 (HoverLocomotion.cpp,
// 0x004FB820..0x004FEF00; vtables 0x007A31EC ILocomotion, 0x007A32B4
// IPersistStream; CLSID {4A582742-9839-11D1-B709-00A024DDAFD1}): the
// amphibious hover transports (SAPC, LCRF; MovementZone=Amphibious,
// SpeedType=Hover). No tracks: the unit turns its own heading (a
// FacingClass with twice the type's ROT) towards the next cell centre and
// slides along it with a speed fraction that ramps up and down by the
// [General] HoverAcceleration/HoverBrake rules (boosted by HoverBoost on
// straight paths), bobbing on a sine wave around HoverHeight (Bob).
//
// `this` of the exe's ILocomotion methods is the object + 4; the field
// comments give the object offsets. The save stream is not ported.

#ifndef RA2_HOVERLOCOMOTION_H
#define RA2_HOVERLOCOMOTION_H

#include "Facing.h"
#include "Locomotion.h"

class HoverLocomotionClass : public LocomotionClass
{
public:
    // game.exe 0x004FB8D0 (constructor)
    HoverLocomotionClass(void);
    virtual ~HoverLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_HOVER; }

    // ---- Phase 7 (m7.2): the image (Locomotion.h) ----
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // ILocomotion (slot numbers in Locomotion.h)
    virtual void Link_To_Object(FootClass *object);      // 0x004FB960
    virtual bool Is_Moving(void);                        // 0x004FC880
    virtual CoordStruct Destination(void);               // 0x004FC900
    virtual CoordStruct Head_To_Coord(void);             // 0x004FC960
    virtual Matrix3D Draw_Matrix(int *key);              // 0x004FBBF0
    virtual Matrix3D Shadow_Matrix(int *key);            // 0x004FBF50
    virtual bool Process(void);                          // 0x004FBFC0
    virtual void Move_To(CoordStruct to);                // 0x004FC9E0
    virtual void Stop_Moving(void);                      // 0x004FDF40
    virtual void Do_Turn(short dir);                     // 0x004FDF90
    virtual bool Power_Off(void);                        // 0x004FE800
    virtual bool Is_Powered(void);                       // 0x004FE880
    virtual bool Is_Ion_Sensitive(void);                 // 0x004FE8B0
    virtual bool Push(short dir);                        // 0x004FEA20
    virtual bool Shove(short dir);                       // 0x004FEBD0
    virtual LayerType In_Which_Layer(void) { return LAYER_GROUND; }  // 0x004FED10
    virtual bool Is_Moving_Now(void);                    // 0x004FC8D0
    virtual void Mark_All_Occupation_Bits(int mark);     // 0x004FEDD0
    virtual bool Is_Moving_Here(CoordStruct to);         // 0x004FEE20

private:
    // game.exe 0x004FB9D0 (inferred name Bob): the height above the floor
    // (the HoverBob sine around the vertical velocity) and the vertical
    // velocity's lift, gravity and damping.
    void Bob(void);
    // game.exe 0x004FDAF0 (inferred name Velocity_AI): the heading and the
    // speed fraction towards HeadToCoord.
    void Velocity_AI(void);
    // game.exe 0x004FCBC0 (inferred name Next_Cell): HeadToCoord from the
    // next path step; the Can_Enter_Cell answer (MoveType), 7 when the
    // move ends. `retry`: a blocked step plans the path again once.
    int Next_Cell(bool retry);
    // game.exe 0x004FE0F0 (inferred name Path_AI): a new path when the
    // path ran out; `mode` for the path finder.
    void Path_AI(int mode);
    // game.exe 0x004FDFD0 (inferred name Trim_Path): the path cut to the
    // straight distance when following a unit or infantry.
    void Trim_Path(void);
    // game.exe 0x004FDA80 (inferred name Stop_Now): speed 0, HeadToCoord
    // given up.
    void Stop_Now(void);
    // game.exe 0x004FEC30 (inferred name Start_Spin): the random spin of a
    // shoved or powered-off hover (two Scen.Random draws).
    void Start_Spin(void);
    // The exe's inline "speed 0" (TargetSpeed, CurrentSpeed, Set_Speed(0)).
    void Halt(void);
    // The exe's inline "HeadToCoord given up" (its occupation bits cleared).
    void Clear_Head_To(void);

    CoordStruct DestinationCoord;  // +0x18 the move's target (Move_To)
    CoordStruct HeadToCoord;    // +0x24 the next cell's centre
    FacingClass Heading;        // +0x30 the direction of travel (ROT = type ROT * 2)
    double TargetSpeed;         // +0x48 the speed fraction wanted (0, 0.5, 1)
    double CurrentSpeed;        // +0x50 the speed fraction now
    double Boost;               // +0x58 HoverBoost on a straight path, else 1
    double ZVelocity;           // +0x60 the vertical velocity (leptons per frame)
    bool IsSpinning;            // +0x68
    int Spin;                   // +0x6C the spin left (DirType steps per frame, signed)
    bool IsPushed;              // +0x70 a push is under way (no turn, full speed)
};

#endif
