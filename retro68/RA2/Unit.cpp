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
    Animation(0)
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
