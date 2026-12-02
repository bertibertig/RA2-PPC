// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RocketLocomotionClass of game.exe 1.006 (RocketLocomotion.cpp; 0x58
// bytes; vtables 0x007A8FA4 IPersistStream, 0x007A8EDC ILocomotion; CLSID
// {B7B49766-E576-11D3-9BD9-00104B972FE8}): the flight of the V3 rocket
// (aircraft V3ROCKET, spawned by the V3 launcher) and the Dreadnought's
// missile (DMISL). Phase 5 m5.7.
//
// The rocket is an AircraftClass the spawn manager (SpawnManager.cpp)
// unlimbos on its launcher. Its first Move_To fixes the target point
// (later ones are ignored) and starts the flight, a state machine:
//   1 pause     PauseFrames on the launcher (speed 0)
//   2 tilt      the pitch goes from PitchInitial to PitchFinal (x pi/2)
//               over TiltFrames; at the end the take-off anim V3TAKOFF
//   3 raise     the speed grows by Acceleration a frame (up to the
//               type's Speed) until the height reaches Altitude; the
//               horizontal distance to the target is kept
//   4 cruise    LazyCurve (V3): the pitch blends from PitchFinal to the
//               direct line to the target by the distance flown;
//               without (DMisl): it levels off by TurnRate a frame and
//               dives once the target is no farther than the height
//   5 dive      the pitch turns by TurnRate a frame onto the target
// Each frame the body turns towards the target (Set_Desired) and moves
// Speed leptons along its pitch and body facing. The nose (BodyLength
// ahead) at or below the target height, or the rocket's death, detonates
// it: the [CombatDamage] V3Warhead/DMislWarhead (the Elite ones when its
// launcher is elite) with Damage/EliteDamage at the nose, the warhead's
// explosion anim, the rocket removed. The values are [General]
// V3Rocket*/DMisl* (RocketRulesStruct, RULES.INI and the map's
// overrides; the rocket's type chooses the set).
//
// Not ported: the AircraftTracker (0x004131E0/0x00413600/0x00413310:
// rockets are not in its cells, so explosions do not hit them), the
// launch sound (the type's AuxSound1), the Bright flash (0x0047F600),
// IPersistStream (save games, Phase 7).

#ifndef RA2_ROCKETLOCOMOTION_H
#define RA2_ROCKETLOCOMOTION_H

#include "Ftimer.h"
#include "Locomotion.h"

class AircraftTypeClass;
class CCINIClass;
class WarheadTypeClass;

// RulesClass +0x408 ([General] V3Rocket*) and +0x438 (DMisl*), 0x30 bytes
// each; the warheads are [CombatDamage] (RulesClass +0xC78.. +0xC84).
struct RocketRulesStruct {
    int PauseFrames;                // +0x00
    int TiltFrames;                 // +0x04
    float PitchInitial;             // +0x08 (0 horizontal .. 1 vertical)
    float PitchFinal;               // +0x0C
    float TurnRate;                 // +0x10 (radians a frame)
    float Acceleration;             // +0x14 (leptons a frame per frame)
    int Altitude;                   // +0x18 (leptons)
    int Damage;                     // +0x1C
    int EliteDamage;                // +0x20
    int BodyLength;                 // +0x24 (leptons)
    bool LazyCurve;                 // +0x28
    AircraftTypeClass *Type;        // +0x2C
    WarheadTypeClass *Warhead;      // RulesClass +0xC78 / +0xC7C
    WarheadTypeClass *EliteWarhead; // RulesClass +0xC80 / +0xC84
};
enum { ROCKET_V3 = 0, ROCKET_DMISL = 1 };
extern RocketRulesStruct RocketRules[2];

// game.exe 0x00647F40's V3Rocket*/DMisl* part and 0x00646C60's warheads:
// RulesClass::Process calls it with RULES.INI and with the map (its
// [General] overrides, ALL01T: V3RocketAltitude=DMislAltitude=1550).
void Read_Rocket_Rules(CCINIClass &ini);

class RocketLocomotionClass : public LocomotionClass
{
public:
    // game.exe 0x0063DAC0 / 0x0063DB30
    RocketLocomotionClass(void);
    virtual ~RocketLocomotionClass(void);
    virtual LocomotorKind Kind(void) const { return LOCO_ROCKET; }

    // ---- Phase 7 (m7.2): the image (Locomotion.h) ----
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // Slot 4 (0x0063DB50): a target point is set.
    virtual bool Is_Moving(void);
    // Slot 5 (0x0063DBB0)
    virtual CoordStruct Destination(void) { return DestinationCoord; }
    // Slot 9 (0x0063EC00): the body facing and the pitch.
    virtual Matrix3D Draw_Matrix(int *key);
    // Slot 16 (0x0063DE90): one frame of flight; true while it has a target.
    virtual bool Process(void);
    // Slot 17 (0x0063EA80): the first call sets the target and starts.
    virtual void Move_To(CoordStruct to);
    // Slot 18 (0x0063EB50): nothing (a rocket does not stop).
    virtual void Stop_Moving(void) {}
    // Slot 29 (0x0063EBF0)
    virtual LayerType In_Which_Layer(void) { return LAYER_AIR; }
    // Slot 32 (0x0063DB90): raising, cruising or diving.
    virtual bool Is_Moving_Now(void) { return State >= 3 && State <= 5; }

    // game.exe 0x0063DBE0 (inferred name Nose_Coord): the point `length`
    // leptons ahead of the owner's coordinate along the pitch and the
    // body facing.
    CoordStruct Nose_Coord(int length) const;
    // game.exe 0x0063DCF0 (inferred name Check_Impact): the nose at or
    // below the target height (or a bridge deck's) detonates the rocket;
    // true then.
    bool Check_Impact(RocketRulesStruct const &rules);
    // game.exe 0x0063DE10 (inferred name Target_Pitch): the pitch of the
    // line from the owner to the target (-pi/2 straight above it).
    double Target_Pitch(void) const;
    // game.exe 0x0063E7D0 (inferred name Explode): the damage at the
    // nose, the anim, the rocket removed.
    void Explode(void);
    // The set of rules of the owner's type (V3 or else DMisl).
    RocketRulesStruct const &Rules(void) const;

    // The offsets are the exe object's (the ILocomotion pointer is +4).
    CoordStruct DestinationCoord;   // +0x18 (empty: no target yet)
    CDTimerClass MissionTimer;      // +0x24 the pause and tilt timer
    int MissionDuration;            // +0x30 its length (the tilt fraction)
    CDTimerClass TrailerTimer;      // +0x34 the V3TRAIL anims, every 3 frames
    int State;                      // +0x40 (0 idle, 1..5 above)
    double Speed;                   // +0x48 leptons a frame
    float Pitch;                    // +0x50 radians (0 level, pi/2 up)
    int ApogeeDistance;             // +0x54 the horizontal distance at the end of the raise
};

#endif
