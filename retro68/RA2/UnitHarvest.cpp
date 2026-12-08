// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 5 m5.8: the harvester (Unit.cpp / Foot.cpp / Techno.cpp parts of
// game.exe 1.006): the bales in the hold (StorageClass), the ore search,
// Mission_Harvest, the radio conversation with the refinery (Foot/Unit/
// TechnoClass::Receive_Message, Mission_Enter) and the unload into the
// house's money. The refinery's side is BuildingDock.cpp.
// docs/findings.md "Economy: harvesting, factories, placement (m5.8)".

#include "Economy.h"

#include <windows.h>

#include "Building.h"
#include "Ccini.h"
#include "Combat.h"
#include "Externs.h"
#include "Hdata.h"
#include "House.h"
#include "Locomotion.h"
#include "Map.h"
#include "Mouse.h"
#include "AStar.h"
#include "Tag.h"
#include "Rules.h"
#include "MapZones.h"
#include "Scenario.h"
#include "Session.h"
#include "Tiberium.h"
#include "Type.h"
#if RA2_YURI
#include "SlaveManager.h"  // Phase 9 m9.3
#endif
#include "Unit.h"
#include "ra2_platform.h"

EconomyRulesStruct EconomyRules = {6 * 256, 48 * 256, 5, 50, 2, 0.016, 0.25f, 200, 200, 2.0};

namespace {

CCINIClass *EconomyRulesIni = 0;

// The exe's "no cell" of the ore search (0, 0).
bool Is_Null_Cell(CellStruct const &cell)
{
    return cell.X == 0 && cell.Y == 0;
}

// Mission handlers' usual answer: the control's delay plus a
// Random_Ranged(0, 2) draw.
int Mission_Delay(MissionClass const *object)
{
    int delay = object->Control().Normal_Delay();
    return delay + Scen.Random.Random_Ranged(0, 2);
}

// The house owns one of the types (0x00491D10 on the house's +0x5420
// counter).
bool House_Owns_Any(HouseClass const *house, TypeList<BuildingTypeClass *> const &types)
{
    if (house == 0)
        return false;
    for (int i = 0; i < types.Count(); i++)
        if (types[i] != 0 && house->Owned_Count(types[i]) > 0)
            return true;
    return false;
}


}  // namespace

// RulesClass::General (0x00647F40) and the [AI] reader: the harvest values.
void Read_Economy_Rules(void)
{
    static int EconomyRulesIniGen = -1;  // campaign pass 2: the rules caches (Externs.h)
    if (RuleINI == 0 || (EconomyRulesIni == RuleINI && EconomyRulesIniGen == RulesGeneration))
        return;
    EconomyRulesIni = RuleINI;
    EconomyRulesIniGen = RulesGeneration;
    CCINIClass &ini = *RuleINI;
    EconomyRulesStruct &r = EconomyRules;
    // The scans are read as leptons (cells x 256, truncated).
    r.TiberiumNearScan = Ftol_Int(ini.Get_Double("AI", "TiberiumNearScan", 6.0) * 256.0);
    r.TiberiumFarScan = Ftol_Int(ini.Get_Double("AI", "TiberiumFarScan", 48.0) * 256.0);
    r.HarvesterTooFarDistance = ini.Get_Int("General", "HarvesterTooFarDistance", r.HarvesterTooFarDistance);
    r.ChronoHarvTooFarDistance =
        ini.Get_Int("General", "ChronoHarvTooFarDistance", r.ChronoHarvTooFarDistance);
    r.HarvesterLoadRate = ini.Get_Int("General", "HarvesterLoadRate", r.HarvesterLoadRate);
    r.HarvesterDumpRate = ini.Get_Double("General", "HarvesterDumpRate", r.HarvesterDumpRate);
    r.PurifierBonus = (float)ini.Get_Double("General", "PurifierBonus", r.PurifierBonus);
    r.AlliedSurvivorDivisor = ini.Get_Int("General", "AlliedSurvivorDivisor", r.AlliedSurvivorDivisor);
    r.SovietSurvivorDivisor = ini.Get_Int("General", "SovietSurvivorDivisor", r.SovietSurvivorDivisor);
    r.SpeakDelay = ini.Get_Double("General", "SpeakDelay", r.SpeakDelay);
    RA2Log("m5.8: economy rules: near scan %d, far scan %d, too far %d (chrono %d), load rate %d, "
           "dump rate %.4f, purifier bonus %.2f",
           r.TiberiumNearScan, r.TiberiumFarScan, r.HarvesterTooFarDistance,
           r.ChronoHarvTooFarDistance, r.HarvesterLoadRate, r.HarvesterDumpRate,
           (double)r.PurifierBonus);
}

// game.exe 0x00636ED0
bool Radio_Has_Free_Slot(RadioClass const *radio, RadioClass const *who)
{
    if (radio == 0)
        return false;
    for (int i = 0; i < radio->ContactCount; i++)
        if (radio->Contacts[i] == 0 || radio->Contacts[i] == who)
            return true;
    return false;
}

// game.exe 0x00636E30
bool Radio_Contains(RadioClass const *radio, RadioClass const *who)
{
    if (radio == 0 || who == 0)
        return false;
    for (int i = 0; i < radio->ContactCount; i++)
        if (radio->Contacts[i] == who)
            return true;
    return false;
}

CoordStruct Building_Center(BuildingClass const *building)
{
    CoordStruct c = building->Coord;
    int width;
    int height;
    Foundation_Size(building->Type != 0 ? building->Type->Foundation : 0, width, height);
    c.X += width * 128 - 128;
    c.Y += height * 128 - 128;
    return c;
}

// game.exe 0x005502E0 (simplified, see Economy.h)
CellStruct Near_By_Location(CellStruct const &cell, FootClass *object)
{
    TechnoTypeClass const *type = object != 0 ? object->Techno_Type_Class() : 0;
    int mz = type != 0 ? type->MovementZone : -1;
    CellStruct from = object != 0 && !object->IsInLimbo ? object->Get_Cell() : cell;
    for (int ring = 0; ring < 32; ring++) {
        CellStruct best = No_Cell();
        int best_dist = 0x7FFFFFFF;
        for (int dy = -ring; dy <= ring; dy++) {
            for (int dx = -ring; dx <= ring; dx++) {
                if (dx != -ring && dx != ring && dy != -ring && dy != ring)
                    continue;
                CellStruct c = Make_Cell(cell.X + dx, cell.Y + dy);
                if (!Map.Coordinates_Legal(c))
                    continue;
                CellClass *p = Map[c];
                if (p == 0 || (p->OccupationFlags & OCCUPY_BUILDING) != 0)
                    continue;
                if (object != 0) {
                    if (object->Can_Enter_Cell(p) != MOVE_OK)
                        continue;
                    if (mz != -1 && !object->IsInLimbo && !Map_Zone_Reachable(from, c, mz, object->OnBridge))
                        continue;
                }
                int d = dx * dx + dy * dy;
                if (d < best_dist) {
                    best_dist = d;
                    best = c;
                }
            }
        }
        if (best_dist != 0x7FFFFFFF)
            return best;
    }
    return No_Cell();
}

void Building_Dock_Anim(BuildingClass *building, int anim, bool start)
{
    if (building != 0)
        RA2Log("m5.8: %s %ld dock anim %d %s at frame %d (not drawn)", building->Name(),
               building->UniqueID, anim, start ? "starts" : "stops", Frame);
}

// ---------------------------------------------------------------------
// TechnoClass: the hold, the stage clock, the tether messages.

// game.exe 0x0069AE10
int TechnoClass::Storage_Total(void) const
{
    int sum = 0;
    for (int i = 0; i < 4; i++)
        sum = Ftol_Int((double)sum + (double)Storage[i]);
    return sum;
}

// game.exe 0x0069AE50
void TechnoClass::Storage_Add(float amount, int index)
{
    if (index >= 0 && index < 4)
        Storage[index] = amount + Storage[index];
}

// game.exe 0x0069AE70
float TechnoClass::Storage_Remove(float amount, int index)
{
    if (index < 0 || index >= 4)
        return 0.0f;
    if (Storage[index] < amount) {
        float had = Storage[index];
        Storage[index] = 0.0f;
        return had;
    }
    Storage[index] -= amount;
    return amount;
}

// game.exe 0x0069AFE0
int TechnoClass::Storage_First(void) const
{
    for (int i = 0; i < 4; i++)
        if (Storage[i] > 0.0f)
            return i;
    return -1;
}

void TechnoClass::Set_Harv_Stage_Rate(int rate)
{
    HarvStageRate = rate;
    HarvStageLength = rate;
    HarvStageStart = Frame;
}

// game.exe 0x006C7E40's stage step (StageClass::Graphic_Logic): a stage
// each Rate frames while Rate is set.
void TechnoClass::Harv_Stage_AI(void)
{
    if (HarvStageRate == 0)
        return;
    int left;
    if (HarvStageStart == -1) {
        left = HarvStageLength;
    } else {
        int passed = Frame - HarvStageStart;
        left = passed < HarvStageLength ? HarvStageLength - passed : 0;
    }
    if (left == 0) {
        HarvStage++;
        HarvStageStart = Frame;
        HarvStageLength = HarvStageRate;
    }
}

// game.exe 0x006C2590
RadioMessageType TechnoClass::Receive_Message(RadioClass *from, RadioMessageType message, long &param)
{
    TechnoClass *other = static_cast<TechnoClass *>(from);
    switch ((int)message) {
    case RADIO_OVER_OUT:
        if (IsTethered && other != 0 && other->IsTethered)
            Transmit_Message((RadioMessageType)RADIO_UNTETHER, from);
        RadioClass::Receive_Message(from, message, param);
        return RADIO_ROGER;
    case RADIO_HOLD_STILL:
    case RADIO_UNLOAD:
    case RADIO_BACKUP_NOW_M58:
        Transmit_Message((RadioMessageType)RADIO_TETHER, from);
        RadioClass::Receive_Message(from, message, param);
        return RADIO_ROGER;
    case RADIO_UNLOADED:
        Transmit_Message((RadioMessageType)RADIO_UNTETHER, from);
        return Transmit_Message(RADIO_OVER_OUT, from);
    case RADIO_TETHER:
        if (!IsTethered) {
            IsTethered = true;
            Transmit_Message((RadioMessageType)RADIO_TETHER, from);
        }
        return RADIO_ROGER;
    case RADIO_UNTETHER:
        if (IsTethered) {
            IsTethered = false;
            Transmit_Message((RadioMessageType)RADIO_UNTETHER, from);
        }
        return RADIO_ROGER;
    default:
        return RadioClass::Receive_Message(from, message, param);
    }
}

// ---------------------------------------------------------------------
// FootClass: the radio, Mission_Enter, the ore and dock searches.

// game.exe 0x004C7B30
RadioMessageType FootClass::Receive_Message(RadioClass *from, RadioMessageType message, long &param)
{
    switch ((int)message) {
    case RADIO_TRYING_TO_LOAD:
        if (Mission == MISSION_ENTER || MissionQueue == MISSION_ENTER) {
            TechnoClass::Receive_Message(from, message, param);
            return RADIO_ROGER;
        }
        break;
    case RADIO_MOVE_HERE: {
        AbstractClass *to = (AbstractClass *)param;
        if (to != 0) {
            CellStruct cell = to->What_Am_I() == RTTI_CELL ? static_cast<CellClass *>(to)->MapCoords
                                                           : Coord_Cell(to->Center_Coord());
            CellStruct own = Get_Cell();
            if (cell.X == own.X && cell.Y == own.Y)
                return (RadioMessageType)RADIO_YEA_NOW_WHAT;
        }
        if (Mission == MISSION_GUARD && MissionQueue == MISSION_NONE)
            Queue_Mission(MISSION_MOVE, false);
        if (MissionQueue == MISSION_ENTER && Ready_To_Commence())
            Commence();
        Assign_Destination(to, true);
        Timer.Set(0);
        return RADIO_ROGER;
    }
    case RADIO_NEED_TO_MOVE:
        param = (long)NavCom;
        if (NavCom != 0 && Is_Locomotor_Moving())
            return RADIO_NEGATIVE;
        return RADIO_ROGER;
    case RADIO_RUN_AWAY:
        // m5.7: the scatter is FootCargo.cpp's / the class's Scatter.
        if (NavCom != 0 && NavCom == (AbstractClass *)Contact(0))
            Assign_Destination(0, true);
        if (Mission == MISSION_SLEEP || Mission == MISSION_ENTER) {
            Queue_Mission(MISSION_GUARD, false);
            Commence();
        }
        if (!TurretRotating && NavCom == 0)
            Scatter(Make_Coord(0, 0, 0), true, true);  // m5.7
        return RADIO_ROGER;
    case RADIO_REPAIR:
        if (NavCom != 0)
            return RADIO_NEGATIVE;
        break;
    default:
        break;
    }
    return TechnoClass::Receive_Message(from, message, param);
}

// game.exe 0x004C7E10 (FootClass::Mission_Enter): FootCargo.cpp (m5.7).

// game.exe 0x004CB6D0
bool FootClass::Can_Harvest_Cell(CellStruct const &cell)
{
    if (!Map.Coordinates_Legal(cell))
        return false;
    CellClass *p = Map[cell];
    if (p == 0)
        return false;
    // Campaign: the player's units skip shrouded ore (+0x372; taken as
    // the player's house).
    if (SessionType == 0 && House != 0 && House->IsPlayerControl && !p->Is_Revealed())
        return false;
    TechnoTypeClass const *type = Techno_Type_Class();
    CellStruct own = Coord_Cell(Coord);
    if (type != 0 && !Map_Zone_Reachable(own, cell, type->MovementZone, OnBridge))
        return false;
    if (p->LandType != LAND_TIBERIUM)
        return false;
#if RA2_YURI
    // Phase 9 m9.3, port: a slave (the only harvesting infantry) may enter
    // its master's dock cell (Infantry.cpp Can_Enter_Cell, 0x006B0880),
    // and a slave miner deployed on ore leaves ore under it, but the port's
    // infantry cannot stand in a building's cell (Find_Infantry_Spot, the
    // traversable buildings of 0x00481180 are not ported): ore under a
    // building is not searched, else the slaves walk at it for good.
    if (What_Am_I() == RTTI_INFANTRY && (p->OccupationFlags & OCCUPY_BUILDING) != 0)
        return false;
#endif
    return Can_Enter_Cell(p, -1, -1, 0, true) == MOVE_OK;
}

// game.exe 0x004CB8F0
CellStruct FootClass::Search_For_Tiberium(int radius)
{
    CellStruct own = Get_Cell();
    CellClass *here = Map[own];
    if (here != 0 && here->LandType == LAND_TIBERIUM)
        return own;
    CellStruct best = Make_Cell(0, 0);
    int best_value = 0;
    for (int r = 1; r < radius; r++) {
        bool found = false;
        for (int i = -r; i <= r; i++) {
            CellStruct cells[4] = {Make_Cell(own.X + i, own.Y - r), Make_Cell(own.X + i, own.Y + r),
                                   Make_Cell(own.X - r, own.Y + i), Make_Cell(own.X + r, own.Y + i)};
            for (int k = 0; k < 4; k++) {
                if (!Can_Harvest_Cell(cells[k]))
                    continue;
                int value = Map[cells[k]]->Tiberium_Value();
                if (value > best_value) {
                    best_value = value;
                    best = cells[k];
                    found = true;
                }
            }
        }
        if (found)
            break;
    }
    return best;
}

// game.exe 0x004CB830
bool FootClass::Goto_Tiberium(int radius)
{
    if (NavCom != 0)
        return false;
    CellStruct cell = Search_For_Tiberium(radius);
    if (Is_Null_Cell(cell))
        return false;
    CellStruct own = Get_Cell();
    if (cell.X == own.X && cell.Y == own.Y)
        return true;
    Assign_Destination(Map[cell], true);
    return false;
}

// game.exe 0x004CD760
BuildingClass *FootClass::Find_Docking_Bay_Of(BuildingTypeClass const *type, bool ignore_busy, int &best)
{
    if (type == 0 || House == 0 || House->Owned_Count(type) <= 0)
        return 0;
    BuildingClass *found = 0;
    TechnoTypeClass const *mytype = Techno_Type_Class();
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass *b = Buildings[i];
        if (b == 0 || b->House != House || b->IsInLimbo || b->Type != type)
            continue;
        if (!ignore_busy && !Radio_Has_Free_Slot(b, this))
            continue;
        // finishing pass (skirmish-ai): 0x004CD806 tests the building's
        // Center_Coord cell against the unit's vtable +0x4C coordinate
        // (Head_To_Coord), not the corner cell and the unit's own cell.
        if (What_Am_I() != RTTI_AIRCRAFT && mytype != 0 &&
            !Map_Zone_Reachable(Coord_Cell(Head_To_Coord()), Coord_Cell(Building_Center(b)),
                                mytype->MovementZone, false))
            continue;
        if (Transmit_Message((RadioMessageType)RADIO_CAN_LOAD, b) != RADIO_ROGER)
            continue;
        CoordStruct a = Center_Coord();
        CoordStruct c = Building_Center(b);
        // 0x005D4DA0: dx * dx + dy * dy in 32-bit integers.
        unsigned dx = (unsigned)(a.X - c.X);
        unsigned dy = (unsigned)(a.Y - c.Y);
        int dist = (int)(dx * dx + dy * dy);
        if (best == -1 || dist < best || b->Build.IsPrimaryFactory) {
            best = dist;
            found = b;
        }
    }
    return found;
}

// game.exe 0x004CD920
BuildingClass *FootClass::Find_Docking_Bay(TypeList<BuildingTypeClass *> const &types, bool ignore_busy)
{
    BuildingClass *found = 0;
    int best = -1;
    for (int i = 0; i < types.Count(); i++) {
        int b = -1;
        BuildingClass *dock = Find_Docking_Bay_Of(types[i], ignore_busy, b);
        if (dock != 0 && (best == -1 || b < best || dock->Build.IsPrimaryFactory)) {
            best = b;
            found = dock;
        }
    }
    return found;
}

// ---------------------------------------------------------------------
// UnitClass: Mission_Harvest, the load, the unload, the radio.

// game.exe 0x00705030
double UnitClass::Tiberium_Load(void) const
{
    if (Type == 0 || Type->Storage <= 0)
        return 0.0;
    return (double)Storage_Total() / (double)Type->Storage;
}

// game.exe 0x007013A0
bool UnitClass::Harvesting(void)
{
    if (NavCom != 0)
        return true;
    CellClass *cell = Map[Get_Cell()];
    if (Type != 0 && Type->Harvester && Tiberium_Load() < 1.0 && cell != 0 &&
        cell->LandType == LAND_TIBERIUM) {
        int index = cell->Tiberium_Type();
        float room = (float)Type->Storage - (float)Storage_Total();
        int amount = room > 1.0f ? 1 : Ftol_Int(room);
        int taken = cell->Reduce_Tiberium(amount);
        if (taken > 0) {
            Storage_Add((float)taken, index);
            RA2Log("m5.8: %s %ld bale %d at %d,%d frame %d", Name(), UniqueID, Storage_Total(),
                   Get_Cell().X, Get_Cell().Y, Frame);
            HarvStage = 0;
            Set_Harv_Stage_Rate(EconomyRules.HarvesterLoadRate);
            return true;
        }
        return false;
    }
    HarvStage = 0;
    HarvStageRate = 0;
    HarvStageLength = 0;
    HarvStageStart = Frame;
    return false;
}

// game.exe 0x007025A0. Not ported: the Teleport locomotor's jumps (m5.7's
// locomotor; a Chrono Miner drives), the weeders (no RA2 type).
int UnitClass::Mission_Harvest(void)
{
    Read_Economy_Rules();
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x0073E5E0 (YR vtable +0x224): a gatherer
    // and destination with slaves (the slave miner) drives to a deploy spot
    // near its destination's ore (SlaveManagerClass 0x006B0DB0).
    if (Type != 0 && Type->ResourceGatherer && Type->ResourceDestination && SlaveManager != 0) {
        SlaveManager->Harvest_Order();
        return Mission_Delay(this);
    }
#endif
    if (Type == 0 || (!Type->Harvester && !Type->Weeder))
        return 450;
    if (Type->Dock.Count() == 0 && House != 0 && !House->Is_Human()) {
        Queue_Mission(MISSION_GUARD, false);
        return 1;
    }
    if (!House_Owns_Any(House, Type->Dock)) {
        Queue_Mission(MISSION_GUARD, false);
        return 1;
    }
    bool teleporter = Type->Teleporter;
    int near_scan = EconomyRules.TiberiumNearScan >> 8;
    switch (Status) {
    case 0: {
        if (Tiberium_Load() >= 1.0) {
            Status = 2;
            return 1;
        }
        if (ArchiveTarget != 0) {
            Assign_Destination(ArchiveTarget, true);
            Set_Archive_Target(0);
        }
        IsHarvesting = false;
        if (Goto_Tiberium(EconomyRules.TiberiumFarScan >> 8)) {
            IsHarvesting = true;
            HarvStage = 0;
            HarvStageStart = Frame;
            HarvStageLength = 2;
            HarvStageRate = 2;
            Status = 1;
            RA2Log("m5.8: %s %ld harvests at %d,%d frame %d", Name(), UniqueID, Get_Cell().X,
                   Get_Cell().Y, Frame);
            return 1;
        }
        if (NavCom == 0) {
            if (ArchiveTarget != 0) {
                Assign_Destination(ArchiveTarget, true);
            } else {
                Status = 4;
                NoOreFound = true;
                if (House != 0 && Type->Harvester)
                    House->Economy.NoOreLeft = true;
                RA2Log("m5.8: %s %ld finds no ore at frame %d", Name(), UniqueID, Frame);
                return 0x69;
            }
        } else {
            NoOreFound = false;
        }
        break;
    }
    case 1: {
        if (HarvStageRate == 0) {
            HarvStage = 0;
            Set_Harv_Stage_Rate(EconomyRules.HarvesterLoadRate);
        }
        if (HarvStage < 9)
            return 1;
        if (Harvesting())
            return 1;
        IsHarvesting = false;
        if (Type->Harvester && Tiberium_Load() == 1.0) {
            Status = 2;
            CellStruct cell = Search_For_Tiberium(near_scan);
            Set_Archive_Target(Is_Null_Cell(cell) ? 0 : Map[cell]);
            RA2Log("m5.8: %s %ld full (%d bales) at frame %d", Name(), UniqueID, Storage_Total(),
                   Frame);
            return 1;
        }
        if (Type->Harvester) {
            bool here = Goto_Tiberium(near_scan);
            if (!here && NavCom == 0) {
                Set_Archive_Target(0);
                Status = 2;
                return 1;
            }
        }
        Status = 1;
        IsHarvesting = true;
        return 1;
    }
    case 2: {
        if (NavCom != 0 && teleporter && Find_Docking_Bay(Type->Dock, false) != 0)
            Abort_Motion();
        if (NavCom != 0)
            break;
        BuildingClass *dock = Find_Docking_Bay(Type->Dock, false);
        int too_far = (teleporter ? EconomyRules.ChronoHarvTooFarDistance
                                  : EconomyRules.HarvesterTooFarDistance) * 256;
        bool docked = false;
        if (dock != 0 && Distance_3D(Building_Center(dock), Center_Coord()) <= too_far) {
            if (Transmit_Message(RADIO_HELLO, dock) == RADIO_ROGER) {
                Status = 3;
                docked = true;
                RA2Log("m5.8: %s %ld docks at %s %ld at frame %d", Name(), UniqueID, dock->Name(),
                       dock->UniqueID, Frame);
            }
        }
        if (!docked) {
            ScenarioLoading++;
            BuildingClass *dock2 = Find_Docking_Bay(Type->Dock, true);
            ScenarioLoading--;
            if (dock2 != 0 &&
                (Distance_3D(Building_Center(dock2), Center_Coord()) > 0x300 || teleporter)) {
                CellStruct base = dock2->Get_Cell();
                CellStruct queue = Make_Cell(base.X + dock2->Type->QueueingCell[0],
                                             base.Y + dock2->Type->QueueingCell[1]);
                CellStruct cell = Near_By_Location(queue, this);
                RA2Log("m5.8: %s %ld heads for %s %ld (queueing cell %d,%d, free %d,%d) frame %d", Name(),
                       UniqueID, dock2->Name(), dock2->UniqueID, queue.X, queue.Y, cell.X, cell.Y, Frame);
                if (Is_No_Cell(cell))
                    Assign_Destination(dock2, true);
                else
                    Assign_Destination(Map[cell], true);
            }
        }
        break;
    }
    case 3:
        Queue_Mission(MISSION_ENTER, false);
        return 1;
    case 4: {
        // 0x00702E39: Repair or Hunt queued, then Guard over it.
        if (NoOreFound) {
            if (Rule.RepairBay != 0 && House != 0 && House->Owned_Count(Rule.RepairBay) > 0)
                Queue_Mission(MISSION_REPAIR, false);
            else
                Queue_Mission(MISSION_HUNT, false);
        }
        CellClass *cell = Map[Get_Cell()];
        BuildingClass *b = cell != 0 ? static_cast<BuildingClass *>(cell->Find_Object(RTTI_BUILDING)) : 0;
        if (b != 0 && b->Type != 0 && (b->Type->Refinery || b->Type->WeederBuilding)) {
            CellStruct out = Near_By_Location(b->Get_Cell(), this);
            if (!Is_No_Cell(out))
                Assign_Destination(Map[out], true);
        }
        Queue_Mission(MISSION_GUARD, false);
        break;
    }
    default:
        break;
    }
    return Mission_Delay(this);
}

// game.exe 0x00701580 from 0x00701BB0 (the harvester part). Not ported:
// the smoke particle systems of the refinery (their Random_Ranged draw
// is taken), the AI's income bonus (Rules +0xFE0 by IQ; its reader is
// not found).
int UnitClass::Mission_Unload_Harvester(void)
{
    Read_Economy_Rules();
    if (!Has_Any_Link()) {
        Enter_Idle_Mode(false);
        IsUnloading = false;
        if (Is_Locomotor_Moving())
            Stop_Driver();
        if (Ready_To_Commence())
            Commence();
        return 1;
    }
    unsigned facing = (unsigned short)PrimaryFacing.Current();
    if (((((facing >> 7) + 1) & 0x1FE)) != 0x80) {
        if (!TurretRotating && Locomotor != 0)
            Locomotor->Do_Turn(0x4000);
        return 5;
    }
    CellStruct own = Get_Cell();
    CellStruct west = Make_Cell(own.X - 1, own.Y);
    CellClass *wcell = Map[west];
    BuildingClass *refinery = wcell != 0 ? static_cast<BuildingClass *>(wcell->Find_Object(RTTI_BUILDING)) : 0;
    if (!IsUnloading) {
        HarvStage = 0;
        IsUnloading = true;
        Set_Harv_Stage_Rate(1);
        if (Type->Harvester && refinery != 0)
            Building_Dock_Anim(refinery, 7, true);
        Status = 3;
    }
    if (Status == 3) {
        if (refinery == 0) {
            if (Has_Any_Link())
                Transmit_Message(RADIO_OVER_OUT);
            Queue_Mission(MISSION_HARVEST, true);
            return Mission_Delay(this);
        }
        if ((double)HarvStage >= EconomyRules.HarvesterDumpRate * 900.0) {
            int index = Storage_First();
            int purifiers = 0;
            if (House != 0) {
                for (int i = 0; i < Buildings.Count(); i++) {
                    BuildingClass *b = Buildings[i];
                    if (b->House == House && !b->IsInLimbo && b->Type != 0 && b->Type->OrePurifier)
                        purifiers++;
                }
                if (House->Power_Fraction() < 1.0)
                    purifiers = 0;
            }
            float amount = index != -1 ? Storage[index] : 0.0f;
            float bonus = (float)purifiers * EconomyRules.PurifierBonus * amount;
            bool empty = index == -1;
            if (!empty) {
                float removed = Storage_Remove(amount, index);
                if (removed <= 0.0f) {
                    empty = true;
                } else if (House != 0) {
                    int before = House->Balance;
                    House->Receive_Tiberium(removed, index);
                    if (bonus > 0.0f)
                        House->Receive_Tiberium(bonus, index);
                    House->Economy.Unloads++;
                    RA2LogAlways("m5.8: %s %ld unloads %.0f bales (tiberium %d) at frame %d: "
                                 "money %d -> %d",
                                 Name(), UniqueID, (double)removed, index, Frame, before,
                                 House->Balance);
                    HarvStage = 0;
                }
            }
            if (empty) {
                Building_Dock_Anim(refinery, 8, true);
                Status = 4;
            }
        }
        if (Status == 3 && NavCom != 0 && MissionQueue != MISSION_NONE &&
            MissionQueue != MISSION_HARVEST) {
            Building_Dock_Anim(refinery, 8, true);
            Status = 4;
        }
        return 1;
    }
    if (Status == 4) {
        IsUnloading = false;
        if (NavCom == 0 || MissionQueue == MISSION_NONE || MissionQueue == MISSION_HARVEST) {
            Queue_Mission(MISSION_HARVEST, false);
            if (Ready_To_Commence()) {
                if (Has_Any_Link())
                    Transmit_Message(RADIO_OVER_OUT);
                Commence();
            }
        } else {
            if (Is_Locomotor_Moving())
                Stop_Driver();
            if (Ready_To_Commence())
                Commence();
        }
    }
    return Mission_Delay(this);
}

// game.exe 0x006FC1F0 (the transport cases are m5.7's)
RadioMessageType UnitClass::Receive_Message(RadioClass *from, RadioMessageType message, long &param)
{
    // ---- m5.7-transport: DOCKING and CAN_LOAD (Unit.cpp) ----
    bool handled = false;
    RadioMessageType transport_answer = Transport_Receive_Message(from, message, param, handled);
    if (handled)
        return transport_answer;
    // ---- end ----
    switch ((int)message) {
    case RADIO_OVER_OUT:
        if (Mission == MISSION_RETURN)
            Assign_Mission(MISSION_GUARD);
        return FootClass::Receive_Message(from, message, param);
    case RADIO_HOLD_STILL: {
        RadioMessageType answer = FootClass::Receive_Message(from, message, param);
        Assign_Destination(0, true);
        Assign_Target(0);
        Queue_Mission(MISSION_SLEEP, false);
        Clear_Navigation();
        if (!IsTethered || Contact(0) == 0) {
            Transmit_Message(RADIO_HELLO, from);
            Transmit_Message((RadioMessageType)RADIO_TETHER, from);
        }
        return answer;
    }
    case RADIO_BACKUP_NOW_M58: {
        FootClass::Receive_Message(from, message, param);
        unsigned facing = (unsigned short)PrimaryFacing.Current();
        if (!TurretRotating && facing != 0x4000) {
            if (Locomotor != 0)
                Locomotor->Do_Turn(0x4000);
            return RADIO_ROGER;
        }
        RadioClass *contact = Contact(0);
        if (!Is_Locomotor_Moving() && IsTethered && contact != 0 &&
            contact->What_Am_I() == RTTI_BUILDING && Mission == MISSION_ENTER)
            Transmit_Message((RadioMessageType)RADIO_IM_IN_M58, contact);
        return RADIO_ROGER;
    }
    case RADIO_RUN_AWAY:
        if (Type != 0 && Type->Harvester && IsUnloading) {
            IsUnloading = false;
            Scatter(false);
            Queue_Mission(MISSION_HARVEST, false);
            if (Ready_To_Commence())
                Commence();
            return RADIO_ROGER;
        }
        return FootClass::Receive_Message(from, message, param);
    default:
        return FootClass::Receive_Message(from, message, param);
    }
}

// game.exe 0x006FD630 (the harvester part; the rest is TechnoClass's):
// a linked or harvesting harvester stays; a human's harvester off the
// ore guards, the rest harvest.
void UnitClass::Enter_Idle_Mode(bool initial)
{
    if (Type == 0 || (!Type->Harvester && !Type->Weeder)) {
        FootClass::Enter_Idle_Mode(initial);
        return;
    }
    if (Has_Any_Link() || Get_Mission() == MISSION_HARVEST || MissionQueue == MISSION_HARVEST)
        return;
    MissionType mission = MISSION_HARVEST;
    if (!initial && House != 0 && House->Is_Human()) {
        CellClass *cell = Map[Get_Cell()];
        if (cell == 0 || cell->LandType != (Type->Harvester ? LAND_TIBERIUM : LAND_WEEDS))
            mission = MISSION_GUARD;
    }
    Assign_Target(0);
    Assign_Destination(0, true);
    if (Mission != MISSION_UNLOAD && Mission != MISSION_AREA_GUARD && (int)Mission != 0x19)
        Queue_Mission(mission, false);
}

// game.exe 0x00704440's harvester part (an AI house's harvester with a
// refinery goes harvesting; the Chrono Miner's next-to-a-refinery test
// is not ported), then the rest of UnitClass::Mission_Guard.
bool UnitClass::Guard_Harvester(void)
{
    if (Type == 0 || (!Type->Harvester && !Type->Weeder) || House == 0 || House->Is_Human())
        return false;
    if (!House_Owns_Any(House, Type->Dock))
        return false;
    if (Type->Harvester && House->Economy.NoOreLeft)
        return false;
    Queue_Mission(MISSION_HARVEST, false);
    return true;
}

// ---------------------------------------------------------------------
// HouseClass

// game.exe 0x004E5100
void HouseClass::Receive_Tiberium(float amount, int index)
{
    Economy.Harvested = Ftol_Int((double)(amount * 5.0f) + (double)Economy.Harvested);
    if (index < 0 || index >= TiberiumClass::Array.Count() || Type == 0)
        return;
    // fild Value, fmul IncomeMult (float), fmul amount, fiadd Balance.
    long double v = (long double)TiberiumClass::Array[index]->Value;
    v *= (long double)Type->Mult[HouseTypeClass::MULT_COUNT - 1];
    v *= (long double)amount;
    v += (long double)Balance;
    Balance = Ftol_Int((double)v);
}
