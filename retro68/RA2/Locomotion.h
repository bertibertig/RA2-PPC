// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LocomotionClass of game.exe 1.006 (Locomotion.cpp; vtables 0x007A33B4,
// ILocomotion 0x007A32EC) and the locomotor factory.
//
// In the exe every locomotor is a COM object (IPersistStream, ILocomotion,
// some IPiggyback), made by CoCreateInstance from the type's Locomotor=
// CLSID (Create_Locomotor 0x0041B650) and linked to its foot object. The
// port keeps the ILocomotion methods as plain virtuals in the
// interface's slot order (slot = ILocomotion vtable offset / 4; the
// comments give the slot) and makes the object with new; the identity
// test the exe does through IPersist::GetClassID is Kind(). Save games
// (IPersistStream) follow in Phase 7. Values the exe returns through a
// hidden result pointer are returned by value.
//
// Ground locomotors: DriveLocomotionClass (DriveLocomotion.cpp, tanks),
// WalkLocomotionClass (WalkLocomotion.cpp, infantry); Hover, Mech and Ship
// follow. Fly, Jumpjet, Rocket, Teleport, Tunnel and DropPod are a later
// wave: Create_Locomotor gives them a StubLocomotionClass that never
// moves (logged once per kind).

#ifndef RA2_LOCOMOTION_H
#define RA2_LOCOMOTION_H

#include "Coord.h"
#include "Matrix3d.h"
#include "Object.h"

class FootClass;
class CellClass;

// The CLSIDs of 0x007A1F60.. ({4A582741-9839-11D1-B709-00A024DDAFD1} Drive, ...).
enum LocomotorKind {
    LOCO_NONE = -1,
    LOCO_BASE = 0,      // {4A582740-...} (no class)
    LOCO_DRIVE,         // {4A582741-9839-11D1-B709-00A024DDAFD1}
    LOCO_HOVER,         // {4A582742-...}
    LOCO_TUNNEL,        // {4A582743-...}
    LOCO_WALK,          // {4A582744-...}
    LOCO_DROPPOD,       // {4A582745-...}
    LOCO_FLY,           // {4A582746-...}
    LOCO_TELEPORT,      // {4A582747-...}
    LOCO_MECH,          // {55D141B8-DB94-11D1-AC98-006008055BB5}
    LOCO_SHIP,          // {2BEA74E1-7CCA-11D3-BE14-00104B62A16C}
    LOCO_JUMPJET,       // {92612C46-F71F-11D1-AC9F-006008055BB5}
    LOCO_ROCKET,        // {B7B49766-E576-11D3-9BD9-00104B972FE8}
    LOCO_KIND_COUNT
};

// The kind of a Locomotor= CLSID text ("{...}", case ignored); LOCO_NONE
// for an unknown or empty one.
LocomotorKind Locomotor_Kind(char const *clsid);

class LocomotionClass
{
public:
    // game.exe 0x0053CFC0 (constructor) / 0x0053CFF0.
    LocomotionClass(void);
    virtual ~LocomotionClass(void);

    virtual LocomotorKind Kind(void) const = 0;     // IPersist::GetClassID

    // Slot 3 Link_To_Object (0x0053D010): Owner = LinkedTo = the foot.
    virtual void Link_To_Object(FootClass *object);
    // Slot 4
    virtual bool Is_Moving(void) { return false; }
    // Slot 5 / 6
    virtual CoordStruct Destination(void);
    virtual CoordStruct Head_To_Coord(void);
    // Slot 7 (0x0053D4F0: 0)
    virtual MoveType Can_Enter_Cell(CellStruct cell) { return MOVE_OK; }
    // Slot 8 (0x0053D4E0: 1)
    virtual bool Is_To_Have_Shadow(void) { return true; }
    // Slot 9 (0x0053D030): the voxel body's matrix, a rotation about Z by
    // the owner's body facing (((f32 - 8) * -pi/16)); `key` receives the
    // voxel cache key bits (0x0053D030 writes the facing; -1 = no cache).
    virtual Matrix3D Draw_Matrix(int *key);
    // Slot 10 (0x0053D0D0)
    virtual Matrix3D Shadow_Matrix(int *key);
    // Slot 11 (0x0053D4D0) / 12 (0x0053D1C0 (0, Adjust_For_Z(height)))
    virtual Point2D Draw_Point(void);
    virtual Point2D Shadow_Point(void);
    // Slot 13 (0x0053D4C0: 0)
    virtual int Visual_Character(bool raw) { return 0; }
    // Slot 14 (0x0053D4A0: 0) / 15 (0x0053D4B0: 2)
    virtual int Z_Adjust(void) { return 0; }
    virtual int Z_Gradient(void) { return 2; }
    // Slot 16: one frame of movement; true while the object is moving.
    virtual bool Process(void) { return false; }
    // Slot 17 / 18 / 19
    virtual void Move_To(CoordStruct to) {}
    virtual void Stop_Moving(void) {}
    virtual void Do_Turn(short dir) {}
    // Slot 20 (0x0053D520) / 21 (0x0053D490)
    virtual void Unlimbo(void) {}
    virtual void Tilt_Pitch_AI(void) {}
    // Slot 22..25 (0x0053D1F0.. : the power state)
    virtual bool Power_On(void);
    virtual bool Power_Off(void);
    virtual bool Is_Powered(void) { return Powered; }
    virtual bool Is_Ion_Sensitive(void) { return false; }
    // Slot 26 / 27 (0x0053D470 / 0x0053D480: false)
    virtual bool Push(short dir) { return false; }
    virtual bool Shove(short dir) { return false; }
    // Slot 28 (0x0053D510)
    virtual void Force_Track(int track, CoordStruct coord) {}
    // Slot 29
    virtual LayerType In_Which_Layer(void) { return LAYER_GROUND; }
    // Slot 30 (0x0053D500) / 31 (0x0053D5E0)
    virtual void Force_Immediate_Destination(CoordStruct coord) {}
    virtual void Force_New_Slope(int ramp) {}
    // Slot 32
    virtual bool Is_Moving_Now(void) { return false; }
    // Slot 33 (0x0053D610: the owner's vtable +0x4BC, its current speed)
    virtual int Apparent_Speed(void);
    // Slot 34 / 35 / 36 / 37 / 38
    virtual int Drawing_Code(void) { return 0; }
    virtual int Can_Fire(void) { return 0; }
    virtual int Get_Status(void) { return 0; }
    virtual void Acquire_Hunter_Seeker_Target(void) {}
    virtual bool Is_Surfacing(void) { return false; }
    // Slot 39
    virtual void Mark_All_Occupation_Bits(int mark) {}
    // Slot 40 / 41 / 42 / 43
    virtual bool Is_Moving_Here(CoordStruct to) { return false; }
    virtual bool Will_Jump_Tracks(void) { return false; }
    virtual bool Is_Really_Moving_Now(void) { return false; }
    virtual void Stop_Movement_Animation(void) {}
    // Slot 44 / 45 (Lock, Unlock) / 46 / 47 / 48 (RA2's interface has no
    // Limbo slot)
    virtual void Lock(void) {}
    virtual void Unlock(void) {}
    virtual int Get_Track_Number(void) { return -1; }
    virtual int Get_Track_Index(void) { return -1; }
    virtual int Get_Speed_Accum(void) { return -1; }

    // ---- Phase 7 (m7.2): save games ----
    // The locomotor's x86 image (CLSIDs::Load 0x0053D3C0 / Save
    // 0x0053D360: u32 old address, then Size_Of bytes; fix-ups for +0x08
    // and +0x0C). Each class maps its fields after the base's.
    virtual void Persist(PersistImage &image);
    // IPiggyback (Drive, Ship, Walk, DropPod, Teleport): the slot of the
    // carried locomotor the Save writes after the image (a byte flag,
    // then OleSaveToStream); 0 for the rest.
    virtual LocomotionClass **Piggyback_Slot(void) { return 0; }
    // ---- end Phase 7 ----

    FootClass *Owner;       // +0x08 (LinkedTo +0x0C is the same object)
    bool Powered;           // +0x10 (inferred; Power_On/Off)
};

// ---- Phase 7 (m7.2) ----
// A foot's locomotor as FootClass::Save writes it (OleSaveToStream: the
// 16-byte CLSID, 16 zero bytes for none; then the class's Save:
// CLSIDs::Save's u32 + image, the piggyback flag and the carried
// locomotor). Load makes the locomotor of the CLSID (unported kinds:
// the stub), announces its old address and fills it; `loco` is 0 for
// CLSID_NULL. False on a stream error or an unknown CLSID.
bool Locomotor_Persist(PersistStream &stream, LocomotionClass *&loco);
// ---- end Phase 7 ----

// The locomotors that are not ported yet (Fly, Jumpjet, ...): never move.
class StubLocomotionClass : public LocomotionClass
{
public:
    explicit StubLocomotionClass(LocomotorKind kind) : TheKind(kind) {}
    virtual LocomotorKind Kind(void) const { return TheKind; }
    LocomotorKind TheKind;
};

// game.exe 0x0041B650 (Create_Locomotor, inferred name): the locomotor of
// a kind (CoCreateInstance + OleRun + QueryInterface(ILocomotion) in the
// exe). The caller links it (Link_To_Object).
LocomotionClass *Create_Locomotor(LocomotorKind kind);

// ---- m5.7 (Locomotion.cpp) ----
// Port: the event lines of the m5.7 movers (paradrops, landings, aircraft
// leaving the map, teleports, jumpjet states, transports, Scatter) are
// logged for every event only with RA2_LOCO_TRACE=1 (the autotests set
// it); otherwise the first of each kind only (log writes are slow on Mac
// OS 9). Use: `static bool once; if (Loco_Trace_Once(once)) RA2Log(...)`.
bool Loco_Trace(void);
bool Loco_Trace_Once(bool &once);
// ---- end m5.7 ----

#endif
