// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TEventClass of game.exe 1.006 (TEvent.cpp; see TEvent.h).

#include "TEvent.h"
#include "Persist.h"  // Phase 7

#include <stdlib.h>

#include "Building.h"
#include "Matrix3d.h"
#include "House.h"
#include "Object.h"
#include "Scenario.h"
#include "Team.h"
#include "Techno.h"
#include "Theater.h"
#include "Trigger.h"
#include "Type.h"
#include "ra2_platform.h"

// game.exe 0x006E5DE0
TEventClass::TEventClass(void) :
    ArrayIndex(-1),
    Next(0),
    Kind(TEVENT_NONE),
    TeamType(0),
    Value(0)
{
    ArrayIndex = TEvents.Add(this);  // Phase 7: 0x006E5DE0 lists it
}

TEventClass::~TEventClass(void)
{
    TEvents.Remove(this);
}

// game.exe 0x006E6900
void TEventClass::Read_INI(TriggerTokens &tokens)
{
    Kind = (TEventType)tokens.Next_Int();
    int param = tokens.Next_Int();
    char const *value = tokens.Next();
    if (param == 1)
        TeamType = value != 0 ? TeamTypeClass::Find(value) : 0;  // 0x006BF260
    else
        Value = value != 0 ? atoi(value) : 0;
}

// game.exe 0x006E6A30
unsigned TEventClass::Attaches(int kind)
{
    unsigned bits = 0;
    switch (kind) {
    case 0: case 1: case 4: case 8: case 0x18: case 0x19: case 0x1A: case 0x1F: case 0x35: case 0x36:
        bits |= ATTACH_GLOBAL;
        break;
    default:
        break;
    }
    switch (kind) {
    case 0: case 1: case 2: case 4: case 6: case 7: case 8: case 0x1D: case 0x21: case 0x22: case 0x23:
    case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x30: case 0x31:
        bits |= ATTACH_OBJECT;
        break;
    default:
        break;
    }
    if (kind == 8 || kind == 0x18)
        bits |= ATTACH_MAP;
    switch (kind) {
    case 3: case 5: case 8: case 9: case 10: case 0xB: case 0xC: case 0xF: case 0x10: case 0x11:
    case 0x12: case 0x13: case 0x14: case 0x15: case 0x16: case 0x1E: case 0x20: case 0x34: case 0x37:
    case 0x38: case 0x39:
        bits |= ATTACH_HOUSE;
        break;
    default:
        break;
    }
    switch (kind) {
    case 8: case 0xD: case 0xE: case 0x17: case 0x1B: case 0x1C: case 0x24: case 0x25: case 0x2D:
    case 0x2E: case 0x2F: case 0x32: case 0x33:
        bits |= ATTACH_LOGIC;
        break;
    default:
        break;
    }
    return bits;
}

// game.exe 0x006E6CF0 / 0x006E6D50
bool TEventClass::Is_Persistent_Kind(int kind)
{
    return kind != 1 && kind != 6 && kind != 0x2C;
}

namespace {

// The object kinds: Check needs the sprung event to be the kind and no
// scenario being initialised (0x006E65xx's switch).
bool Is_Object_Kind(int kind)
{
    switch (kind) {
    case 1: case 2: case 3: case 4: case 6: case 7: case 0x12: case 0x13: case 0x14: case 0x15:
    case 0x16: case 0x17: case 0x18: case 0x19: case 0x1A: case 0x1D: case 0x1F: case 0x21: case 0x22:
    case 0x23: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x30:
    case 0x31: case 0x32: case 0x35:
        return true;
    default:
        return false;
    }
}

// game.exe 0x006E6558 / 0x006E657B: the house's building count of type
// `index` (CounterClass 0x00491D10 on house +0x5460), as
// HouseClass::Owned_Count: placed buildings only. A factory's object in
// limbo does not count (SOV03: Other3's beacon in production fired
// "Beacon Built" and, abandoned after "Change Beacon House", "Beacon
// Destroyed").
bool Has_Building_Of(HouseClass const *house, int index)
{
    if (house == 0 || index < 0 || index >= BuildingTypeClass::Array.Count())
        return false;
    return house->Owned_Count(BuildingTypeClass::Array[index]) > 0;
}

}  // namespace

// game.exe 0x006E6050
bool TEventClass::Check(TEventType event, HouseClass *house, ObjectClass *object, TriggerTimer const &timer,
                        bool *flag, TechnoClass *source) const
{
    int kind = Kind;
    switch (kind) {
    case TEVENT_ELAPSED_TIME:
    case TEVENT_RANDOM_DELAY:
        return timer.Expired();
    case TEVENT_MISSION_TIMER_EXPIRED:
        if (TriggerScen.MissionTimer.Start == -1)
            return false;
        return TriggerScen.MissionTimer.Expired();
    case TEVENT_GLOBAL_SET:
        return Value >= 0 && Value < VARIABLE_COUNT && Scen.Variables[Value].Value;   // 0x006613B0
    case TEVENT_GLOBAL_CLEARED:
        return !(Value >= 0 && Value < VARIABLE_COUNT && Scen.Variables[Value].Value);
    case TEVENT_LOCAL_SET:
        return Value >= 0 && Value < VARIABLE_COUNT && TriggerScen.LocalValues[Value];  // 0x00661650
    case TEVENT_LOCAL_CLEARED:
        return !(Value >= 0 && Value < VARIABLE_COUNT && TriggerScen.LocalValues[Value]);
    case TEVENT_AMBIENT_LIGHT_BELOW:
        return Scen.AmbientCurrent <= Value;
    case TEVENT_AMBIENT_LIGHT_ABOVE:
        return Value <= Scen.AmbientCurrent;
    case TEVENT_ELAPSED_SCENARIO_TIME:
        return Value <= Frame / 15;
    default:
        break;
    }
    if (kind == TEVENT_NONE)
        return false;
    if (kind != TEVENT_ATTACKED_BY_HOUSE && kind != 1 && kind != 0x19 && kind != 0x1A && kind != 0x22
        && kind != 0x18 && kind != 0x13 && kind != 0x14 && kind != 0x15 && kind != 0x16 && kind != 0x35
        && Is_Object_Kind(kind)) {
        if (event != kind || ScenarioInit)
            return false;
    }
    // Entered by, zone entry, crossing a line: the object's house, when
    // Value names one, must be the event's.
    if (kind == TEVENT_ENTERED_BY || kind == TEVENT_CROSSES_HORIZONTAL_LINE || kind == TEVENT_CROSSES_VERTICAL_LINE
        || kind == TEVENT_ZONE_ENTRY_BY) {
        if (event != kind)
            return false;
        if (Value != -1 && House_By_Country(Value) == 0)
            return false;
        if (object == 0)
            return false;
        if (Value != -1) {
            HouseClass const *owner = object->Owner();
            HouseClass const *wanted = House_By_Country(Value);
            if (owner == 0 || owner->ArrayIndex != wanted->ArrayIndex)  // vtable +0x38 (Owner's index)
                return false;
        }
        *flag = true;
        return true;
    }
    if (kind == TEVENT_SPY_AS_HOUSE || kind == TEVENT_SPY_AS_INFANTRY) {
        // vtable +0xCC / +0xC8 (the spy's disguise): the spies are m5.3+.
        if (event != kind)
            return false;
        RA2Log("unported: trigger event %d (the spy's disguise, InfantryClass)", kind);
        return false;
    }
    if (kind == TEVENT_COMES_NEAR_WAYPOINT) {
        if (event != kind || object == 0)
            return false;
        CellStruct cell = Scen.Get_Waypoint(Value);  // 0x006631C0 (the waypoint's coordinate)
        CoordStruct wp = Cell_Coord(cell, 0);
        CoordStruct at = object->Center_Coord();
        double dx = (double)(at.X - wp.X);
        double dy = (double)(at.Y - wp.Y);
        double dz = (double)(at.Z - wp.Z);
        int distance = (int)Fast_Sqrt(dy * dy + dz * dz + dx * dx);
        return distance < 0x501;
    }
    if (kind == TEVENT_ATTACKED_BY_HOUSE) {
        if (event != kind || source == 0)
            return false;
        if (source->House == 0 || Value != source->House->ArrayIndex)
            return false;
    }
    if (house != 0) {
        switch (kind) {
        case TEVENT_CREDITS_EXCEED:
            if (house->Balance < Value)  // vtable +0x18 of the house's money (Available_Money)
                return false;
            break;
        case TEVENT_DESTROYED_BUILDINGS_NUM:
            if (house->DestroyedBuildings < Value)
                return false;
            break;
        case TEVENT_DESTROYED_UNITS_NUM:
            if (house->DestroyedUnits < Value)
                return false;
            break;
        case TEVENT_NO_FACTORIES_LEFT:
            if (house->CurrentBuildingCount > 0) {
                for (int i = 0; i < Buildings.Count(); i++) {
                    BuildingClass const *building = Buildings[i];
                    // The house's buildings (+0x6C list) with a Factory= (type +0xC44).
                    if (building->House == house && !building->IsInLimbo && building->Type != 0
                        && building->Type->FactoryType != 0)
                        return false;
                }
            }
            break;
        case TEVENT_CIVILIANS_EVACUATED:
            if (!house->CiviliansEvacuated)
                return false;
            break;
        case TEVENT_BUILD_BUILDING_TYPE:
            if (house->LastBuiltBuilding != Value)
                return false;
            *flag = true;
            break;
        case TEVENT_BUILD_UNIT_TYPE:
            if (house->LastBuiltUnit != Value)
                return false;
            *flag = true;
            break;
        case TEVENT_BUILD_INFANTRY_TYPE:
            if (house->LastBuiltInfantry != Value)
                return false;
            *flag = true;
            break;
        case TEVENT_BUILD_AIRCRAFT_TYPE:
            if (house->LastBuiltAircraft != Value)
                return false;
            *flag = true;
            break;
        case TEVENT_TEAM_LEAVES_MAP: {
            int i = 0;
            for (; i < Teams.Count(); i++) {
                TeamClass const *team = Teams[i];
                if (team->Type == TeamType && team->Member_Count() == 0 && team->TargetNotAssigned) {
                    *flag = true;
                    break;
                }
            }
            if (i == Teams.Count())
                return false;
            break;
        }
        case TEVENT_BUILDING_EXISTS:
            if (!Has_Building_Of(house, Value))
                return false;
            *flag = true;
            break;
        case TEVENT_CREDITS_BELOW:
            if (Value < house->Balance)
                return false;
            break;
        case TEVENT_BUILDING_DOES_NOT_EXIST:
            if (Has_Building_Of(house, Value))
                return false;
            *flag = true;
            break;
        default:
            break;
        }
    }
    // The house named by Value (none: met).
    HouseClass const *other = House_By_Country(Value);
    if (other == 0)
        return true;
    switch (Kind) {
    case TEVENT_THIEVED_BY:
        return other->IsThieved;
    case TEVENT_HOUSE_DISCOVERED:
        return other->IsDiscovered;
    case TEVENT_DESTROYED_UNITS_ALL:
        return other->CurrentUnitCount <= 0 && other->CurrentInfantryCount <= 0;
    case TEVENT_DESTROYED_BUILDINGS_ALL:
        return other->CurrentBuildingCount <= 0;
    case TEVENT_DESTROYED_ALL:
        return other->CurrentBuildingCount <= 0 && other->CurrentUnitCount <= 0
            && other->CurrentInfantryCount < 1;
    case TEVENT_LOW_POWER: {
        // 0x004E8330 (the house's power ratio below 1.0): the power is
        // not ported (Power.cpp draws the bar only); never low.
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported: trigger event 0x1E (low power: HouseClass power ratio 0x004E8330)");
        }
        return false;
    }
    case TEVENT_DESTROYED_UNITS_NAVAL:
        return other->CurrentNavalCount <= 0;
    case TEVENT_DESTROYED_UNITS_LAND:
        return other->CurrentUnitCount - other->CurrentNavalCount <= 0 && other->CurrentInfantryCount <= 0;
    default:
        return true;
    }
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TypeList<TEventClass *> TEvents;

TEventClass::TEventClass(NoInitClass const &x) :
    AbstractClass(x),
    ArrayIndex(-1),
    Next(0),
    Kind(TEVENT_NONE),
    TeamType(0),
    Value(0)
{
}

// game.exe 0x006E6C60 / 0x006E6CD0: static, as the actions.
void TEventClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    if (image.Loading)
        return;
    image.I32(0x24, ArrayIndex);
    image.Ptr(0x28, Next);
    image.Enum32(0x2C, Kind);
    image.Ptr(0x30, TeamType);
    image.I32(0x34, Value);
}

namespace {

AbstractClass *Persist_Match_TEvent(PersistImage &image)
{
    int index = (int)image.Get32(0x24);
    int kind = (int)image.Get32(0x2C);
    if (index >= 0 && index < TEvents.Count() && TEvents[index]->ArrayIndex == index
        && (int)TEvents[index]->Kind == kind)
        return TEvents[index];
    Persist_Log("TEventClass %d (kind %d) not in the port's events (%d)", index, kind, TEvents.Count());
    return 0;
}

}  // namespace

PERSIST_MATCH_FACTORY(TEventClass, RTTI_EVENT, Persist_Match_TEvent);
