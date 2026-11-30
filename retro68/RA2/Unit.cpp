// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// UnitClass of game.exe 1.006 (Unit.cpp; see Unit.h).

#include "Unit.h"

#include <windows.h>

#include "Ccini.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Objectini.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Tag.h"  // m5.6

TypeList<UnitClass *> Units;

// game.exe 0x006FA400
UnitClass::UnitClass(UnitTypeClass *type, HouseClass *house) :
    FootClass(house),
    Type(type),
    FollowerCar(0),
    Animation(0),
    IsDeploying(false)  // m5.4
{
    if (type != 0) {
        Strength = type->Strength;
        PrimaryFacing.Set_ROT(type->ROT);
    }
    Units.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
}

UnitClass::~UnitClass(void)
{
    if (IsDown)
        Mark(MARK_UP);
    Units.Remove(this);
    if (House != 0)
        House->Remove_Tracking(this);  // m5.6 (0x004EA800)
    Leave_Teams();  // m5.6
}

TechnoTypeClass const *UnitClass::Techno_Type_Class(void) const
{
    return Type;
}

// UnitTypeClass vtable +0x6C (game.exe 0x0070B320): at least the floor.
CoordStruct UnitClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (c.Z < floor)
        c.Z = floor;
    return c;
}

// game.exe 0x006FC940
bool UnitClass::Unlimbo(CoordStruct const &coord, int dir)
{
    if (!FootClass::Unlimbo(coord, dir))
        return false;
    if (Type != 0 && (Type->SmallVisceroid || Type->LargeVisceroid))
        Animation = Scen.Random.Random_Ranged(0, 0x1D);
    return true;
}

// game.exe 0x00703040 (see Unit.h)
MoveType UnitClass::Can_Enter_Cell(CellStruct const &cell) const
{
    CellClass *ptr = Map[cell];
    if (ptr == 0 || Type == 0)
        return MOVE_NO;
    // 0x00850EA0[land * 9 + speed type] == 0: impassable.
    if (Rule.Land_Speed(ptr->LandType, Type->SpeedType) == 0.0f)
        return MOVE_NO;
    unsigned flags = OnBridge ? ptr->AltOccupationFlags : ptr->OccupationFlags;
    if ((flags & (OCCUPY_UNIT | OCCUPY_BUILDING | OCCUPY_SPOTS)) != 0)
        return MOVE_NO;
    return MOVE_OK;
}

// game.exe 0x00707980
void UnitClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell == 0)
        return;
    if (OnBridge)
        cell->AltOccupationFlags |= OCCUPY_UNIT;
    else
        cell->OccupationFlags |= OCCUPY_UNIT;
}

void UnitClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell == 0)
        return;
    if (OnBridge)
        cell->AltOccupationFlags &= ~(unsigned)OCCUPY_UNIT;
    else
        cell->OccupationFlags &= ~(unsigned)OCCUPY_UNIT;
}

// game.exe 0x00706AE0
void UnitClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Units";
    int count = ini.Entry_Count(section);
    int made = 0;
    TypeList<int> follows;
    for (int index = 0; index < count; index++) {
        char const *entry = ini.Get_Entry(section, index);
        char text[0x80];
        ini.Get_String(section, entry, "", text, sizeof(text));
        ObjectINITokens tokens(text);
        int house = HouseClass::Find_Index_By_Name(tokens.Next());
        if (house == -1)
            continue;
        int type = UnitTypeClass::Find_Index(tokens.Next());
        if (type == -1)
            continue;
        UnitClass *unit = new UnitClass(UnitTypeClass::Array[type], Houses[house]);
        int health = tokens.Next_Int();
        CellStruct cell = tokens.Next_Cell();
        CoordStruct coord = Cell_Coord(cell, 0);
        int dir = tokens.Next_Int();
        MissionType mission = Mission_From_Name(tokens.Next());
        Attach_Tag_Token(unit, tokens.Next());  // m5.6: the tag
        char const *token = tokens.Next();
        if (token != 0)
            unit->Veterancy = atoi(token);  // 0x00713590 (VeterancyStruct: not ported)
        token = tokens.Next();
        if (token != 0)
            unit->Group = atoi(token);
        token = tokens.Next();
        if (token != 0) {
            unit->OnBridge = atoi(token) != 0;
            // 0x00AD057C: the bridge deck's height above the floor (a
            // Rules value not read yet; 4 levels assumed).
            if (unit->OnBridge)
                coord.Z = Map.Get_Cell_Floor_Height(coord) + 4 * CELL_HEIGHT;
        }
        // The follower index goes into the list whether or not the unit is
        // placed (as in the exe).
        token = tokens.Next();
        if (token != 0)
            follows.Add(atoi(token));
        token = tokens.Next();
        if (token != 0)
            unit->AutocreateNo = atoi(token) != 0;
        token = tokens.Next();
        if (token != 0)
            unit->AutocreateYes = atoi(token) != 0;
        if (!unit->Unlimbo(coord, dir)) {
            delete unit;
            continue;
        }
        int strength = Scaled_Strength(health, unit->Type->Strength);
        unit->Strength = strength == 0 ? 1 : strength;
        if (SessionType == 0 || unit->House->Is_Human()) {
            unit->Queue_Mission(mission, false);  // m5.1: and Commence, as the exe
            if (unit->Ready_To_Commence())
                unit->Commence();
        } else
            unit->Enter_Idle_Mode(false);
        made++;
    }
    // The followers (trains): the [Units] index of the car behind.
    for (int i = 0; i < Units.Count(); i++) {
        int follower = i < follows.Count() ? follows[i] : -1;
        Units[i]->FollowerCar = follower >= 0 && follower < Units.Count() ? Units[follower] : 0;
    }
    RA2Log("[Units]: %d of %d entries placed", made, count);
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the unit's logic.

namespace {

// The unit's type deploys into a building that is one of the rules'
// BaseUnit= (the MCV; Rules +0x7CC).
bool Is_Base_Unit(UnitTypeClass const *type)
{
    if (type == 0 || type->DeploysInto == 0)
        return false;
    for (int i = 0; i < Rule.BaseUnit.Count(); i++)
        if (Rule.BaseUnit[i] == type)
            return true;
    return false;
}

// The house test of the AI MCV (HouseClass +0x13B, and for the Hunt in AI
// also +0x60 == 0: nothing built yet). Neither field is read by the port
// yet (m5.5): false, logged once, so the AI's MCV stays where it is.
bool AI_House_Deploys_Base(HouseClass const *house, bool hunt)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported (m5.5): the AI MCV's deploy decision (HouseClass +0x13B, +0x60)");
    }
    (void)house;
    (void)hunt;
    return false;
}

}  // namespace

// game.exe 0x006FB100 (partial, see Unit.h)
void UnitClass::AI(void)
{
    if (Is_Base_Unit(Type) && House != 0 && !House->Is_Human() && SessionType != 0
        && Mission != MISSION_HUNT && Mission != MISSION_UNLOAD
        && AI_House_Deploys_Base(House, true))
        Queue_Mission(MISSION_HUNT, false);
    if (Ready_To_Commence())
        Commence();
    FootClass::AI();
    if (!IsActive)
        return;
    if (Ready_To_Commence())
        Commence();
}

// game.exe 0x00707A40 (partial, see Unit.h)
bool UnitClass::Ready_To_Commence(void) const
{
    if (Mission == MISSION_STICKY || Mission == MISSION_RESCUE)
        return false;
    if (MissionQueue != MISSION_ENTER) {
        if (Is_Locomotor_Moving() && Height() >= 0 && Mission != MISSION_GUARD
            && (Mission != MISSION_ATTACK || TarCom != 0) && !IsMissionChanged)
            return false;
    }
    return true;
}

// game.exe 0x00704440 (partial, see Unit.h)
int UnitClass::Mission_Guard(void)
{
    if (Is_Base_Unit(Type) && House != 0 && !House->Is_Human()
        && AI_House_Deploys_Base(House, false)) {
        Queue_Mission(MISSION_UNLOAD, false);
        int delay = Control().Normal_Delay();
        return Scen.Random.Random_Ranged(0, 2) + delay;
    }
    return FootClass::Mission_Guard();
}
// m5.3 combat (Unit.h "m5.3 combat"; docs/findings.md "Combat ... (m5.3)").

#include "Combat.h"

// game.exe 0x00704C00
int UnitClass::Can_Fire(AbstractClass *target, int which, bool check_range) const
{
    int e = TechnoClass::Can_Fire(target, which, check_range);
    if (e != FIRE_OK)
        return e;
    WeaponStruct const *w = Get_Weapon(which);
    if (w != 0 && w->WeaponType != 0 && w->WeaponType->OmniFire)
        return FIRE_OK;
    int diff = (short)(Weapon_Facing() - Direction_To(target));
    if (diff < 0)
        diff = -diff;
    int limit = (Type != 0 && Type->ROT != 0 ? 16 : 8) << 8;
    if (diff > limit)
        return FIRE_FACING;
    return FIRE_OK;
}

// game.exe 0x006FB890 (the turret part) + 0x006FBC90
void UnitClass::Firing_AI(void)
{
    if (Type == 0)
        return;
    if (Type->Turret) {
        // The turret follows the target (TurretLocked: the body), back to
        // the body without one.
        short want = PrimaryFacing.Current();
        if (TarCom != 0 && !Type->Weapons[0].TurretLocked)
            want = Direction_To(TarCom);
        TurretFacing.Set_Desired(want);
    }
    if (TarCom == 0)
        return;
    int which = Select_Weapon(TarCom);
    int e = Can_Fire(TarCom, which, true);
    if (e == FIRE_OK) {
        Fire_At(TarCom, which);
    } else if (e == FIRE_FACING && !Type->Turret) {
        // The body turns to the target (standing units; m5.2's
        // locomotors own the moving case).
        PrimaryFacing.Set_Desired(Direction_To(TarCom));
    }
}

// game.exe 0x006FD3A0. Crew escape: the exe draws
// Scen.Random_Ranged(0, 0x7FFFFFFE) against CrewEscape for crewed types
// and makes the survivor (more draws); the draw is taken, the crew is not
// made (not ported).
void UnitClass::Destroyed(TechnoClass *killer)
{
    (void)killer;
    Techno_Death_Anims(this);
    if (Type != 0 && Type->Crewed)
        (void)Scen.Random.Random_Ranged(0, 0x7FFFFFFE);
    Combat_Remove(this);
}
// --- end m5.3 ---

// m5.4 production (Unit.h "m5.4"; docs/findings.md "Production,
// buildings and economy (m5.4)"): the MCV deploy.

#include "Building.h"
#include "Infantry.h"
#include "Aircraft.h"
#include "Production.h"

namespace {

// 0x0045EC90 (BuildingTypeClass, inferred): the facing a unit deploys
// into the type at: 0x80 (south west) unless one of the type's +0x135E,
// +0x1362..+0x1364 flags is set (not read by the port; none on the
// construction yards).
int Deploy_Dir(BuildingTypeClass const *type)
{
    return 0x80;
}

// Every techno that targets `from` targets `to` (0x006FE2D9's loop over
// the techno vector 0x00A40C24).
template <class T> void Retarget(TypeList<T *> &list, TechnoClass *from, TechnoClass *to)
{
    for (int i = 0; i < list.Count(); i++) {
        T *techno = list[i];
        if (techno->TarCom == from && techno->IsActive && techno != from && techno != to)
            techno->Assign_Target(to);
    }
}

}  // namespace

// game.exe 0x006FDFC0
bool UnitClass::Try_To_Deploy(void)
{
    if (Type == 0 || Type->DeploysInto == 0 || IsInLimbo)
        return false;
    BuildingTypeClass *btype = Type->DeploysInto;
    // The foundation's top left: the unit's cell, or one up and left
    // (0x00851A8C) for the types 0x0045EC50 does not except.
    CellStruct cell = Get_Cell();
    cell.X -= 1;
    cell.Y -= 1;
    // The type's placement check (vtable +0xA8) with the unit lifted.
    Mark(MARK_UP);
    bool fits = Building_Type_Fits(btype, cell);
    Mark(MARK_DOWN);
    if (!fits) {
        IsDeploying = false;
        RA2Log("m5.4: %s cannot deploy at %d,%d", Name(), cell.X, cell.Y);
        return false;
    }
    // Turn to the deploy facing first (0x006FE17A: the 8-bit facing).
    int dir = Deploy_Dir(btype);
    int now = ((((unsigned short)PrimaryFacing.Current() >> 7) + 1) >> 1) & 0xFF;
    if (now != dir) {
        if (!PrimaryFacing.Is_Rotating())
            PrimaryFacing.Set_Desired((short)(dir << 8));
        IsDeploying = true;
        return true;
    }
    bool selected = IsSelected;
    Mark(MARK_UP);
    BuildingClass *building = new BuildingClass(btype, House);
    building->Queue_Mission(MISSION_CONSTRUCTION, false);
    CoordStruct coord = Cell_Coord(cell);
    if (!building->Unlimbo(coord, 0)) {
        delete building;
        Mark(MARK_DOWN);
        IsDeploying = false;
        return false;
    }
    Retarget(Units, this, building);
    Retarget(Infantry, this, building);
    Retarget(Aircraft, this, building);
    Retarget(Buildings, this, building);
    building->IsReadyToCommence = true;
    // The strength in proportion (0x006FE52A: ftol(ratio * Strength), >= 1).
    int strength = Ftol_Int(Health_Ratio() * (double)btype->Strength);
    building->Strength = strength > 1 ? strength : 1;
    if (selected)
        building->Select();
    RA2Log("m5.4: %s deploys into %s at %d,%d (frame %d)", Name(), building->Name(), cell.X, cell.Y,
           Frame);
    if (AttachedTag != 0) {
        building->Attach_Tag(AttachedTag);
        AttachedTag = 0;
    }
    Combat_Remove(this);
    return true;
}

// game.exe 0x00701580
int UnitClass::Mission_Unload(void)
{
    if (Type != 0 && Type->DeploysInto != 0) {
        switch (Status) {
        case 0:
            Status = 1;
            // fall through
        case 1:
            Try_To_Deploy();
            if (IsActive && !IsInLimbo) {
                if (IsDeploying)
                    Status = 2;
                else if (House != 0 && !House->Is_Human())
                    Queue_Mission(MISSION_HUNT, false);
                else
                    Queue_Mission(MISSION_GUARD, false);
            }
            break;
        case 2:
            if (!IsDeploying) {
                Enter_Idle_Mode(false);
                Commence();
            } else if (!Try_To_Deploy()) {
                IsDeploying = false;
            }
            break;
        default:
            break;
        }
    }
    int delay = Control().Normal_Delay();
    return Scen.Random.Random_Ranged(0, 2) + delay;
}
