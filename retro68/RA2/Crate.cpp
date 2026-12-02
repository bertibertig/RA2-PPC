// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The crates of game.exe 1.006 (see Crate.h). Phase 5 finishing pass,
// stream "skirmish-start".

#include "Crate.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "Anim.h"
#include "Ccini.h"
#include "Cell.h"
#include "Combat.h"
#include "Coord.h"
#include "Hdata.h"
#include "House.h"
#include "HouseAI.h"
#include "Layer.h"
#include "Logic.h"
#include "Map.h"
#include "Mouse.h"
#include "Random.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Tactical.h"
#include "Tag.h"
#include "Techno.h"
#include "Type.h"
#include "Unit.h"
#include "Vocclass.h"  // m6.3
#include "ra2_platform.h"

CrateRulesStruct CrateRules = {1, 255, 0x280, 10.0, 2000, CRATE_HEAL_BASE, CRATE_MONEY, CRATE_MONEY};

// The compiled defaults of 0x007D38DC (weights); anims none, no water,
// values 0 (BSS) until [Powerups] is read.
PowerupStruct Powerups[CRATE_COUNT] = {
    {50, -1, false, 0}, {20, -1, false, 0}, {1, -1, false, 0}, {3, -1, false, 0}, {5, -1, false, 0},
    {5, -1, false, 0}, {20, -1, false, 0}, {1, -1, false, 0}, {1, -1, false, 0}, {10, -1, false, 0},
    {10, -1, false, 0}, {10, -1, false, 0}, {1, -1, false, 0}, {3, -1, false, 0}, {1, -1, false, 0},
    {1, -1, false, 0}, {1, -1, false, 0}, {1, -1, false, 0}, {1, -1, false, 0}};

namespace {

// The [Powerups] keys (0x0079DE54).
char const *const PowerupNames[CRATE_COUNT] = {
    "Money", "Unit", "HealBase", "Cloak", "Explosion", "Napalm", "Squad", "Darkness", "Reveal", "Armor",
    "Speed", "Firepower", "ICBM", "Invulnerability", "Veteran", "IonStorm", "Gas", "Tiberium", "Pod"};

// One crate slot (MapClass +0x154 + 16 * i): a CDTimer (start frame, -1
// while stopped; +4 unused; the frames left) and the cell (none = 0,0,
// 0x00A6F238).
struct CrateSlot
{
    int Start;
    int Left;
    CellStruct Cell;
};
enum { CRATE_SLOTS = 0x100 };
CrateSlot Slots[CRATE_SLOTS];

bool Is_None(CellStruct const &cell)
{
    return cell.X == 0 && cell.Y == 0;
}

CellStruct None_Cell(void)
{
    return Make_Cell(0, 0);
}

// The cell's crate overlay types (WoodCrateImg +0xF0, CrateImg +0xF4,
// WaterCrateImg +0xF8).
bool Is_Crate_Image(int index)
{
    if (index < 0)
        return false;
    OverlayTypeClass const *wood = Rule.WoodCrateImg;
    OverlayTypeClass const *crate = Rule.CrateImg;
    OverlayTypeClass const *water = Rule.WaterCrateImg;
    return (wood != 0 && wood->ArrayIndex == index) || (crate != 0 && crate->ArrayIndex == index)
           || (water != 0 && water->ArrayIndex == index);
}

OverlayTypeClass *Overlay_At(int index)
{
    if (index < 0 || index >= OverlayTypeClass::Array.Count())
        return 0;
    return OverlayTypeClass::Array[index];
}

// game.exe 0x00493C80: the crate overlay of `cell` removed (and redrawn).
bool Remove_Crate_Overlay(CellStruct const &cell)
{
    if (!Map.Coordinates_Legal(cell))
        return false;
    CellClass *c = Map[cell];
    if (!Is_Crate_Image(c->OverlayTypeIndex))
        return false;
    c->NeedsRedraw = true;
    c->OverlayTypeIndex = -1;
    c->OverlayData = 0;
    return true;
}

// game.exe 0x00493AD0: a crate overlay on `cell` (an OverlayClass of
// WaterCrateImg on water, WoodCrateImg elsewhere, data 0xFF: a random
// goodie). Only in the usable area and where no overlay lies.
bool Put_Crate_Overlay(CellStruct const &cell)
{
    if (!Map.Is_Within_Usable_Area(cell, true))
        return false;
    CellClass *c = Map[cell];
    if (c->OverlayTypeIndex != -1)
        return false;
    OverlayTypeClass *type = c->LandType == LAND_WATER ? Rule.WaterCrateImg : Rule.WoodCrateImg;
    // OverlayClass's constructor (0x005DA7D0) takes a unique ID
    // (AbstractClass 0x0040FFD0).
    ++Scen.UniqueID;
    // Its Unlimbo (0x005DA970) sets the overlay when the cell is clear to
    // move for Track (Float on water) ignoring nothing (IsClearToMove);
    // the port's MapNearby keeps that test private: the caller's
    // NearByLocation already picked a cell clear for the same speed.
    if (type != 0) {
        c->OverlayTypeIndex = type->ArrayIndex;
        c->OverlayData = 0xFF;
    }
    c->NeedsRedraw = true;
    return true;
}

// game.exe 0x00493930: the slot's crate removed; a running timer keeps
// what it has left, stopped.
bool Slot_Remove(CrateSlot &slot)
{
    if (Is_None(slot.Cell))
        return false;
    Remove_Crate_Overlay(slot.Cell);
    slot.Cell = None_Cell();
    if (slot.Start != -1) {
        int passed = Frame - slot.Start;
        slot.Left = passed < slot.Left ? slot.Left - passed : 0;
        slot.Start = -1;
    }
    return true;
}

// game.exe 0x004939A0: the slot's crate at `cell` (an old one removed
// first) with a new timer of CrateRegen * (450 .. 1800) frames.
bool Slot_Place(CrateSlot &slot, CellStruct const &cell)
{
    if (!Is_None(slot.Cell)) {
        Remove_Crate_Overlay(slot.Cell);
        slot.Cell = None_Cell();
        if (slot.Start != -1) {
            int passed = Frame - slot.Start;
            slot.Left = passed < slot.Left ? slot.Left - passed : 0;
            slot.Start = -1;
        }
    }
    if (!Put_Crate_Overlay(cell))
        return false;
    Map[cell]->NeedsRedraw = true;  // TacticalClass::RegisterCellAsVisible
    slot.Cell = cell;
    int r = Scen.Random.Random_Ranged(0, 0x7FFFFFFE);
    int left;
    {
        // The exe computes with its x87 mode of rounding toward zero.
        Combat_Chop chop;
        double lo = CrateRules.CrateRegen * 1800.0;
        double hi = CrateRules.CrateRegen * 450.0;
        left = Ftol_Int((hi - lo) * ((double)r * 4.656612877414201e-10) + lo);
    }
    slot.Start = Frame;
    slot.Left = left;
    return true;
}

int First_Free_Slot(void)
{
    for (int i = 0; i < CRATE_SLOTS; i++)
        if (Is_None(Slots[i].Cell))
            return i;
    return -1;
}

// The cell of a cell index or the work cell (the inlined operator[] of
// 0x0054E410 and 0x0054E580).
CellClass *Cell_Or_Work(CellStruct const &cell)
{
    return Map[cell];
}

// The goodie name of a [CrateRules] entry (0x0046AE30 through 0x00482DA0).
int Powerup_From_Name(char const *name, int value)
{
    for (int i = 0; i < CRATE_COUNT; i++)
        if (strcasecmp(name, PowerupNames[i]) == 0)
            return i;
    return value;
}

// 0x004EF6F0: the first type of `list` whose Owner has the house's
// country bit.
UnitTypeClass *First_Ownable(TypeList<UnitTypeClass *> const &list, HouseClass *house)
{
    int country = HouseTypeClass::Find_Index(house->Type->ParentCountry);
    for (int i = 0; i < list.Count(); i++)
        if ((list[i]->Owner & (1u << (country & 0x1F))) != 0)
            return list[i];
    return 0;
}

bool Is_Player(HouseClass const *house)
{
    return house != 0 && house->IsPlayerControl;
}

// The distance (leptons) from the crate's cell centre on the floor to an
// object (0x004BA410 sqrt, then ftol).
int Crate_Distance(CellStruct const &cell, ObjectClass const *object)
{
    CoordStruct at = Cell_Coord(cell, 0);
    at.Z = Map.Get_Cell_Floor_Height(at);
    CoordStruct c = object->Center_Coord();
    double dx = (double)(at.X - c.X);
    double dy = (double)(at.Y - c.Y);
    double dz = (double)(at.Z - c.Z);
    return Ftol_Int(sqrt(dx * dx + dy * dy + dz * dz));
}

bool Is_Foot(ObjectClass const *object)
{
    int rtti = object->What_Am_I();
    return rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
}

// Port stand-in for vtable +0x28C (asked before a firepower goodie): the
// techno has a primary weapon.
bool Has_Weapon(TechnoClass const *techno)
{
    WeaponStruct const *w = techno->Get_Weapon(0);
    return w != 0 && w->WeaponType != 0;
}

void Unported(int goodie)
{
    static bool logged[CRATE_COUNT];
    if (!logged[goodie]) {
        logged[goodie] = true;
        RA2Log("unported: the %s crate goodie (CellClass::Collect_Crate 0x00476CC0)", PowerupNames[goodie]);
    }
}

}  // namespace

// game.exe 0x006469B0 (the numbers; the type references stay in
// RulesClass::Crate_Rules).
void Read_Crate_Rules(CCINIClass &ini)
{
    char const *const s = "CrateRules";
    CrateRules.CrateMinimum = ini.Get_Int(s, "CrateMinimum", CrateRules.CrateMinimum);
    CrateRules.CrateMaximum = ini.Get_Int(s, "CrateMaximum", CrateRules.CrateMaximum);
    CrateRules.CrateRadius = ini.Get_Lepton(s, "CrateRadius", CrateRules.CrateRadius);
    CrateRules.CrateRegen = ini.Get_Double(s, "CrateRegen", CrateRules.CrateRegen);
    CrateRules.SoloCrateMoney = ini.Get_Int(s, "SoloCrateMoney", CrateRules.SoloCrateMoney);
    char buffer[0x80];
    if (ini.Get_String(s, "SilverCrate", "", buffer, sizeof(buffer)) != 0)
        CrateRules.SilverCrate = Powerup_From_Name(buffer, CrateRules.SilverCrate);
    if (ini.Get_String(s, "WoodCrate", "", buffer, sizeof(buffer)) != 0)
        CrateRules.WoodCrate = Powerup_From_Name(buffer, CrateRules.WoodCrate);
    if (ini.Get_String(s, "WaterCrate", "", buffer, sizeof(buffer)) != 0)
        CrateRules.WaterCrate = Powerup_From_Name(buffer, CrateRules.WaterCrate);
}

// game.exe 0x0064D490 (RulesClass::Read_Powerups): "weight, anim, water
// (yes/no), value" per goodie; a value with "%" is * 0.01.
void Read_Powerups(CCINIClass &ini)
{
    for (int i = 0; i < CRATE_COUNT; i++) {
        char buffer[0x80];
        if (ini.Get_String("Powerups", PowerupNames[i], "0,NONE", buffer, sizeof(buffer)) == 0)
            continue;
        char *token = strtok(buffer, ",");
        if (token == 0)
            continue;
        while (*token == ' ' || *token == '\t')
            token++;
        Powerups[i].Weight = atoi(token);
        token = strtok(0, ",");
        if (token != 0) {
            while (*token == ' ' || *token == '\t')
                token++;
            char *end = token + strlen(token);
            while (end > token && (end[-1] == ' ' || end[-1] == '\t'))
                *--end = 0;
            Powerups[i].Anim = AnimTypeClass::Find_Index(token);
        }
        token = strtok(0, ",");
        if (token != 0) {
            while (*token == ' ' || *token == '\t')
                token++;
            if (strncasecmp(token, "yes", 3) == 0)
                Powerups[i].Water = true;
            else if (strncasecmp(token, "no", 2) == 0)
                Powerups[i].Water = false;
        }
        token = strtok(0, ",");
        if (token != 0) {
            double value = atof(token);
            if (strchr(token, '%') != 0)
                value *= 0.01;
            Powerups[i].Value = value;
        }
    }
}

void Crates_Clear(void)
{
    for (int i = 0; i < CRATE_SLOTS; i++) {
        Slots[i].Start = -1;
        Slots[i].Left = 0;
        Slots[i].Cell = None_Cell();
    }
}

// game.exe 0x0054E410
bool Map_Place_Random_Crate(void)
{
    int slot = First_Free_Slot();
    if (slot < 0)
        return false;
    for (int i = 0; i < 1000; i++) {
        int x = Scen.Random.Random_Ranged(0, Map.ArrayWidth - 1) + Map.ArrayX;
        int y = Scen.Random.Random_Ranged(0, Map.ArrayHeight - 1) + Map.ArrayY;
        CellStruct cell = Make_Cell(x, y);
        int speed = Cell_Or_Work(cell)->LandType == LAND_WATER ? 5 : 1;  // Float / Track
        CellStruct near = Map_Nearby_Location(cell, speed, -1, 0, false, 1, 1, false, false, false, true,
                                               None_Cell(), false);
        if (Slot_Place(Slots[slot], near))
            return true;
    }
    return false;
}

// game.exe 0x0054E580
bool Map_Place_Crate(CellStruct const &cell, int goodie)
{
    int speed = Cell_Or_Work(cell)->LandType == LAND_WATER ? 5 : 1;
    CellStruct near = Map_Nearby_Location(cell, speed, -1, 0, false, 1, 1, false, false, false, true, None_Cell(),
                                           false);
    int slot = First_Free_Slot();
    if (slot < 0 || !Slot_Place(Slots[slot], near))
        return false;
    if (goodie != 0x14)
        Cell_Or_Work(near)->OverlayData = (unsigned char)goodie;
    return true;
}

// game.exe 0x0054E6E0
bool Map_Remove_Crate(CellStruct const &cell)
{
    if (SessionType == 0) {
        CellClass *c = Map[cell];
        OverlayTypeClass const *type = Overlay_At(c->OverlayTypeIndex);
        if (type == 0 || !type->Crate)
            return false;
        c->NeedsRedraw = true;
        c->OverlayTypeIndex = -1;
        c->OverlayData = 0;
        return true;
    }
    for (int i = 0; i < CRATE_SLOTS; i++)
        if (!Is_None(Slots[i].Cell) && Slots[i].Cell.X == cell.X && Slots[i].Cell.Y == cell.Y)
            return Slot_Remove(Slots[i]);
    return false;
}

// game.exe 0x0054E300
void Crates_AI(void)
{
    if (SessionType == 0 || !SessionCrates)
        return;
    for (int i = 0; i < CRATE_SLOTS; i++) {
        CrateSlot &slot = Slots[i];
        if (Is_None(slot.Cell))
            continue;
        int left = slot.Left;
        if (slot.Start != -1) {
            int passed = Frame - slot.Start;
            left = passed < slot.Left ? slot.Left - passed : 0;
        }
        if (left != 0)
            continue;
        Slot_Remove(slot);
        Map_Place_Random_Crate();
    }
}

// Multiplayer_Start 0x0065E8C0 (the crate part).
void Place_Start_Crates(void)
{
    if (!SessionCrates)
        return;
    int count = CrateRules.CrateMinimum;
    if (count <= SessionPlayerCount)  // 0x00A3D55C, the human players
        count = SessionPlayerCount;
    if (CrateRules.CrateMaximum <= count)
        count = CrateRules.CrateMaximum;
    int placed = 0;
    for (; count > 0; count--)
        if (Map_Place_Random_Crate())
            placed++;
    for (int i = 0; i < CRATE_SLOTS; i++)
        if (!Is_None(Slots[i].Cell))
            RA2Log("Crate: start crate at %d,%d, regeneration in %d frames", Slots[i].Cell.X, Slots[i].Cell.Y,
                   Slots[i].Left);
    (void)placed;
    // Port test aid (tests/autotest/phase5-crate.txt): RA2_CRATE_AT=
    // "x,y,goodie;..." puts crates with fixed goodies (0..18, 20 random)
    // on those cells. Each takes a slot and its timer draw: the game is
    // no longer the original's.
    char const *env = RA2GetEnv("RA2_CRATE_AT");
    if (env != 0 && *env != 0) {
        char list[256];
        strncpy(list, env, sizeof(list) - 1);
        list[sizeof(list) - 1] = 0;
        for (char *item = strtok(list, ";"); item != 0; item = strtok(0, ";")) {
            int x = 0, y = 0, goodie = 0x14;
            if (sscanf(item, "%d,%d,%d", &x, &y, &goodie) < 2)
                continue;
            int slot = First_Free_Slot();
            CellStruct cell = Make_Cell(x, y);
            if (slot >= 0 && Slot_Place(Slots[slot], cell)) {
                if (goodie != 0x14)
                    Map[cell]->OverlayData = (unsigned char)goodie;
                RA2Log("Crate: test crate at %d,%d, goodie %d", x, y, goodie);
            }
        }
    }
}

// game.exe 0x0055A120
void Map_Reveal_All(void)
{
    if (PlayerPtr == 0 || PlayerPtr->IsMapRevealed)
        return;
    PlayerPtr->IsMapRevealed = true;
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next())
        cell->Unshroud();  // +0x12C |= 0x18 (the exe also clears +0x130/+0x134, sets +0x140 bits 0, 1)
    // The shroud frames again (the port's shroud drawing reads ShroudMask).
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
        cell->ShroudMask = (signed char)TacticalClass::Get_Occlusion(cell->MapCoords, false);
        cell->NeedsRedraw = true;
    }
    Map.Flag_To_Redraw(true);
}

// game.exe 0x00476CC0 (CellClass::Collect_Crate)
bool Cell_Collect_Crate(CellClass *cell, TechnoClass *techno)
{
    if (techno == 0 || cell == 0 || cell->OverlayTypeIndex == -1)
        return true;
    OverlayTypeClass const *overlay = Overlay_At(cell->OverlayTypeIndex);
    if (overlay == 0 || !overlay->Crate)
        return true;
    HouseClass *house = techno->House;
    if (house == 0)
        return true;
    if (SessionType != 0 && house->Type->MultiplayPassive)
        return true;
    CellStruct where = cell->MapCoords;
    if (overlay->CrateTrigger) {
        if (techno->AttachedTag != 0) {
            RA2Log("Springing trigger on crate at %d,%d", where.X, where.Y);
            techno->AttachedTag->Spring(0x31, techno, None_Cell(), false, 0);
            if (!techno->IsActive)
                return false;
        }
        // Scen +0x223C set (not ported: no reader known).
    }

    // The goodie: the cell's own (OverlayData 0..18) or a weighted draw.
    int goodie;
    if (cell->OverlayData < CRATE_COUNT) {
        goodie = cell->OverlayData;
    } else {
        int total = 0;
        for (int i = 0; i < CRATE_COUNT; i++)
            total += Powerups[i].Weight;
        int pick = Scen.Random.Random_Ranged(1, total);
        int sum = 0;
        goodie = 0;
        for (int i = 0; i < CRATE_COUNT; i++, goodie++) {
            sum += Powerups[i].Weight;
            if (pick <= sum)
                break;
        }
        // Port: only with weights that do not add up (the exe then reads
        // past its tables).
        if (goodie >= CRATE_COUNT)
            goodie = CRATE_MONEY;
    }
    bool force_mcv = false;
    int money = 0;  // local_17c: the solo money (campaign)
    if (SessionType == 0) {
        if (cell->OverlayData == 0) {
            money = CrateRules.SoloCrateMoney;
            OverlayTypeClass const *image = overlay;
            if (image == Rule.CrateImg)
                goodie = CrateRules.SilverCrate;
            if (image == Rule.WoodCrateImg)
                goodie = CrateRules.WoodCrate;
            if (image == Rule.WaterCrateImg)
                goodie = CrateRules.WaterCrate;
        }
    } else {
        // A house without buildings, with money but no MCV gets one.
        UnitTypeClass *mcv = First_Ownable(Rule.BaseUnit, house);
        if (house->CurrentBuildingCount == 0 && house->Available_Money() > 1500
            && (mcv == 0 || house->Owned_Count(mcv) == 0) && SessionBases) {
            goodie = CRATE_UNIT;
            force_mcv = true;
        }
        bool water = cell->LandType == LAND_WATER || cell->LandType == LAND_BEACH;
        switch (goodie) {
        case CRATE_UNIT:
            if (house->CurrentUnitCount > 50 || water)
                goodie = CRATE_MONEY;
            break;
        case CRATE_SQUAD:
            if (house->CurrentInfantryCount > 100 || water)
                goodie = CRATE_MONEY;
            break;
        case CRATE_CLOAK:
            Unported(CRATE_CLOAK);  // techno +0x32A (already cloakable) not kept
            break;
        case CRATE_ARMOR:
            if (techno->ArmorBias != 1.0)
                goodie = CRATE_MONEY;
            break;
        case CRATE_SPEED:
            if (techno->What_Am_I() == RTTI_AIRCRAFT || !Is_Foot(techno)
                || static_cast<FootClass *>(techno)->SpeedMultiplier != 1.0)
                goodie = CRATE_MONEY;
            break;
        case CRATE_FIREPOWER:
            if (techno->FirepowerBias != 1.0 || !Has_Weapon(techno))
                goodie = CRATE_MONEY;
            break;
        case CRATE_VETERAN: {
            TechnoTypeClass const *type = techno->Techno_Type_Class();
            if (type == 0 || !type->Trainable || techno->Is_Elite())
                goodie = CRATE_MONEY;
            break;
        }
        default:
            break;
        }
        if (cell->LandType == LAND_WATER && !Powerups[goodie].Water)
            goodie = CRATE_MONEY;
        // Session 4 (WOL): UnitTrackerClass::IncrementUnitCount (not ported).
    }

    Map_Remove_Crate(where);
    if (SessionType != 0 && SessionCrates)
        Map_Place_Random_Crate();
    if (goodie == CRATE_SQUAD)
        goodie = CRATE_MONEY;
    double value = Powerups[goodie].Value;
    int radius = CrateRules.CrateRadius;
    bool keep_going = true;
    // m6.3: the goodies' sounds play at the crate cell's centre on its
    // floor (0x004706C0), whoever picks the crate up.
    CoordStruct sound_at = Cell_Coord(where, 0);
    sound_at.Z = Map.Get_Cell_Floor_Height(sound_at);

    switch (goodie) {
    case CRATE_UNIT: {
        RA2Log("Crate at %d,%d contains a unit", where.X, where.Y);
        UnitTypeClass *type = 0;
        if (force_mcv)
            type = First_Ownable(Rule.BaseUnit, house);
        if (type == 0) {
            // A refinery but no harvester: a harvester.
            int refineries = 0;
            TypeList<BuildingTypeClass *> const &refs = Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY];
            for (int i = 0; i < 2 && i < refs.Count(); i++)
                refineries += house->Owned_Count(refs[i]) > 0 ? 1 : 0;
            int harvesters = 0;
            for (int i = 0; i < 2 && i < Rule.HarvesterUnit.Count(); i++)
                harvesters += house->Owned_Count(Rule.HarvesterUnit[i]);
            if (refineries > 0 && harvesters == 0)
                type = First_Ownable(Rule.HarvesterUnit, house);
        }
        if (Rule.UnitCrateType != 0)
            type = Rule.UnitCrateType;
        while (type == 0) {
            UnitTypeClass *pick = UnitTypeClass::Array[Scen.Random.Random_Ranged(0, UnitTypeClass::Array.Count() - 1)];
            bool base = false;
            for (int i = 0; i < Rule.BaseUnit.Count(); i++)
                if (Rule.BaseUnit[i] == pick)
                    base = true;
            bool human = house->Is_Human();
            if (!pick->CrateGoodie)
                continue;
            if (!SessionBases) {
                if (!base)
                    type = pick;
                continue;
            }
            if (!base || human || force_mcv)
                type = pick;
        }
        UnitClass *unit = new UnitClass(type, house);
        CoordStruct at = Cell_Coord(where, 0);
        at.Z = Map.Get_Cell_Floor_Height(at);
        if (unit->Unlimbo(at, 0)) {
            RA2Log("Crate: %s for house %d at %d,%d", type->ID, house->ArrayIndex, where.X, where.Y);
            VocClass::Play_At(Rules_Sound(0x1F0), sound_at);  // m6.3: 0x00477709 CrateUnitSound
            return false;  // the unit stands in the cell (the player hears the crate sound)
        }
        CellStruct near = Map_Nearby_Location(where, type->SpeedType, -1, 0, false, 1, 1, false, false, false,
                                               true, None_Cell(), false);
        if (!Is_None(near)) {
            CoordStruct to = Cell_Coord(near, 0);
            if (unit->Unlimbo(to, 0)) {
                RA2Log("Crate: %s for house %d at %d,%d", type->ID, house->ArrayIndex, near.X, near.Y);
                VocClass::Play_At(Rules_Sound(0x1F0), sound_at);  // m6.3
                return false;
            }
        }
        delete unit;
        goodie = CRATE_MONEY;
    }
        // Fall through: money instead.
    case CRATE_MONEY: {
        RA2Log("Crate at %d,%d contains money", where.X, where.Y);
        int amount = money;
        if (amount == 0) {
            int base = Ftol_Int(value);
            amount = Scen.Random.Random_Ranged(base, base + 900);
        }
        HouseClass *to = house->IsPlayerControl && SessionType == 0 ? PlayerPtr : house;
        to->Give_Money(amount);
        RA2Log("Crate: %d credits for house %d", amount, to->ArrayIndex);
        VocClass::Play_At(Rules_Sound(0x1DC), sound_at);  // m6.3: 0x00477823 CrateMoneySound
        break;
    }
    case CRATE_HEAL_BASE:
        RA2Log("Crate at %d,%d contains base healing", where.X, where.Y);
        // Every logic object of the house to full strength through the
        // C4 warhead (the exe's techno test reads the collector's flags;
        // the port keeps to technos).
        for (int i = 0; i < Logic.Count(); i++) {
            ObjectClass *object = Logic[i];
            if (object == 0 || !object->Is_Techno())
                continue;
            TechnoClass *t = static_cast<TechnoClass *>(object);
            if (t->House != house)
                continue;
            ObjectTypeClass const *type = t->Class_Of();
            if (type == 0)
                continue;
            int damage = t->Strength - type->Strength;
            t->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, false);
        }
        VocClass::Play_At(Rules_Sound(0x638), sound_at);  // m6.3: 0x00477EC5 HealCrateSound
        break;
    case CRATE_REVEAL:
        RA2Log("Crate at %d,%d contains 'reveal'", where.X, where.Y);
        if (Is_Player(house))
            Map_Reveal_All();
        VocClass::Play_At(Rules_Sound(0x1E0), sound_at);  // m6.3: 0x00477300 CrateRevealSound
        break;
    case CRATE_DARKNESS:
        RA2Log("Crate at %d,%d contains 'shroud'", where.X, where.Y);
        if (Is_Player(house))
            Unported(CRATE_DARKNESS);  // 0x00559F10, the map shrouded again
        break;
    case CRATE_ARMOR:
    case CRATE_SPEED:
    case CRATE_FIREPOWER:
    case CRATE_VETERAN: {
        RA2Log("Crate at %d,%d contains %s", where.X, where.Y, PowerupNames[goodie]);
        // Every techno of the ground layer near the crate, whoever owns it.
        LayerClass &ground = Layers[LAYER_GROUND];
        for (int i = 0; i < ground.Count(); i++) {
            ObjectClass *object = ground[i];
            if (object == 0 || !object->Is_Techno())
                continue;
            if (goodie == CRATE_SPEED && !Is_Foot(object))
                continue;
            if (goodie == CRATE_VETERAN && !object->IsDown)
                continue;
            if (Crate_Distance(where, object) >= radius)
                continue;
            TechnoClass *t = static_cast<TechnoClass *>(object);
            switch (goodie) {
            case CRATE_ARMOR:
                if (t->ArmorBias == 1.0)
                    t->ArmorBias = value * t->ArmorBias;
                break;
            case CRATE_FIREPOWER:
                if (t->FirepowerBias == 1.0)
                    t->FirepowerBias = value * t->FirepowerBias;
                break;
            case CRATE_SPEED: {
                FootClass *f = static_cast<FootClass *>(t);
                if (f->SpeedMultiplier == 1.0 && f->What_Am_I() != RTTI_AIRCRAFT)
                    f->SpeedMultiplier = value * f->SpeedMultiplier;
                break;
            }
            case CRATE_VETERAN: {
                TechnoTypeClass const *type = t->Techno_Type_Class();
                if (type == 0 || !type->Trainable)
                    break;
                // Per level: veteran -> elite, then rookie -> veteran,
                // then a negative value -> rookie (0x007133A0.., 1.0
                // veteran, 2.0 elite; m6.3: was percent, which made every
                // crate promotion elite).
                for (int level = 0; (double)level < value; level++) {
                    if (t->Veterancy >= 1.0 && t->Veterancy < 2.0)
                        t->Veterancy = 2.0;
                    if (t->Veterancy >= 0.0 && t->Veterancy < 1.0)
                        t->Veterancy = 1.0;
                    if (t->Veterancy < 0.0)
                        t->Veterancy = 0.0;
                }
                break;
            }
            }
        }
        // m6.3: the crate sound (0x004785A3 CrateFireSound, 0x004781E1
        // CrateArmourSound, 0x004783D0 CrateSpeedSound, 0x00477E3C
        // CratePromoteSound); the EVA lines are m6.2's.
        VocClass::Play_At(Rules_Sound(goodie == CRATE_ARMOR ? 0x1E8 : goodie == CRATE_SPEED ? 0x1EC
                                      : goodie == CRATE_FIREPOWER ? 0x1E4 : 0x1F4), sound_at);
        break;
    }
    case CRATE_CLOAK:
    case CRATE_EXPLOSION:
    case CRATE_NAPALM:
    case CRATE_ICBM:
    case CRATE_GAS:
    case CRATE_TIBERIUM:
        // Weight 0 in the 1.006 rules.ini.
        Unported(goodie);
        break;
    default:
        // Squad (money above), Invulnerability, IonStorm, Pod: nothing.
        break;
    }
    // The goodie's anim 200 leptons above the cell's floor.
    if (Powerups[goodie].Anim >= 0 && Powerups[goodie].Anim < AnimTypeClass::Array.Count()) {
        CoordStruct at = Cell_Coord(where, 0);
        at.Z = Map.Get_Cell_Floor_Height(at) + 200;
        new AnimClass(AnimTypeClass::Array[Powerups[goodie].Anim], at, 0, 1, 0x600, 0);
    }
    return keep_going;
}

// ---- The computer houses' start ----

int MultiplayerAICM[3] = {0, 0, 0};

void Read_Start_Rules(CCINIClass &ini)
{
    char buffer[0x80];
    if (ini.Get_String("General", "MultiplayerAICM", "", buffer, sizeof(buffer)) == 0)
        return;
    int i = 0;
    for (char *token = strtok(buffer, ","); token != 0 && i < 3; token = strtok(0, ","))
        MultiplayerAICM[i++] = atoi(token);
}

// game.exe 0x0065EA31 (inside Multiplayer_Start 0x0065E8C0)
void Computer_House_Start(HouseClass *house)
{
    int level = house->IQ;  // +0xC8 the difficulty (0 hard, 1 normal, 2 easy)
    if (level < 0 || level > 2)
        level = 1;
    house->AIData.EnemyTimerStart = Frame;
    house->AIData.EnemyTimerLength = AIRule.AIHateDelays[level];
    int money = house->Available_Money();
    int bonus;
    {
        Combat_Chop chop;
        bonus = Ftol_Int((double)MultiplayerAICM[level] * 0.01 * (double)money);
    }
    house->Give_Money(bonus);
    RA2Log("Computer house %d: difficulty %d, enemy timer %d, bonus money %d (%d%% of %d)", house->ArrayIndex,
           level, house->AIData.EnemyTimerLength, bonus, MultiplayerAICM[level], money);
}
