// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Production, buildings and the economy (Phase 5 m5.4): the rules values
// the factories, the power and the money read, the event entry points the
// sidebar calls (m5.1's event queue routes to them once it lands) and the
// port's temporary harness until m5.1's LogicClass::AI runs the houses,
// factories and buildings. docs/findings.md "Production, buildings and
// economy (m5.4)".

#ifndef RA2_PRODUCTION_H
#define RA2_PRODUCTION_H

#include "Coord.h"
#include "Typelist.h"

class CCINIClass;

class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class TechnoClass;
class TechnoTypeClass;

// The rules values production reads (RulesClass offsets). Read from
// RuleINI once per rules file, as Combat.cpp's CombatRules.
struct ProductionRulesStruct {
    double BuildSpeed;                  // +0x13B0 [General] BuildSpeed (read as a float)
    float MinLowPowerProductionSpeed;   // +0x490
    float MaxLowPowerProductionSpeed;   // +0x494
    float LowPowerPenaltyModifier;      // +0x498
    float MultipleFactory;              // +0x49C
    double WallBuildSpeedCoefficient;   // +0x678
    bool SeparateAircraft;              // +0x142C
    int MaximumQueuedObjects;           // +0xE8
    double RefundPercent;               // +0x13A0
    double RepairPercent;               // +0x1338
    int RepairStep;                     // +0x1334
    double RepairRate;                  // +0x1348 minutes
    int GrowthRate;                     // +0x1298 minutes (ore growth)
    // [General] PrerequisitePower/Factory/Barracks/Radar/Tech/Proc
    // (Rules +0x2BC..): the buildings a generic prerequisite -1..-6
    // stands for (building heap indices).
    TypeList<int> PrerequisiteGroup[6];
};
extern ProductionRulesStruct ProductionRules;
void Read_Production_Rules(void);

// The game frame for production: Frame (0x00A40D2C; m5.6's counter in
// Conquer.cpp until m5.1 owns it).
int Production_Frame(void);

// game.exe 0x005D9760 (Anim.cpp's Normalize_Rate): a rate for the game
// speed (the buildings' anim controls after the buildup).
int Anim_Normalize_Rate(int rate);

// The CDTimerClass the exe keeps everywhere ({start frame, ?, length}):
// 0x00453EB0, the frames left (start -1: the whole length).
int Timer_Time_Left(int start, int length);

// The event entry points (EventClass::Execute 0x004B65C0's production
// cases, m5.1). The sidebar and the harness call them directly for now;
// m5.1 makes the sidebar queue events (0xE PRODUCE, 0xF SUSPEND, 0x10
// ABANDON, 0xB PLACE, sell, repair) and calls these when they execute.
// `rtti` is the type's RTTI (RTTI_BUILDINGTYPE, RTTI_UNITTYPE, ...),
// `id` its heap index.
void Event_Produce(HouseClass *house, int rtti, int id, bool naval);
void Event_Suspend(HouseClass *house, int rtti, int id, bool naval);
void Event_Abandon(HouseClass *house, int rtti, int id, bool naval);
// PLACE: a building at `cell`, or (cell.X == -1) a unit out of its
// factory.
void Event_Place(HouseClass *house, int rtti, CellStruct const &cell, bool naval);
// SELL / REPAIR of a building (the sidebar's sell and repair modes).
void Event_Sell(BuildingClass *building);
void Event_Repair(BuildingClass *building);

// game.exe 0x00482C00 (ObjectTypeClass::GetTechnoType, inferred name):
// the techno type of `rtti` (object or type RTTI) and heap index `id`.
TechnoTypeClass *Techno_Type_Of(int rtti, int id);
// The type's heap index (ArrayIndex of its class).
int Techno_Type_Index(TechnoTypeClass const *type);

// The techno type virtuals production uses, as free functions (Type.h
// stays as it is):
// - vtable +0x8C Create_One_Of (building 0x004584A0, ...): a new object
//   of the type for `house`, in limbo.
// - vtable +0xAC raw cost (Techno: Cost; building 0x004589F0: Cost less
//   the refinery's harvester share and the FreeUnit's cost, >= 0).
// - vtable +0x90 Cost_Of (Techno 0x006DAD30: ftol(raw * the house's cost
//   multiplier); building 0x00458A70 adds the harvester share and the
//   FreeUnit's Cost_Of again, >= 0).
// - vtable +0x88 (0x006DAD10): ftol(Cost * Rules BuildSpeed * 0.9).
TechnoClass *Type_Create_One_Of(TechnoTypeClass const *type, HouseClass *house);
int Type_Raw_Cost(TechnoTypeClass const *type);
int Type_Cost_Of(TechnoTypeClass const *type, HouseClass const *house);
int Type_Build_Time(TechnoTypeClass const *type);
// game.exe 0x006C22A0 (TechnoClass::TimeToBuild): the frames for the
// whole object: the type's time, the house's BuildTime multiplier, the
// low power slow-down, MultipleFactory per extra factory, the wall
// coefficient. x87 order and truncation as the exe (call under
// Combat_Chop).
int Techno_Time_To_Build(TechnoClass const *techno);

// game.exe 0x0045E790 (BuildingTypeClass vf30, inferred name
// Get_Buildup_Data; Bdata.cpp): the buildup shape, read on demand for a
// DemandLoadBuildup type (and its anim control set).
struct SHPStruct;
SHPStruct const *Building_Type_Buildup(BuildingTypeClass *type);
// Port only (perf, Phase 5): reads that shape ahead in the background
// (Bdata.cpp); called when a factory starts the building.
void Building_Type_Prefetch_Buildup(BuildingTypeClass const *type);

// Port (DisplayClass input for the factories): a mouse key at screen
// x, y on the sidebar (the cameos, the tabs) or, in placement mode, the
// right button cancelling. True when the key was used.
bool Production_Mouse_Key(unsigned key, int x, int y);
// Port: a left click on `cell` while the player places a building: the
// PLACE event when it fits. True when placement mode took the click.
bool Production_Place_Click(CellStruct const &cell);
// The placement check (Passes_Proximity_Check and the foundation test;
// inferred: free buildable foundation cells within Adjacent= of one of
// the house's BaseNormal buildings).
bool Building_Can_Place(BuildingClass const *building, CellStruct const &cell);
// BuildingTypeClass vtable +0xA8 (the part an empty map needs): every
// foundation cell of `type` at `cell` on the map and unoccupied.
bool Building_Type_Fits(BuildingTypeClass const *type, CellStruct const &cell);
// The stand-in for NormalDrawer 0x008323C4 in the game (Production.cpp).
class ConvertClass;
ConvertClass *Palette_Drawer(void);
// m5.8: game.exe 0x006A5670 (inferred name Draw_Placement_Grid): the
// pending building's foundation grid (PLACE.SHP) at the cursor
// (Production.cpp).
void Draw_Placement_Grid(void);

#endif
