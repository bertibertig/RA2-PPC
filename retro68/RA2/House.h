// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseClass of game.exe 1.006 (House.CPP; 90000 bytes in the exe): one
// player of the scenario (a human, a computer or one of the map's own
// houses Neutral and Special), the house vector and the player's house.
// The port keeps what the start of a game needs: the type, the colour,
// money, the start position, human/player flags, the alliances and the
// tech level. The AI, factories, power and the rest follow with the game
// loop.

#ifndef RA2_HOUSE_H
#define RA2_HOUSE_H

#include "Abstract.h"
#include "Coord.h"
#include "Typelist.h"
#include "Ftimer.h"

class HouseTypeClass;
class BuildingClass;      // m5.4
class FactoryClass;       // m5.4
class TechnoTypeClass;    // m5.4
class CCINIClass;
class TechnoClass;
class WaypointPathClass;  // Phase 7

class HouseClass : public AbstractClass
{
public:
    // game.exe 0x004E18C0: a house of `type`, appended to Houses (its
    // ArrayIndex), allied with itself; the side from the type; the first
    // AI timer from Random_Ranged(450, 1800) * Rules AttackDelay. An
    // AbstractClass in the exe (it takes a UniqueID; Phase 7).
    explicit HouseClass(HouseTypeClass *type);
    virtual ~HouseClass(void);
    virtual RTTIType What_Am_I(void) const { return RTTI_HOUSE; }  // 0x004F6B80
    virtual int Size_Of(void) const { return 0x15F90; }  // 0x004EE890

    // ---- Phase 7: save games (House.cpp; Load 0x004EDA60, Save
    // 0x004EE440). The load constructor (FUN_004E1680): no house list,
    // no anger nodes, no supers, no random draw.
    explicit HouseClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // After the image: BaseClass (+0x55F0, Save 0x0042C8E0: its 0x78 raw
    // bytes, the nodes, two cell vectors), 12 CounterClasses
    // (+0x5420..+0x54D0, count + ints), the supers (+0x19C), the related
    // tags (+0x38), the anger nodes (+0x54F4, 8 bytes each), the scout
    // nodes (+0x550C, 8 bytes), five building vectors (+0x50 .. +0xB0)
    // and a flag for the COM object at +0x56CC.
    virtual bool Persist_Extra(PersistStream &stream);
    // Into Houses at its ArrayIndex; PlayerPtr; the port's caches.
    virtual void Persist_Loaded(void);
    // +0x158: the planning paths of the waypoint mode (12 slots, made on
    // demand by 0x004EE8A0, zeroed by the constructor 0x004E26E2, deleted
    // by the destructor 0x004E3100). The port only carries them through
    // a save (WaypointPath.h).
    WaypointPathClass *PlanningPaths[12];
    // ---- end Phase 7 ----

    // game.exe 0x004F52F0 (IsControlledByHuman, YRpp name).
    bool Is_Human(void) const { return IsHuman; }
    // game.exe 0x004F5400 / 0x004F5570 (inferred): the colour scheme's
    // RGB and its normalised colour (Fast_Sqrt) for the radar and the
    // laser fences; the port keeps the scheme index until the colour
    // schemes are ported.
    // game.exe 0x004E8300 (inferred name Assign_Color_And_Money): the
    // [Colors] entry of the player colour (also written into the type,
    // HouseType +0xC0), the money (StartCredits and Balance).
    void Assign_Color_And_Money(int color, int country, int credits);
    // game.exe 0x004E2E40 (inferred name Set_IQ): the AI's skill (0 easy
    // .. 2 hard for a computer house, 1 for a human); assigns the Rules
    // [Easy]/[Normal]/[Difficult] multipliers (only ROF and Firepower are
    // used so far).
    void Set_IQ(int iq);  // m5.5: the team delay timer (HouseAI.cpp)
    // Alliances: +0x5674 (AllyMask) a bit per allied house ArrayIndex
    // (not the house itself); Is_Ally also counts the house itself.
    bool Is_Ally(HouseClass const *house) const;
    // game.exe 0x004EC4E0 (inferred name Can_Ally): no Civilian-side
    // house in a multiplayer game; while a scenario is read always;
    // otherwise not when the alliance would leave no enemy.
    bool Can_Ally(HouseClass const *house) const;
    // game.exe 0x004E5660 (Make_Ally, inferred name; the mask parts): the
    // bit into AllyMask, and into Allies while a scenario is read. The
    // messages, the AI's target updates and the sidebar redraw are not
    // ported.
    void Make_Ally(HouseClass *house);
    // game.exe 0x004E5440 (GiveMoney): money onto the balance.
    void Give_Money(int amount) { Balance += amount; }

    // game.exe 0x004F5B40 (FindIndexByName): the house whose IniName is
    // `name` (case-sensitive), -1 without one.
    static int Find_Index_By_Name(char const *name);

    int ArrayIndex;             // +0x30 the house vector index
    HouseTypeClass *Type;       // +0x34
    int IQ;                     // +0xC8
    // ---- m5.3 finishing (combat): the handicap 0x004E2E40 sets from
    // Rules [Easy]/[Normal]/[Difficult] (index IQ; x the country's
    // Firepower=/Groundspeed=/.. in a multiplayer game). Read by Fire
    // (+0xD0) and Get_ROF (+0xE8 is unused by 1.006: the difficulty's
    // Armor= has no effect); CostBias/BuildTime for production.
    struct HandicapStruct {
        double Firepower;       // +0xD0
        double Groundspeed;     // +0xD8 (x GameSpeedBias)
        double Airspeed;        // +0xE0 (x GameSpeedBias)
        double Armor;           // +0xE8
        double ROF;             // +0xF0
        double Cost;            // +0xF8
        double BuildTime;       // +0x100 (x GameSpeedBias)
        double RepairDelay;     // +0x108
        double BuildDelay;      // +0x110
        HandicapStruct(void) :
            Firepower(1.0), Groundspeed(1.0), Airspeed(1.0), Armor(1.0), ROF(1.0), Cost(1.0),
            BuildTime(1.0), RepairDelay(0.02), BuildDelay(0.03)
        {
        }
    } Handicap;
    // ---- end ----
    int TechLevel;              // +0x11C
    unsigned Allies;            // +0x120 1 << ArrayIndex: itself and the allies made while a scenario is read
    bool IsDefeated;            // +0x13D
    int StartCredits;           // +0x124
    int Side;                   // +0x130 SideClass index (0 Allies, 1 Soviets; -1 for Neutral/Special)
    bool IsHuman;               // +0x134
    bool IsPlayerControl;       // +0x135 the local player
    int Balance;                // +0x24C the money
    CoordStruct StartCoord;     // +0x53BC the start position's centre (cell * 256 + 128); 0 for none
    int AITimerStart;           // +0x54E0 (the frame)
    int AITimerLength;          // +0x54E8
    unsigned AllyMask;          // +0x5674 1 << ArrayIndex of each ally
    char IniName[0x15];         // +0x15EE0 "<human player>", "Computer" or the type's ID
    wchar_t UIName[0x15];       // +0x15F16 the player's handle or "Computer"
    int ColorSchemeIndex;       // +0x15F40 the house colour (a ColorScheme index; Color_Scheme_Of)
    int Color;                  // the session colour (0..7) it came from (-1 for the map houses)
    bool IsObserver;            // port: the observer's house (0x00A72D28 in the exe)

    // --- m5.4 production and economy (House.cpp "m5.4") ---
    // The house's factories (one per kind), power and money parts. The
    // fields sit in their own struct so the constructor initialises them
    // without touching the other milestones' lines.
    struct ProductionStruct {
        ProductionStruct(void);
        FactoryClass *AircraftFactory;   // +0x52D8
        FactoryClass *InfantryFactory;   // +0x52DC
        FactoryClass *UnitFactory;       // +0x52E0
        FactoryClass *NavalFactory;      // +0x52E4
        FactoryClass *BuildingFactory;   // +0x52E8
        FactoryClass *DefenseFactory;    // +0x52F8 (BuildCat=Combat)
        int PowerOutput;                 // +0x52D0
        int PowerDrain;                  // +0x52D4
        bool IsRecalcNeeded;             // +0x5668 the power to recount
        bool IsPowerChanged;             // +0x5669
        bool IsRecheckTechTree;          // +0x144 the sidebar to refill
        bool WasLowPower;                // the last Recalc_Power's state (0x004F4B20's input)
        int CreditsSpent;                // +0x21C
        int Tiberium;                    // the refined ore in storage (StorageClass +0x..; 0 until silos)
        int PendingType;                 // port: the player's ready building (0x00833684 type id, -1)
    } Production;

    // game.exe 0x004F5A80 (Available_Money, inferred name): the balance
    // and the ore in storage.
    int Available_Money(void) const;
    // game.exe 0x004E5280 (TakeMoney): from the balance, then the
    // storage; counted as spent.
    void Spend_Money(int amount);
    // game.exe 0x004E5440 (GiveMoney) for a refund (production
    // abandoned, a building sold).
    void Refund_Money(int amount) { Give_Money(amount); }
    // game.exe 0x004F5960 / 0x004F5A70: the type's cost and build time
    // multipliers of the house's country (HouseType +0x114.. / +0x134..).
    float Cost_Multiplier(TechnoTypeClass const *type) const;
    float Build_Time_Multiplier(TechnoTypeClass const *type) const;
    // game.exe 0x004E3660 (CanBuild): 1 yes, 0 no, -1 the build limit
    // (CanBuildResult). `skip_prereq` skips everything before the limit
    // check; `include_production` counts a type in production as ok.
    int Can_Build(TechnoTypeClass const *type, bool skip_prereq, bool include_production) const;
    // game.exe 0x004F4F30: the build limit reached with the objects in
    // production.
    bool Limit_Reached(TechnoTypeClass const *type) const;
    // game.exe 0x00491D10 on +0x5460 (the house's building count of a
    // type), and the like for the other kinds (objects out of limbo).
    int Owned_Count(TechnoTypeClass const *type) const;
    // game.exe 0x004EB980: the factory buildings of `rtti` (a type RTTI)
    // and `naval` the house has.
    int Factory_Count(int rtti, bool naval) const;
    // game.exe 0x005D5FC0 (TechnoTypeClass vtable +0x94,
    // Who_Can_Build_Me) for this house: the factory building that makes
    // `type` (the primary one first).
    BuildingClass *Who_Can_Build(TechnoTypeClass const *type, bool need_power, bool check_canbuild) const;
    // The factory slot of the kind `type` belongs to (+0x52D8..).
    FactoryClass *&Factory_Slot(TechnoTypeClass const *type);
    // game.exe 0x004EB580 (GetPrimaryFactory, by type).
    FactoryClass *Factory_Of(TechnoTypeClass const *type) const;
    // game.exe 0x004E5E30 / 0x004E63F0 / 0x004E64F0 / 0x004E6950: the
    // production events of the house (results as the exe's: 1 done,
    // 0 refused or queued, 3 no factory).
    int Begin_Production(int rtti, int id, bool naval, bool from_queue);
    int Suspend_Production(int rtti, int id, bool naval);
    int Abandon_Production(int rtti, int id, bool naval);
    int Place_Object(int rtti, CellStruct const &cell, bool naval);
    // game.exe 0x004E8330 (inferred name Power_Fraction): output over
    // drain, 1.0 with enough power.
    double Power_Fraction(void) const;
    // game.exe 0x004F2CC0 (inferred name Recalc_Power): the buildings'
    // output and drain, the factories' rates.
    void Recalc_Power(void);
    // game.exe 0x004F5800 (a spy in a power plant, BuildingClass
    // 0x00452390): the house's output counts 0 for `frames` (Rules
    // SpyPowerBlackout) and the power is recounted.
    void Power_Blackout(int frames);
    // +0x1EC: the blackout timer (Recalc_Power reads it; HouseClass::AI
    // recounts the power in its last frame).
    CDTimerClass BlackoutTimer;
    // game.exe 0x004F3170 (Update_FactoriesQueues): queued types no
    // longer buildable dropped, factories halted without a powered
    // factory building or run again.
    void Update_Factories_Queues(void);
    // House AI 0x004E4110's production part: the power recount, the tech
    // tree recheck into the sidebar (the player), the factories' AI.
    void Production_AI(void);
    // --- end m5.4 ---

    // ---- m5.6: the campaign houses and what the triggers read and change ----
    // game.exe 0x004EBBB0 (inferred name Read_INI, partial): the house's
    // section of the map ([<IniName>]: TechLevel, Credits, PlayerControl,
    // UIName, the AI ratios, IQ, Edge, Color, Allies); not ported: the
    // colour's light tint, the AI timer and the base nodes (0x0042C460).
    void Read_INI(CCINIClass &ini);
    // game.exe 0x0042C460 (Phase 7 m7.4): the house's base nodes.
    void Read_Base_Nodes(CCINIClass &ini, char const *section);
    // game.exe 0x004EBA20: the campaign's houses from [Houses] (a house per
    // value, the country from its section's Country=), each read, with
    // the campaign IQ.
    static void Read_Scenario_Houses(CCINIClass &ini);
    // game.exe 0x004EA970 (AddTracking) / 0x004EAA90 (RemoveTracking,
    // inferred address): the house's counts of its units (+0x228, naval
    // +0x22C), buildings (+0x230), infantry (+0x234) and aircraft
    // (+0x238); insignificant types do not count.
    void Add_Tracking(TechnoClass const *techno);
    void Remove_Tracking(TechnoClass const *techno);
    void Init_Trigger_Fields(void);

    bool ProductionStarted;     // +0x136 (action 3)
    bool AutocreateAllowed;     // +0x137 (action 13)
    bool AITriggersActive;      // +0x13A (action 0x4A)
    bool IsDiscovered;          // +0x13C (event 5)
    bool CiviliansEvacuated;    // +0x141 (event 0x12)
    bool IsMapRevealed;         // +0x188 the player's whole map is revealed (action 0x10)
    bool IsThieved;             // +0x18B (event 3)
    // Phase 7 m7.4 (ALL05): a spy of this house infiltrated (BuildingClass
    // 0x00452390): a [AI] BuildTech= building of a house of side 1 / side
    // 0, an infantry factory, a vehicle factory.
    bool Side1TechInfiltrated;  // +0x204
    bool Side0TechInfiltrated;  // +0x205
    bool BarracksInfiltrated;   // +0x206
    bool WarFactoryInfiltrated; // +0x207
    int IQLevel;                // +0x118 IQ= (at most [IQ] MaxIQLevels, else 1)
    int IQLevel2;               // +0x194 (IQ= again)
    int LastBuiltBuilding;      // +0x1B4 the type's index (-1; events 0x13..0x16)
    int LastBuiltInfantry;      // +0x1B8
    int LastBuiltUnit;          // +0x1BC
    int LastBuiltAircraft;      // +0x1C0
    int AllowWinBlockers;       // +0x1C4 tags with an allow-win action
    int Edge;                   // +0x128 Edge= (North 0 .. West 3; -1)
    int CurrentUnitCount;       // +0x228
    int CurrentNavalCount;      // +0x22C
    int CurrentBuildingCount;   // +0x230
    int CurrentInfantryCount;   // +0x234
    int CurrentAircraftCount;   // +0x238
    int DestroyedUnits;         // +0x5360 (event 0x10; the combat counts, m5.3)
    int DestroyedBuildings;     // +0x53B4 (event 0xF)
    int RatioAITriggerTeam;     // +0x554C
    int RatioTeamAircraft;      // +0x5550 (75)
    int RatioTeamInfantry;      // +0x5554 (75)
    int RatioTeamUnits;         // +0x5558 (75)
    int BaseDefenseTeams;       // +0x555C the base defense teams (TeamClass)

    // --- m5.5 skirmish AI (HouseAI.cpp, Base.cpp; docs/findings.md
    // "Skirmish AI (m5.5)") ---
    // The computer house's AI state, in its own struct so the constructor
    // initialises it without touching the other milestones' lines.
    struct AngerStruct {
        HouseClass *House;
        int Anger;
    };
    // BaseNodeClass (16 bytes in the exe): a building of the base plan.
    struct BaseNodeStruct {
        int Type;           // building type heap index; -1 a defense slot, -2..-4 special
        CellStruct Cell;    // 0,0 not placed yet
        bool Rebuild;       // +8 (the multiplayer rebuild gate 0x004F64C0)
        int Attempts;       // +0xC
    };
    struct AIStruct {
        AIStruct(void);
        bool AutoBaseBuilding;          // +0x13B
        bool NodeLogic;                 // +0x138 (1 in the ctor)
        bool BaseSearch;                // +0x139 the MCV's deploy-spot search
        int Mode;                       // +0x12C (AI_Building/Unit/... order)
        int AIMode;                     // +0x198 0 normal, 1 broke, 3 recently attacked, 4 sell
        int LastAttackFrame;            // +0x5408 (LATime)
        int EnemyHouse;                 // +0x54F0 (-1)
        TypeList<AngerStruct> AngerNodes;  // +0x54F4
        int ExpertTimerStart;           // +0x5524
        int ExpertTimerLength;          // +0x552C
        int EnemyTimerStart;            // +0x5530
        int EnemyTimerLength;           // +0x5538
        int TeamTimerStart;             // +0x5684
        int TeamTimerLength;            // +0x568C
        int BuildStructure;             // +0x553C chosen type indices (-1)
        int BuildUnit;                  // +0x5540
        int BuildInfantry;              // +0x5544
        int BuildAircraft;              // +0x5548
        TypeList<BaseNodeStruct> Nodes; // +0x55F4 BaseClass nodes
        CellStruct BaseCenter;          // +0x5640
        // AI base pass: the border cells of the house's base area (cells
        // with CellClass::BaseOwners' bit and some but not all eight
        // neighbours with it; 0x004510D0 / 0x004513B0).
        TypeList<CellStruct> BaseCells; // +0x5614 (vector +0x5610, count +0x5620)
        bool HasBaseCenter;
    } AIData;

    // game.exe 0x004E4110 (vtable +0x5C, HouseClass::AI; the parts after
    // m5.4's power and production, Production_AI): AutoBaseBuilding, the
    // team delay timer (AITriggerTypes, Create_One_Of), the trigger part
    // (House_Triggers_AI, m5.6), the Expert_AI timer and the AI's
    // production choices. Not ported: the flag carrier, the player
    // messages, the superweapons and the multiplayer defeat check.
    void AI(void);
    // game.exe 0x004E8990 (Expert_AI): the enemy, the AI mode, the money
    // urgency; the delay to the next call 105 + Random_Ranged(1, 7).
    int Expert_AI(void);
    // game.exe 0x004EEBA0 (Update_Anger, inferred name): `amount` onto the
    // anger at `house`; the enemy the angriest other house.
    void Update_Anger(int amount, HouseClass *house);
    // game.exe 0x004E9660 / 0x004E9C90 / 0x004EA1B0 / 0x004EA4D0: the next
    // building (base plan), vehicle, infantry and aircraft the AI's
    // factories build (AIData.Build*).
    void AI_Building(void);
    void AI_Unit(void);
    void AI_Infantry(void);
    void AI_Aircraft(void);
    // game.exe 0x004E74C0 (Suggest_New_Object, inferred name): the choice
    // of a factory building's kind (an RTTI type), -1 none.
    int Suggest_New_Object(int rtti) const;
    // game.exe 0x004EF890 (inferred name Plan_Base): the base plan from
    // the house's AIBuildThis= types, the [AI] lists and the defense
    // counts (Random_Ranged for the extra refineries and the defenses).
    void Plan_Base(void);
    // game.exe 0x0042C3D0 (BaseClass, inferred name Next_Buildable_Index):
    // the first node of `type` (-1 any) not built, -1 none.
    int Next_Buildable(int type);
    // game.exe 0x0042C000 / 0x0042C0A0: the node's building stands.
    bool Node_Is_Built(int index) const;
    BuildingClass *Node_Building(int index) const;
    void AI_Link_Anger(void);
    void AI_Unlink_Anger(void);
    // --- end m5.5 ---
    // --- m5.8 economy (UnitHarvest.cpp; docs/findings.md "Economy ...
    // (m5.8)") ---
    // game.exe 0x004E5100 (Receive_Tiberium, inferred name): `amount`
    // bales of tiberium `index` into the balance (Value x IncomeMult x
    // amount, the x87 order of the exe) and the harvested count.
    void Receive_Tiberium(float amount, int index);
    struct EconomyStruct {
        EconomyStruct(void) : Harvested(0), NoOreLeft(false), Unloads(0), FundsSpeakFrame(0) {}
        int Harvested;          // +0x5418 the bales x 5 (the score)
        bool NoOreLeft;         // +0x189 a harvester found no ore (the AI)
        int Unloads;            // port: the unload count (the economy test's log)
        int FundsSpeakFrame;    // +0x56C0 the speech timer (as its end frame)
    } Economy;
    // --- end m5.8 ---
    // --- m5.9 superweapons and the end of a game (Super.cpp,
    // HouseWin.cpp; docs/findings.md "Superweapons, victory and defeat
    // (m5.9)") ---
    struct VictoryStruct {
        VictoryStruct(void) :
            IsToWin(false), IsToLose(false), IsToDie(false), BorrowedStart(-1), BorrowedLeft(0),
            Kills(0), Losses(0), Built(0)
        {}
        bool IsToWin;           // +0x13F Flag_To_Win
        bool IsToLose;          // +0x140 Flag_To_Lose
        bool IsToDie;           // +0x13E Flag_To_Die (Blowup_All when the time is up)
        int BorrowedStart;      // +0x1E0 BorrowedTime (CDTimerClass start, -1 stopped)
        int BorrowedLeft;       // +0x1E8
        int Kills;              // port: the score's kills (the exe: +0x5310.. per kind)
        int Losses;             // port: the score's losses (+0x5360 + +0x53B4)
        int Built;              // port: objects tracked after frame 0 (the exe: 0x00491D90 counters)
    } Victory;
    // +0x19C (data +0x1A0, count +0x1AC): one SuperClass per
    // SuperWeaponType, in type order.
    TypeList<class SuperClass *> SuperList;
    // game.exe 0x004E7EE0 / 0x004E80D0 / 0x004E7E80 / 0x004E82C0
    // (Flag_To_Win, Flag_To_Lose, Flag_To_Die, the trigger's win-or-time).
    void Flag_To_Win(bool quiet);
    void Flag_To_Lose(bool quiet);
    void Flag_To_Die(void);
    void Flag_To_Win_Or_Time(void);
    // game.exe 0x004E7DF0 (Blowup_All): every techno of the house dies.
    void Blowup_All(void);
    // game.exe 0x004E77F0 (MPlayer_Defeated): the house is out; the game
    // ends when no enemies are left (or no human).
    void MPlayer_Defeated(void);
    // --- end m5.9 ---
};

// 0x00A3229C (count 0x00A322A8): every house, in creation order.
extern TypeList<HouseClass *> Houses;
// 0x00A35DB4: the local player's house.
extern HouseClass *PlayerPtr;
// 0x00A72D28: the observer's house (0 in a skirmish).
extern HouseClass *ObserverPtr;

// game.exe 0x006715D0 (inferred name): the colour scheme of a session
// colour 0..8 (0x007F3224: 3, 11, 21, 29, 13, 25, 17, 15, 5; -2 gives
// the observer's 5).
int Color_Scheme_Of(int color);
// game.exe 0x00663D90 (inferred name): the colour scheme with a [Colors]
// name and number of shades (53 for the house colours). The scheme
// list (0x00AB6EFC, two schemes per [Colors] entry) is not ported: the
// port takes 2 * entry + 1 (the 53-shade scheme, inferred from the
// session table's odd indices).
int Color_Scheme_Index(char const *name, int shades);

// Every house deleted (Clear_Scenario).
void Free_Houses(void);

#endif
