// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The skirmish AI of game.exe 1.006 (Phase 5 m5.5): the computer house's
// per-frame AI (HouseClass::AI 0x004E4110, House.CPP), its base plan and
// building placement (BaseClass, Base.cpp), the AI's factories and the
// teams it makes from the AITriggerTypes. HouseClass members are declared
// in House.h ("m5.5"); this header holds the rules the AI reads and the
// hooks the other files call. docs/findings.md "Skirmish AI (m5.5)".

#ifndef RA2_HOUSEAI_H
#define RA2_HOUSEAI_H

class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class HouseClass;
class TeamTypeClass;
class UnitClass;
class UnitTypeClass;  // finishing pass (skirmish-ai)
template <class T> class TypeList;

// The rules numbers of the AI ([IQ] 0x0064D850, [AI] 0x0064C2B0 and the
// lists of [General] 0x00647F40); the per-difficulty lists are indexed
// by the house's IQ (+0xC8: 0 hard, 1 normal, 2 easy).
struct AIRulesStruct
{
    AIRulesStruct(void);
    int MaxIQLevels;                    // +0x109C [IQ]
    int IQSuperWeapons;                 // +0x10A0
    int IQProduction;                   // +0x10A4
    int IQGuardArea;                    // +0x10A8
    int IQRepairSell;                   // +0x10AC
    int IQHarvester;                    // +0x10C0
    int IQSellBack;                     // +0x10C4
    int AIBaseSpacing;                  // +0x10C8 [AI]
    bool CompEasyBonus;                 // +0x1427 [AI]
    int HarvestersPerRefinery;          // +0x1414 [General]
#if RA2_YURI
    int HarvestersPerRefineryYR[3];     // gamemd.exe Rules +0x1358 (a list by difficulty; Phase 9 m9.3)
#endif
    double PlacementDelay;              // +0x518 [General] minutes
    int AIRestrictReplaceTime;          // +0xBE4 [General] frames
    int AISafeDistance;                 // +0xB84 [General] cells (the teams' gather points)
    int Stray;                          // +0x1384 [General] leptons (a team's member is there)
    int RelaxedStray;                   // +0x1388 [General] leptons (the same for the gather lines)
    int TeamDelays[3];                  // +0xE30 [General]
    int AlliedBaseDefenseCounts[3];     // +0xB90
    int SovietBaseDefenseCounts[3];     // +0xBAC
    int AIPickWallDefensePercent[3];    // +0xBC8
    int AIHateDelays[3];                // +0xE4C
    int FillEarliestTeamProbability[3]; // +0x1058
    int MinimumAIDefensiveTeams[3];     // +0xFF8
    int MaximumAIDefensiveTeams[3];     // +0x1014
    int TotalAITeamCap[3];              // +0x1030
    // finishing pass (skirmish-ai)
    int MaximumBaseDefenseValue;        // +0x9CC [AI] (the defense values' cap, 0x0045EAA0)
    // AI attack pass
    bool UseMinDefenseRule;             // +0x1437 [General] (0x0041C990: defense teams first)
    float AIMinorSuperReadyPercent;     // +0xB80 [General] (conditions 5/6, script action 0x37)
};
extern AIRulesStruct AIRule;

// RulesClass::Process: the numbers above (called next to
// Read_Trigger_Rules; the exe reads them in its section readers).
void Read_AI_Rules(CCINIClass &ini);

// game.exe 0x0044B480 (the AI part of BuildingClass 0x0043C930): an AI
// house's factory building makes what the house chose (Suggest_New_
// Object) in its own FactoryClass (+0x41C) and puts it out when done.
void AI_Building_Factory_AI(BuildingClass *building);
// The factory of an AI building, 0 none; Detach and the destructor.
void AI_Building_Factory_Removed(BuildingClass *building);
// Phase 7 m7.4 (port): drops every AI factory (the scenario clear).
void AI_Factories_Clear(void);

// AI base pass: the house's base area (CellClass +0xDC, HouseClass
// +0x5614; Base.cpp). game.exe 0x004527E0 (vtable +0x7C): the building
// stays out of it; 0x004510D0: mark (BuildingClass::Unlimbo);
// 0x004513B0: unmark (Limbo, and the port's destructor).
bool Base_Area_Excluded(BuildingClass const *building);
void Base_Area_Mark(BuildingClass *building, bool norecalc);
void Base_Area_Unmark(BuildingClass *building);

// game.exe 0x006FB100 / 0x00704440 (UnitClass::AI, Mission_Guard): an AI
// house's MCV deploys (AutoBaseBuilding, +0x13B; `hunt`: and the house
// has no construction yard yet, +0x60).
bool AI_House_Deploys_Base(HouseClass const *house, bool hunt);
// game.exe 0x00702F60 (UnitClass vtable +0x210 Mission_Hunt, the MCV
// part): -1 when the unit is no base unit of the house (FootClass's
// Hunt follows), else the mission delay.
int AI_MCV_Mission_Hunt(UnitClass *unit);
// game.exe 0x004EF5A0 (from Try_To_Deploy): the base plan once the AI's
// construction yard stands.
void AI_Base_Deployed(HouseClass *house, BuildingClass *yard);

// MapClass::NearByLocation (0x005502E0), simplified: a free cell near
// `start` (false when none within 16 cells); with `speed` (a SpeedType,
// -1 none) its 4x4 area must be passable for that speed type.
struct CellStruct;
bool AI_Near_Free_Cell(CellStruct const &start, int speed, CellStruct &found);

// The AI teams' script actions TeamClass::AI (0x006B7AD0) dispatches that
// m5.6 left out: 0 attack quarry (0x006BB480), 0x31 success, 0x35
// gather at the enemy (0x006BDAA0), 0x36 gather at the base (0x006BDDB0),
// 0x3A move to an own building (0x006BC980). False: not handled.
class TeamClass;
bool AI_Team_Script(TeamClass *team, int action, int argument, bool first);
// Coordinate_Move's distance (0x006BA1A0): RelaxedStray on the gather
// lines (0x35, 0x36), else Stray; 0 before the rules are read.
int AI_Team_Stray(TeamClass const *team);

// RA2_AI_LOG set: the AI's detailed lines (every production start,
// placement, team gather point and target; HOUSE/TEAM lines every 30
// frames). Without it only the first of each kind is logged (file writes
// are slow on Mac OS 9).
bool AI_Verbose(void);

// The skirmish AI's per-frame line for tools/compare (RA2_AI_LOG): money,
// counts, the chosen types.
void AI_Log_Frame(void);

// ---- Phase 5 finishing pass (skirmish-ai) ----
// RA2_AI_LOG: at the reference tool's point (MainLoop 0x00540676, after
// the frame's logic and events) the lines tools/ra2ref-peek/ra2crc.c
// writes: "NEW frame F KIND TYPE house H x X y Y" for every new building,
// unit and infantry, "MIS frame F KIND TYPE house H cell X,Y mission M
// queue Q status S" when a techno's mission changes, and every 30 frames
// "AIHARV frame F house H cell X,Y mission M status S load L" per
// computer harvester (tools/compare_ai.py compares them).
void AI_Log_Objects(void);
// The AI's urgencies (Base.cpp; Expert_AI 0x004E8990 calls them):
// IHouse +0x34 Fire_Sale, IHouse +0x38 All_To_Hunt, 0x004E90F0
// Raise_Money.
void AI_Fire_Sale(HouseClass *house);
void AI_All_To_Hunt(HouseClass *house);
void AI_Raise_Money(HouseClass *house, UnitTypeClass *harvester);
// ---- end ----

#endif
