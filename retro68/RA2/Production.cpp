// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Production, buildings and the economy (Production.h): the rules values,
// the techno type virtuals production needs, the production events, the
// factories' and houses' part of LogicClass::AI, the player's sidebar
// clicks and building placement, and the port's production test
// (RA2_PROD_TEST).

#include "Production.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Aircraft.h"
#include "Building.h"
#include "Ccini.h"
#include "Combat.h"
#include "Event.h"
#include "Externs.h"
#include "Factory.h"
#include "House.h"
#include "Infantry.h"
#include "Logic.h"
#include "Map.h"
#include "Mouse.h"
#include "Queue.h"
#include "Rules.h"
#include "Target.h"
#include "Type.h"
#include "Unit.h"
#include "Wwmous.h"
// m5.8: the placement grid
#include "Display.h"
#include "Mixfile.h"
#include "Convert.h"
#include "Dsurface.h"
#include "Shape.h"
#include "Theater.h"
#include "Tactical.h"
#include "ra2_platform.h"

ProductionRulesStruct ProductionRules = {
    0.7, 0.5f, 0.8f, 1.0f, 0.8f, 3.0, false, 29, 0.5, 0.15, 8, 0.016, 5,
    {TypeList<int>(), TypeList<int>(), TypeList<int>(), TypeList<int>(), TypeList<int>(),
     TypeList<int>()}};

namespace {

CCINIClass *ProductionRulesIni = 0;

// A comma list of building names into heap indices.
void Read_Building_List(CCINIClass &ini, char const *entry, TypeList<int> &list)
{
    list.Clear();
    char buffer[0x200];
    if (ini.Get_String("General", entry, "", buffer, sizeof(buffer)) == 0)
        return;
    for (char *name = strtok(buffer, ", \t"); name != 0; name = strtok(0, ", \t")) {
        int index = BuildingTypeClass::Find_Index(name);
        if (index != -1)
            list.Add(index);
    }
}

}  // namespace

// RulesClass::General (0x00647F40) parts, once per rules file.
void Read_Production_Rules(void)
{
    static int ProductionRulesIniGen = -1;  // campaign pass 2: the rules caches (Externs.h)
    if (RuleINI == 0 || (ProductionRulesIni == RuleINI && ProductionRulesIniGen == RulesGeneration))
        return;
    ProductionRulesIni = RuleINI;
    ProductionRulesIniGen = RulesGeneration;
    CCINIClass &ini = *RuleINI;
    ProductionRulesStruct &r = ProductionRules;
    // BuildSpeed: read as a float (0x00647F40 stores the float into the
    // double at +0x13B0).
    r.BuildSpeed = (double)(float)ini.Get_Double("General", "BuildSpeed", r.BuildSpeed);
    r.MinLowPowerProductionSpeed =
        (float)ini.Get_Double("General", "MinLowPowerProductionSpeed", r.MinLowPowerProductionSpeed);
    r.MaxLowPowerProductionSpeed =
        (float)ini.Get_Double("General", "MaxLowPowerProductionSpeed", r.MaxLowPowerProductionSpeed);
    r.LowPowerPenaltyModifier =
        (float)ini.Get_Double("General", "LowPowerPenaltyModifier", r.LowPowerPenaltyModifier);
    r.MultipleFactory = (float)ini.Get_Double("General", "MultipleFactory", r.MultipleFactory);
    r.WallBuildSpeedCoefficient =
        ini.Get_Double("General", "WallBuildSpeedCoefficient", r.WallBuildSpeedCoefficient);
    r.SeparateAircraft = ini.Get_Bool("General", "SeparateAircraft", r.SeparateAircraft);
    r.MaximumQueuedObjects = ini.Get_Int("General", "MaximumQueuedObjects", r.MaximumQueuedObjects);
    r.RefundPercent = ini.Get_Double("General", "RefundPercent", r.RefundPercent);
    r.RepairPercent = ini.Get_Double("General", "RepairPercent", r.RepairPercent);
    r.RepairStep = ini.Get_Int("General", "RepairStep", r.RepairStep);
    r.RepairRate = ini.Get_Double("General", "RepairRate", r.RepairRate);
    r.GrowthRate = ini.Get_Int("General", "GrowthRate", r.GrowthRate);
    static char const *const groups[6] = {"PrerequisitePower", "PrerequisiteFactory",
                                          "PrerequisiteBarracks", "PrerequisiteRadar",
                                          "PrerequisiteTech", "PrerequisiteProc"};
    for (int i = 0; i < 6; i++)
        Read_Building_List(ini, groups[i], r.PrerequisiteGroup[i]);
    RA2Log("m5.4: production rules: BuildSpeed %.4f, MultipleFactory %.2f, low power %.2f..%.2f "
           "x%.2f, queue %d, refund %.2f",
           r.BuildSpeed, (double)r.MultipleFactory, (double)r.MinLowPowerProductionSpeed,
           (double)r.MaxLowPowerProductionSpeed, (double)r.LowPowerPenaltyModifier,
           r.MaximumQueuedObjects, r.RefundPercent);
}

int Production_Frame(void)
{
    return Frame;
}

// game.exe 0x00453EB0
int Timer_Time_Left(int start, int length)
{
    if (start == -1)
        return length;
    int passed = Frame - start;
    if (passed < length)
        return length - passed;
    return 0;
}

/*
 * The techno types.
 */

// game.exe 0x00482C00
TechnoTypeClass *Techno_Type_Of(int rtti, int id)
{
    switch (rtti) {
    case RTTI_BUILDING:
    case RTTI_BUILDINGTYPE:
        return id >= 0 && id < BuildingTypeClass::Array.Count() ? BuildingTypeClass::Array[id] : 0;
    case RTTI_UNIT:
    case RTTI_UNITTYPE:
        return id >= 0 && id < UnitTypeClass::Array.Count() ? UnitTypeClass::Array[id] : 0;
    case RTTI_INFANTRY:
    case RTTI_INFANTRYTYPE:
        return id >= 0 && id < InfantryTypeClass::Array.Count() ? InfantryTypeClass::Array[id] : 0;
    case RTTI_AIRCRAFT:
    case RTTI_AIRCRAFTTYPE:
        return id >= 0 && id < AircraftTypeClass::Array.Count() ? AircraftTypeClass::Array[id] : 0;
    default:
        return 0;
    }
}

int Techno_Type_Index(TechnoTypeClass const *type)
{
    if (type == 0)
        return -1;
    switch (type->What_Am_I()) {
    case RTTI_BUILDINGTYPE:
        return ((BuildingTypeClass const *)type)->ArrayIndex;
    case RTTI_UNITTYPE:
        return ((UnitTypeClass const *)type)->ArrayIndex;
    case RTTI_INFANTRYTYPE:
        return ((InfantryTypeClass const *)type)->ArrayIndex;
    case RTTI_AIRCRAFTTYPE:
        return ((AircraftTypeClass const *)type)->ArrayIndex;
    default:
        return -1;
    }
}

// vtable +0x8C
TechnoClass *Type_Create_One_Of(TechnoTypeClass const *type, HouseClass *house)
{
    TechnoTypeClass *t = const_cast<TechnoTypeClass *>(type);
    switch (type->What_Am_I()) {
    case RTTI_BUILDINGTYPE:
        return new BuildingClass((BuildingTypeClass *)t, house);
    case RTTI_UNITTYPE:
        return new UnitClass((UnitTypeClass *)t, house);
    case RTTI_INFANTRYTYPE:
        return new InfantryClass((InfantryTypeClass *)t, house);
    case RTTI_AIRCRAFTTYPE:
        return new AircraftClass((AircraftTypeClass *)t, house);
    default:
        return 0;
    }
}

namespace {

// The refinery's harvester share (0x004589F0/0x00458A70): the type is
// the first harvester's first dock and SeparateAircraft is off.
bool Has_Harvester_Share(TechnoTypeClass const *type)
{
    if (Rule.HarvesterUnit.Count() < 2 || ProductionRules.SeparateAircraft)
        return false;
    UnitTypeClass const *harvester = Rule.HarvesterUnit[0];
    return harvester != 0 && harvester->Dock.Count() > 0 && harvester->Dock[0] == type;
}

}  // namespace

// vtable +0xAC (TechnoType 0x006DACE0: Cost; building 0x004589F0)
int Type_Raw_Cost(TechnoTypeClass const *type)
{
    int cost = type->Cost;
    if (type->What_Am_I() != RTTI_BUILDINGTYPE)
        return cost;
    if (Has_Harvester_Share(type))
        cost -= (Type_Raw_Cost(Rule.HarvesterUnit[1]) + Type_Raw_Cost(Rule.HarvesterUnit[0])) / 2;
    UnitTypeClass const *free = ((BuildingTypeClass const *)type)->FreeUnit;
    if (free != 0)
        cost -= Type_Raw_Cost(free);
    return cost > 0 ? cost : 0;
}

// vtable +0x84 (TechnoType 0x006DAD30; building 0x00458A70)
int Type_Cost_Of(TechnoTypeClass const *type, HouseClass const *house)
{
    int raw = Type_Raw_Cost(type);
    int cost = house != 0 ? Ftol_Int((double)raw * (double)house->Cost_Multiplier(type)) : raw;
    if (type->What_Am_I() != RTTI_BUILDINGTYPE)
        return cost;
    if (Has_Harvester_Share(type))
        cost += (Type_Cost_Of(Rule.HarvesterUnit[1], house) + Type_Cost_Of(Rule.HarvesterUnit[0], house)) / 2;
    UnitTypeClass const *free = ((BuildingTypeClass const *)type)->FreeUnit;
    if (free != 0)
        cost += Type_Cost_Of(free, house);
    return cost > 0 ? cost : 0;
}

// game.exe 0x006DAD10
int Type_Build_Time(TechnoTypeClass const *type)
{
    return Ftol_Int((double)type->Cost * ProductionRules.BuildSpeed * 0.9);
}

// game.exe 0x006C22A0
int Techno_Time_To_Build(TechnoClass const *techno)
{
    TechnoTypeClass const *type = techno->Techno_Type_Class();
    HouseClass const *house = techno->House;
    if (type == 0 || house == 0)
        return 0;
    ProductionRulesStruct const &r = ProductionRules;
    int time = Type_Build_Time(type);
    time = Ftol_Int((double)house->Build_Time_Multiplier(type) * (double)time);
    float power = (float)house->Power_Fraction();
    double f = 1.0 - (1.0 - (double)power) * (double)r.LowPowerPenaltyModifier;
    if (!(f > (double)r.MinLowPowerProductionSpeed))
        f = r.MinLowPowerProductionSpeed;
    if (power < 1.0f && !(f < (double)r.MaxLowPowerProductionSpeed))
        f = r.MaxLowPowerProductionSpeed;
    if (f == 0.0)
        f = 0.01f;
    time = Ftol_Int((double)time / f);
    int rtti = type->What_Am_I();
    bool naval = rtti == RTTI_UNITTYPE && type->Naval;
    if (r.MultipleFactory > 0.0f) {
        int count = house->Factory_Count(rtti, naval);
        for (int i = 1; i < count; i++)
            time = Ftol_Int((double)time * (double)r.MultipleFactory);
    }
    if (rtti == RTTI_BUILDINGTYPE && ((BuildingTypeClass const *)type)->Wall)
        time = Ftol_Int((double)time * r.WallBuildSpeedCoefficient);
    return time;
}

/*
 * The events.
 */

namespace {

void Queue_Production_Event(HouseClass *house, EventType kind, int rtti, int id, bool naval,
                            CellStruct const *cell)
{
    if (house == 0)
        return;
    EventClass event(house->ArrayIndex, kind);
    event.Put_Long(EventClass::OFS_RTTI, rtti);
    event.Put_Long(EventClass::OFS_HEAPID, id);
    event.Put_Long(EventClass::OFS_ISNAVAL, naval ? 1 : 0);
    if (cell != 0) {
        event.Put_Short(EventClass::OFS_CELL, cell->X);
        event.Put_Short(EventClass::OFS_CELL + 2, cell->Y);
    }
    if (!Queue_Out_Event(event))
        RA2Log("m5.4: the event list is full");
}

}  // namespace

void Event_Produce(HouseClass *house, int rtti, int id, bool naval)
{
    Queue_Production_Event(house, EVENT_PRODUCE, rtti, id, naval, 0);
}

void Event_Suspend(HouseClass *house, int rtti, int id, bool naval)
{
    Queue_Production_Event(house, EVENT_SUSPEND, rtti, id, naval, 0);
}

void Event_Abandon(HouseClass *house, int rtti, int id, bool naval)
{
    Queue_Production_Event(house, EVENT_ABANDON, rtti, id, naval, 0);
}

void Event_Place(HouseClass *house, int rtti, CellStruct const &cell, bool naval)
{
    Queue_Production_Event(house, EVENT_PLACE, rtti, -1, naval, &cell);
}

void Event_Sell(BuildingClass *building)
{
    if (building == 0 || building->House == 0)
        return;
    EventClass event(building->House->ArrayIndex, EVENT_SELL, TargetClass(building));
    Queue_Out_Event(event);
}

void Event_Repair(BuildingClass *building)
{
    if (building == 0 || building->House == 0)
        return;
    EventClass event(building->House->ArrayIndex, EVENT_REPAIR, TargetClass(building));
    Queue_Out_Event(event);
}

/*
 * Placement.
 */

// The placement check (DisplayClass::Passes_Proximity_Check and the
// foundation test of the placement cursor; port, inferred from the rules:
// every foundation cell free and buildable, and a cell within Adjacent=
// cells of one of the house's BaseNormal buildings).
bool Building_Can_Place(BuildingClass const *building, CellStruct const &cell)
{
    if (building == 0 || building->Type == 0)
        return false;
    if (const_cast<BuildingClass *>(building)->Can_Enter_Cell(Map[cell]) != MOVE_OK)
        return false;
    int width;
    int height;
    Foundation_Size(building->Type->Foundation, width, height);
    int adjacent = building->Type->Adjacent;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House != building->House || b->IsInLimbo || b->Type == 0 || !b->Type->BaseNormal)
            continue;
        int bw;
        int bh;
        Foundation_Size(b->Type->Foundation, bw, bh);
        CellStruct bc = b->Get_Cell();
        int gapx = cell.X > bc.X + bw - 1 ? cell.X - (bc.X + bw - 1)
                                          : (bc.X > cell.X + width - 1 ? bc.X - (cell.X + width - 1) : 0);
        int gapy = cell.Y > bc.Y + bh - 1 ? cell.Y - (bc.Y + bh - 1)
                                          : (bc.Y > cell.Y + height - 1 ? bc.Y - (cell.Y + height - 1) : 0);
        if (gapx <= adjacent + 1 && gapy <= adjacent + 1)
            return true;
    }
    return false;
}

bool Building_Type_Fits(BuildingTypeClass const *type, CellStruct const &cell)
{
    if (type == 0)
        return false;
    int width;
    int height;
    Foundation_Size(type->Foundation, width, height);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            CellClass *ptr = Map[Make_Cell(cell.X + x, cell.Y + y)];
            if (ptr == 0 || ptr->OccupierPtr != 0)
                return false;
        }
    }
    return true;
}

namespace {

BuildingClass *Pending_Building(HouseClass *house)
{
    if (house == 0)
        return 0;
    FactoryClass *factories[2] = {house->Production.BuildingFactory, house->Production.DefenseFactory};
    for (int i = 0; i < 2; i++)
        if (factories[i] != 0 && factories[i]->Is_Done() && factories[i]->Object != 0 &&
            factories[i]->Object->What_Am_I() == RTTI_BUILDING)
            return (BuildingClass *)factories[i]->Object;
    return 0;
}

}  // namespace

bool Production_Mouse_Key(unsigned key, int x, int y)
{
    bool release = (key & 0x800) != 0;
    unsigned low = key & 0xFF;
    bool in_sidebar = x >= TacticalRect.X + TacticalRect.Width;
    if (in_sidebar) {
        if (!release && (low == VK_LBUTTON || low == VK_RBUTTON))
            Map.Production_Click(x, y, low == VK_RBUTTON);
        return true;
    }
    if (PlayerPtr != 0 && PlayerPtr->Production.PendingType != -1 && low == VK_RBUTTON && !release) {
        PlayerPtr->Production.PendingType = -1;
        RA2Log("m5.4: placement cancelled");
        return true;
    }
    return false;
}

bool Production_Place_Click(CellStruct const &cell)
{
    if (PlayerPtr == 0 || PlayerPtr->Production.PendingType == -1)
        return false;
    BuildingClass *building = Pending_Building(PlayerPtr);
    if (building == 0) {
        PlayerPtr->Production.PendingType = -1;
        return false;
    }
    if (!Building_Can_Place(building, cell)) {
        RA2Log("m5.4: %s cannot go to %d,%d", building->Name(), cell.X, cell.Y);
        return true;
    }
    Event_Place(PlayerPtr, RTTI_BUILDING, cell, false);
    return true;
}

// ---- m5.8: the placement grid ----

// 0x008323C4 (Shapebtn's NormalDrawer): Init_Game (0x00511B53..
// 0x00511BF8) makes it from PALETTE.PAL (6-bit components << 2) over the
// theater palette with 53 shades. Port: that part of Init_Game is not
// ported and NormalDrawer stays 0 (the shell's buttons start with it), so
// the in-game users (the placement grid, the health bars) share this one,
// made on first use.
ConvertClass *Palette_Drawer(void)
{
    static ConvertClass *drawer = 0;
    static bool tried = false;
    if (drawer != 0 || tried)
        return drawer;
    tried = true;
    unsigned char const *data = (unsigned char const *)MixFileClass::Retrieve("PALETTE.PAL");
    if (data == 0) {
        RA2Log("PALETTE.PAL not found");
        return 0;
    }
    unsigned char palette[768];
    for (int i = 0; i < 768; i++)
        palette[i] = (unsigned char)(data[i] << 2);
    drawer = new ConvertClass(palette, TheaterPalette, PrimarySurface, 0x35, false);
    return drawer;
}

namespace {

SHPStruct const *PlaceShape = 0;  // 0x00852614 PLACE.SHP (loaded at 0x00498B70)
bool PlaceShapeLoaded = false;

// The per-cell part of game.exe 0x00473F20 (CellClass, inferred name
// Draw_Place). Port (inferred): a foundation cell is free when it is on
// the map, holds no object and its land is buildable; the exe's tests of
// the cell's objects (0x00471660, 0x004718B0) are not ported one to one.
bool Place_Cell_Free(CellStruct const &cell)
{
    if (!Map.Coordinates_Legal(cell))
        return false;
    CellClass *ptr = Map[cell];
    if (ptr == 0 || ptr->OccupierPtr != 0)
        return false;
    switch (ptr->LandType) {
    case LAND_WATER:
    case LAND_ROCK:
    case LAND_WALL:
    case LAND_TIBERIUM:
    case LAND_BEACH:
    case LAND_TUNNEL:
        return false;
    default:
        return true;
    }
}

}  // namespace

// game.exe 0x006A5670 (inferred name Draw_Placement_Grid; called from
// 0x006A45A0 before the object layers with 0). PLACE.SHP over every cell
// of the pending building's foundation at the cursor cell: frame 0 (red)
// for a blocked cell, frame 2 + the cell's slope for a free one, the cell
// centre lifted 15 pixels a level. Not ported: the ghost image of the
// building (0x00833680, Rules +0x13 0x00A40D13), the second cell list
// (cell flag 4, frame 1) and the Z-buffer flags.
void Draw_Placement_Grid(void)
{
    if (PlayerPtr == 0 || PlayerPtr->Production.PendingType == -1 || TacticalMap == 0 || WWMouse == 0)
        return;
    BuildingClass *building = Pending_Building(PlayerPtr);
    if (building == 0 || building->Type == 0)
        return;
    if (!PlaceShapeLoaded) {
        PlaceShapeLoaded = true;
        PlaceShape = (SHPStruct const *)MixFileClass::Retrieve("PLACE.SHP");
        if (PlaceShape == 0)
            RA2Log("m5.8: PLACE.SHP not found");
    }
    ConvertClass *PlaceDrawer = Palette_Drawer();
    if (PlaceShape == 0 || PlaceDrawer == 0)
        return;
    Point2D mouse = WWMouse->Get_Mouse_XY();
    Point2D client = {mouse.X - TacticalRect.X, mouse.Y - TacticalRect.Y};
    if (client.X < 0 || client.Y < 0 || client.X >= TacticalRect.Width || client.Y >= TacticalRect.Height)
        return;
    CellStruct origin = Click_Cell(client);
    bool proximity = Building_Can_Place(building, origin);
    int width;
    int height;
    Foundation_Size(building->Type->Foundation, width, height);
    int frames = SHP_Get_Frame_Count(PlaceShape);
    for (int x = 0; x < width; x++) {
        for (int y = 0; y < height; y++) {
            CellStruct cell = Make_Cell(origin.X + x, origin.Y + y);
            if (!Map.Coordinates_Legal(cell))
                continue;
            CellClass *ptr = Map[cell];
            CoordStruct center = {cell.X * 256 + 0x80, cell.Y * 256 + 0x80, 0};
            Point2D point = TacticalClass::Coords_To_Screen(center);
            point.X -= TacticalMap->TacPos.X;
            point.Y -= TacticalMap->TacPos.Y + 1 + 15 * ptr->Level;
            int frame = proximity && Place_Cell_Free(cell) ? ptr->SlopeIndex + 2 : 0;
            if (frame >= frames)
                frame = 0;
            CC_Draw_Shape(TempSurface, PlaceDrawer, PlaceShape, frame, point, TacticalRect,
                          SHAPE_CENTER | SHAPE_0x400);
        }
    }
}

/*
 * LogicClass::AI's factories and the houses' production.
 */

namespace {

// RA2_PROD_TEST=build: the player's base by script (port only; the
// numbers for the reference comparison).
int TestMode = -1;
int TestStep = 0;
int TestWait = 0;
bool TestEconomy = false;  // m5.8: RA2_PROD_TEST=economy

bool Test_Active(void)
{
    if (TestMode < 0) {
        char const *value = RA2GetEnv("RA2_PROD_TEST");
        TestMode = value != 0 && value[0] != 0 && strcmp(value, "0") != 0 ? 1 : 0;
        TestEconomy = TestMode == 1 && strcmp(value, "economy") == 0;  // m5.8
    }
    return TestMode == 1;
}

// The player's first buildable type of the kind `want` picks.
TechnoTypeClass *Test_Pick(int rtti, bool (*want)(TechnoTypeClass const *))
{
    int count = rtti == RTTI_BUILDINGTYPE ? BuildingTypeClass::Array.Count()
              : rtti == RTTI_INFANTRYTYPE ? InfantryTypeClass::Array.Count()
                                          : UnitTypeClass::Array.Count();
    for (int id = 0; id < count; id++) {
        TechnoTypeClass *type = Techno_Type_Of(rtti, id);
        if (type == 0 || !want(type))
            continue;
        if (PlayerPtr->Can_Build(type, false, true) == 1 && PlayerPtr->Who_Can_Build(type, true, true) != 0)
            return type;
    }
    return 0;
}

bool Is_Power(TechnoTypeClass const *t) { return ((BuildingTypeClass const *)t)->Power > 0 && ((BuildingTypeClass const *)t)->BuildCat != 5; }
bool Is_Barracks(TechnoTypeClass const *t) { return ((BuildingTypeClass const *)t)->FactoryType == RTTI_INFANTRYTYPE; }
bool Is_Any(TechnoTypeClass const *t) { return !t->Naval; }
bool Is_Refinery(TechnoTypeClass const *t) { return ((BuildingTypeClass const *)t)->Refinery; }  // m5.8

int TestStartMoney = 0;
int TestStartFrame = 0;

bool Test_Place(void)
{
    BuildingClass *building = Pending_Building(PlayerPtr);
    if (building == 0)
        return false;
    BuildingClass *yard = 0;
    for (int i = 0; i < Buildings.Count() && yard == 0; i++)
        if (Buildings[i]->House == PlayerPtr && Buildings[i]->Type->ConstructionYard)
            yard = Buildings[i];
    if (yard == 0)
        return false;
    CellStruct base = yard->Get_Cell();
    for (int ring = 0; ring < 12; ring++) {
        for (int dy = -ring; dy <= ring; dy++) {
            for (int dx = -ring; dx <= ring; dx++) {
                if (dx != -ring && dx != ring && dy != -ring && dy != ring)
                    continue;
                CellStruct c = Make_Cell(base.X + 5 + dx, base.Y + dy);
                if (Building_Can_Place(building, c)) {
                    Event_Place(PlayerPtr, RTTI_BUILDING, c, false);
                    return true;
                }
            }
        }
    }
    RA2Log("m5.4 test: no cell for %s", building->Name());
    return false;
}

bool Test_Produce(int rtti, bool (*want)(TechnoTypeClass const *))
{
    TechnoTypeClass *type = Test_Pick(rtti, want);
    if (type == 0)
        return false;
    TestStartMoney = PlayerPtr->Available_Money();
    TestStartFrame = Frame;
    RA2LogAlways("m5.4 test: produce %s (cost %d, time %d) at frame %d, money %d", type->ID,
                 Type_Cost_Of(type, PlayerPtr), 0, Frame, TestStartMoney);
    Event_Produce(PlayerPtr, rtti, Techno_Type_Index(type), type->Naval);
    return true;
}

bool Factory_Busy(FactoryClass const *factory)
{
    return factory != 0 && (factory->Object != 0 || factory->Queue.Count() != 0);
}

void Test_AI(void)
{
    if (!Test_Active() || PlayerPtr == 0)
        return;
    if (TestWait > 0) {
        TestWait--;
        return;
    }
    HouseClass *h = PlayerPtr;
    // m5.8: the economy test: after the deploy a power plant, a
    // refinery (its free harvester's trips), a barracks and an infantry
    // unit; done after the second unload.
    if (TestEconomy && TestStep >= 1) {
        UnitClass *harvester = 0;
        switch (TestStep) {
        case 1:
            if (Test_Produce(RTTI_BUILDINGTYPE, Is_Power))
                TestStep = 2;
            return;
        case 3:
            if (Test_Produce(RTTI_BUILDINGTYPE, Is_Refinery))
                TestStep = 4;
            return;
        case 5:
            if (Test_Produce(RTTI_BUILDINGTYPE, Is_Barracks))
                TestStep = 6;
            return;
        case 2:
        case 4:
        case 6:
            if (Pending_Building(h) != 0) {
                RA2LogAlways("m5.4 test: %s done at frame %d (%d frames), money %d -> %d",
                             Pending_Building(h)->Name(), Frame, Frame - TestStartFrame,
                             TestStartMoney, h->Available_Money());
                if (Test_Place())
                    TestStep++;
            }
            return;
        case 7:
            if (Test_Produce(RTTI_INFANTRYTYPE, Is_Any))
                TestStep = 8;
            return;
        case 8:
            if (!Factory_Busy(h->Production.InfantryFactory)) {
                RA2LogAlways("m5.4 test: infantry out at frame %d (%d frames), money %d", Frame,
                             Frame - TestStartFrame, h->Available_Money());
                TestStep = 9;
            }
            return;
        case 9:
            if ((Frame & 63) == 0) {
                for (int i = 0; i < Units.Count(); i++)
                    if (Units[i]->House == h && Units[i]->Type != 0 && Units[i]->Type->Harvester)
                        harvester = Units[i];
            }
            if ((Frame & 63) == 0 && harvester != 0 && harvester->IsActive) {
                RA2LogAlways("m5.8 test: frame %d harvester at %d,%d mission %d status %d load %d "
                             "money %d",
                             Frame, harvester->Get_Cell().X, harvester->Get_Cell().Y,
                             (int)harvester->Mission, harvester->Status, harvester->Storage_Total(),
                             h->Balance);
            }
            if (h->Economy.Unloads >= 2) {
                RA2LogAlways("m5.8 test: done at frame %d, money %d, %d unloads, harvested %d",
                             Frame, h->Balance, h->Economy.Unloads, h->Economy.Harvested);
                TestStep = 10;
            }
            return;
        case 10:
            // One more power plant, left ready for the script's cameo
            // click (the placement grid's screenshot).
            if (Test_Produce(RTTI_BUILDINGTYPE, Is_Power))
                TestStep = 11;
            return;
        case 11:
            if (Pending_Building(h) != 0) {
                RA2LogAlways("m5.8 test: %s ready for the grid at frame %d", Pending_Building(h)->Name(),
                             Frame);
                TestStep = 99;
            }
            return;
        default:
            return;
        }
    }
    switch (TestStep) {
    case 0: {
        // The MCV deploys (DEPLOY event, as the player's click).
        for (int i = 0; i < Units.Count(); i++) {
            UnitClass *u = Units[i];
            if (u->House == h && u->Type != 0 && u->Type->DeploysInto != 0 && !u->IsInLimbo) {
                RA2LogAlways("m5.4 test: deploy %s at %d,%d frame %d", u->Name(), u->Get_Cell().X,
                             u->Get_Cell().Y, Frame);
                Queue_Out_Event(EventClass(h->ArrayIndex, EVENT_DEPLOY, TargetClass(u)));
                TestStep = 1;
                return;
            }
        }
        TestStep = 99;
        return;
    }
    case 1:
        // The yard is up when the power plant can be made.
        if (Test_Produce(RTTI_BUILDINGTYPE, Is_Power))
            TestStep = 2;
        return;
    case 2:
    case 4:
        if (Pending_Building(h) != 0) {
            RA2LogAlways("m5.4 test: %s done at frame %d (%d frames), money %d -> %d",
                         Pending_Building(h)->Name(), Frame, Frame - TestStartFrame,
                         TestStartMoney, h->Available_Money());
            if (Test_Place())
                TestStep++;
        }
        return;
    case 3:
        if (Test_Produce(RTTI_BUILDINGTYPE, Is_Barracks))
            TestStep = 4;
        return;
    case 5:
        if (Test_Produce(RTTI_INFANTRYTYPE, Is_Any))
            TestStep = 6;
        return;
    case 6:
        if (!Factory_Busy(h->Production.InfantryFactory)) {
            RA2LogAlways("m5.4 test: infantry out at frame %d (%d frames), money %d", Frame,
                         Frame - TestStartFrame, h->Available_Money());
            TestStep = 99;
        }
        return;
    default:
        return;
    }
}

}  // namespace

// LogicClass::AI step 14 (the factories, 0x00A35E94) and the production
// part of step 15 (HouseClass::AI 0x004E4110: the power recount, the tech
// tree into the sidebar), in house order.
void Logic_Factories_AI(void)
{
    Read_Production_Rules();
    Test_AI();
    for (int i = 0; i < Factories.Count(); i++)
        Factories[i]->AI();
    for (int i = 0; i < Houses.Count(); i++)
        Houses[i]->Production_AI();
    // The per-frame production line tools/ra2ref-peek/ra2crc.c writes for
    // the reference (money, building/infantry/unit factory stage).
    if (Test_Active() && PlayerPtr != 0) {
        HouseClass::ProductionStruct const &p = PlayerPtr->Production;
        RA2LogAlways("PROD frame %d money %d build %d inf %d unit %d", Frame, PlayerPtr->Balance,
                     p.BuildingFactory != 0 ? p.BuildingFactory->Stage : -1,
                     p.InfantryFactory != 0 ? p.InfantryFactory->Stage : -1,
                     p.UnitFactory != 0 ? p.UnitFactory->Stage : -1);
    }
}
