// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TechnoClass of game.exe 1.006 (Techno.CPP; the base of units,
// infantry, buildings and aircraft): owner, facings, sight. Techno.cpp
// holds TechnoTypeClass (Type.h) as well, as in the exe.

#ifndef RA2_TECHNO_H
#define RA2_TECHNO_H

#include "Facing.h"
#include "Radio.h"

class BulletClass;       // m5.3
struct WeaponStruct;     // m5.3

class TechnoClass : public RadioClass
{
public:
    // game.exe 0x006C0CD0 (the shared part of the techno constructors):
    // the owner; one Scen.Random() draw, its low 16 bits kept at +0x320.
    explicit TechnoClass(HouseClass *house);
    virtual ~TechnoClass(void);

    virtual HouseClass *Owner(void) const { return House; }
    virtual bool Is_Techno(void) const { return true; }
    virtual TechnoTypeClass const *Techno_Type_Class(void) const = 0;
    virtual ObjectTypeClass const *Class_Of(void) const;

    // vtable +0xD4 (game.exe 0x006C4610): ObjectClass::Unlimbo, then the
    // sight (Look), the facings (dir << 8; the turret too) and idle mode.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0x418 (Look, inferred name): the owner sees the cells
    // within Sight= (Map.Sight_From); the range is kept at +0x1F4.
    virtual void Look(void);
    // vtable +0x414 (Enter_Idle_Mode, inferred name; the [Units] reader
    // calls it for computer houses): the mission at rest (Guard).
    virtual void Enter_Idle_Mode(bool initial);

    // m5.6: the destination the teams give (vtable +0x410, Assign_Destination
    // (AbstractClass *, bool); m5.2 moves the object there). The port's
    // cells are no AbstractClass: a cell destination comes through
    // Assign_Destination_Cell. A 0 target clears the destination.
    virtual void Assign_Destination(AbstractClass *target, bool = true) { (void)target; }
    virtual void Assign_Destination_Cell(CellStruct const &cell, bool = true) { (void)cell; }
    // m5.6 end

    HouseClass *House;          // +0x1B4 the owner
    int Group;                  // +0x1AC [Units] group (-1)
    int LastSightRange;         // +0x1F4 the sight of the last Look
    unsigned short RandomValue; // +0x320 (the constructor's draw)
    bool IsWithinUsableArea;    // +0x32D (Unlimbo: the cell is in the map's local area)
    int Veterancy;              // [Units] veterancy (VeterancyStruct at +0x150 in the exe; percent here)
    FacingClass PrimaryFacing;  // the body
    FacingClass TurretFacing;   // the turret (or the body again)

    // --- m5.3 combat (Techno.cpp "m5.3 combat"; Combat.h) ---
    // vtable +0x39C (0x006D8540): the weapon slot (the elite ones when
    // elite and set); 0 for -1.
    virtual WeaponStruct const *Get_Weapon(int which) const;
    // vtable +0x2B8 (0x006C1380): primary (0) or secondary (1) against
    // `target` (the Verses of their warheads against its armor).
    virtual int Select_Weapon(AbstractClass *target) const;
    // vtable +0x154 (0x006CD810): the weapon's Range= (leptons).
    virtual int Weapon_Range(int which) const;
    // vtable +0x350 (0x006C50A0 -> 0x006C4BB0, IsCloseEnough): `target`
    // within the weapon's range (MinimumRange, the arc for Arcing shots,
    // the foundation for buildings, the elevation bonus).
    virtual bool In_Range(AbstractClass *target, int which) const;
    // vtable +0x368 (0x006C9260, GetFireError): why the weapon cannot fire
    // at `target` now (FireErrorType, Combat.h).
    virtual int Can_Fire(AbstractClass *target, int which, bool check_range) const;
    // vtable +0x2EC (0x006C9C00): the frames until the next shot (the
    // Burst delays, ROF with Scen.Random_Ranged(0, 2)).
    virtual int Get_ROF(int which);
    // vtable +0xAC (0x006C1830, the fire coordinate): the FLH of the
    // weapon turned by the turret (or body) facing, from the render
    // coordinate.
    virtual CoordStruct Fire_Coord(int which) const;
    // vtable +0x288: the facing the weapon points along (units: the
    // turret, else the body). vtable +0x2DC: the facing a shot leaves at.
    virtual short Weapon_Facing(void) const;
    virtual short Firing_Facing(void) const { return Weapon_Facing(); }
    // vtable +0x374 (0x006CA890, Fire): one shot at `target`; the bullet
    // or 0.
    virtual BulletClass *Fire_At(AbstractClass *target, int which);
    // vtable +0x370 (SetTarCom, 0x006C9AF0): the target.
    virtual void Assign_Target(AbstractClass *target) { TarCom = target; }
    // The per-frame firing of the object's class (Unit Firing_AI
    // 0x006FBC90 + Rotation_AI 0x006FB890, Infantry 0x00507530, Building
    // Mission_Attack 0x00446920's firing part); m5.1's AI and missions
    // call Combat_AI.
    virtual void Firing_AI(void) {}
    // TechnoClass::AI 0x006C74C0's combat part (the target check every
    // 16 frames, the range check), then Firing_AI.
    void Combat_AI(void);
    // vtable +0x360 (Destroyed): the class's death (anims, removal).
    virtual void Destroyed(TechnoClass *killer) {}
    virtual int Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                            TechnoClass *source, bool forced, bool no_escape);
    virtual void Detach(AbstractClass *target);
    // 0x007133A0 / 0x00713420 (VeterancyStruct, 1.0 veteran, 2.0 elite;
    // the port keeps the [Units] percent).
    bool Is_Veteran(void) const { return Veterancy >= 100 && Veterancy < 200; }
    bool Is_Elite(void) const { return Veterancy >= 200; }
    // 0x005D2730 (DirTo, inferred name): the facing from this object's
    // centre to `target`'s.
    short Direction_To(AbstractClass *target) const;

    AbstractClass *TarCom;      // +0x228 the target
    int ROFTimerStart;          // +0x244 the ROF timer (CDTimerClass)
    int ROFTimerLeft;           // +0x24C
    int LastROF;                // +0x250
    int Ammo;                   // +0x254 (-1 unlimited)
    int BurstIndex;             // +0x310
    double ArmorBias;           // +0x120 (1.0)
    double FirepowerBias;       // +0x128 (1.0)
    int ROF_Left(void) const;
    // --- end m5.3 ---
};


// The Scen.Random draws since the seed (the check mode tags every techno
// with its constructor's draw).
int Random_Draws(void);

// m5.3: a dying techno's Explosion= and DestroyAnim= anims (one
// Scen.Random() each, Techno.cpp).
void Techno_Death_Anims(TechnoClass *techno);

#endif
