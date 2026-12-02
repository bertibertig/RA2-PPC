// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AircraftClass of game.exe 1.006 (Aircraft.cpp) and the aircraft vector.
// m5.7: the flight (FlyLocomotion.cpp), the paradrop missions, the
// retreat off the map and the IFlyControl interface (+0x5A8; the Fly_*
// methods here). Docking at airfields and helipads (RadioClass
// conversations, rearming) and the attack run are partial (Aircraft.cpp).

#ifndef RA2_AIRCRAFT_H
#define RA2_AIRCRAFT_H

#include "Foot.h"
#include "Typelist.h"

class AircraftTypeClass;
class CCINIClass;

class AircraftClass : public FootClass
{
public:
    // game.exe 0x00413A40: in limbo, in the aircraft vector.
    AircraftClass(AircraftTypeClass *type, HouseClass *house);
    virtual ~AircraftClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit AircraftClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    virtual RTTIType What_Am_I(void) const { return RTTI_AIRCRAFT; }
    virtual int Size_Of(void) const { return 0x5C0; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const;
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);

    // game.exe 0x0041A840 (AircraftClass::Read_INI, inferred name):
    // [Aircraft] "house,type,strength,x,y,facing,mission,tag,veterancy,
    // group,autocreateno,autocreateyes".
    static void Read_INI(CCINIClass &ini);

    // --- m5.7 ---
    virtual void AI(void);                                   // +0x5C  0x004147F0
    virtual bool Unlimbo(CoordStruct const &coord, int dir); // +0xD4  0x00414020
    virtual void Enter_Idle_Mode(bool initial);              // +0x414 0x00417010 (partial)
    virtual void Assign_Destination(AbstractClass *target, bool flag = true);  // +0x410 0x0041A1C0 (partial)
    virtual int Mission_Move(void);                          // +0x214 0x00415FF0
    virtual int Mission_Guard(void);                         // +0x204 0x00419D00 (partial)
    virtual int Mission_Area_Guard(void);                    // +0x208 0x0041A080 (partial)
    virtual int Mission_Retreat(void);                       // +0x218 0x00415300
    virtual int Mission_Paradrop_Approach(void);             // +0x248 0x00415190
    virtual int Mission_Paradrop_Overfly(void);              // +0x24C 0x00415210
    virtual int Mission_Unload(void);                        // +0x224 (not ported: 450)
    virtual int Mission_Attack(void);                        // +0x1F8 0x004178A0
    // game.exe 0x00418F10 (inferred name Good_Fire_Location): the cell to
    // attack `target` from (the target itself for a weapon run), 0 none.
    AbstractClass *Good_Fire_Location(AbstractClass *target);
    // game.exe 0x00419250 (inferred name): no other aircraft at or heading
    // for `cell`.
    bool Cell_Is_Free_For(CellStruct const &cell, bool include_self);

    // IFlyControl (+0x5A8):
    int Fly_Landing_Altitude(void);     // +0x0C 0x0041ADF0
    int Fly_Landing_Direction(void);    // +0x10 0x0041AEB0 (0..7)
    bool Fly_Is_Loaded(void) const { return Passengers.First != 0; }  // +0x14
    bool Fly_Weapon_Run(void) const;    // +0x18 0x0041AF40
    bool Fly_Is_Fighter(void) const;    // +0x1C (type Fighter=)
    bool Fly_Is_Locked(void) const { return IsLocked; }  // +0x20 (+0x5BA)

    // vtable +0x468 (game.exe 0x0041AFD0, inferred name Is_Leaving_Map):
    // an aircraft that was in the usable area, has no target and no
    // paradrop mission (and no team, or SpawnedInAir) leaves for good when
    // it gets outside.
    bool Is_Leaving_Map(void);
    // vtable +0x4D4 (inferred): the aircraft may land in `cell`.
    bool Can_Land_In(CellStruct const &cell);
    // RadioClass::ContainsLink (0x00636E30): `object` is a radio contact.
    bool Is_In_Contact_With(ObjectClass const *object) const;
    // game.exe 0x00415510 (inferred name Drop_Passenger): one paratrooper
    // out at 128 leptons to the left or right (by Ammo's parity).
    void Drop_Passenger(void);

    bool Unknown5B0;      // +0x5B0 (one shot to take from Ammo at the end of an attack)
    bool HasPassengers;   // +0x5B1 (set by Unlimbo with passengers / reinforcements)
    bool IsLocked;        // +0x5BA the paradrop is dropping (IFlyControl Is_Locked)
    signed char PassesLeft;  // +0x5BB the paradrop approaches left (5)
    // --- m5.7 end ---

    AircraftTypeClass *Type;
    // ---- m5.7-rocket ----
    bool IsKamikaze;  // +0x5B2 a launched missile (KamikazeControl, SpawnManager.cpp)
    // ---- end ----
};

// m5.7: game.exe 0x00639970's drop branch (Droppod= teams): a PDPLANE of
// the first member's house at the map edge (or the transport waypoint)
// with the members as passengers, MISSION_PARADROP_APPROACH to `cell`.
// False when the plane could not be made or put down.
class FootClass;
bool Paradrop_Reinforcements(FootClass *members, CellStruct const &cell, bool transport_origin,
                             CellStruct const &origin);

// Every aircraft (the exe's AircraftClass vector).
extern TypeList<AircraftClass *> Aircraft;

#endif
