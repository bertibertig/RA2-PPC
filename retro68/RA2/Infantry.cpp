// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// InfantryClass of game.exe 1.006 (Infantry.CPP; see Infantry.h) and the
// spot search of CellClass (Cell.cpp's FindInfantrySubposition, kept here
// with its only user so far).

#include "Infantry.h"

#include <windows.h>

#include "Ccini.h"
#include "House.h"
#include "Map.h"
#include "Matrix3d.h"
#include "Mouse.h"
#include "Objectini.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Tag.h"  // m5.6

TypeList<InfantryClass *> Infantry;

namespace {

// 0x00850E50: the spot offsets (x, y; z 0), built at start-up.
int const SpotOffsets[5][2] = {{128, 128}, {64, 64}, {192, 64}, {64, 192}, {192, 192}};

// 0x007D2B80: the search orders for a cell centre (one of four at random).
unsigned char const CentreOrders[4][4] = {{1, 2, 3, 4}, {2, 3, 4, 1}, {3, 4, 1, 2}, {4, 1, 2, 3}};
// 0x007D2B6C: the search orders when the wanted spot (1..4) is taken.
unsigned char const SpotOrders[5][4] = {{1, 2, 3, 4}, {0, 2, 3, 4}, {0, 1, 4, 3}, {0, 1, 4, 2}, {0, 2, 3, 1}};

// game.exe 0x004764B0 (CellClass::FindInfantrySubposition): the spot for
// infantry that wants `coord` in `cell`; -1 when there is none. `force`
// takes the coordinate's own spot. Spots 0 and 1 are never chosen by the
// search, so three infantry share a cell.
int Find_Infantry_Spot(CellClass const *cell, CoordStruct const &coord, bool force, bool bridge)
{
    int spot = Coord_Spot(coord);
    if (force)
        return spot;
    unsigned flags = bridge ? cell->AltOccupationFlags : cell->OccupationFlags;
    if ((flags & OCCUPY_UNIT) != 0)
        return -1;
    if ((cell->OccupationFlags & OCCUPY_BUILDING) != 0)
        return -1;  // a building (0x004764B0 lets infantry onto traversable ones; not ported)
    unsigned char const *order;
    if (spot == 0) {
        order = CentreOrders[Scen.Random.Random_Ranged(0, 3)];
    } else {
        if (spot != 1 && (flags & (1u << spot)) == 0)
            return spot;
        order = SpotOrders[spot];
    }
    for (int i = 0; i < 4; i++) {
        int s = order[i];
        if (s == 0 || s == 1)
            continue;
        if ((flags & (1u << s)) == 0)
            return s;
    }
    return -1;
}

}  // namespace

// game.exe 0x00483390
CoordStruct Spot_Coord(int spot)
{
    if (spot < 0 || spot > 4)
        spot = 0;
    return Make_Coord(SpotOffsets[spot][0], SpotOffsets[spot][1], 0);
}

// The quadrant part of 0x004764B0: the spot of the coordinate's offset in
// its cell (the centre within 60 leptons is spot 0, so is the north
// quadrant).
int Coord_Spot(CoordStruct const &coord)
{
    int dx = (coord.X & 0xFF) - 128;
    int dy = (coord.Y & 0xFF) - 128;
    // 0x0047D060: the distance (Fast_Sqrt, truncated).
    Init_Fast_Math();
    int distance = (int)Fast_Sqrt((double)dy * (double)dy + (double)dx * (double)dx);
    if (distance < 0x3C)
        return 0;
    int quadrant = ((coord.X & 0xFF) > 0x80 ? 1 : 0) | ((coord.Y & 0xFF) > 0x80 ? 2 : 0);
    return quadrant == 0 ? 0 : quadrant + 1;
}

// game.exe 0x004FF640
InfantryClass::InfantryClass(InfantryTypeClass *type, HouseClass *house) :
    FootClass(house),
    Type(type),
    LastWarhead(0)  // m5.3
{
    if (type != 0) {
        Strength = type->Strength;
        PrimaryFacing.Set_ROT(type->ROT);
    }
    Infantry.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
}

InfantryClass::~InfantryClass(void)
{
    if (IsDown)
        Mark(MARK_UP);
    Infantry.Remove(this);
    if (House != 0)
        House->Remove_Tracking(this);  // m5.6 (0x004EA800)
    Leave_Teams();  // m5.6
}

TechnoTypeClass const *InfantryClass::Techno_Type_Class(void) const
{
    return Type;
}

// InfantryTypeClass vtable +0x6C (game.exe 0x0050A9B0): at least the floor.
CoordStruct InfantryClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (c.Z < floor)
        c.Z = floor;
    return c;
}

// game.exe 0x00504FD0
bool InfantryClass::Unlimbo(CoordStruct const &coord, int dir)
{
    int floor = Map.Get_Cell_Floor_Height(coord);
    CoordStruct c = coord;
    if (coord.Z == floor) {
        CellStruct cellxy = Coord_Cell(coord);
        bool force = ScenarioLoading != 0 || !Map.Is_Within_Usable_Area(cellxy, true);
        CellClass *cell = Map[cellxy];
        if (cell == 0)
            cell = &WorkCell;
        int spot = Find_Infantry_Spot(cell, coord, force, false);
        if (spot < 0)
            return false;
        CoordStruct offset = Spot_Coord(spot);
        c.X = cellxy.X * LEPTONS_PER_CELL + offset.X;
        c.Y = cellxy.Y * LEPTONS_PER_CELL + offset.Y;
        c.Z = floor;
    }
    if (!FootClass::Unlimbo(c, dir))
        return false;
    Mark_Occupation_Bits(Coord);
    return true;
}

// The parts an empty map needs (InfantryClass vtable +0x194).
MoveType InfantryClass::Can_Enter_Cell(CellStruct const &cell) const
{
    CellClass *ptr = Map[cell];
    if (ptr == 0 || Type == 0)
        return MOVE_NO;
    if (Rule.Land_Speed(ptr->LandType, Type->SpeedType) == 0.0f)
        return MOVE_NO;
    unsigned flags = OnBridge ? ptr->AltOccupationFlags : ptr->OccupationFlags;
    if ((flags & (OCCUPY_UNIT | OCCUPY_BUILDING)) != 0)
        return MOVE_NO;
    if ((flags & 0x1C) == 0x1C)
        return MOVE_NO;  // spots 2, 3 and 4 taken
    return MOVE_OK;
}

// game.exe 0x00508410
void InfantryClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell == 0)
        return;
    unsigned bit = 1u << Coord_Spot(coord);
    if (OnBridge)
        cell->AltOccupationFlags |= bit;
    else
        cell->OccupationFlags |= bit;
}

void InfantryClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell == 0)
        return;
    unsigned bit = 1u << Coord_Spot(coord);
    if (OnBridge)
        cell->AltOccupationFlags &= ~bit;
    else
        cell->OccupationFlags &= ~bit;
}

// game.exe 0x00506960
void InfantryClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Infantry";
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
        int type = InfantryTypeClass::Find_Index(tokens.Next());
        if (type == -1)
            continue;
        InfantryClass *infantry = new InfantryClass(InfantryTypeClass::Array[type], Houses[house]);
        int health = tokens.Next_Int();
        CellStruct cell = tokens.Next_Cell();
        int spot = tokens.Next_Int();
        CoordStruct offset = Spot_Coord(spot);
        CoordStruct coord = Make_Coord(cell.X * LEPTONS_PER_CELL + offset.X, cell.Y * LEPTONS_PER_CELL + offset.Y, 0);
        MissionType mission = Mission_From_Name(tokens.Next());
        char const *token = tokens.Next();
        int dir = token != 0 ? atoi(token) : 0;
        Attach_Tag_Token(infantry, tokens.Next());  // m5.6: the tag
        token = tokens.Next();
        if (token != 0)
            infantry->Veterancy = atoi(token);
        token = tokens.Next();
        if (token != 0)
            infantry->Group = atoi(token);
        token = tokens.Next();
        if (token != 0) {
            infantry->OnBridge = atoi(token) != 0;
            coord.Z = Map.Get_Cell_Floor_Height(coord);
            if (infantry->OnBridge)
                coord.Z += 4 * CELL_HEIGHT;  // 0x00A41120 the bridge height (not read yet: 4 levels assumed)
        }
        token = tokens.Next();
        if (token != 0)
            infantry->AutocreateNo = atoi(token) != 0;
        token = tokens.Next();
        if (token != 0)
            infantry->AutocreateYes = atoi(token) != 0;
        if (Map[cell] == 0 || !infantry->Unlimbo(coord, dir)) {
            delete infantry;
            continue;
        }
        int strength = Scaled_Strength(health, infantry->Type->Strength);
        infantry->Strength = strength < 1 ? 1 : strength;
        if (SessionType == 0 || infantry->House->Is_Human()) {
            infantry->Queue_Mission(mission, false);  // m5.1: and Commence
            if (infantry->Ready_To_Commence())
                infantry->Commence();
        } else
            infantry->Enter_Idle_Mode(false);
        made++;
    }
    RA2Log("[Infantry]: %d of %d entries placed", made, count);
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the infantry's logic.

// game.exe 0x00502D20 (partial, see Infantry.h)
void InfantryClass::AI(void)
{
    if (Ready_To_Commence()) {
        if (Get_Mission() == MISSION_NONE && MissionQueue == MISSION_NONE)
            Enter_Idle_Mode(false);
        Commence();
    }
    FootClass::AI();
    if (!IsActive)
        return;
    if (Ready_To_Commence()) {
        if (Get_Mission() == MISSION_NONE && MissionQueue == MISSION_NONE)
            Enter_Idle_Mode(false);
        Commence();
    }
}

// game.exe 0x00508770 (partial, see Infantry.h)
bool InfantryClass::Ready_To_Commence(void) const
{
    if (Mission == MISSION_STICKY || Mission == MISSION_RESCUE)
        return false;
    if (Is_Locomotor_Moving() && Mission != MISSION_GUARD && Mission != MISSION_HUNT) {
        if (Mission != MISSION_ATTACK || TarCom != 0)
            return false;
    }
    return true;
}

// game.exe 0x00506470 (0x00507F70 answers -1 for everything the port has)
int InfantryClass::Mission_Guard(void)
{
    return FootClass::Mission_Guard();
}

// game.exe 0x00506490
int InfantryClass::Mission_Area_Guard(void)
{
    return FootClass::Mission_Area_Guard();
}
// m5.3 combat (Infantry.h "m5.3 combat"; docs/findings.md "Combat ...
// (m5.3)").

#include "Anim.h"
#include "Combat.h"

// game.exe 0x00507530 (partial: no fire sequence)
void InfantryClass::Firing_AI(void)
{
    if (TarCom == 0)
        return;
    int which = Select_Weapon(TarCom);
    int e = Can_Fire(TarCom, which, true);
    if (e == FIRE_OK) {
        PrimaryFacing.Set(Direction_To(TarCom));
        Fire_At(TarCom, which);
    }
}

// game.exe 0x004FFB70
int InfantryClass::Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                               TechnoClass *source, bool forced, bool no_escape)
{
    LastWarhead = warhead;
    return TechnoClass::Take_Damage(damage, distance, warhead, source, forced, no_escape);
}

// game.exe 0x004FFB70's death part
void InfantryClass::Destroyed(TechnoClass *killer)
{
    (void)killer;
    CoordStruct c = Center_Coord();
    AnimTypeClass *anim = 0;
    int death = LastWarhead != 0 ? LastWarhead->InfDeath : 0;
    if (Type != 0 && Type->DeathAnims.Count() > 0 && death > 0 &&
        death - 1 < Type->DeathAnims.Count())
        anim = Type->DeathAnims[death - 1];
    if (anim == 0) {
        switch (death) {
        case 3: anim = CombatRules.InfantryExplode; break;
        case 4: anim = CombatRules.FlamingInfantry; break;
        case 6: anim = CombatRules.InfantryHeadPop; break;
        case 7: anim = CombatRules.InfantryNuked; break;
        default: break;  // 1, 2: DIE1/DIE2 sequences (not ported)
        }
    }
    if (anim != 0)
        new AnimClass(anim, c, 0, 1, 0x600, 0);
    Combat_Remove(this);
}
// --- end m5.3 ---
