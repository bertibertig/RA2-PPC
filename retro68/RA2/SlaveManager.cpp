// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SlaveManagerClass of gamemd.exe 1.001 (see SlaveManager.h) and the
// slave's side of the work (InfantryClass Mission_Harvest and the unload,
// gamemd.exe 0x00522D00..0x00522FC0). Phase 9 m9.3: Yuri's economy.
// docs/findings.md "Phase 9 m9.3: slave miner".

#include "SlaveManager.h"

#if RA2_YURI

#include <math.h>
#include <stdlib.h>
#include <stdio.h>

#include "Building.h"
#include "Ccini.h"
#include "Cell.h"
#include "Combat.h"
#include "Economy.h"
#include "Externs.h"
#include "Foot.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Locomotion.h"
#include "Map.h"
#include "MapZones.h"
#include "Mouse.h"
#include "Production.h"
#include "Radio.h"
#include "Rules.h"
#include "Scenario.h"
#include "Session.h"
#include "Side.h"
#include "Techno.h"
#include "Type.h"
#include "Unit.h"
#include "Vocclass.h"
#include "ra2_platform.h"
#include "Persist.h"
#include "PersistList.h"

SlaveRulesStruct SlaveRules = {
    8 * 256, 14 * 256, 48 * 256, 3 * 256, 150, 1, -1, {0, 0, 0}, {4, 3, 2}};

TypeList<SlaveManagerClass *> SlaveManagerClass::Array;

namespace {

CCINIClass *SlaveRulesIni = 0;
int SlaveRulesIniGen = -1;

// The exe's "no cell" (0, 0).
bool Is_Null(CellStruct const &cell)
{
    return cell.X == 0 && cell.Y == 0;
}

bool Same_Cell(CellStruct const &a, CellStruct const &b)
{
    return a.X == b.X && a.Y == b.Y;
}

// gamemd.exe 0x006B1A70 and the inlined copies in Master_AI: the length
// of a cell difference (sqrt of the squares, truncated to a short).
int Cell_Length(int dx, int dy)
{
    return (short)Ftol_Int(sqrt((double)dy * (double)dy + (double)dx * (double)dx));
}

bool Is_Building(TechnoClass const *techno)
{
    return techno != 0 && techno->What_Am_I() == RTTI_BUILDING;
}

// The width and height of the building `techno` is, or of the unit's
// DeploysInto= (1 x 1 without one): BuildingTypeClass 0x0045EC90 /
// 0x0045ECA0.
void Foundation_Of(TechnoClass const *techno, int &width, int &height)
{
    width = 1;
    height = 1;
    BuildingTypeClass const *type = 0;
    if (Is_Building(techno)) {
        type = static_cast<BuildingClass const *>(techno)->Type;
    } else if (techno != 0 && techno->What_Am_I() == RTTI_UNIT) {
        UnitClass const *unit = static_cast<UnitClass const *>(techno);
        if (unit->Type != 0)
            type = unit->Type->DeploysInto;
    }
    if (type != 0)
        Foundation_Size(type->Foundation, width, height);
}

// The cells in `type`'s Storage= the slave carries: the fill ratio
// (vtable +0x2B4 of an infantry, Storage_Total / Storage).
double Slave_Load(InfantryClass const *slave)
{
    if (slave->Type == 0 || slave->Type->Storage == 0)
        return 0.0;
    return (double)slave->Storage_Total() / (double)slave->Type->Storage;
}

// BuildingTypeClass +0x408 UndeploysInto=: the port's buildings do not
// read it; the unit type whose DeploysInto= is `type` stands in (SMIN for
// YAREFN).
UnitTypeClass *Undeploy_Type(BuildingTypeClass const *type)
{
    if (type == 0)
        return 0;
    for (int i = 0; i < UnitTypeClass::Array.Count(); i++)
        if (UnitTypeClass::Array[i]->DeploysInto == type)
            return UnitTypeClass::Array[i];
    return 0;
}

bool On_Tiberium(TechnoClass const *techno)
{
    CellClass *cell = Map[techno->Get_Cell()];
    return cell != 0 && cell->LandType == LAND_TIBERIUM;
}

// vtable +0x3D0 (TechnoClass 0x0070D0D0; inferred name Stop): no
// destination, target or archive, Guard.
void Stop_Techno(TechnoClass *techno)
{
    techno->Assign_Destination(0, true);
    techno->Assign_Target(0);
    techno->Set_Archive_Target(0);
    techno->Queue_Mission(MISSION_GUARD, false);
}

// gamemd.exe 0x00522D00: Harvest, unless that is the mission already.
void Slave_Queue_Harvest(InfantryClass *slave)
{
    if (slave->Get_Mission() != MISSION_HARVEST)
        slave->Queue_Mission(MISSION_HARVEST, false);
}

// The slave goes into its master (vtable +0xD4 Limbo with the foot's
// parts the port's ObjectClass::Limbo lacks, as FootCargo.cpp's entry).
void Limbo_Slave(InfantryClass *slave)
{
    slave->Transmit_To_All(RADIO_OVER_OUT);
    if (slave->IsDown && slave->Locomotor != 0) {
        slave->Locomotor->Mark_All_Occupation_Bits(0);
        // Port: a slave next to the dock is home while it still walks (see
        // Slaves_AI), so its walker may hold a head-to spot. The exe's
        // slave goes in standing in the dock cell, with none. Its spot is
        // free now; the walker forgets it, else the next Set_Head_To after
        // the Unlimbo clears the old spot instead of the new one and the
        // new cell keeps a phantom infantry bit for good (m9.3: the base
        // filled with them and walled the slaves in).
        slave->Locomotor->Force_Immediate_Destination(Make_Coord(0, 0, 0));
    }
    slave->Limbo_Movement();
    slave->Limbo();
}

// HouseClass +0x538C, the house's working ore purifiers (as the RA2
// harvester's unload counts them, UnitHarvest.cpp).
int House_Purifiers(HouseClass const *house)
{
    int purifiers = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House == house && !b->IsInLimbo && b->Type != 0 && b->Type->OrePurifier)
            purifiers++;
    }
    if (const_cast<HouseClass *>(house)->Power_Fraction() < 1.0)
        purifiers = 0;
    return purifiers;
}

int House_Diff(HouseClass const *house)
{
    int d = house->IQ;
    return d < 0 ? 0 : (d > 2 ? 2 : d);
}

// gamemd.exe 0x00522D50 (inferred name Unload_To): every tiberium the
// slave carries goes into its house's money, with the purifier bonus
// (the computer's multiplayer houses add AIVirtualPurifiers=).
void Slave_Unload(InfantryClass *slave)
{
    HouseClass *house = slave->House;
    if (house == 0)
        return;
    int before = house->Balance;
    float total = 0.0f;
    for (int index = slave->Storage_First(); index != -1; index = slave->Storage_First()) {
        int purifiers = House_Purifiers(house);
        if (!house->IsHuman && SessionType != 0)
            purifiers += SlaveRules.AIVirtualPurifiers[House_Diff(house)];
        float amount = slave->Storage[index];
        float bonus = (float)purifiers * EconomyRules.PurifierBonus * amount;
        float removed = slave->Storage_Remove(amount, index);
        if (removed <= 0.0f)
            break;
        house->Receive_Tiberium(removed, index);
        if (bonus > 0.0f)
            house->Receive_Tiberium(bonus, index);
        total += removed;
    }
    if (total > 0.0f) {
        house->Economy.Unloads++;
        RA2LogAlways("m9.3: %s %ld unloads %.0f bales into %s at frame %d: money %d -> %d", slave->Name(),
                     slave->UniqueID, (double)total, house->Type != 0 ? house->Type->ID : "-", Frame,
                     before, house->Balance);
    }
}

}  // namespace

// RulesClass 0x0066D530 ([General]) and the AI's lists (0x0066FA40).
void Read_Slave_Rules(void)
{
    if (RuleINI == 0 || (SlaveRulesIni == RuleINI && SlaveRulesIniGen == RulesGeneration))
        return;
    SlaveRulesIni = RuleINI;
    SlaveRulesIniGen = RulesGeneration;
    CCINIClass &ini = *RuleINI;
    SlaveRulesStruct &r = SlaveRules;
    r.SlaveMinerShortScan = ini.Get_Lepton("General", "SlaveMinerShortScan", r.SlaveMinerShortScan);
    r.SlaveMinerSlaveScan = ini.Get_Lepton("General", "SlaveMinerSlaveScan", r.SlaveMinerSlaveScan);
    r.SlaveMinerLongScan = ini.Get_Lepton("General", "SlaveMinerLongScan", r.SlaveMinerLongScan);
    r.SlaveMinerScanCorrection =
        ini.Get_Lepton("General", "SlaveMinerScanCorrection", r.SlaveMinerScanCorrection);
    r.SlaveMinerKickFrameDelay =
        ini.Get_Int("General", "SlaveMinerKickFrameDelay", r.SlaveMinerKickFrameDelay);
    // RulesClass +0xDF8 is an integer: "1.5" reads as 1.
    r.ApproachTargetResetMultiplier =
        ini.Get_Int("General", "ApproachTargetResetMultiplier", r.ApproachTargetResetMultiplier);
    r.SlavesFreeSound = Read_Sound(ini, "AudioVisual", "SlavesFreeSound", r.SlavesFreeSound);
    // The per-difficulty lists (Rules +0x1320 / +0x133C; hard, normal,
    // easy as the house's difficulty indexes them).
    char buffer[64];
    if (ini.Get_String("General", "AIVirtualPurifiers", "", buffer, sizeof(buffer)) > 0)
        sscanf(buffer, "%d,%d,%d", &r.AIVirtualPurifiers[0], &r.AIVirtualPurifiers[1],
               &r.AIVirtualPurifiers[2]);
    if (ini.Get_String("General", "AISlaveMinerNumber", "", buffer, sizeof(buffer)) > 0)
        sscanf(buffer, "%d,%d,%d", &r.AISlaveMinerNumber[0], &r.AISlaveMinerNumber[1],
               &r.AISlaveMinerNumber[2]);
    RA2Log("m9.3: slave rules: scans %d/%d/%d correction %d (cells), kick %d, reset x%d, free sound %d, "
           "virtual purifiers %d,%d,%d, AI miners %d,%d,%d",
           r.SlaveMinerShortScan >> 8, r.SlaveMinerSlaveScan >> 8, r.SlaveMinerLongScan >> 8,
           r.SlaveMinerScanCorrection >> 8, r.SlaveMinerKickFrameDelay, r.ApproachTargetResetMultiplier,
           r.SlavesFreeSound, r.AIVirtualPurifiers[0], r.AIVirtualPurifiers[1], r.AIVirtualPurifiers[2],
           r.AISlaveMinerNumber[0], r.AISlaveMinerNumber[1], r.AISlaveMinerNumber[2]);
}

// gamemd.exe 0x004DD0A0 (FootClass) / 0x0070F8F0 (TechnoClass, the
// deployed miner): vtable +0x338.
CellStruct Slave_Search_Tiberium(TechnoClass *techno, int radius)
{
    if (techno == 0)
        return Make_Cell(0, 0);
    if (!Is_Building(techno))
        return static_cast<FootClass *>(techno)->Search_For_Tiberium(radius);
    // The building's search: from its centre's cell, the richest ore of
    // the first ring that has any (no zone or entry test).
    // Port (m9.3): ore under a building is skipped, the port's slaves
    // cannot harvest it (UnitHarvest.cpp Can_Harvest_Cell); else the ore
    // under the master itself keeps a mined-out master from moving on (the
    // exe's miners moved on at about frame 11000 of phase9-yr-ai, the
    // port's stayed for good).
    CellStruct own = Coord_Cell(techno->Center_Coord());
    CellClass *here = Map[own];
    if (here != 0 && here->LandType == LAND_TIBERIUM && (here->OccupationFlags & OCCUPY_BUILDING) == 0)
        return own;
    CellStruct best = Make_Cell(0, 0);
    int best_value = -1;
    for (int r = 1; r < radius; r++) {
        for (int i = -r; i <= r; i++) {
            CellStruct cells[4] = {Make_Cell(own.X + i, own.Y - r), Make_Cell(own.X + i, own.Y + r),
                                   Make_Cell(own.X - r, own.Y + i), Make_Cell(own.X + r, own.Y + i)};
            for (int k = 0; k < 4; k++) {
                if (!Map.Coordinates_Legal(cells[k]))
                    continue;
                CellClass *cell = Map[cells[k]];
                if (cell == 0 || cell->LandType != LAND_TIBERIUM || (cell->OccupationFlags & OCCUPY_BUILDING) != 0)
                    continue;
                int value = cell->Tiberium_Value();
                if (value > best_value) {
                    best_value = value;
                    best = cells[k];
                }
            }
        }
        if (best_value != -1)
            break;
    }
    return best;
}

// gamemd.exe 0x006F3F40's slave part (TechnoClass::Init)
void TechnoClass::Init_Slave_Manager(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0 || type->Enslaves == 0)
        return;
    Read_Slave_Rules();
    SlaveManager = new SlaveManagerClass(this, type->Enslaves, type->SlavesNumber, type->SlaveRegenRate,
                                         type->SlaveReloadRate);
}

// gamemd.exe 0x006AF1A0
SlaveManagerClass::SlaveManagerClass(TechnoClass *owner, InfantryTypeClass *type, int count, int regen,
                                     int reload) :
    AbstractClass(NoInitClass()),
    Owner(owner),
    SlaveType(type),
    Count(count),
    RegenRate(regen),
    ReloadRate(reload),
    NodeCount(0),
    State(SLAVEMAN_READY),
    StateFrame(Frame)
{
    for (int i = 0; i < MAX_SLAVES; i++) {
        Nodes[i].Slave = 0;
        Nodes[i].State = SLAVE_DEAD;
        Nodes[i].Timer.Set(0);
    }
    if (count > MAX_SLAVES) {
        RA2Log("SlaveManager: %s SlavesNumber %d > %d", owner->Name(), count, (int)MAX_SLAVES);
        count = MAX_SLAVES;
    }
    for (int i = 0; i < count; i++) {
        Make_Slave(Nodes[i]);
        NodeCount++;
    }
    UpdateTimer.Set(10);
    Array.Add(this);
    RA2Log("m9.3: %s %ld slave manager: %d x %s, regen %d, reload %d", owner->Name(), owner->UniqueID,
           NodeCount, type != 0 ? type->ID : "-", regen, reload);
}

// ---- m9.4: save games ----

SlaveManagerClass::SlaveManagerClass(NoInitClass const &x) :
    AbstractClass(x),
    Owner(0),
    SlaveType(0),
    Count(0),
    RegenRate(0),
    ReloadRate(0),
    NodeCount(0),
    State(SLAVEMAN_READY),
    StateFrame(0)
{
    for (int i = 0; i < MAX_SLAVES; i++) {
        Nodes[i].Slave = 0;
        Nodes[i].State = SLAVE_DEAD;
        Nodes[i].Timer.Set(0);
    }
}

PERSIST_FACTORY(SlaveManagerClass, RTTI_SLAVEMANAGER);

// gamemd.exe 0x006B1170 / 0x006B1300 (the image part, AbstractClass's
// 0x00410380 / 0x00410320 first).
void SlaveManagerClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Owner);
    image.Ptr(0x28, SlaveType);
    image.I32(0x2C, Count);
    image.I32(0x30, RegenRate);
    image.I32(0x34, ReloadRate);
    if (!image.Loading)
        image.Put32(0x48, (unsigned)NodeCount);  // the node vector's count
    Persist_Timer(image, 0x50, UpdateTimer);
    image.I32(0x5C, State);
    image.I32(0x60, StateFrame);
}

bool SlaveManagerClass::Persist_Extra(PersistStream &stream)
{
    int count = NodeCount;
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        if (count < 0 || count > 0x100) {
            stream.Failed = true;
            return false;
        }
        if (count > MAX_SLAVES)
            Persist_Log("SlaveManager: %d nodes, the port keeps %d", count, (int)MAX_SLAVES);
    }
    for (int i = 0; i < count; i++) {
        SlaveNodeStruct scratch;
        SlaveNodeStruct &node = i < MAX_SLAVES ? Nodes[i] : scratch;
        stream.Ptr(node.Slave);
        stream.I32(node.State);
        stream.I32(node.Timer.StartFrame);
        stream.I32(node.Timer.Unused);
        stream.I32(node.Timer.TimeLeft);
        if (stream.Failed)
            return false;
    }
    if (stream.Loading)
        NodeCount = count < MAX_SLAVES ? count : MAX_SLAVES;
    return !stream.Failed;
}

void SlaveManagerClass::Persist_Loaded(void)
{
    Persist_Log("SlaveManager: owner %s %ld, %d slaves", Owner != 0 ? Owner->Name() : "-",
                Owner != 0 ? Owner->UniqueID : 0L, NodeCount);
}

// ---- end m9.4 ----

// gamemd.exe 0x006AF4A0
SlaveManagerClass::~SlaveManagerClass(void)
{
    for (int i = 0; i < NodeCount; i++)
        if (Nodes[i].Slave != 0 && Nodes[i].Slave->SlaveOwner == Owner)
            Nodes[i].Slave->SlaveOwner = 0;
    for (int i = 0; i < Array.Count(); i++) {
        if (Array[i] == this) {
            Array.Delete(i);
            break;
        }
    }
}

// gamemd.exe 0x006AF650
void SlaveManagerClass::Make_Slave(SlaveNodeStruct &node)
{
    node.Slave = 0;
    node.State = SLAVE_DEAD;
    if (SlaveType == 0 || Owner == 0 || Owner->House == 0)
        return;
    // InfantryTypeClass Create_One_Of (vtable +0x8C) with the master's
    // house: a new infantry, in limbo.
    InfantryClass *slave = new InfantryClass(SlaveType, Owner->House);
    node.Slave = slave;
    slave->SlaveOwner = Owner;
    node.State = SLAVE_READY;
    node.Timer.Set(0);
}

// gamemd.exe 0x006AF580
void SlaveManagerClass::Transfer(TechnoClass *to)
{
    if (Owner != 0)
        Owner->SlaveManager = 0;
    Owner = to;
    if (to->SlaveManager != 0) {
        // The new object's own slaves (a YAREFN's) go.
        to->SlaveManager->Free_Slaves(0, 0);
        delete to->SlaveManager;
    }
    to->SlaveManager = this;
    for (int i = NodeCount - 1; i >= 0; i--)
        if (Nodes[i].Slave != 0)
            Nodes[i].Slave->SlaveOwner = Owner;
}

// gamemd.exe 0x006AF5F0
void SlaveManagerClass::AI(void)
{
    if (UpdateTimer.Remaining() != 0)
        return;
    UpdateTimer.Set(10);
    if (Owner == 0)
        return;
    Read_Slave_Rules();
    int states[MAX_SLAVES];
    for (int i = 0; i < NodeCount; i++)
        states[i] = Nodes[i].State;
    int state = State;
    TechnoClass *owner = Owner;
    Slaves_AI();
    Master_AI();
    // Port: the state changes in the debug log (RA2_SLAVE_TRACE=1).
    static int trace = -1;
    if (trace < 0) {
        char const *v = RA2GetEnv("RA2_SLAVE_TRACE");
        trace = v != 0 && v[0] == '1';
    }
    if (!trace)
        return;
    if (State != state)
        RA2Log("m9.3: %s %ld master %d -> %d (frame %d)", owner->Name(), owner->UniqueID, state, State, Frame);
    for (int i = 0; i < NodeCount; i++) {
        if (Nodes[i].State == states[i])
            continue;
        InfantryClass *slave = Nodes[i].Slave;
        RA2Log("m9.3: %s %ld slave %d (%ld) %d -> %d at %d,%d (frame %d)", owner->Name(), owner->UniqueID, i,
               slave != 0 ? slave->UniqueID : -1L, states[i], Nodes[i].State,
               slave != 0 ? slave->Get_Cell().X : 0, slave != 0 ? slave->Get_Cell().Y : 0, Frame);
    }
}

CellStruct SlaveManagerClass::Dock_Cell(void) const
{
    CellStruct cell = Owner->Get_Cell();
    if (!Is_Building(Owner))
        return cell;
    int width, height;
    Foundation_Of(Owner, width, height);
    return Make_Cell(cell.X + width - 1, cell.Y + height / 2);
}

// gamemd.exe 0x006AF6C0
void SlaveManagerClass::Slaves_AI(void)
{
    for (int i = 0; i < NodeCount; i++) {
        SlaveNodeStruct &node = Nodes[i];
        InfantryClass *slave = node.Slave;
        if (slave == 0 && node.State != SLAVE_DEAD) {
            node.State = SLAVE_DEAD;
            node.Timer.Set(RegenRate);
        }
        switch (node.State) {
        case SLAVE_SCANNING: {
            CellStruct ore = Slave_Search_Tiberium(slave, SlaveRules.SlaveMinerSlaveScan >> 8);
            if (Is_Null(ore)) {
                // No ore: back to the master.
                slave->Set_Archive_Target(0);
                slave->Assign_Destination(Map[Dock_Cell()], true);
                slave->Queue_Mission(MISSION_MOVE, false);
                node.State = SLAVE_RETURNING;
            } else {
                slave->Assign_Destination(Map[ore], true);
                slave->Queue_Mission(MISSION_MOVE, false);
                node.State = SLAVE_MOVING;
            }
            break;
        }

        case SLAVE_MOVING:
            if (On_Tiberium(slave)) {
                Slave_Queue_Harvest(slave);
                node.State = SLAVE_HARVESTING;
            } else if (slave->NavCom == 0) {
                node.State = SLAVE_SCANNING;
            }
            break;

        case SLAVE_HARVESTING:
            if (Slave_Load(slave) == 1.0) {
                // Full: remember the ore and go home.
                slave->Set_Archive_Target(Map[slave->Get_Cell()]);
                slave->Assign_Destination(Map[Dock_Cell()], true);
                slave->Queue_Mission(MISSION_MOVE, false);
                node.State = SLAVE_RETURNING;
            } else if (!On_Tiberium(slave)) {
                // gamemd.exe 0x00522D20: Guard.
                slave->Queue_Mission(MISSION_GUARD, false);
                node.State = SLAVE_SCANNING;
            } else if (slave->Get_Mission() != MISSION_HARVEST) {
                // gamemd.exe 0x00522FC0
                node.State = SLAVE_SCANNING;
            }
            break;

        case SLAVE_RETURNING: {
            CellStruct dock = Dock_Cell();
            bool reroute = false;
            if (slave->NavCom != 0) {
                CellStruct to = Coord_Cell(slave->NavCom->Center_Coord());
                if (Cell_Length(to.X - dock.X, to.Y - dock.Y) > SlaveRules.ApproachTargetResetMultiplier)
                    reroute = true;
            }
            // Port: the port's infantry spots and paths do not enter a
            // building's foundation, so the walk into a building's dock
            // cell ends next to it: a slave next to the dock is home.
            CellStruct at = slave->Get_Cell();
            bool next_to = Is_Building(Owner) && abs(at.X - dock.X) <= 1 && abs(at.Y - dock.Y) <= 1;
            if ((Same_Cell(at, dock) && slave->NavCom == 0) || next_to) {
                Slave_Unload(slave);
                Limbo_Slave(slave);
                node.State = SLAVE_RELOADING;
                node.Timer.Set(ReloadRate);
            } else if (slave->NavCom == 0 || reroute) {
                slave->Assign_Destination(Map[dock], true);
                slave->Queue_Mission(MISSION_MOVE, false);
            }
            break;
        }

        case SLAVE_RELOADING:
            if (node.Timer.Expired()) {
                slave->Strength = slave->Type->Strength;
                node.State = SLAVE_READY;
            }
            break;

        case SLAVE_DEAD:
            if (node.Timer.Expired())
                Make_Slave(node);
            break;

        default:
            break;
        }
    }
}

// gamemd.exe 0x006AFD60
void SlaveManagerClass::Master_AI(void)
{
    switch (State) {
    case SLAVEMAN_READY:
        if (Is_Building(Owner) && Owner->Mission != MISSION_SELLING &&
            Owner->Mission != MISSION_CONSTRUCTION) {
            State = SLAVEMAN_DEPLOYED;
            StateFrame = 0x7FFFFFFF;
        }
        break;

    case SLAVEMAN_SCANNING: {
        if (Owner->What_Am_I() == RTTI_UNIT && static_cast<FootClass *>(Owner)->NavCom != 0) {
            State = SLAVEMAN_MOVING;
            StateFrame = 0x7FFFFFFF;
            return;
        }
        CellStruct ore = Slave_Search_Tiberium(Owner, SlaveRules.SlaveMinerLongScan >> 8);
        if (!Is_Null(ore)) {
            CellStruct spot = Deploy_Spot(ore);
            if (!Is_Null(spot)) {
                // Port: the spot is the archive too, so the computer's
                // Area Guard (the factory's exit order) keeps the miner
                // there instead of driving it back to its old archive.
                Owner->Set_Archive_Target(Map[spot]);
                Owner->Assign_Destination(Map[spot], true);
                Owner->Queue_Mission(MISSION_MOVE, false);
                State = SLAVEMAN_MOVING;
                StateFrame = 0x7FFFFFFF;
                RA2Log("m9.3: %s %ld drives to %d,%d for ore at %d,%d (frame %d)", Owner->Name(),
                       Owner->UniqueID, spot.X, spot.Y, ore.X, ore.Y, Frame);
                return;
            }
        }
        State = SLAVEMAN_READY;
        StateFrame = Frame;
        return;
    }

    case SLAVEMAN_MOVING:
        if (Owner->What_Am_I() == RTTI_UNIT) {
            UnitClass *unit = static_cast<UnitClass *>(Owner);
            if (unit->NavCom != 0)
                return;
            if (!unit->Try_To_Deploy()) {
                State = SLAVEMAN_DEPLOY_RETRY;
                UpdateTimer.Set(30);
                StateFrame = 0x7FFFFFFF;
                return;
            }
            // The unit may be gone already (deployed: the manager is the
            // building's now).
            State = SLAVEMAN_DEPLOYING;
            StateFrame = 0x7FFFFFFF;
            return;
        }
        State = SLAVEMAN_READY;
        StateFrame = Frame;
        return;

    case SLAVEMAN_DEPLOY_RETRY:
        if (Owner->What_Am_I() != RTTI_UNIT) {
            State = SLAVEMAN_READY;
            StateFrame = Frame;
            return;
        }
        if (static_cast<UnitClass *>(Owner)->Try_To_Deploy()) {
            State = SLAVEMAN_DEPLOYING;
            StateFrame = 0x7FFFFFFF;
            return;
        }
        State = SLAVEMAN_SCANNING;
        StateFrame = 0x7FFFFFFF;
        break;

    case SLAVEMAN_DEPLOYING:
        if (Is_Building(Owner) && static_cast<BuildingClass *>(Owner)->Build.BState != 0) {
            State = SLAVEMAN_DEPLOYED;
            StateFrame = 0x7FFFFFFF;
            return;
        }
        if (Owner->What_Am_I() == RTTI_UNIT) {
            UnitClass *unit = static_cast<UnitClass *>(Owner);
            if (!unit->IsDeploying && unit->Mission == MISSION_GUARD) {
                State = SLAVEMAN_MOVING;
                StateFrame = 0x7FFFFFFF;
                return;
            }
        }
        break;

    case SLAVEMAN_DEPLOYED:
        if (Owner->What_Am_I() == RTTI_UNIT) {
            State = SLAVEMAN_READY;
            StateFrame = Frame;
            return;
        }
        {
            // No ore within SlaveMinerShortScan=: the ore within
            // SlaveMinerLongScan= is worth the move when its deploy spot is
            // SlaveMinerScanCorrection= cells closer to it than the miner.
            CellStruct near = Slave_Search_Tiberium(Owner, SlaveRules.SlaveMinerShortScan >> 8);
            if (Is_Null(near)) {
                CellStruct far = Slave_Search_Tiberium(Owner, SlaveRules.SlaveMinerLongScan >> 8);
                if (!Is_Null(far)) {
                    CellStruct spot = Deploy_Spot(far);
                    CellStruct own = Owner->Get_Cell();
                    int spot_far = Cell_Length(far.X - spot.X, far.Y - spot.Y);
                    int own_far = Cell_Length(own.X - far.X, own.Y - far.Y);
                    if (!Is_Null(spot) && (SlaveRules.SlaveMinerScanCorrection >> 8) + spot_far < own_far &&
                        Undeploy(spot)) {
                        RA2Log("m9.3: ore at %d,%d: the deploy spot %d,%d is %d cells from it, the miner %d",
                               far.X, far.Y, spot.X, spot.Y, spot_far, own_far);
                        State = SLAVEMAN_UNDEPLOYING;
                        StateFrame = 0x7FFFFFFF;
                    }
                }
            }
        }
        if (State != SLAVEMAN_UNDEPLOYING && Owner != 0)
            Launch_Slaves();
        break;

    case SLAVEMAN_UNDEPLOYING:
        if (Owner->What_Am_I() != RTTI_UNIT)
            return;
        Stop_Slaves();
        State = SLAVEMAN_SCANNING;
        StateFrame = 0x7FFFFFFF;
        break;

    default:
        break;
    }
}

// gamemd.exe 0x00449C30 (BuildingClass Mission_Selling, YR vtable +0x248)
// for a building with UndeploysInto= (Master_AI's undeploy: +0x4F8 set,
// the archive target, Queue_Mission(SELLING)): status 2 makes the unit
// (0x007353C0) on the building's place, the strength in proportion, the
// slave manager handed over (0x006AF580) and the unit sent to its
// archive target. Port: the port's buildings have no UndeploysInto= and
// no undeploy, so the master does it here at once (no build-down anim,
// no undeploy sound): the building leaves (Combat_Remove), the
// DeploysInto= unit of its type comes out where the deploying unit stood
// (one in from the top left, Unit.cpp Try_To_Deploy) and drives to `to`.
bool SlaveManagerClass::Undeploy(CellStruct const &to)
{
    if (!Is_Building(Owner) || Owner->House == 0)
        return false;
    BuildingClass *building = static_cast<BuildingClass *>(Owner);
    UnitTypeClass *utype = Undeploy_Type(building->Type);
    if (utype == 0)
        return false;
    CellStruct cell = building->Get_Cell();
    cell.X += 1;
    cell.Y += 1;
    double ratio = building->Health_Ratio();
    bool selected = building->IsSelected;
    UnitClass *unit = new UnitClass(utype, building->House);
    Combat_Remove(building);
    if (!unit->Unlimbo(Cell_Coord(cell), 0)) {
        // The place is taken after all: the building stays gone (the exe
        // gives the house the building's value then, 0x004F9950).
        RA2Log("m9.3: %s %ld cannot undeploy at %d,%d (frame %d)", building->Name(), building->UniqueID, cell.X,
               cell.Y, Frame);
        delete unit;
        Free_Slaves(0, building->House);
        return false;
    }
    int strength = Ftol_Int(ratio * (double)utype->Strength);
    unit->Strength = strength > 1 ? strength : 1;
    if (selected)
        unit->Select();
    RA2Log("m9.3: %s %ld undeploys into %s %ld at %d,%d for %d,%d (frame %d)", building->Name(),
           building->UniqueID, unit->Name(), unit->UniqueID, cell.X, cell.Y, to.X, to.Y, Frame);
    Transfer(unit);
    unit->Set_Archive_Target(Map[to]);  // the exe's archive target (0x0070C610)
    unit->Assign_Destination(Map[to], true);
    unit->Queue_Mission(MISSION_MOVE, false);
    return true;
}

// gamemd.exe 0x006B0300
CellStruct SlaveManagerClass::Deploy_Spot(CellStruct const &ore) const
{
    int width, height;
    Foundation_Of(Owner, width, height);
    // The unit's movement (a deployed miner's: its UndeploysInto= unit's).
    TechnoTypeClass const *type = Owner->Techno_Type_Class();
    if (Is_Building(Owner))
        type = Undeploy_Type(static_cast<BuildingClass *>(Owner)->Type);
    int speed = type != 0 ? type->SpeedType : 0;
    if (speed == 4)  // Winged
        speed = 1;
    int mzone = type != 0 ? type->MovementZone : -1;
    CellStruct own = Owner->Get_Cell();
    int zone = mzone == -1 ? -1 : (int)Map_Movement_Zone_Type(own, mzone, false);
    CellStruct spot = Map_Nearby_Location(ore, speed, zone, mzone, false, width, height, false, false, false,
                                          false, Make_Cell(0, 0), false);
    if (Is_Null(spot))
        return spot;
    // The exe adds one for sides over 2; the port's Try_To_Deploy puts
    // the building's top left one up and left of the unit (Unit.cpp), so
    // the unit stands one in from the block's top left here.
    if (width > 1)
        spot.X += 1;
    if (height > 1)
        spot.Y += 1;
    return spot;
}

// gamemd.exe 0x006B0490
void SlaveManagerClass::Stop_Slaves(void)
{
    for (int i = NodeCount - 1; i >= 0; i--)
        if (Nodes[i].State != SLAVE_DEAD && Nodes[i].Slave != 0)
            Stop_Techno(Nodes[i].Slave);
}

// gamemd.exe 0x006B04C0
void SlaveManagerClass::Launch_Slaves(void)
{
    for (int i = NodeCount - 1; i >= 0; i--) {
        SlaveNodeStruct &node = Nodes[i];
        if (node.State != SLAVE_READY || node.Slave == 0)
            continue;
        CellStruct dock = Dock_Cell();
        if (Is_Null(dock))
            continue;
        CoordStruct at = Map[dock]->Center_Coord();
        if (!node.Slave->Unlimbo(at, 0)) {
            // Port: the port's infantry spots refuse a building's cell
            // (Infantry.cpp Find_Infantry_Spot; 0x004764B0's traversable
            // buildings are not ported): the slave comes out on the
            // nearest free cell instead.
            InfantryTypeClass const *type = node.Slave->Type;
            int mzone = type != 0 ? type->MovementZone : -1;
            int zone = mzone == -1 ? -1 : (int)Map_Movement_Zone_Type(dock, mzone, false);
            CellStruct near = Map_Nearby_Location(dock, type != 0 ? type->SpeedType : 0, zone, mzone, false, 1, 1,
                                                  false, false, false, false, Make_Cell(0, 0), false);
            if (Is_Null(near) || !node.Slave->Unlimbo(Map[near]->Center_Coord(), 0))
                continue;
        }
        node.Slave->Scatter(Owner->Center_Coord(), true, true);
        node.State = SLAVE_SCANNING;
    }
}

// gamemd.exe 0x006B0880
bool SlaveManagerClass::Is_Dock_Cell(InfantryClass const *slave, CellClass const *cell) const
{
    if (Owner == 0 || cell == 0)
        return false;
    CellStruct dock = Dock_Cell();
    CellClass *north = 0;
    if (Is_Building(Owner)) {
        // The cell above the dock counts too when it is the master's.
        CellClass *above = Map[Make_Cell(dock.X, dock.Y - 1)];
        if (above != 0 && above->Find_Object(RTTI_BUILDING) == Owner)
            north = above;
    }
    if (cell != Map[dock] && (north == 0 || cell != north))
        return false;
    for (int i = NodeCount - 1; i >= 0; i--)
        if (Nodes[i].Slave == slave)
            return slave != 0;
    return false;
}

// gamemd.exe 0x006B0A20
void SlaveManagerClass::Lost_Slave(TechnoClass *slave)
{
    for (int i = NodeCount - 1; i >= 0; i--) {
        SlaveNodeStruct &node = Nodes[i];
        if ((TechnoClass *)node.Slave != slave)
            continue;
        if (node.Slave != 0)
            node.Slave->SlaveOwner = 0;
        node.Slave = 0;
        node.State = SLAVE_DEAD;
        node.Timer.Set(RegenRate);
        return;
    }
}

// gamemd.exe 0x006B0AE0
void SlaveManagerClass::Free_Slaves(TechnoClass *killer, HouseClass *house)
{
    if (Owner == 0)
        return;
    HouseClass *neutral = 0;
    int civilian = SideClass::Find_Index("Civilian");
    for (int i = 0; i < Houses.Count(); i++) {
        if (Houses[i]->Type != 0 && Houses[i]->Type->Side == civilian) {
            neutral = Houses[i];
            break;
        }
    }
    InfantryClass *first = 0;
    for (int i = NodeCount - 1; i >= 0; i--) {
        SlaveNodeStruct &node = Nodes[i];
        InfantryClass *slave = node.Slave;
        if (slave == 0)
            continue;
        slave->SlaveOwner = 0;
        node.Slave = 0;
        node.State = SLAVE_DEAD;
        if (slave->IsInLimbo) {
            // In the master: gone with it.
            Combat_Remove(slave);
            continue;
        }
        HouseClass *to = killer != 0 ? killer->House : (house != 0 ? house : neutral);
        if (to == 0) {
            int damage = slave->Strength;
            slave->Take_Damage(damage, 0, Rule.C4Warhead, 0, false, false);
            continue;
        }
        slave->Set_Owner(to, true);
        Stop_Techno(slave);
        if (first == 0)
            first = slave;
    }
    if (first != 0 && SlaveRules.SlavesFreeSound != -1)
        VocClass::Play_At(SlaveRules.SlavesFreeSound, first->Center_Coord());
    if (first != 0)
        RA2Log("m9.3: %s %ld frees its slaves to %s (frame %d)", Owner->Name(), Owner->UniqueID,
               first->House != 0 && first->House->Type != 0 ? first->House->Type->ID : "-", Frame);
    Owner = 0;
}

// gamemd.exe 0x006B0C80
void SlaveManagerClass::Reset(void)
{
    State = SLAVEMAN_READY;
    StateFrame = Frame;
    Stop_Slaves();
}

// gamemd.exe 0x006B0CC0
void SlaveManagerClass::Resume(void)
{
    if (State != SLAVEMAN_READY)
        return;
    State = SLAVEMAN_SCANNING;
    StateFrame = 0x7FFFFFFF;
    Stop_Slaves();
}

// gamemd.exe 0x006B0D60 / 0x006B0D10
void SlaveManagerClass::Deploying(void)
{
    if (State != SLAVEMAN_READY)
        return;
    State = SLAVEMAN_DEPLOYING;
    StateFrame = 0x7FFFFFFF;
    Stop_Slaves();
}

// gamemd.exe 0x006B0DB0
void SlaveManagerClass::Harvest_Order(void)
{
    if (Owner == 0)
        return;
    if (Owner->What_Am_I() == RTTI_UNIT) {
        FootClass *foot = static_cast<FootClass *>(Owner);
        if (foot->NavCom != 0) {
            CellStruct ore = Coord_Cell(foot->NavCom->Center_Coord());
            CellStruct spot = Deploy_Spot(ore);
            if (Is_Null(spot)) {
                State = SLAVEMAN_READY;
                StateFrame = Frame;
                Owner->Queue_Mission(MISSION_GUARD, false);
                return;
            }
            Owner->Set_Archive_Target(Map[spot]);  // port, as in Master_AI
            Owner->Assign_Destination(Map[spot], true);
            Owner->Queue_Mission(MISSION_MOVE, false);
            State = SLAVEMAN_MOVING;
            StateFrame = 0x7FFFFFFF;
            Stop_Slaves();
            return;
        }
    }
    // A deployed miner with an archive target moves (undeploys) there:
    // not ported (no undeploy), so it stays like the rest.
    Owner->Queue_Mission(MISSION_GUARD, false);
    State = SLAVEMAN_READY;
    StateFrame = Frame;
}

// gamemd.exe 0x006B1020
bool SlaveManagerClass::Should_Wake(void) const
{
    if (Owner == 0 || State != SLAVEMAN_READY)
        return false;
    if (Owner->House != 0 && !Owner->House->IsHuman)
        return true;
    if (On_Tiberium(Owner))
        return true;
    if (SlaveRules.SlaveMinerKickFrameDelay + StateFrame < Frame) {
        CellStruct ore = Slave_Search_Tiberium(Owner, SlaveRules.SlaveMinerShortScan >> 8);
        if (!Is_Null(ore))
            return true;
    }
    return false;
}

// gamemd.exe 0x00522E70 (InfantryClass vtable +0x224, Mission_Harvest:
// the slave's shovel on the ore; one bale per HarvestRate= frames).
int InfantryClass::Mission_Harvest(void)
{
    if (Type == 0 || Type->Storage == 0 || !On_Tiberium(this) || Slave_Load(this) == 1.0) {
        Do_Action(0);
        Queue_Mission(MISSION_GUARD, false);
        return 1;
    }
    // The Shovel sequence (DoType 0x26) is beyond the port's DoType list:
    // Do_Action refuses it, the slave stands.
    Do_Action(0x26);
    CellClass *cell = Map[Get_Cell()];
    int index = cell->Tiberium_Type();
    float room = (float)Type->Storage - (float)Storage_Total();
    int amount = room > 1.0f ? 1 : Ftol_Int(room);
    int taken = cell->Reduce_Tiberium(amount);
    if (taken > 0)
        Storage_Add((float)taken, index);
    return Type->HarvestRate;
}

#endif  // RA2_YURI
