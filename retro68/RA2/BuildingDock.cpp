// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 5 m5.8: the building side of the economy and the factories
// (Building.cpp of game.exe 1.006): the refinery's radio (the harvester
// dock), the free unit, the exit of new objects (the barracks' exit
// cell, the weapons factory's door) and Find_Exit_Cell.
// docs/findings.md "Economy: harvesting, factories, placement (m5.8)".

#include "Building.h"

#include <windows.h>

#include "Combat.h"
#include "Economy.h"
#include "Externs.h"
#include "House.h"
#include "Infantry.h"
#include "Map.h"
#include "MapZones.h"  // finishing pass (skirmish-ai)
#include "Mouse.h"
#include "Production.h"
#include "Rules.h"
#include "Hdata.h"
#include "Scenario.h"
#include "Session.h"  // m6.2
#include "Super.h"    // m6.2: PlayerObserving
#include "Vox.h"      // m6.2
#include "Tag.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

namespace {

// The foundations' outside cells (BuildingTypeClass +0xC60,
// FoundationOutside): the lists the static initializer 0x00456030 fills
// at 0x0084F848 (30 cells per BSizeType, 0x7FFF ends a list), read out of
// the original with the x86 oracle. Their order (and quirks: 2x6 and 3x4
// skip a row, 4x4 has two corners twice, 3x3Refinery and 6x4 have one
// cell) decides which cell Find_Exit_Cell takes.
struct OutsideList {
    signed char Count;
    signed char Cells[22][2];
};
OutsideList const FoundationOutside[] = {
    /* 1x1 */ {8, {{0, 1}, {-1, 1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1}, {-1, -1}, {1, -1}}},
    /* 2x1 */ {10, {{0, 1}, {1, 1}, {-1, 1}, {2, 1}, {-1, 0}, {2, 0}, {0, -1}, {1, -1}, {-1, -1}, {2, -1}}},
    /* 1x2 */ {10, {{0, 2}, {1, 2}, {-1, 2}, {-1, 1}, {1, 1}, {-1, 0}, {1, 0}, {0, -1}, {-1, -1}, {1, -1}}},
    /* 2x2 */ {12, {{0, 2}, {1, 2}, {-1, 2}, {2, 2}, {-1, 1}, {2, 1}, {-1, 0}, {2, 0}, {0, -1}, {1, -1},
                    {-1, -1}, {2, -1}}},
    /* 2x3 */ {14, {{0, 3}, {1, 3}, {-1, 3}, {2, 3}, {-1, 2}, {2, 2}, {-1, 1}, {2, 1}, {-1, 0}, {2, 0},
                    {0, -1}, {1, -1}, {-1, -1}, {2, -1}}},
    /* 3x2 */ {14, {{0, 2}, {1, 2}, {2, 2}, {-1, 2}, {3, 2}, {-1, 1}, {3, 1}, {-1, 0}, {3, 0}, {0, -1},
                    {1, -1}, {2, -1}, {-1, -1}, {3, -1}}},
    /* 3x3 */ {16, {{0, 3}, {1, 3}, {2, 3}, {-1, 3}, {3, 3}, {-1, 2}, {3, 2}, {-1, 1}, {3, 1}, {-1, 0},
                    {3, 0}, {0, -1}, {1, -1}, {2, -1}, {-1, -1}, {3, -1}}},
    /* 3x5 */ {20, {{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {-1, 0}, {3, 0}, {-1, 1}, {3, 1},
                    {-1, 2}, {3, 2}, {-1, 3}, {3, 3}, {-1, 4}, {3, 4}, {-1, 5}, {0, 5}, {1, 5}, {2, 5},
                    {3, 5}}},
    /* 4x2 */ {16, {{0, 2}, {1, 2}, {2, 2}, {3, 2}, {-1, 2}, {4, 2}, {-1, 1}, {4, 1}, {-1, 0}, {4, 0},
                    {0, -1}, {1, -1}, {2, -1}, {3, -1}, {-1, -1}, {4, -1}}},
    /* 3x3Refinery */ {1, {{0, 0}}},
    /* 1x3 */ {12, {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {-1, 2}, {1, 2},
                    {-1, 3}, {0, 3}, {1, 3}}},
    /* 3x1 */ {12, {{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {-1, 0}, {3, 0}, {-1, 1}, {0, 1},
                    {1, 1}, {2, 1}, {3, 1}}},
    /* 4x3 */ {16, {{0, 3}, {1, 3}, {2, 3}, {-1, 3}, {3, 3}, {-1, 2}, {3, 2}, {-1, 1}, {3, 1}, {-1, 0},
                    {3, 0}, {0, -1}, {1, -1}, {2, -1}, {-1, -1}, {3, -1}}},
    /* 1x4 */ {14, {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {-1, 2}, {1, 2},
                    {-1, 3}, {1, 3}, {-1, 4}, {0, 4}, {1, 4}}},
    /* 1x5 */ {16, {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {1, 1}, {-1, 2}, {1, 2},
                    {-1, 3}, {1, 3}, {-1, 4}, {1, 4}, {-1, 5}, {0, 5}, {1, 5}}},
    /* 2x6 */ {18, {{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {-1, 0}, {2, 0}, {-1, 1}, {2, 1}, {-1, 2},
                    {2, 2}, {-1, 3}, {2, 3}, {-1, 5}, {2, 5}, {-1, 6}, {0, 6}, {1, 6}, {2, 6}}},
    /* 2x5 */ {16, {{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {-1, 0}, {2, 0}, {-1, 1}, {2, 1}, {-1, 2},
                    {2, 2}, {-1, 3}, {2, 3}, {-1, 5}, {0, 5}, {1, 5}, {2, 5}}},
    /* 5x3 */ {20, {{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {4, -1}, {5, -1}, {-1, 0}, {5, 0},
                    {-1, 1}, {5, 1}, {-1, 2}, {5, 2}, {-1, 3}, {0, 3}, {1, 3}, {2, 3}, {3, 3}, {4, 3},
                    {5, 3}}},
    /* 4x4 */ {22, {{-1, -1}, {0, -1}, {1, -1}, {2, -1}, {3, -1}, {4, -1}, {-1, 4}, {0, 4}, {1, 4},
                    {2, 4}, {3, 4}, {4, 4}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 3}, {-1, 4}, {4, 0},
                    {4, 1}, {4, 2}, {4, 3}, {4, 4}}},
    /* 3x4 */ {16, {{0, 4}, {1, 4}, {2, 4}, {-1, 4}, {3, 4}, {-1, 2}, {3, 2}, {-1, 1}, {3, 1}, {-1, 0},
                    {3, 0}, {0, -1}, {1, -1}, {2, -1}, {-1, -1}, {3, -1}}},
    /* 6x4 */ {1, {{2, -1}}},
    /* 0x0 */ {0, {{0, 0}}}};

OutsideList const &Outside_Of(BuildingTypeClass const *type)
{
    int count = (int)(sizeof(FoundationOutside) / sizeof(FoundationOutside[0]));
    int f = type != 0 ? type->Foundation : 0;
    if (f < 0 || f >= count)
        f = 0;
    return FoundationOutside[f];
}

int Mission_Delay(MissionClass const *object)
{
    int delay = object->Control().Normal_Delay();
    return delay + Scen.Random.Random_Ranged(0, 2);
}

BuildingClass *Building_At(CellStruct const &cell)
{
    CellClass *p = Map[cell];
    return p != 0 ? static_cast<BuildingClass *>(p->Find_Object(RTTI_BUILDING)) : 0;
}

}  // namespace

// game.exe 0x004397F0. Not ported: the repair bay (UnitRepair: the
// docking unit's repair) and helipad cases (m5.7), the naval and hover
// tests of CAN_LOAD, the dock's anim control on OVER_OUT.
RadioMessageType BuildingClass::Receive_Message(RadioClass *from, RadioMessageType message, long &param)
{
    switch ((int)message) {
    case RADIO_CAN_LOAD: {
        TechnoClass::Receive_Message(from, message, param);
        TechnoClass *other = static_cast<TechnoClass *>(from);
        if (House == 0 || !House->Is_Ally(other->House))
            return RADIO_STATIC;
        MissionType mission = Get_Mission();
        if (mission == MISSION_CONSTRUCTION || mission == MISSION_SELLING)
            return RADIO_NEGATIVE;
        if (Build.BState == 0)
            return RADIO_NEGATIVE;
        if (ScenarioLoading == 0 && !Radio_Has_Free_Slot(this, from))
            return RADIO_NEGATIVE;
        if (!IsPowered)
            return RADIO_NEGATIVE;
        if (Type != 0 && Type->DockUnload && from->What_Am_I() == RTTI_UNIT) {
            UnitClass *unit = static_cast<UnitClass *>(from);
            // +0xFC (0 here: not traced) or the ignore-busy search.
            if (unit->Type != 0 && unit->Type->Harvester)
                return RADIO_ROGER;
        }
        return RADIO_STATIC;
    }
    case RADIO_DOCKING: {
        TechnoClass::Receive_Message(from, message, param);
        if (!IsPowered)
            return RADIO_NEGATIVE;
        if (Radio_Has_Free_Slot(this, from))
            Transmit_Message(RADIO_HELLO, from);
        if (!Radio_Contains(this, from) || Type == 0 || (!Type->DockUnload && !Type->WeederBuilding))
            return RADIO_ROGER;
        CellStruct base = Get_Cell();
        CellClass *dock = Map[Make_Cell(base.X + 3, base.Y + 1)];
        // `far`: the harvester heads somewhere other than the dock cell.
        FootClass *foot = static_cast<FootClass *>(from);
        bool far = foot->NavCom != 0 && foot->NavCom != dock;
        if (Transmit_Message((RadioMessageType)RADIO_NEED_TO_MOVE, from) != RADIO_ROGER && !far)
            return RADIO_ROGER;
        long where = (long)dock;
        if (Transmit_Message((RadioMessageType)RADIO_MOVE_HERE, where, from) ==
            (RadioMessageType)RADIO_YEA_NOW_WHAT) {
            Transmit_Message((RadioMessageType)RADIO_TETHER, from);
            if (Transmit_Message((RadioMessageType)RADIO_BACKUP_NOW_M58, from) != RADIO_ROGER)
                static_cast<TechnoClass *>(from)->Scatter(true);
        }
        return RADIO_ROGER;
    }
    case RADIO_ARE_REFINERY:
        if (Type != 0 && (Type->Refinery || Type->WeederBuilding))
            return RADIO_ROGER;
        return RADIO_NEGATIVE;
    case RADIO_IM_IN_M58:
        if (Type != 0 && Type->DockUnload) {
            static_cast<TechnoClass *>(from)->Queue_Mission(MISSION_UNLOAD, false);
            return RADIO_ROGER;
        }
        break;
    default:
        break;
    }
    return TechnoClass::Receive_Message(from, message, param);
}

// game.exe 0x0044A400 (the naval weapons factory part is not ported)
CellStruct BuildingClass::Find_Exit_Cell(TechnoClass *object)
{
    CellStruct base = Get_Cell();
    if (Type == 0 || object == 0)
        return No_Cell();
    if (Type->GDIBarracks) {
        CellStruct c = Make_Cell(base.X + 1, base.Y + 2);
        if (Map.Coordinates_Legal(c) && object->Can_Enter_Cell(Map[c], -1, -1, 0, true) == MOVE_OK)
            return c;
    }
    if (Type->NODBarracks) {
        CellStruct c = Make_Cell(base.X + 2, base.Y + 2);
        if (Map.Coordinates_Legal(c) && object->Can_Enter_Cell(Map[c], -1, -1, 0, true) == MOVE_OK)
            return c;
    }
    if (!Type->Hospital) {
        OutsideList const &list = Outside_Of(Type);
        for (int i = 0; i < list.Count; i++) {
            CellStruct c = Make_Cell(base.X + list.Cells[i][0], base.Y + list.Cells[i][1]);
            if (Map.Coordinates_Legal(c) && object->Can_Enter_Cell(Map[c], -1, -1, 0, false) == MOVE_OK)
                return c;
        }
        return No_Cell();
    }
    // A hospital: the rows below and above, then the columns right and
    // left (0x0044A727).
    int width;
    int height;
    Foundation_Size(Type->Foundation, width, height);
    for (int x = -1; x <= width; x++) {
        CellStruct cells[2] = {Make_Cell(base.X + x, base.Y + height), Make_Cell(base.X + x, base.Y - 1)};
        for (int k = 0; k < 2; k++)
            if (Map.Coordinates_Legal(cells[k]) &&
                object->Can_Enter_Cell(Map[cells[k]], -1, -1, 0, true) == MOVE_OK)
                return cells[k];
    }
    for (int y = -1; y <= height; y++) {
        CellStruct cells[2] = {Make_Cell(base.X + width, base.Y + y), Make_Cell(base.X - 1, base.Y + y)};
        for (int k = 0; k < 2; k++)
            if (Map.Coordinates_Legal(cells[k]) &&
                object->Can_Enter_Cell(Map[cells[k]], -1, -1, 0, true) == MOVE_OK)
                return cells[k];
    }
    return No_Cell();
}

// game.exe 0x00440520 (vtable +0xF8). Ported: the refinery's own unit,
// the infantry factories (barracks, hospital, armory, cloning vats) and
// the weapons factory; aircraft and the naval yard keep m5.4's ring exit
// (Exit_Object_Ring). Not ported: the AI's rally archive (0x004EB270),
// the radio link between the barracks and its infantry (HELLO/UNLOAD).
int BuildingClass::Exit_Object(TechnoClass *object)
{
    if (object == 0 || Type == 0)
        return 0;
    RTTIType rtti = object->What_Am_I();
    if (rtti == RTTI_AIRCRAFT || Type->Naval)
        return Exit_Object_Ring(object);

    if (Type->Refinery || Type->WeederBuilding) {
        if (rtti != RTTI_UNIT) {
            object->Scatter(false);
            return 0;
        }
        CoordStruct center = Building_Center(this);
        CellStruct c = Coord_Cell(center);
        c = Make_Cell(c.X - 1, c.Y + 2);  // + adj[5] (-1, 1) + adj[4] (0, 1)
        if (!object->Unlimbo(Cell_Coord(c), 0xA0))
            return 0;
        object->PrimaryFacing.Set((short)0x8000);
        object->Queue_Mission(MISSION_HARVEST, false);
        return 2;
    }

    bool infantry_factory = Type->FactoryType == RTTI_INFANTRYTYPE || Type->Hospital ||
                            Type->Armory || Type->Cloning;
    if (!Type->WeaponsFactory && infantry_factory) {
        object->Set_Archive_Target(ArchiveTarget);
        CellStruct exit = Find_Exit_Cell(object);
        if (Is_No_Cell(exit)) {
            RA2Log("m5.8: %s %ld finds no exit cell for %s", Name(), UniqueID, object->Name());
            return 0;
        }
        // Phase 9 m9.3: the cloning vats (the loop at game.exe 0x00441230
        // and gamemd.exe 0x004449E7, both builds): an infantry factory (Factory=InfantryType) that is
        // not a vat itself makes, for each of the house's Cloning=
        // buildings (HouseClass +0x9C / gamemd +0xFC, filled at Unlimbo;
        // the port walks the buildings in order), one more of the type
        // (vtable +0x8C Create_One_Of for the vat's house) that the vat
        // lets out (vtable +0xF8 / +0x100 Exit_Object; the exe ignores
        // the result, the port deletes a clone that found no way out).
        if (Type->FactoryType == RTTI_INFANTRYTYPE && !Type->Cloning) {
            TechnoTypeClass const *type = object->Techno_Type_Class();
            for (int i = 0; i < Buildings.Count() && type != 0; i++) {
                BuildingClass *vat = Buildings[i];
                if (vat == 0 || vat == this || vat->House != House || vat->Type == 0 || !vat->Type->Cloning
                    || vat->IsInLimbo)
                    continue;
                TechnoClass *clone = Type_Create_One_Of(type, vat->House);
                if (clone == 0)
                    continue;
                if (vat->Exit_Object(clone) == 0) {
                    delete clone;
                    continue;
                }
                RA2Log("Cloning: %s %ld clones %s %ld as %ld frame %d", vat->Name(), vat->UniqueID,
                       object->Name(), object->UniqueID, clone->UniqueID, Frame);
            }
        }
        CellStruct base = Get_Cell();
        int width;
        int height;
        Foundation_Size(Type->Foundation, width, height);
        // The start: the exit cell moved one step into the foundation.
        int x = exit.X;
        int y = exit.Y;
        if (x >= base.X + width)
            x--;
        else if (x < base.X)
            x++;
        if (y >= base.Y + height)
            y--;
        else if (y < base.Y)
            y++;
        CoordStruct start = Cell_Coord(Make_Cell(x, y));
        if ((Type->GDIBarracks && exit.X == base.X + 1 && exit.Y == base.Y + 2) ||
            (Type->NODBarracks && exit.X == base.X + 2 && exit.Y == base.Y + 2)) {
            start.X += Type->ExitCoord[0];
            start.Y += Type->ExitCoord[1];
            start.Z += Type->ExitCoord[2];
        }
        short facing = Direction_To(Map[exit]);
        ScenarioLoading++;
        bool placed = object->Unlimbo(start, ((unsigned short)facing >> 8) & 0xFF);
        ScenarioLoading--;
        if (!placed) {
            RA2Log("m5.8: %s cannot be put at %d,%d (exit %d,%d)", object->Name(), x, y, exit.X, exit.Y);
            return 0;
        }
        object->Queue_Mission(MISSION_MOVE, false);
        object->Assign_Destination(Map[exit], true);
        if (House == 0 || !House->Is_Human() || Type->Hospital)
            object->Queue_Mission(MISSION_AREA_GUARD, false);
        RA2Log("m5.8: %s %ld leaves %s %ld at %d,%d for %d,%d (frame %d)", object->Name(),
               object->UniqueID, Name(), UniqueID, x, y, exit.X, exit.Y, Frame);
        return 1;
    }

    if (Type->WeaponsFactory) {
        if (Get_Mission() == MISSION_UNLOAD) {
            // Busy: an idle factory of the same type takes the object.
            for (int i = 0; i < Buildings.Count(); i++) {
                BuildingClass *b = Buildings[i];
                if (b != this && b->House == House && b->Type == Type && !b->IsInLimbo &&
                    b->Get_Mission() == MISSION_GUARD)
                    return b->Exit_Object(object);
            }
            return 0;
        }
        // The exit coordinate (vtable +0xB0): the foundation's corner plus
        // ExitCoord (inferred).
        CoordStruct door = Render_Coord();
        door.X += Type->ExitCoord[0];
        door.Y += Type->ExitCoord[1];
        door.Z += Type->ExitCoord[2];
        ScenarioLoading++;
        bool placed = object->Unlimbo(door, 0x40);
        ScenarioLoading--;
        if (!placed)
            return Exit_Object_Ring(object);
        Transmit_Message(RADIO_HELLO, object);
        Transmit_Message((RadioMessageType)RADIO_TETHER, object);
        Queue_Mission(MISSION_UNLOAD, false);
        RA2Log("m5.8: %s %ld leaves %s %ld through the door (frame %d)", object->Name(),
               object->UniqueID, Name(), UniqueID, Frame);
        return 1;
    }
    return Exit_Object_Ring(object);
}

// game.exe 0x00449290 (the door's anims are not drawn: the timers are
// kept as frame waits; the gate part of other buildings is not ported)
int BuildingClass::Mission_Unload(void)
{
    if (Type == 0 || !Type->WeaponsFactory) {
        Queue_Mission(MISSION_GUARD, false);
        return 1;
    }
    CellStruct base = Get_Cell();
    switch (Status) {
    case 0: {
        RadioClass *contact = Contact(0);
        if (contact != 0) {
            static_cast<TechnoClass *>(contact)->Queue_Mission(MISSION_GUARD, false);
            static_cast<TechnoClass *>(contact)->Commence();
        }
        // The door opens (its anim is not drawn: one call per step).
        Status = 1;
        break;
    }
    case 1:
        Status = 2;
        break;
    case 2: {
        RadioClass *contact = Contact(0);
        if (contact == 0) {
            Status = 4;
            break;
        }
        TechnoClass *unit = static_cast<TechnoClass *>(contact);
        unit->Queue_Mission(MISSION_MOVE, false);
        // The fallback of 0x004496D0: the cell (5, 1) from the corner
        // (FoundationOutside[10] of the 5x3 factories).
        OutsideList const &list = Outside_Of(Type);
        CellStruct out = list.Count > 10
                             ? Make_Cell(base.X + list.Cells[10][0], base.Y + list.Cells[10][1])
                             : Make_Cell(base.X + 5, base.Y + 1);
        unit->Assign_Destination(Map[out], true);
        Status = 3;
        break;
    }
    case 3: {
        // Port: the exe waits for the unit to untether (0x00449780); here
        // the factory lets go once the unit is out of the foundation.
        RadioClass *contact = Contact(0);
        TechnoClass *unit = static_cast<TechnoClass *>(contact);
        if (unit == 0 || Building_At(unit->Get_Cell()) != this) {
            if (unit != 0) {
                Transmit_Message((RadioMessageType)RADIO_UNTETHER, unit);
                Transmit_Message(RADIO_OVER_OUT, unit);
            }
            Status = 4;
        }
        break;
    }
    case 4:
    default:
        Enter_Idle_Mode(false);
        break;
    }
    return Mission_Delay(this);
}

// vtable +0x468 (game.exe 0x004426D0, the FreeUnit part at 0x00443155;
// the human house's +0x258 limit test is not ported)
void BuildingClass::Grand_Opening(void)
{
    if (Type == 0 || House == 0 || ScenarioLoading != 0)
        return;
    // m6.2: 0x00442FC7..0x0044304B: in a multiplayer game another house's
    // new superweapon building is announced (the super's index: 0 nuclear
    // silo, 1 iron curtain, 2 weather device (the exe says
    // "WeatherDeviceReady"), 3 chronosphere). Not ported: the exe's
    // further test of the super type's +0x24/+0xC0 building in the
    // owner's building counter (+0x5460).
    if (!Vox_Is_Current_Player(House) && PlayerObserving == 0 && SessionType != 0) {
        static char const *const detected[4] = {"EVA_NuclearSiloDetected", "EVA_IronCurtainDetected",
                                                "EVA_WeatherDeviceReady", "EVA_ChronosphereDetected"};
        if (Type->SuperWeapon >= 0 && Type->SuperWeapon <= 3)
            EVA_Speak(detected[Type->SuperWeapon]);
    }
    if (Type->FreeUnit == 0)
        return;
    CellStruct cell = Coord_Cell(Building_Center(this));
    cell = Make_Cell(cell.X, cell.Y + 1);  // + adj[4]
    UnitClass *unit = new UnitClass(Type->FreeUnit, House);
    bool placed = unit->Unlimbo(Cell_Coord(cell), 0xC0);
    if (!placed) {
        // finishing pass (skirmish-ai): 0x00443338's NearByLocation from the
        // building's cell with speed 2 and the zone the unit's movement
        // zone has there (the simplified search ignored the zone of a unit
        // in limbo: the AI's free harvester landed on an isolated cell).
        int mzone = unit->Type->MovementZone;
        int zone = mzone == -1 ? -1 : (int)Map_Movement_Zone_Type(Get_Cell(), mzone, false);
        CellStruct near = Map_Nearby_Location(Get_Cell(), 2, zone, mzone, false, 1, 1, false, false, false, true,
                                              Make_Cell(0, 0), false);
        if (!Is_No_Cell(near) && !(near.X == 0 && near.Y == 0))
            placed = unit->Unlimbo(Cell_Coord(near), 0xA0);
    }
    if (!placed) {
        // The cost back (GiveMoney of Cost_Of).
        House->Give_Money(Type_Cost_Of(Type->FreeUnit, House));
        RA2Log("m5.8: %s's free unit %s found no cell", Name(), Type->FreeUnit->ID);
        delete unit;
        return;
    }
    unit->Queue_Mission(MISSION_HARVEST, false);
    unit->Commence();
    RA2LogAlways("m5.8: %s %ld gives its free %s %ld at %d,%d (frame %d)", Name(), UniqueID,
                 Type->FreeUnit->ID, unit->UniqueID, unit->Get_Cell().X, unit->Get_Cell().Y, Frame);
}

// ---------------------------------------------------------------------
// The survivors of a sale.

// game.exe 0x0044C520 (+0x5B0 and +0x5B3, the no-survivor and doubled
// flags, are not kept: 0). The side test reads house +0x114 (taken as
// the side).
int BuildingClass::Survivor_Count(void) const
{
    if (Type == 0 || !Type->Crewed || House == 0)
        return 0;
    int divisor = House->Side == 1 ? EconomyRules.SovietSurvivorDivisor
                                   : EconomyRules.AlliedSurvivorDivisor;
    if (divisor == 0)
        return 0;
    int count = Refund_Amount() / divisor;
    if (count < 1)
        return 1;
    if (count > 5)
        return 5;
    return count;
}

// game.exe 0x00449FB0 and 0x006D30B0
InfantryTypeClass *BuildingClass::Survivor_Type(void)
{
    if (Scen.Random.Random_Ranged(0, 99) < 25 && Type != 0 && Type->FactoryType == RTTI_BUILDINGTYPE)
        return Rule.Engineer;
    if (Type == 0 || !Type->Crewed || House == 0)
        return 0;
    InfantryTypeClass *type = House->Side == 0   ? Rule.AlliedCrew
                              : House->Side == 1 ? Rule.SovietCrew
                                                 : Rule.Technician;
    if (House->Type == 0 || House->Type->Side == -1)
        return Rule.Technician;
    bool armed = Type->Weapons[0].WeaponType != 0;
    if (armed && Scen.Random.Random_Ranged(0, 99) < 15)
        return Rule.Technician;
    return type;
}

// game.exe 0x0044622F (the survivors part of Mission_Selling). The
// survivor's free spot in the cell (0x004764B0) and its Scatter are not
// ported: it stands at the cell's centre (+0xA4 in Y as the exe's
// coordinate) and gets Move.
void BuildingClass::Spawn_Survivors(void)
{
    if (IsTethered)
        return;
    int count = Survivor_Count();
    int cells = 0;
    for (CellStruct const *c = Occupy_List(); c->X != 0x7FFF || c->Y != 0x7FFF; c++)
        cells++;
    bool had_engineer = false;
    CellStruct base = Get_Cell();
    for (int n = count; n > 0; n--) {
        InfantryTypeClass *type = Survivor_Type();
        if (type != 0 && type == Rule.Engineer) {
            while (had_engineer && type == Rule.Engineer)
                type = Survivor_Type();
            if (type == Rule.Engineer)
                had_engineer = true;
        }
        if (type == 0)
            continue;
        InfantryClass *infantry = new InfantryClass(type, House);
        ScenarioLoading++;
        int index = Scen.Random.Random_Ranged(0, cells - 1);
        CellStruct const &offset = Occupy_List()[index];
        CoordStruct coord = Make_Coord((base.X + offset.X) * 256 + 0x80, (base.Y + offset.Y) * 256 + 0xA4, 0);
        coord.Z = Map.Get_Cell_Floor_Height(coord);
        if (infantry->Unlimbo(coord, 0)) {
            infantry->Queue_Mission(MISSION_MOVE, false);
            RA2Log("m5.8: %s %ld survives the sale of %s %ld at %d,%d", infantry->Name(),
                   infantry->UniqueID, Name(), UniqueID, base.X + offset.X, base.Y + offset.Y);
        } else {
            delete infantry;
        }
        ScenarioLoading--;
    }
}
