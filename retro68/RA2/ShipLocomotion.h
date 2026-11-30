// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ShipLocomotionClass of game.exe 1.006 (ShipLocomotion.cpp,
// 0x00675460..0x0067AE00; vtables 0x007AB204 IPersistStream, 0x007AB13C
// ILocomotion; CLSID {2BEA74E1-7CCA-11D3-BE14-00104B62A16C}): the naval
// units (Locomotor= of CARRIER, DEST, SUB, AEGIS, DRED, SQD, DLPH, HYD,
// VLAD, CRUISE, TUG, CDEST; MovementZone=Water, SpeedType=Float).
//
// In the exe the class is a second compilation of DriveLocomotionClass
// (m5.7-ship, function by function against 0x0049F430..0x004A4E90):
// the same object layout (0x6C bytes, the fields of DriveLocomotion.h),
// its own copies of the track tables (RawTracks 0x007AAD10, TurnTrack
// 0x007AADF0, the points 0x007A96D0..) that are byte-identical to
// Drive's (0x007A00A0, 0x007A0180, 0x0079EA60..), and the same code for
// every ILocomotion slot except Process. Slot 42 (Is_Really_Moving_Now)
// even points at Drive's 0x004A4C10. No rocking or bobbing: Draw_Matrix
// 0x00676010, Shadow_Matrix 0x006764C0 and Z_Adjust 0x0067A780 are
// Drive's code (the slope ramp key, then the facing matrix; Z 0).
//
// Address map (Ship = Drive): ctor 0x00675600 = 0x0049F640, dtor
// 0x006756A0 = 0x0049F6E0, Force_New_Slope 0x00675BF0 = 0x0049FC30,
// Is_Moving 0x00675C30 = 0x0049FC70, Is_Moving_Now 0x00675CD0 =
// 0x0049FD10, Destination 0x00675D40 = 0x0049FD80, Head_To_Coord
// 0x00675D70 = 0x0049FDB0, Move_To 0x00675DF0 = 0x0049FE30, Stop_Moving
// 0x00675EB0 = 0x0049FEF0, Draw_Matrix 0x00676010 = 0x004A0050,
// Shadow_Matrix 0x006764C0 = 0x004A0500, Unlimbo 0x00676580 =
// 0x004A05C0, Mark_Track 0x00676B20 = 0x004A0BC0, Force_Track 0x00676C90
// = 0x004A0D30, Stop_Driver 0x00676DF0 = 0x004A0E90, Start_Driver
// 0x00676E40 = 0x004A0EE0, Do_Turn 0x00676F30 = 0x004A0FD0, While_Moving
// 0x00676F60 = 0x004A1000, Start_Of_Move 0x006785C0 = 0x004A2670,
// Smooth_Turn 0x0067A690 = 0x004A4740, In_Which_Layer 0x0067A730 =
// 0x004A47E0, Arrived 0x0067A7A0 = 0x004A4850, Mark_All_Occupation_Bits
// 0x0067A7E0 = 0x004A4890, Is_Moving_Here 0x0067A830 = 0x004A48E0,
// Will_Jump_Tracks 0x0067AA10 = 0x004A4AC0, Lock/Unlock/Get_Track_Number/
// Get_Track_Index/Get_Speed_Accum 0x0067AAF0..0x0067AB30 =
// 0x004A4BA0..0x004A4BE0.
//
// The differences, all reproduced here or harmless for the port:
// - Process 0x006765B0 (ShipLocomotionClass::Process below): no chase of
//   an infantry NavCom between two tracks, and the wake every 8th frame
//   (Drive: 10th) and not for an Underwater type.
// - While_Moving: the slow-down uses the type's Speed (TechnoType +0x5A0)
//   where Drive calls the foot's vtable +0x338 (which returns the same
//   value); the port's Drive code already uses type->Speed.
// - Start_Of_Move: the +0x238 test (0x0068A680) comes before the two
//   busy tests (vtable +0x1BC/+0x1C0) instead of after; none of the three
//   is ported (all false), so the order makes no difference.

#ifndef RA2_SHIPLOCOMOTION_H
#define RA2_SHIPLOCOMOTION_H

#include "DriveLocomotion.h"

class ShipLocomotionClass : public DriveLocomotionClass
{
public:
    // game.exe 0x00675600 / 0x006756A0
    ShipLocomotionClass(void) {}
    virtual ~ShipLocomotionClass(void) {}
    virtual LocomotorKind Kind(void) const { return LOCO_SHIP; }

    // game.exe 0x006765B0
    virtual bool Process(void);
};

#endif
