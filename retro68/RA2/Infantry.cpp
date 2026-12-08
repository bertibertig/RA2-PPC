// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// InfantryClass of game.exe 1.006 (Infantry.CPP; see Infantry.h) and the
// spot search of CellClass (Cell.cpp's FindInfantrySubposition, kept here
// with its only user so far).

#include "Locomotion.h"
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
#if RA2_YURI
#include "SlaveManager.h"  // Phase 9 m9.3
#endif
#include "Logic.h"  // m5.3 finishing
#include "Building.h"   // campaign pass 2
#include "Economy.h"    // campaign pass 2
#include "MapBridge.h"  // campaign pass 2
#include "TEvent.h"     // campaign pass 2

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

// game.exe 0x004764B0 (the coordinate form; m5.2)
CoordStruct Find_Infantry_Subposition(CellClass *cell, CoordStruct const &coord, bool force,
                                      bool bridge)
{
    int spot = Find_Infantry_Spot(cell, coord, force, bridge);
    if (spot < 0)
        return Make_Coord(0, 0, 0);  // 0x00850C00 the empty coordinate
    CoordStruct offset = Spot_Coord(spot);
    int z = Map.Get_Cell_Floor_Height(coord);
    if (bridge)
        z += 4 * CELL_HEIGHT;  // 0x00850C30 ftol(4 * 104 + 0.5) = 416
    return Make_Coord(coord.X - (coord.X & 0xFF) + offset.X, coord.Y - (coord.Y & 0xFF) + offset.Y, z);
}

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
    Stage(0),
    Rate(0),
    Step(1),
    Sequence(-1),
    PanicDurationLeft(0),
    IsProne(false),
    CheckNavCell(false),
    DeployPending(false),
    WaterState(2),
    Type(type),
    LastWarhead(0)  // m5.3
{
    StageTimer.Set(0);  // TechnoClass 0x006C0CD0: {Frame, -, 0}
    // m5.2: 0x004FF640 sets the body's rate of turn to 0x7F (not the
    // type's ROT=); the walk locomotor sets the facing outright anyway.
    PrimaryFacing.Set_ROT(0x7F);
    if (type != 0) {
        Strength = type->Strength;
        // m5.2: the locomotor (the constructor's inline CoCreateInstance of
        // Type +0x31C, then Link_To_Object).
        Locomotor = Create_Locomotor(Locomotor_Kind(type->Locomotor));
        if (Locomotor != 0)
            Locomotor->Link_To_Object(this);
    }
    Infantry.Add(this);
    if (house != 0)
        house->Add_Tracking(this);  // m5.6 (0x004EA970)
    Init_Capture_Manager();  // Phase 7: TechnoClass::Init 0x006C1C50's capture part (Yuri)
}

// m5.3 finishing: the soldiers playing their Die1/Die2 sequence
// (Infantry_Dying_AI).
static TypeList<InfantryClass *> Dying;

InfantryClass::~InfantryClass(void)
{
    Dying.Remove(this);  // m5.3 finishing
    if (IsDown) {
        // m5.2: the spot reservation (the walker's head-to spot or its own).
        if (Locomotor != 0)
            Locomotor->Mark_All_Occupation_Bits(0);
        else
            Clear_Occupation_Bits(Coord);
        Mark(MARK_UP);
    }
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

namespace {

// TechnoClass 0x006C16F0 (CombatDamage(-1), partial): the mean damage of
// the primary and secondary weapons (the deployed-weapon branch of
// 0x006DF680 is not ported). Can_Enter_Cell only asks whether it is > 0.
int Combat_Damage(TechnoClass const *techno)
{
    int sum = 0;
    int count = 0;
    for (int which = 0; which < 2; which++) {
        WeaponStruct const *w = techno->Get_Weapon(which);
        if (w != 0 && w->WeaponType != 0) {
            sum += w->WeaponType->Damage + w->WeaponType->AmbientDamage;
            count++;
        }
    }
    return count != 0 ? sum / count : 0;
}

} // namespace

// game.exe 0x00503190 (m5.2). Not ported (no such objects yet): tubes
// (none on the RA2 maps), the
// parasite victim, the special missions' type flags (InfantryType +0xC10,
// +0xC11, +0xC14), ArchiveTarget, the building kinds (invisible, laser
// fence, gate, +0x135A), cloaked enemies, a disguised enemy (vtable +0xC4)
// and the wall attack (an infantry that cannot destroy the wall: MOVE_NO).
MoveType InfantryClass::Can_Enter_Cell(CellClass *cell, int facing, int level, CellClass *from, bool flag)
{
    if (cell == 0 || Type == 0)
        return MOVE_NO;
    bool bridge = (cell->Flags & 0x100) != 0;
    bool alt = bridge && (level == -1 || abs(level - cell->Level) >= 2);
    unsigned occupation = cell->OccupationFlags & 0xFF;
    bool unit = ((cell->OccupationFlags >> 5) & 1) != 0;
    int infantry_owner = cell->InfantryOwner;
    if (facing == 8)
        return MOVE_NO;  // into a tube: there are none (TubeIndex -1)
    if (level - cell->Level > 4)
        return MOVE_OK;
    if (Check_Level(cell, facing, level, alt, from) == MOVE_NO)
        return MOVE_NO;
    if (level != -1 && bridge && level == cell->Level + 4) {
        infantry_owner = cell->AltInfantryOwner;
        occupation = cell->AltOccupationFlags & 0xFF;
        unit = ((cell->AltOccupationFlags >> 5) & 1) != 0;
    }
    // vtable +0x2F4 (leaving the map, inferred) is not ported: false.
    if (IsWithinUsableArea && !Map.Is_Within_Usable_Area(cell))  // perf (combat): same test
        return MOVE_NO;

    int result = MOVE_OK;
    if (cell->OverlayTypeIndex != -1 && cell->OverlayTypeIndex < OverlayTypeClass::Array.Count()) {
        OverlayTypeClass const *overlay = OverlayTypeClass::Array[cell->OverlayTypeIndex];
        if (overlay->Crate && (House == 0 || !House->Is_Human()))
            return MOVE_NO;
        if (overlay->Wall && (cell->OverlayData >> 4) != overlay->DamageLevels)
            return MOVE_NO;  // an armed wall breaker would get MOVE_(FRIENDLY_)DESTROYABLE
    }

    float land_speed = Rule.Land_Speed(cell->LandType, Type->SpeedType);
    int standing_allies = 0;
    for (ObjectClass *obj = alt ? cell->AltOccupierPtr : cell->OccupierPtr; obj != 0; obj = obj->Next) {
        if (obj == this)
            continue;
#if RA2_YURI
        // Phase 9 m9.3: gamemd.exe 0x0051BF90 (0x0051C0A0..): a slave
        // walks into its master's dock cell (SlaveManagerClass 0x006B0880).
        // Port: only as the last step to its destination. The port's
        // infantry cannot stand in a building's cell (no spot there,
        // Find_Infantry_Spot), so a path through the dock cells (the exe's
        // slaves take them as a short cut) left the walker in front of the
        // building for good; the walk home ends next to the dock instead
        // (SlaveManager.cpp Slaves_AI).
        if (SlaveOwner != 0 && obj == SlaveOwner && SlaveOwner->SlaveManager != 0 &&
            SlaveOwner->SlaveManager->Is_Dock_Cell(this, cell) && NavCom == (AbstractClass *)cell)
            continue;
#endif
        // Campaign pass 2: vtable +0x16C (Get_Mission, 0x00594770), so a
        // queued Enter counts while the walker has not commenced it.
        MissionType current = Get_Mission();
        // Phase 7 m7.4 (0x00503252..0x005032A6): also Sabotage (0x11) for
        // a C4 infantry (+0xC10) and Area Guard / Patrol / Guard for an
        // engineer (+0xC11).
        if (current == 7 || current == 8 || current == 9 || (current == MISSION_SABOTAGE && Type->C4)
            || ((current == MISSION_AREA_GUARD || current == MISSION_PATROL || current == MISSION_GUARD)
                && Type->Engineer)) {
            // Enter, Capture, Eaten (inferred names): the target itself.
            CellClass *objcell = Map[Coord_Cell(obj->Coord)];
            if (obj == NavCom || objcell == NavCom || obj == TarCom) {
                // vtable +0x14C (0x0041B300): false.
                if (!alt && land_speed == 0.0f)
                    return MOVE_NO;
                return MOVE_OK;
            }
            ObjectClass *building = cell->Find_Object(RTTI_BUILDING);
            if (building != 0 && building != obj) {
                if (building == NavCom)
                    continue;
                if (Map[Coord_Cell(building->Center_Coord())] == NavCom || building == TarCom)
                    continue;
            }
        }
        RTTIType rtti = obj->What_Am_I();
        if (!House->Is_Ally(obj->Owner())) {
            if (Combat_Damage(this) < 1 && rtti != RTTI_TERRAIN)
                return MOVE_NO;
            if (rtti == RTTI_BUILDING) {
                // BuildingType +0x1350 (BridgeRepairHut): MOVE_NO; not ported.
                if (result < MOVE_DESTROYABLE)
                    result = MOVE_DESTROYABLE;
            } else if (rtti == RTTI_INFANTRY) {
                // vtable +0xC4 (disguised as ours, inferred): MOVE_TEMP.
            } else if (rtti != RTTI_TERRAIN && result < MOVE_DESTROYABLE) {
                result = MOVE_DESTROYABLE;
            }
            continue;
        }
        switch (rtti) {
        case RTTI_UNIT: {
            FootClass *foot = static_cast<FootClass *>(obj);
            bool moving = foot->Locomotor != 0 && foot->Locomotor->Is_Moving();
            if (!moving && foot->NavCom == 0) {
                if (result < MOVE_TEMP)
                    result = MOVE_TEMP;
            } else if (foot->MarksOccupation ||
                       (foot->Locomotor != 0 && foot->Locomotor->Will_Jump_Tracks())) {
                if (result < MOVE_MOVING_BLOCK)
                    result = MOVE_MOVING_BLOCK;
            }
            break;
        }
        case RTTI_AIRCRAFT:
        case RTTI_BUILDING:
            return MOVE_NO;
        case RTTI_INFANTRY: {
            FootClass *foot = static_cast<FootClass *>(obj);
            if (foot->Locomotor == 0 || !foot->Locomotor->Is_Moving())
                standing_allies++;
            break;
        }
        default:
            break;
        }
    }
    // Techno +0x370 (inferred: a radio passenger) skips the land test.
    if (!alt && land_speed == 0.0f)
        return MOVE_NO;
    if (result == MOVE_OK && unit)
        return MOVE_MOVING_BLOCK;
    if (infantry_owner != -1) {
        HouseClass *owner = infantry_owner < Houses.Count() ? Houses[infantry_owner] : 0;
        if (House->Is_Ally(owner)) {
            if ((occupation & 0x1C) == 0x1C && result < MOVE_MOVING_BLOCK)
                return standing_allies == 3 ? MOVE_TEMP : MOVE_MOVING_BLOCK;
        } else {
            if (Combat_Damage(this) < 1)
                return MOVE_NO;
            if (result < MOVE_DESTROYABLE)
                return MOVE_DESTROYABLE;
        }
    }
    if (result == MOVE_OK && (occupation & 0x1C) == 0x1C)
        return MOVE_NO;  // spots 2, 3 and 4 taken
    return (MoveType)result;
}

// game.exe 0x00508410: the spot's bit on the deck when the cell has a
// bridge and the coordinate is at least BridgeHeight (0x00A41120, 416)
// above its floor; the cell's infantry house.
void InfantryClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
    int spot = Coord_Spot(coord);
    CellClass *cell = Map[Coord_Cell(coord)];
    int floor = Map.Get_Cell_Floor_Height(coord);
    int house = House != 0 ? House->ArrayIndex : -1;
    if (coord.Z < floor + 4 * CELL_HEIGHT || (cell->Flags & 0x100) == 0) {
        cell->OccupationFlags = (cell->OccupationFlags & ~0xFFu) |
                                ((cell->OccupationFlags | (1u << spot)) & 0xFFu);
        cell->InfantryOwner = house;
        return;
    }
    cell->AltOccupationFlags = (cell->AltOccupationFlags & ~0xFFu) |
                               ((cell->AltOccupationFlags | (1u << spot)) & 0xFFu);
    cell->AltInfantryOwner = house;
}

// game.exe 0x005084A0 (the deck by the height alone)
void InfantryClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
    int spot = Coord_Spot(coord);
    CellClass *cell = Map[Coord_Cell(coord)];
    int floor = Map.Get_Cell_Floor_Height(coord);
    if (coord.Z < floor + 4 * CELL_HEIGHT) {
        cell->OccupationFlags &= ~(1u << spot);
        if ((cell->OccupationFlags & 0x1C) == 0)
            cell->InfantryOwner = -1;
    } else {
        cell->AltOccupationFlags &= ~(1u << spot);
        if ((cell->AltOccupationFlags & 0x1C) == 0)
            cell->AltInfantryOwner = -1;
    }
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
            infantry->Veterancy = atoi(token) * 0.01;  // 0x00713590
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
    // ---- m5.7-teleport ----
    if (Chrono_Warp_AI())
        return;
    // ---- end ----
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
#include "Super.h"  // m9.3: Infantry_Mutate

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

// ---- m5.3 finishing (combat): the dying soldiers ----
void Infantry_Dying_AI(void)
{
    for (int i = Dying.Count() - 1; i >= 0; i--) {
        InfantryClass *inf = Dying[i];
        inf->Pre_Movement_AI();  // the stage clock
        int seq = inf->Sequence;
        if (seq >= 0 && inf->Type != 0 && inf->Stage < inf->Type->Sequence[seq].CountFrames)
            continue;
        Dying.Delete(i);
        // m5.2-W: the walker's spot, then off the map (Destroyed's tail).
        if (inf->IsDown && inf->Locomotor != 0)
            inf->Locomotor->Mark_All_Occupation_Bits(0);
        Combat_Remove(inf);
    }
}
// ---- end ----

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
        default: break;  // 1, 2: DIE1/DIE2 sequences (below)
        }
    }
#if RA2_YURI
    // m9.3, gamemd.exe 0x00517FA0 InfDeath 9 (the Genetic Mutator): the
    // mutation anim (a Brute at its end, Super.cpp), else Die2.
    if (anim == 0 && death == 9)
        death = Infantry_Mutate(this, killer) ? -1 : 2;
#endif
    if (anim != 0)
        new AnimClass(anim, c, 0, 1, 0x600, 0);
    // ---- m5.3 finishing (combat): InfDeath 1/2 (most bullets) play
    // the Die1/Die2 sequence before the soldier goes (0x004FFB70's
    // Do_Action; the exe's dead infantry waits in its AI for the end of
    // the sequence, 0x005078B0). The port takes it out of the logic and
    // the targeting at once and lets Infantry_Dying_AI run the stages.
    if (anim == 0 && (death == 1 || death == 2) && Type != 0 && IsDown && !IsInLimbo) {
        int seq = death == 2 ? 0x0C : 0x0B;  // Die2, Die1
        if (Type->Sequence[seq].CountFrames > 0 && Dying.Count() < 256) {
            Combat_Detach(this);
            Unselect();
            Logic.Remove(this);
            IsActive = false;
            Do_Action(seq, true, false);
            Step = 1;
            Dying.Add(this);
            return;
        }
    }
    // ---- end ----
    // m5.2-W: Occupation_Marking is false, so Mark(MARK_UP) leaves the
    // spot taken; free it (the walker's head-to spot) before the removal.
    if (IsDown && Locomotor != 0)
        Locomotor->Mark_All_Occupation_Bits(0);
    Combat_Remove(this);
}
// --- end m5.3 ---

// ---------------------------------------------------------------------
// m5.2 movement (Infantry.h "m5.2 movement"): the walk sequences, the
// stage clock and the infantry parts of the movement.

namespace {

// 0x007A3474 (DoControls, 4 bytes per DoType): may another sequence
// interrupt it, does it move, does it start at a random stage, the
// frames per stage.
struct DoControlStruct {
    bool Interrupt;
    bool IsMobile;
    bool RandomStart;
    unsigned char Rate;
};

DoControlStruct const DoControls[DO_COUNT] = {
    {true, false, false, 0},  {true, false, false, 0},  {true, false, false, 6},
    {true, true, true, 3},    {true, false, false, 1},  {false, true, false, 1},
    {true, true, true, 1},    {false, false, false, 1}, {true, false, false, 1},
    {true, false, false, 3},  {true, false, false, 3},  {false, false, false, 1},
    {false, false, false, 1}, {false, false, false, 1}, {false, false, false, 1},
    {false, false, false, 1}, {true, false, false, 3},  {true, true, true, 1},
    {true, false, false, 3},  {true, false, false, 3},  {false, false, false, 1},
    {false, false, false, 1}, {true, false, false, 1},  {true, true, false, 2},
    {true, true, false, 1},   {true, true, false, 1},   {true, true, false, 1},
    {false, false, false, 1}, {true, false, false, 1},  {true, false, false, 1},
    {true, false, false, 1},  {false, false, false, 1}, {true, false, false, 3},
    {true, false, false, 1},  {false, false, false, 3}, {false, false, false, 1},
    {false, false, false, 3}, {true, true, true, 4},
};

// 0x007A33F4: the SHP facing (0 N .. 7 NW) of the 32 body steps.
int const FacingEighth[32] = {7, 7, 6, 6, 6, 6, 5, 5, 5, 5, 4, 4, 4, 4, 3, 3,
                              3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, 7, 7};

}  // namespace

// game.exe 0x00508770
bool InfantryClass::Ready_To_Commence(void) const
{
    if (Mission == MISSION_STICKY || Mission == MISSION_RESCUE || IsFiring || IsFallingDown)
        return false;
    // The locomotor's vtable +0x80 (Is_Moving_Now), as UnitClass
    // 0x00707A40: a jumpjet infantry hovering at its team's destination
    // stays "moving" and never left the team's Move for the player's
    // order (ALL02's rocketeers). Get_Mission (vtable +0x16C) here.
    if (Locomotor != 0 && Locomotor->Is_Moving_Now()) {
        MissionType mission = Get_Mission();
        if (mission != MISSION_GUARD && mission != MISSION_HUNT
            && (mission != MISSION_ATTACK || TarCom != 0))
            return false;
    }
    // A sequence that may not be interrupted (getting down or up, dying)
    // plays out first.
    if (Sequence != -1 && !DoControls[Sequence].Interrupt)
        return false;
    return true;
}

// game.exe 0x00504740 (Do_Action). Not ported: the amphibious water
// substitutes (MovementZone 3 on water or beach), the in-air sequence
// (0x17), GetAnimSpeed's rate for the idle and wet sequences (9, 10,
// 0x12, 0x13, 0x17, 0x20: DoControls' rate here) and vtable +0x48C for a
// dead infantry.
bool InfantryClass::Do_Action(int seq, bool force, bool randomstart)
{
    if (seq < 0 || seq >= DO_COUNT || Type == 0)
        return false;
    if (Sequence == 0x21 && IsFallingDown)
        return false;  // the paradrop holds
    int count = Type->Sequence[seq].CountFrames;
    if (count == 0)
        return false;
    if (seq == DO_WALK && PanicDurationLeft > 199)
        seq = 0x25;  // Panic
    if (seq == Sequence)
        return false;
    if (Sequence != -1 && !force && !DoControls[Sequence].Interrupt)
        return false;
    Sequence = seq;
    int rate = DoControls[seq].Rate;
    StageTimer.Set(rate);
    Rate = rate;
    Stage = randomstart ? Scen.Random.Random_Ranged(0, (count < 1 ? 1 : count) - 1) : 0;
    if (seq == DO_DOWN)
        IsProne = true;
    else if (seq == DO_UP || seq == 0x1B)
        IsProne = false;
    return true;
}

// game.exe 0x00500350 (inferred name Shape_Number)
int InfantryClass::Shape_Number(void) const
{
    int seq = Sequence;
    if (seq == -1) {
        seq = DO_READY;
        CellClass *cell = Map[Coord_Cell(Coord)];
        if (cell->LandType == LAND_WATER && !OnBridge)
            seq = 0x10;  // Tread
    }
    DoInfoStruct const &info = Type->Sequence[seq];
    int count = info.CountFrames < 1 ? 1 : info.CountFrames;
    int frame = info.StartFrame + Stage % count;
    if (info.FacingMultiplier > 0) {
        unsigned dir = (unsigned short)PrimaryFacing.Current();
        frame += FacingEighth[((dir >> 10) + 1) >> 1 & 0x1F] * info.FacingMultiplier;
    }
    return frame;
}

// TechnoClass::AI 0x006C74C0's stage clock (not for buildings): the next
// stage when the timer ran out.
void InfantryClass::Pre_Movement_AI(void)
{
    if (StageTimer.Remaining() == 0 && Rate != 0) {
        Stage += Step;
        StageTimer.Set(Rate);
    }
}

// InfantryClass::AI 0x00502D20 after FootClass::AI: 0x005078B0, 0x00507B90.
void InfantryClass::Post_Movement_AI(void)
{
    if (!IsActive || Type == 0)
        return;
    Sequence_End_AI();
    Walk_Sequence_AI();
}

// game.exe 0x005078B0, the default case: the sequence ran through (or
// there is none), so walk, crawl, lie or stand. The death, deploy, paradrop
// and idle cases are not ported (they keep their sequence here).
void InfantryClass::Sequence_End_AI(void)
{
    if (Sequence != -1 && Stage < Type->Sequence[Sequence].CountFrames)
        return;
    switch (Sequence) {
    case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F:  // Die1..5
    case 0x14: case 0x15:                                   // WetDie1/2
    case 0x21: case 0x22: case 0x23: case 0x24:             // Paradrop, AirDeath*
        return;
    default:
        break;
    }
    if (Sequence != -1) {
        int facing = Type->Sequence[Sequence].Facing;
        if (facing != -1)
            PrimaryFacing.Set((short)(facing << 13));
    }
    if (Locomotor != 0 && Locomotor->Is_Moving() && SpeedPercentage > 0.1) {
        Do_Action(IsProne ? DO_CRAWL : DO_WALK, true, false);
    } else if (Sequence >= 0x1B && Sequence <= 0x1E) {
        Do_Action(0x1C, true, false);  // Deployed
    } else {
        Do_Action(IsProne ? DO_PRONE : DO_READY, true, false);
    }
}

// game.exe 0x00507B90: a finished move goes idle (or re-plans), then the
// walk or stand sequence. The NavCom zone test (+0x5C4) and the jumpjet
// sequences (0x17/0x18) are not ported.
void InfantryClass::Walk_Sequence_AI(void)
{
    if (Locomotor == 0)
        return;
    if (Mission == MISSION_MOVE && !Locomotor->Is_Moving()) {
        if (NavCom == 0) {
            Enter_Idle_Mode(false);
        } else {
            Assign_Destination(NavCom, true);
            Set_Speed(1.0);
        }
    }
    if (!Locomotor->Is_Really_Moving_Now()) {
        if (Sequence == DO_WALK || Sequence == 0x17 || Sequence == 0x18)
            Do_Action(DO_READY, false, false);
        else if (Sequence == DO_CRAWL)
            Do_Action(DO_PRONE, false, false);
        else if (Sequence == 0x11)
            Do_Action(0x10, false, false);  // Swim -> Tread
    } else {
        Do_Action(IsProne ? DO_CRAWL : DO_WALK, false, false);
    }
}

// game.exe 0x00501CE0 (the jumpjet same-cell test: m5.7). Not ported: the
// enter-a-transport radio link (MISSION_ENTER keeps the path) and the
// walk locomotor's destination queue (bridges).
void InfantryClass::Assign_Destination(AbstractClass *target, bool flag)
{
    bool human = House != 0 && House->Is_Human();
    if (human && Sequence >= 0x1B && Sequence <= 0x1E)
        return;  // deploying
    // ---- m5.7-jumpjet ----
    // 0x00501D24: jumpjet infantry ignore a target in their own cell (the
    // centres' cells).
    if (Type != 0 && Type->JumpJet && target != 0) {
        CellStruct own = Coord_Cell(Center_Coord());
        CellStruct at = Coord_Cell(target->Center_Coord());
        if (own.X == at.X && own.Y == at.Y)
            return;
    }
    // ---- end ----
    if (Locomotor != 0 && Locomotor->Is_Moving() && target != 0) {
        // The next cell's IsClearToMove (0x004834A0; the port: its land
        // speed): a re-plan from where the walker is.
        CellClass *next = Map[Coord_Cell(Locomotor->Head_To_Coord())];
        if (Rule.Land_Speed(next->LandType, Type->SpeedType) != 0.0f &&
            (Mission != MISSION_ATTACK || NavCom != target))
            Stop_Driver();
    }
    // Type +0xC0D / +0xC00 (inferred: not a crawler) are not ported.
    if (human && target != 0 && NavCom == target && IsProne)
        Do_Action(DO_UP, false, false);
    // ---- m5.7-transport ----
    // 0x00501EB3: entering a transport opens the radio link here: HELLO,
    // then DOCKING ("may I come in?"; DOCKING back means the transport
    // drives here, keep the old destination). A busy unit or building is
    // queued (QueueUpToEnter, Enter_Queue_AI asks again each frame).
    if ((Get_Mission() == MISSION_ENTER || MissionQueue == MISSION_ENTER) && !Has_Any_Link()) {
        TechnoClass *t = 0;
        if (target != 0) {
            RTTIType rtti = target->What_Am_I();
            if (rtti == RTTI_UNIT || rtti == RTTI_AIRCRAFT || rtti == RTTI_BUILDING || rtti == RTTI_INFANTRY)
                t = static_cast<TechnoClass *>(target);
        }
        if (t != 0) {
            if (t->Has_Any_Link()) {
                if (t->What_Am_I() == RTTI_UNIT || t->What_Am_I() == RTTI_BUILDING) {
                    QueueUpToEnter = t;
                    Set_Archive_Target(0);
                    target = 0;
                } else {
                    Set_Archive_Target(target);
                }
            } else if (Transmit_Message(RADIO_HELLO, t) == RADIO_ROGER) {
                RadioMessageType answer = Transmit_Message(RADIO_DOCKING);
                if (answer == RADIO_DOCKING)
                    return;
                if (answer != RADIO_ROGER)
                    Transmit_Message(RADIO_OVER_OUT);
            }
        }
    } else {
        PathDirections[0] = PATH_END;
    }
    // ---- end ----
    FootClass::Assign_Destination(target, flag);
}

// game.exe 0x00500AA0 (the end of a cell). Not ported: capture, enter,
// sabotage, the radio passenger's message, the scatter of a full cell and
// drowning on water or rock (an E1 never stops there).
void InfantryClass::Per_Cell_Process(PCPType why)
{
    if (why == PCP_END) {
        if (MissionQueue == MISSION_NONE && NavCom == 0 && TarCom == 0)
            Enter_Idle_Mode(false);
        // NextMission (vtable +0x1D4): the port's Assign_Mission sets the
        // mission at once.
        Look();
        // ---- Phase 7 m7.4: the engineer's capture (before the enter
        // part, as the exe tests the missions) ----
        if (Per_Cell_Capture())
            return;
        // ---- m5.7-transport ----
        if (Per_Cell_Enter())
            return;
        // ---- end ----
    }
    if (IsActive)
        FootClass::Per_Cell_Process(why);
}

// game.exe 0x00508980
int InfantryClass::Current_Speed(void)
{
    int speed = FootClass::Current_Speed();
    if (IsProne && Type != 0) {
        if (Type->Crawls) {
            // The exe's multiply-high by 0x55555555 (speed / 3) and halving.
            int third = (int)(((long long)0x55555555 * speed) >> 32);
            int t = third - speed;
            speed += (t >> 1) - (t >> 31);
        } else {
            speed += speed / 2;
        }
    }
    return speed;
}

// game.exe 0x00508730
void InfantryClass::Walk_Blocked(void)
{
    if (Sequence == DO_WALK || Sequence == DO_CRAWL || Sequence == 0x11)
        Sequence = -1;
}

// game.exe 0x00508750
void InfantryClass::Walk_Stopped(void)
{
    if (DeployPending) {
        DeployPending = false;
        Do_Action(0x1B, false, false);  // Deploy
    }
}
// --- end m5.2 ---

// m5.7: game.exe 0x005083B0
bool InfantryClass::Spawn_Parachuted(CoordStruct const &coord)
{
    if (!ObjectClass::Spawn_Parachuted(coord))
        return false;
    if (House == 0 || !House->Is_Human())
        Queue_Mission(MISSION_HUNT, false);
    else
        Queue_Mission(MISSION_GUARD, false);
    Do_Action(0x21, true, false);
    return true;
}

// ---------------------------------------------------------------------
// ---- m5.7-transport (Infantry.h "m5.7-transport"; FootCargo.cpp) ----

#include "Cell.h"
#include "Team.h"
#include "WalkLocomotion.h"
#include "Hdata.h"  // Phase 7 m7.4: MultiplayPassive
#include "TEvent.h"  // Phase 7 m7.4
#include "Super.h"   // Phase 7 m7.4: Techno_Is_Iron_Curtained

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;

namespace {

// The exe's 8-way direction of a 16-bit facing: ((f >> 12) + 1) >> 1 & 7.
int Scatter_Dir8(unsigned short facing)
{
    return (((facing >> 12) + 1) >> 1) & 7;
}

// CellClass::GetBuilding 0x004717B0 / GetAircraft 0x00473E80 / GetUnit
// 0x00473E30: the first object of the kind in the cell (the two foot
// kinds on the bridge deck with `alt`).
TechnoClass *Cell_Kind(CellClass *cell, RTTIType rtti, bool alt)
{
    for (ObjectClass *o = alt ? cell->AltOccupierPtr : cell->OccupierPtr; o != 0; o = o->Next)
        if (o->What_Am_I() == rtti)
            return static_cast<TechnoClass *>(o);
    return 0;
}

// The order 0x00500AA0 looks for the object to enter: a Doggie= (the
// dogs) units first, everyone else buildings first.
TechnoClass *Enter_Candidate(CellClass *cell, bool doggie, bool alt)
{
    TechnoClass *t;
    if (doggie) {
        t = Cell_Kind(cell, RTTI_UNIT, alt);
        if (t == 0)
            t = Cell_Kind(cell, RTTI_AIRCRAFT, alt);
        if (t == 0)
            t = Cell_Kind(cell, RTTI_BUILDING, false);
    } else {
        t = Cell_Kind(cell, RTTI_BUILDING, false);
        if (t == 0)
            t = Cell_Kind(cell, RTTI_AIRCRAFT, alt);
        if (t == 0)
            t = Cell_Kind(cell, RTTI_UNIT, alt);
    }
    return t;
}

} // namespace

// game.exe 0x00504120 (vtable +0x15C)
void InfantryClass::Scatter(CoordStruct const &threat, bool forced, bool nokidding)
{
    if (Type == 0)
        return;
    bool deploying = Sequence >= 0x1B && Sequence <= 0x1E;
    if (deploying && forced && nokidding)
        Do_Action(0x1F, false, false);  // Undeploy
    else if (House != 0 && House->Is_Human() && deploying)
        return;
    if (Locomotor != 0 && Locomotor->Is_Moving())
        forced = false;
    if (!Control().Scatter && !forced)
        return;
    if (!Type->Fraidycat && TarCom != 0 && !forced)
        return;
    if (Sequence != -1 && Sequence != 0x1F && !DoControls[Sequence].Interrupt)
        return;
    if (!forced) {
        // The player's own infantry scatters by itself only in a team
        // (PlayerScatter= lifts that; HasAbility(SCATTER) of the
        // veterancy is not ported: false), and only a Fraidycat= one.
        bool player = !Rule.PlayerScatter && !nokidding && House != 0 && House->Is_Human();
        if (player && Team_Of(this) == 0)
            return;
        if (!Type->Fraidycat)
            return;
    }
    int start;
    if (threat.X != 0 || threat.Y != 0 || threat.Z != 0) {
        double y = (double)threat.Y - (double)Coord.Y;
        double x = (double)Coord.X - (double)threat.X;
        unsigned short dir = (unsigned short)Dir_From_Rad(Fast_ArcTan2(y, x));
        int r = Scen.Random.Random_Ranged(0, 4);
        start = r + Scatter_Dir8(dir) - 2;
    } else {
        // From the cell's centre towards the own sub-cell spot (the body
        // facing at the centre).
        CoordStruct c = Center_Coord();
        int sx = c.X & 0xFF;
        int sy = c.Y & 0xFF;
        unsigned short dir;
        if (sx == 0x80 && sy == 0x80)
            dir = (unsigned short)PrimaryFacing.Current();
        else
            dir = (unsigned short)Dir_From_Rad(Fast_ArcTan2(128.0 - (double)sy, (double)sx - 128.0));
        int d8 = Scatter_Dir8(dir);
        int r = Scen.Random.Random_Ranged(0, 4);
        start = d8 + r - 2;
        CellStruct own = Coord_Cell(Head_To_Coord());
        CellStruct to = Map_Nearby_Location(own, Type->SpeedType, -1, 0, OnBridge, 1, 1, false, true, false,
                                            true, Make_Cell(0, 0), false);
        if (to.X != 0 || to.Y != 0) {
            Assign_Destination(Map[to], true);
            if (Locomotor != 0)
                Locomotor->Process();
            RA2Log("Scatter: %s %ld to (%d,%d) frame %d", Name(), UniqueID, to.X, to.Y, Frame);
            return;
        }
    }
    Scatter_To_Neighbour(start);
}

// game.exe 0x00500AA0, the C4 part (0x00501773..0x00501918): a C4
// infantry (Type +0xC10) in MISSION_SABOTAGE standing in the building that
// is its NavCom springs the building's tag (event 1). Unless the building
// is being sold or iron-curtained (vtable +0x32C), the C4 goes on: the
// building's +0x5AF, its timer (Frame, ftol(Rules C4Delay * 900)) and the
// planter; already planted: the infantry only leaves (Assign_Destination
// 0, Scatter from the building). Then it stops (AbortMotion 0x004CD9B0)
// and scatters away from the building's centre. Not ported: the
// building's vtable +0x13C (ftol(C4Delay * 450)), the infantry's
// vtable +0x3F0 (0) and its +0x244 timer from vtable +0x2EC.
bool InfantryClass::Per_Cell_Sabotage(void)
{
    if (Type == 0 || !Type->C4 || Get_Mission() != MISSION_SABOTAGE)
        return false;
    TechnoClass *found = Cell_Kind(Map[Get_Cell()], RTTI_BUILDING, false);
    if (found == 0 || found != NavCom)
        return false;
    BuildingClass *building = static_cast<BuildingClass *>(found);
    if (building->AttachedTag != 0)
        building->AttachedTag->Spring(TEVENT_ENTERED_BY, this, Make_Cell(0, 0), false, 0);
    if (building->Get_Mission() != MISSION_SELLING && !Techno_Is_Iron_Curtained(building)) {
        if (building->IsGoingToBlow) {
            Assign_Destination(0, true);
            Scatter(building->Center_Coord(), true, true);
            return true;
        }
        building->IsGoingToBlow = true;
        building->C4TimerStart = Frame;
        building->C4TimerLeft = Ftol_Int(Rule.C4Delay * 900.0);
        building->C4AppliedBy = this;
        RA2Log("C4: %s %ld plants C4 on %s %ld at frame %d (%d frames)", Name(), UniqueID, building->Name(),
               building->UniqueID, Frame, building->C4TimerLeft);
    }
    Abort_Motion();
    Scatter(building->Center_Coord(), true, true);
    return true;
}

// game.exe 0x00500AA0, the building part of the capture missions
// (0x00500D23..0x0050143A without the bridge hut, which Per_Cell_Enter
// keeps): the building in the infantry's cell that is its NavCom or
// TarCom springs its tag (event 1, ENTERED_BY). An engineer (Type
// +0xC11): an enemy building (HouseClass::Is_Ally 0x004E5580 false; a
// MultiplayPassive house's CanBeOccupied building counts as friendly) that
// is Capturable= changes owner (vtable +0x378, announce) unless it is
// being sold (then the engineer gives up and scatters); a friendly one at
// full strength: give up and scatter, else the repair (vtable +0x3A4, not
// ported). Then the engineer's own tag (event 0x30) and UnInit.
// A spy (Type +0xC12 Agent=): BuildingClass 0x00452390 (Phase 7 m7.4,
// Building_Infiltrate). Then, for every capture-mission infantry, the
// infantry's own tag (event 0x30) and UnInit.
// The campaign session only: the multiplayer engineer damage
// (0x00A3D298/0x00A3D2CC, EngineerDamage=) is not ported, nor the house
// flag +0x18B, the engineer's
// tag handed to the building (TagClass::ShouldReplace), the building's
// +0x290 from the infantry type +0xB90 and its vtable +0x2B4.
bool InfantryClass::Per_Cell_Capture(void)
{
    if (Per_Cell_Sabotage())
        return true;
    MissionType mission = Get_Mission();
    if (Type == 0 || (mission != MISSION_CAPTURE && mission != MISSION_AREA_GUARD && mission != MISSION_PATROL))
        return false;
    TechnoClass *found = Cell_Kind(Map[Get_Cell()], RTTI_BUILDING, false);
    if (found == 0 || (found != NavCom && found != TarCom))
        return false;
    BuildingClass *building = static_cast<BuildingClass *>(found);
    if (building->Type != 0 && building->Type->BridgeRepairHut)
        return false;  // the hut: Per_Cell_Enter's part
    if (building->AttachedTag != 0)
        building->AttachedTag->Spring(TEVENT_ENTERED_BY, this, Make_Cell(0, 0), false, 0);
    if (Type->Engineer && building->Type != 0) {
        bool ally = House != 0 && House->Is_Ally(building->House);
        HouseClass *owner = building->House;
        bool passive_occupiable = owner != 0 && owner->Type != 0 && owner->Type->MultiplayPassive
                                  && building->Type->CanBeOccupied;
        if (!ally && !passive_occupiable) {
            if (building->Type->Capturable) {
                if (building->Get_Mission() == MISSION_SELLING) {
                    Assign_Destination(0, true);
                    Scatter(building->Center_Coord(), true, true);
                    return true;
                }
                RA2Log("Capture: %s %ld captures %s %ld of %s at frame %d", Name(), UniqueID, building->Name(),
                       building->UniqueID, owner != 0 ? owner->IniName : "-", Frame);
                building->Set_Owner(House, true);
            }
        } else {
            if (building->Strength == building->Type->Strength) {
                Assign_Destination(0, true);
                Scatter(building->Center_Coord(), true, true);
                return true;
            }
            RA2Log("unported: the engineer's repair of a friendly building (vtable +0x3A4)");
        }
    } else if (Type->Agent) {
        // Phase 7 m7.4 (0x00500F12): the spy (+0xC12 Agent=) infiltrates.
        Building_Infiltrate(building, House);
        RA2Log("Spy: %s %ld infiltrates %s %ld of %s at frame %d", Name(), UniqueID, building->Name(),
               building->UniqueID, building->House != 0 ? building->House->IniName : "-", Frame);
    }
    if (AttachedTag != 0)
        AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYTHING, this, Make_Cell(0, 0), false, 0);
    Combat_Remove(this);
    return true;
}

// game.exe 0x00500AA0, the entering part (0x005014BA..0x00501773)
bool InfantryClass::Per_Cell_Enter(void)
{
    if (Type == 0 || Get_Mission() != MISSION_ENTER)
        return false;
    CellClass *own = Map[Get_Cell()];
    TechnoClass *here = Enter_Candidate(own, Type->Doggie, OnBridge);
    // A cell as the destination: the object in that cell counts too.
    TechnoClass *there = 0;
    if (NavCom != 0 && NavCom->What_Am_I() == RTTI_CELL)
        there = Enter_Candidate(Map[Coord_Cell(NavCom->Center_Coord())], Type->Doggie, true);
    if (here == 0)
        return false;
    if (NavCom != here && TarCom != here && (there == 0 || here != there))
        return false;
    if (here->AttachedTag != 0)
        here->AttachedTag->Spring(1, this, Make_Cell(0, 0), false, 0);  // TEVENT_ENTERED_BY
    // ---- campaign pass 2: an engineer in a bridge repair hut
    // (0x00500FE6..0x00501195, 0x00501429..0x0050144A) ----
    if (here->What_Am_I() == RTTI_BUILDING && Type->Engineer
        && static_cast<BuildingClass *>(here)->Type != 0
        && static_cast<BuildingClass *>(here)->Type->BridgeRepairHut) {
        CellStruct hut = here->Get_Cell();
        // The engineer's house controlled by the player: EVA and a radar
        // event (0x0063B5B0 type 0xE, not ported) at the hut.
        if (House != 0 && House->IsPlayerControl)
            EVA_Speak("EVA_BridgeRepaired");
        // 0x0050105C: a wood or low bridge in the hut's 5x5 cells takes
        // 0x00552570 (not ported), else 0x00555A60.
        Map_Repair_Bridge_Near(hut);
        // Not ported: the 0x00A35E4C list's vtable +0x28 (here, 0) and the
        // hut's vtable +0x2B4.
        RA2Log("Bridge hut: %s %ld repairs at %d,%d frame %d", Name(), UniqueID, hut.X, hut.Y, Frame);
        // 0x00501429: the engineer's own tag (event 48), then UnInit.
        if (AttachedTag != 0)
            AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYTHING, this, Make_Cell(0, 0), false, 0);
        Combat_Remove(this);
        return true;
    }
    // ---- end ----
    if (here->What_Am_I() == RTTI_BUILDING)
        return false;  // not ported: Occupier=, Infiltrate=, Engineer=, the bio reactor
    CellStruct at = here->Get_Cell();
    CellStruct cell = Get_Cell();
    if (at.X != cell.X || at.Y != cell.Y || here != NavCom)
        return false;
    if (Transmit_Message(RADIO_CAN_LOAD, here) == RADIO_ROGER) {
        Set_Archive_Target(0);
        OnBridge = false;
        // vtable +0xD0 (Limbo). The port's chain lacks RadioClass::Limbo's
        // OVER_OUT to every contact (0x00636B60) and FootClass::Limbo's
        // movement part (0x004C9BD0); both here, with the walker's spot.
        Transmit_To_All(RADIO_OVER_OUT);
        if (IsDown && Locomotor != 0)
            Locomotor->Mark_All_Occupation_Bits(0);
        Limbo_Movement();
        Limbo();
        static_cast<FootClass *>(here)->Add_Passenger(this);
        Clear_Discovered();
        if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Transport: %s %ld entered %s %ld (%d passengers) frame %d", Name(), UniqueID, here->Name(),
               here->UniqueID, here->Passengers.NumPassengers, Frame);
        return true;
    }
    Assign_Destination(0, true);
    Queue_Mission(MISSION_GUARD, false);
    Scatter(Make_Coord(0, 0, 0), true, true);
    return true;
}
// ---- end ----

// ---- Phase 7 m7.4 (ALL05): the spy's disguise ----
// game.exe 0x005092B0 (vtable +0x3FC): an infantry target only. A target
// that is disguised itself passes its disguise on (vtable +0xC0, +0xC8(1),
// +0xCC(1)), else its type (vtable +0x84) and owner (vtable +0x3C);
// TechnoClass 0x006D8680 marks the disguise first.
void InfantryClass::Disguise_As(AbstractClass *target)
{
    if (target == 0 || target->What_Am_I() != RTTI_INFANTRY)
        return;
    TechnoClass::Disguise_As(target);
    InfantryClass *other = static_cast<InfantryClass *>(target);
    if (other->IsDisguised) {
        Disguise = const_cast<ObjectTypeClass *>(other->Get_Disguise(true));
        DisguisedAsHouse = other->Get_Disguise_House(true);
    } else {
        Disguise = const_cast<ObjectTypeClass *>(other->Class_Of());
        DisguisedAsHouse = other->Owner();
    }
    RA2Log("Spy: %s %ld disguised as %s of %s at frame %d", Name(), UniqueID,
           Disguise != 0 ? Disguise->ID : "-", DisguisedAsHouse != 0 ? DisguisedAsHouse->IniName : "-", Frame);
}

// game.exe 0x00509390 (vtable +0xC4): disguised, `house` no ally of the
// spy's, no sensors of `house` over its cell (the cell's per-house
// counts at +0xAC are not kept by the port: none), and the look is
// `house`'s own, an ally's of `house` or the default one (+0x410 0).
bool InfantryClass::Is_Disguised_To(HouseClass const *house) const
{
    if (!IsDisguised)
        return false;
    if (House != 0 && house != 0 && House->Is_Ally(house))
        return false;
    HouseClass const *look = DisguisedAsHouse;
    if (look != 0 && look != house && (house == 0 || !house->Is_Ally(look)))
        return false;
    return true;
}

// game.exe 0x00509200 (vtable +0xC8): for the player's allies (HouseClass
// 0x004E5540 on PlayerPtr) without `raw` the real type; else the
// disguise, or Rules AlliedDisguise (+0xB6C) when the player is on side
// 0, SovietDisguise (+0xB70) otherwise.
ObjectTypeClass const *InfantryClass::Get_Disguise(bool raw) const
{
    if (!raw && PlayerPtr != 0 && House != 0 && PlayerPtr->Is_Ally(House))
        return Type;
    if (Disguise != 0)
        return Disguise;
    if (PlayerPtr != 0 && PlayerPtr->Side == 0)
        return Rule.AlliedDisguise;
    return Rule.SovietDisguise;
}

// game.exe 0x00509270 (vtable +0xCC)
HouseClass *InfantryClass::Get_Disguise_House(bool raw) const
{
    if (!raw && PlayerPtr != 0 && House != 0 && PlayerPtr->Is_Ally(House))
        return House;
    return DisguisedAsHouse != 0 ? DisguisedAsHouse : PlayerPtr;
}
// ---- end ----

// ---- campaign pass 2: the cheer (trigger action 113) ----
// game.exe 0x00509670
bool InfantryClass::Can_Cheer(void)
{
    int mission = Get_Mission();
    if (mission != MISSION_GUARD && mission != MISSION_AREA_GUARD)
        return false;
    return Sequence == DO_READY || Sequence == 9 || Sequence == 10 || Sequence == DO_CHEER;
}

// game.exe 0x005096B0
void InfantryClass::Cheer(void)
{
    if (Can_Cheer())
        Do_Action(DO_CHEER, false, false);
}

// game.exe 0x00508820: unless the type is Fearless or the veteran has
// the ability FEARLESS (HasAbility 0xD).
void InfantryClass::Panic(void)
{
    if (Type != 0 && !Type->Fearless && !Has_Ability(TechnoTypeClass::ABILITY_FEARLESS))
        PanicDurationLeft = 300;
}
// ---- end ----

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. InfantryClass::Load (game.exe 0x00508570):
// as UnitClass's (unique ID table, FootClass's Load), fix-ups for +0x5A8
// (Type), +0x40C and +0x410. Save (0x00508710) is FootClass's.

#include "TechnoPersist.h"

InfantryClass::InfantryClass(NoInitClass const &x) :
    FootClass(x)
{
    Stage = 0;
    Rate = 0;
    Step = 1;
    Sequence = -1;
    PanicDurationLeft = 0;
    IsProne = false;
    CheckNavCell = false;
    DeployPending = false;
    WaterState = 2;
    Type = 0;
    LastWarhead = 0;
}

void InfantryClass::Persist(PersistImage &image)
{
    FootClass::Persist(image);
    // ObjectClass's StageClass under the infantry's names (TechnoClass
    // mapped the same bytes as HarvStage*; these are written last).
    image.I32(0xE0, Stage);
    Persist_Timer(image, 0xE4, StageTimer);
    image.I32(0xF0, Rate);
    image.I32(0xF4, Step);
    image.Ptr(0x5A8, Type);
    image.I32(0x5AC, Sequence);
    image.I32(0x5BC, PanicDurationLeft);
    image.Bool(0x5C3, IsProne);
    image.Bool(0x5C4, CheckNavCell);
    image.Bool(0x5CC, DeployPending);
    image.I32(0x5D0, WaterState);
    // LastWarhead is port-only (0 after a load).
}

// Port: a soldier saved while playing Die1/Die2 (inactive, no strength;
// the exe's dead infantry waits for the sequence in its AI) goes back
// into the port's Dying list.
void InfantryClass::Persist_Loaded(void)
{
    FootClass::Persist_Loaded();
    if (!IsActive && Strength <= 0 && IsDown && (Sequence == 0x0B || Sequence == 0x0C) &&
        Dying.Index_Of(this) < 0 && Dying.Count() < 256)
        Dying.Add(this);
}

PERSIST_FACTORY(InfantryClass, RTTI_INFANTRY);
