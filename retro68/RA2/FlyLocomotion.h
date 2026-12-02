// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FlyLocomotionClass of game.exe 1.006 (FlyLocomotion.cpp; 0x60 bytes;
// constructor 0x004BC110, ILocomotion vtable 0x007A1004; CLSID
// {4A582746-9839-11D1-B709-00A024DDAFD1}): the aircraft locomotor
// (ORCA, BEAG, ASW, HORNET, PDPLANE, CARGOPLANE in RA2 1.006).
//
// An aircraft flies straight along its body facing at Apparent_Speed =
// ftol(type Speed * speed fraction) leptons a frame (Movement_AI
// 0x004BCD50). Fly_To (0x004BE720) turns the facing at the destination
// (Fast_ArcTan2) and picks the target height (the type's flight level) and
// the target speed fraction (0 / 0.5 / 0.75 inside 0x80 / 0x200 / 0x300
// leptons, or distance / SlowdownDistance); the current fraction follows
// it by 0.1 a frame. The height climbs 20 a frame (10 loaded, 16 for a
// dropship) and sinks by a twentieth of the difference (20..50). At the
// destination cell an aircraft that may land starts landing (Start_Landing
// 0x004BF1F0, Landing_AI 0x004BDFB0) and takes off again with the next
// Move_To (Takeoff 0x004BF0D0). In the air it is in LAYER_TOP.
//
// The aircraft's IFlyControl interface (AircraftClass +0x5A8) is
// AircraftClass's Fly_* methods in the port (Aircraft.h).
//
// Not ported (logged where they would act): the AircraftTracker (a
// spatial index the exe keeps for anti-air scans), Power_Off crashes of
// aircraft (no RA2 aircraft is ion sensitive), the crash fall's death
// weapon and debris (the aircraft is destroyed on impact), HunterSeeker
// (a Tiberian Sun type; RA2 1.006 has none), the off-map push-back of
// 0x00491750, IPersistStream (Phase 7).

#ifndef RA2_FLYLOCOMOTION_H
#define RA2_FLYLOCOMOTION_H

#include "Locomotion.h"

class AircraftClass;

class FlyLocomotionClass : public LocomotionClass
{
public:
    // game.exe 0x004BC110
    FlyLocomotionClass(void);
    virtual ~FlyLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_FLY; }

    // ---- Phase 7 (m7.2): the image (Locomotion.h) ----
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // Slot 3 (0x004BC190): AirportBound when the owner is an aircraft of
    // an AirportBound= type.
    virtual void Link_To_Object(FootClass *object);
    // Slot 4 (0x004BF3E0): moving, or the owner pitched forward.
    virtual bool Is_Moving(void);
    // Slot 5 (0x004BF410)
    virtual CoordStruct Destination(void);
    // Slot 9 (0x004BED90): the body facing, the pitch while faster than
    // PitchSpeed and the roll while turning.
    virtual Matrix3D Draw_Matrix(int *key);
    // Slot 11 (0x004BEFB0): the bob of a flying, non-dropship aircraft
    // above its landing altitude, sin((Frame % 20) * pi/10) pixels.
    virtual Point2D Draw_Point(void);
    // Slot 12 (0x004BF060): (0, 0).
    virtual Point2D Shadow_Point(void);
    // Slot 16 (0x004BC2B0)
    virtual bool Process(void);
    // Slot 17 (0x004BC3E0)
    virtual void Move_To(CoordStruct to);
    // Slot 18 (0x004BC730): land at (or near) the current cell.
    virtual void Stop_Moving(void);
    // Slot 19 (0x004BF3C0): FacingClass::Set_Desired of the body.
    virtual void Do_Turn(short dir);
    // Slot 29 (0x004BF470): LAYER_TOP above the ground, else LAYER_GROUND.
    virtual LayerType In_Which_Layer(void);
    // Slot 32 (0x004BF580)
    virtual bool Is_Moving_Now(void) { return CurrentSpeed != 0.0; }
    // Slot 33 (0x004BF5A0)
    virtual int Apparent_Speed(void);
    // Slot 36 (0x004BF5D0): 1 landing, 0 taking off, 2 moving, 3 idle.
    virtual int Get_Status(void);

    // game.exe 0x004BF0D0 (Takeoff, inferred name)
    void Takeoff(void);
    // game.exe 0x004BF1F0 (Start_Landing, inferred name)
    void Start_Landing(void);

    bool AirportBound;              // +0x18
    CoordStruct DestinationCoord;   // +0x1C (empty: none)
    CoordStruct Coord28;            // +0x28 (empty; never read in 1.006's movement)
    bool IsMoving;                  // +0x34
    int TargetHeight;               // +0x38 the height Movement_AI climbs or sinks to
    double TargetSpeed;             // +0x40 the speed fraction Movement_AI ramps to
    double CurrentSpeed;            // +0x48 the speed fraction (0..1)
    bool IsTakingOff;               // +0x50
    bool IsLanding;                 // +0x51
    bool LandingAnimDone;           // +0x52 (the landing sound/anim played)
    bool IsCrashing;                // +0x53 (Power_Off)
    int CrashRate;                  // +0x54
    int FallAccum;                  // +0x58 the crash fall
    bool NoLanding;                 // +0x5C fly through the destination, do not land

private:
    // game.exe 0x004BCD50 (Movement_AI, inferred name)
    void Movement_AI(void);
    // game.exe 0x004BE720 (Fly_To, inferred name): the facing, target height
    // and speed for `coord`; `adjust` with the speed steps. The distance.
    int Fly_To(bool adjust, CoordStruct coord);
    // game.exe 0x004BCA00 (inferred name): the landing/take-off step and
    // the layer change it causes.
    void Layer_Change(void);
    // game.exe 0x004BCC60 (inferred name): a retreating aircraft that left
    // the usable area is removed with its passengers.
    bool Leave_Map(void);
    // game.exe 0x004BDD10 (inferred name): the crash roll of Power_Off.
    void Crash_AI(void);
    // game.exe 0x004BDDF0 (Takeoff_AI, inferred name)
    void Takeoff_AI(void);
    // game.exe 0x004BDFB0 (Landing_AI, inferred name)
    void Landing_AI(void);
    // game.exe 0x004BF8F0 (inferred name): false while the aircraft keeps
    // full speed through its destination (a locked paradrop, a loaded
    // fighter run).
    bool Should_Slow_Down(void);
    AircraftClass *Aircraft(void) const;
};

#endif
