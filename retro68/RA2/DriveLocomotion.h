// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// DriveLocomotionClass of game.exe 1.006 (DriveLocomotion.cpp,
// 0x0049F430..0x004A4E90; vtables 0x007A0594 IPersistStream, 0x007A04CC
// ILocomotion, 0x007A04A8 IPiggyback; CLSID 0x007A1F70): the tracked and
// wheeled vehicles. The ancestor is RA1's DriveClass (DRIVE.CPP): the
// unit follows precomputed tracks of points one or two cells long
// (TurnTrack picks the track for the current and the next path
// direction, mirrored and rotated by its flags), one point per 7 units
// of the speed accumulator, with the occupation bits of the cells it
// drives into marked ahead (Mark_Track).
//
// `this` of the exe's ILocomotion methods is the object + 4; the field
// comments give the object offsets. The IPiggyback interface (Begin/End
// piggyback, used by the chrono and teleport locomotors) and the save
// stream are not ported yet.

#ifndef RA2_DRIVELOCOMOTION_H
#define RA2_DRIVELOCOMOTION_H

#include "Locomotion.h"

// 0x0079EA60..: one point of a track: the offset from the track's end
// cell centre (HeadToCoord) in leptons and the body facing (DirType).
struct TrackPoint {
    int X;
    int Y;
    int Facing;
};

// 0x007A00A0 RawTracks[14] (RA1 RawTrackType): the points (a (0,0) at an
// index other than 0 ends them), the point where a unit may jump into
// the next turn track (-1 none), the entry point of that next track and
// the point where the track crosses into its second cell (-1 none).
struct RawTrackType {
    TrackPoint const *Track;
    int Jump;
    int Entry;
    int Cell;
};

// 0x007A0180 TurnTrack[67] (RA1 TrackControlType): per (current
// direction * 8 + next direction), the track, the short track used when
// starting from a standstill, the facing of the track's end and the
// flags; 64..66 are the factory exit tracks.
struct TurnTrackType {
    signed char Track;
    signed char StartTrack;
    int Facing;
    int Flag;
};

// TurnTrack flags (RA1 DriveClass F_T, F_X, F_Y, F_D).
enum {
    TRACK_F_T = 1,  // transpose X and Y
    TRACK_F_X = 2,  // mirror X
    TRACK_F_Y = 4,  // mirror Y
    TRACK_F_D = 8   // the track spans two cells
};

class DriveLocomotionClass : public LocomotionClass
{
public:
    // game.exe 0x0049F640 / 0x0049F6E0
    DriveLocomotionClass(void);
    virtual ~DriveLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_DRIVE; }

    // ---- Phase 7 (m7.2): the image (Locomotion.h) ----
    virtual void Persist(PersistImage &image);
    virtual LocomotionClass **Piggyback_Slot(void) { return &Piggybackee; }
    // ---- end Phase 7 ----

    // ILocomotion (slot numbers in Locomotion.h)
    virtual bool Is_Moving(void);                        // 0x0049FC70
    virtual CoordStruct Destination(void);               // 0x0049FD80
    virtual CoordStruct Head_To_Coord(void);             // 0x0049FDB0
    virtual Matrix3D Draw_Matrix(int *key);              // 0x004A0050
    virtual Matrix3D Shadow_Matrix(int *key);            // 0x004A0500
    virtual int Z_Adjust(void) { return 0; }             // 0x004A4830
    virtual bool Process(void);                          // 0x004A05F0
    virtual void Move_To(CoordStruct to);                // 0x0049FE30
    virtual void Stop_Moving(void);                      // 0x0049FEF0
    virtual void Do_Turn(short dir);                     // 0x004A0FD0
    virtual void Unlimbo(void);                          // 0x004A05C0
    virtual void Force_Track(int track, CoordStruct coord);  // 0x004A0D30
    virtual LayerType In_Which_Layer(void) { return LAYER_GROUND; }  // 0x004A47E0
    virtual void Force_New_Slope(int ramp);              // 0x0049FC30
    virtual bool Is_Moving_Now(void);                    // 0x0049FD10
    virtual void Mark_All_Occupation_Bits(int mark);     // 0x004A4890
    virtual bool Is_Moving_Here(CoordStruct to);         // 0x004A48E0
    virtual bool Will_Jump_Tracks(void);                 // 0x004A4AC0
    virtual bool Is_Really_Moving_Now(void);             // 0x004A4C10
    virtual void Lock(void) { UnLocked = false; }        // 0x004A4BA0
    virtual void Unlock(void) { UnLocked = true; }       // 0x004A4BB0
    virtual int Get_Track_Number(void) { return TrackNumber; }  // 0x004A4BC0
    virtual int Get_Track_Index(void) { return TrackIndex; }    // 0x004A4BD0
    virtual int Get_Speed_Accum(void) { return SpeedAccum; }    // 0x004A4BE0

    // The ramp the body is drawn on (Objdraw: the slope matrix).
    int Current_Ramp(void) const { return CurrentRamp; }

    static TurnTrackType const TurnTrack[67];
    static RawTrackType const RawTracks[14];

protected:
    // m5.7-ship: protected (was private) so that ShipLocomotionClass
    // (ShipLocomotion.cpp), the exe's copy of this class with the same
    // layout and tables, shares the track code.
    // game.exe 0x004A2670 (RA1 Start_Of_Move): the next track from the
    // path; true = try again next frame.
    bool Start_Of_Move(bool &out, bool retry, bool straight);
    // game.exe 0x004A373B / 0x004A4234 (part of Start_Of_Move)
    bool Close_Enough_Stop(bool &result, class CellClass *blocked);
    // game.exe 0x004A1000 (RA1 While_Moving): one frame along the track;
    // true when the unit went idle.
    bool While_Moving(bool nospeed);
    // game.exe 0x004A0BC0 (RA1 Mark_Track): the occupation bits of the
    // track's cells (0 up, 1 and 3 down, 2 nothing).
    void Mark_Track(CoordStruct const &headto, int mark);
    // game.exe 0x004A4740 (RA1 Smooth_Turn): a track point turned by the
    // track's flags, relative to HeadToCoord (Z not written: the caller's).
    void Smooth_Turn(CoordStruct &out, TrackPoint const &point, int &facing) const;
    // game.exe 0x004A0E90 / 0x004A0EE0 (RA1 Stop_Driver / Start_Driver).
    bool Stop_Driver(void);
    bool Start_Driver(CoordStruct const &headto);
    // game.exe 0x004A4850 (inferred name Arrived): the destination reached.
    void Arrived(void);
    // The track (RawTracks index) the unit is on.
    int Track_Of(int number) const
    {
        return IsOnShortTrack ? TurnTrack[number].StartTrack : TurnTrack[number].Track;
    }

    int CurrentRamp;            // +0x1C the ramp (cell +0x11C) drawn
    int PreviousRamp;           // +0x20 the ramp before the last change
    int SlopeTimerStart;        // +0x24 SlopeTimer (Frame at the change)
    int SlopeTimerLeft;         // +0x2C (3 on a change)
    int SlopeRate;              // +0x30 (3 on a change, 0 forced)
    CoordStruct DestinationCoord;  // +0x34 the move's target (Move_To)
    CoordStruct HeadToCoord;    // +0x40 the current track's end
    int SpeedAccum;             // +0x4C the sub-point accumulator (7 per point)
    double TargetSpeed;         // +0x50 the speed fraction to reach
    int TrackNumber;            // +0x58 TurnTrack index (-1 none)
    int TrackIndex;             // +0x5C the point of the track
    bool IsOnShortTrack;        // +0x60
    bool IsTurretLockedDown;    // +0x61
    bool IsRotating;            // +0x62 the body turns in place
    bool IsDriving;             // +0x63 a track is being driven
    bool IsRocking;             // +0x64 a crushable overlay ahead: straight tracks
    bool UnLocked;              // +0x65 (1)
    LocomotionClass *Piggybackee;  // +0x68
};

#endif
