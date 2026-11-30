// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BuildingClass of game.exe 1.006 (Building.cpp; see Building.h).

#include "Building.h"

#include <string.h>  // m5.6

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

TypeList<BuildingClass *> Buildings;

namespace {

// The BSizeType sizes (0x007D19B8 names "1x1" .. "0x0"; "3x3Refinery" is
// 3x3 here: its missing corner is not ported).
signed char const FoundationSizes[][2] = {
    {1, 1}, {2, 1}, {1, 2}, {2, 2}, {2, 3}, {3, 2}, {3, 3}, {3, 5}, {4, 2}, {3, 3}, {1, 3},
    {3, 1}, {4, 3}, {1, 4}, {1, 5}, {2, 6}, {2, 5}, {5, 3}, {4, 4}, {3, 4}, {6, 4}, {0, 0}};

}  // namespace

void Foundation_Size(int foundation, int &width, int &height)
{
    int count = (int)(sizeof(FoundationSizes) / sizeof(FoundationSizes[0]));
    if (foundation < 0 || foundation >= count)
        foundation = 0;
    width = FoundationSizes[foundation][0];
    height = FoundationSizes[foundation][1];
}

// game.exe 0x00438CE0
BuildingClass::BuildingClass(BuildingTypeClass *type, HouseClass *house) :
    TechnoClass(house),
    IsReadyToCommence(false),
    Type(type),
    IsAllowedToSell(false),
    IsToRebuild(false),
    IsPowered(true),
    Spotlight(0),
    AIRepairable(false),
    Nominal(false)
{
    if (type != 0)
        Strength = type->Strength;
    int width;
    int height;
    Foundation_Size(type != 0 ? type->Foundation : 0, width, height);
    int n = 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width && n < 63; x++)
            OccupyCells[n++] = Make_Cell(x, y);
    OccupyCells[n] = Make_Cell(0x7FFF, 0x7FFF);
    Buildings.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
}

BuildingClass::~BuildingClass(void)
{
    if (IsDown)
        Mark(MARK_UP);
    Buildings.Remove(this);
    if (House != 0)
        House->Remove_Tracking(this);  // m5.6 (0x004EA800)
}

TechnoTypeClass const *BuildingClass::Techno_Type_Class(void) const
{
    return Type;
}

// BuildingTypeClass vtable +0x6C (game.exe 0x0045D830): on the floor.
CoordStruct BuildingClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    c.Z = Map.Get_Cell_Floor_Height(c);
    return c;
}

// game.exe 0x00445380: ObjectClass::Sort_Y over Render_Coord (the top left
// corner, 0x100 below Coord.X + Coord.Y), +0x20 for a type with +0x135F
// set (not read by the port's type yet), -0x10 for a gate. The corner puts
// a building ahead of terrain with the same X + Y in the ground layer, as
// the reference's sync hash shows (m5.1, docs/findings.md).
int BuildingClass::Sort_Y(void) const
{
    int sort = ObjectClass::Sort_Y();
    if (Type != 0 && Type->Gate)
        sort -= 0x10;
    return sort;
}

// game.exe 0x00453C70
CoordStruct BuildingClass::Render_Coord(void) const
{
    CoordStruct coord = Coord;
    coord.X -= 0x80;
    coord.Y -= 0x80;
    return coord;
}

CellStruct const *BuildingClass::Occupy_List(void) const
{
    return OccupyCells;
}

MoveType BuildingClass::Can_Enter_Cell(CellClass *target, int facing, int level, CellClass *from, bool flag)
{
    CellStruct cell = target->MapCoords;
    for (CellStruct const *offset = OccupyCells; offset->X != 0x7FFF; offset++) {
        CellClass *ptr = Map[Make_Cell(cell.X + offset->X, cell.Y + offset->Y)];
        if (ptr == 0 || ptr->OccupierPtr != 0)
            return MOVE_NO;
    }
    return MOVE_OK;
}

bool BuildingClass::Mark(MarkType mark)
{
    return ObjectClass::Mark(mark);
}

void BuildingClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
    CellStruct base = Coord_Cell(coord);
    for (CellStruct const *offset = OccupyCells; offset->X != 0x7FFF; offset++) {
        CellClass *cell = Map[Make_Cell(base.X + offset->X, base.Y + offset->Y)];
        if (cell != 0)
            cell->OccupationFlags |= OCCUPY_BUILDING;
    }
}

void BuildingClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
    CellStruct base = Coord_Cell(coord);
    for (CellStruct const *offset = OccupyCells; offset->X != 0x7FFF; offset++) {
        CellClass *cell = Map[Make_Cell(base.X + offset->X, base.Y + offset->Y)];
        if (cell != 0)
            cell->OccupationFlags &= ~(unsigned)OCCUPY_BUILDING;
    }
}

// game.exe 0x0044AB80
void BuildingClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Structures";
    int count = ini.Entry_Count(section);
    int made = 0;
    for (int index = 0; index < count; index++) {
        char const *entry = ini.Get_Entry(section, index);
        char text[0x80];
        ini.Get_String(section, entry, "", text, sizeof(text));
        ObjectINITokens tokens(text);
        int house = HouseClass::Find_Index_By_Name(tokens.Next());
        if (house == -1)
            continue;
        HouseClass *owner = Houses[house];
        if (SessionType != 0 && owner == PlayerPtr)
            continue;
        int type = BuildingTypeClass::Find_Index(tokens.Next());
        if (type == -1)
            continue;
        int health = tokens.Next_Int();
        CellStruct cell = tokens.Next_Cell();
        int dir = tokens.Next_Int();
        // m5.6: the tag (attached after the building is made).
        char tag[0x20];
        char const *tag_token = tokens.Next();
        strncpy(tag, tag_token != 0 ? tag_token : "", sizeof(tag) - 1);
        tag[sizeof(tag) - 1] = 0;
        char const *token = tokens.Next();
        bool sellable = token != 0 && atoi(token) != 0;
        token = tokens.Next();
        bool rebuild = token != 0 && atoi(token) != 0;
        token = tokens.Next();
        bool powered = token == 0 || atoi(token) != 0;
        tokens.Next();  // upgrades (the count; the names follow)
        token = tokens.Next();
        int spotlight = token != 0 ? atoi(token) : 0;
        for (int i = 0; i < 3; i++)
            tokens.Next();  // the upgrades' types (not ported)
        token = tokens.Next();
        bool repairable = token != 0 && atoi(token) != 0;
        token = tokens.Next();
        bool nominal = token != 0 && atoi(token) != 0;
        BuildingClass *building = new BuildingClass(BuildingTypeClass::Array[type], owner);
        building->IsAllowedToSell = sellable;
        building->IsToRebuild = rebuild;
        building->IsPowered = powered;
        building->Spotlight = spotlight;
        building->AIRepairable = repairable;
        building->Nominal = nominal;
        Attach_Tag_Token(building, tag);  // m5.6
        building->Strength = Scaled_Strength(health, building->Type->Strength);
        if (!building->Unlimbo(Cell_Coord(cell, 0), dir)) {
            delete building;
            continue;
        }
        made++;
    }
    RA2Log("[Structures]: %d of %d entries placed", made, count);
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the building's logic.

// game.exe 0x0043C930 (partial, see Building.h)
void BuildingClass::AI(void)
{
    if (Ready_To_Commence() && Commence())
        IsReadyToCommence = false;
    TechnoClass::AI();
    if (!IsActive)
        return;
    if (Ready_To_Commence() && Commence())
        IsReadyToCommence = false;
}

// game.exe 0x00445620 (partial, see Building.h). Armed: vtable +0x28C
// (the type has a weapon; m5.3 reads them: here the primary weapon).
int BuildingClass::Mission_Guard(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    bool armed = type != 0 && type->Weapons[0].WeaponType != 0;
    int delay = Control().Normal_Delay();
    if (!armed) {
        // +0x134F: 100 frames; Status 0 -> 1 (0x00443D60, the idle
        // animation), the refinery/helipad radio cases: not ported.
        return Scen.Random.Random_Ranged(0, 2) + delay * 3;
    }
    IsReadyToCommence = true;
    if (TarCom != 0) {
        Queue_Mission(MISSION_ATTACK, false);
        Commence();
        return 1;
    }
    return Scen.Random.Random_Ranged(0, 2) + delay;
}
// m5.3 combat (Building.h "m5.3 combat"; docs/findings.md "Combat ...
// (m5.3)").

#include "Anim.h"
#include "Combat.h"

// game.exe 0x00446920 (the firing part)
void BuildingClass::Firing_AI(void)
{
    if (TarCom == 0 || Type == 0)
        return;
    int which = Select_Weapon(TarCom);
    WeaponStruct const *w = Get_Weapon(which);
    if (w == 0 || w->WeaponType == 0)
        return;
    if (Type->Turret) {
        short want = Direction_To(TarCom);
        TurretFacing.Set_Desired(want);
        int diff = (short)(TurretFacing.Current() - want);
        if (diff < 0)
            diff = -diff;
        if (diff > (8 << 8) && !w->WeaponType->OmniFire)
            return;
    }
    if (Can_Fire(TarCom, which, true) == FIRE_OK)
        Fire_At(TarCom, which);
}

// game.exe 0x0043E270 (partial): the explosion anims over the
// foundation and the removal. The exe's survivors, rubble, debris and
// its many Scen draws are not ported.
void BuildingClass::Destroyed(TechnoClass *killer)
{
    (void)killer;
    Techno_Death_Anims(this);
    Combat_Remove(this);
}
// --- end m5.3 ---
