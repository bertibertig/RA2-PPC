// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The computer house's AI of game.exe 1.006 (Phase 5 m5.5; House.CPP):
// HouseClass::AI's AI parts, Expert_AI, the production choices and the
// teams from the AITriggerTypes. Base.cpp holds the base plan, the
// placement and the AI's factories. Hand-written from the analysis of
// the exe (docs/findings.md "Skirmish AI (m5.5)").

#include "HouseAI.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AITriggerType.h"
#include "Aircraft.h"
#include "Building.h"
#include "Ccini.h"
#include "Combat.h"
#include "Factory.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Logic.h"
#include "Matrix3d.h"
#include "Mission.h"
#include "Production.h"
#include "Rules.h"
#include "Scenario.h"
#include "Script.h"
#include "Super.h"  // m5.9: House_Victory_AI
#include "Session.h"
#include "Side.h"  // AI attack pass: condition 7
#include "Target.h"
#include "Team.h"
#include "Trigger.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"
#include "Map.h"       // finishing pass (skirmish-ai)
#include "MapZones.h"  // finishing pass (skirmish-ai)
#include "Tag.h"       // finishing pass (skirmish-ai): Is_No_Cell
#include "Locomotion.h"  // skirmish AI pass: TEAM log
#if RA2_YURI
#include "SlaveManager.h"  // Phase 9 m9.3
#endif

AIRulesStruct AIRule;

AIRulesStruct::AIRulesStruct(void) :
    MaxIQLevels(5),
    IQSuperWeapons(4),
    IQProduction(5),
    IQGuardArea(2),
    IQRepairSell(1),
    IQHarvester(2),
    IQSellBack(2),
    AIBaseSpacing(1),
    CompEasyBonus(false),
    HarvestersPerRefinery(2),
    PlacementDelay(0.0),
    AIRestrictReplaceTime(0),
    AISafeDistance(0),
    Stray(0),
    RelaxedStray(0),
    MaximumBaseDefenseValue(1000),  // finishing pass (skirmish-ai)
    UseMinDefenseRule(false),       // AI attack pass
    AIMinorSuperReadyPercent(0.0f)
{
    for (int i = 0; i < 3; i++) {
        TeamDelays[i] = 2000;
        AlliedBaseDefenseCounts[i] = 0;
        SovietBaseDefenseCounts[i] = 0;
        AIPickWallDefensePercent[i] = 0;
        AIHateDelays[i] = 0;
        FillEarliestTeamProbability[i] = 100;
        MinimumAIDefensiveTeams[i] = 0;
        MaximumAIDefensiveTeams[i] = 0;
        TotalAITeamCap[i] = 30;
#if RA2_YURI
        HarvestersPerRefineryYR[i] = 2;
#endif
    }
}

namespace {

// A list of three integers ("a,b,c"; the exe's TypeList<int> readers
// 0x0050E450); missing values keep their defaults.
void Read_Three(CCINIClass &ini, char const *section, char const *entry, int value[3])
{
    char buffer[0x80];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return;
    char *p = buffer;
    for (int i = 0; i < 3 && p != 0 && *p != 0; i++) {
        value[i] = atoi(p);
        p = strchr(p, ',');
        if (p != 0)
            p++;
    }
}

// The difficulty index of a house (+0xC8), 0..2.
int Diff(HouseClass const *house)
{
    int d = house->IQ;
    return d < 0 ? 0 : (d > 2 ? 2 : d);
}

// CDTimerClass: the time left (start -1: stopped, the length left).
int Time_Left(int start, int length)
{
    if (start == -1)
        return length;
    int elapsed = Frame - start;
    return elapsed < length ? length - elapsed : 0;
}

// HouseClass::IsControlledByHuman as the AI parts test it inline: in a
// multiplayer game the human flag, in a campaign also the player's house.
bool Is_Human_Inline(HouseClass const *house)
{
    if (SessionType != 0)
        return house->IsHuman;
    return house->IsHuman || house->IsPlayerControl;
}

bool Is_Passive(HouseClass const *house)
{
    return house->Type != 0 && house->Type->MultiplayPassive;
}

unsigned Owner_Bit(HouseClass const *house)
{
    return house->Type != 0 ? 1u << (house->Type->ArrayIndex & 0x1F) : 0;
}

// The house's object of `kind` is free for a team (0x004C8D00): its
// house, out of limbo, in no team, a recruitable mission and +0x379.
bool Is_Free_For(FootClass const *object, HouseClass const *house)
{
    if (object->House != house || object->IsInLimbo)
        return false;
    if (Team_Of(object) != 0)
        return false;
    if (!Is_Recruitable_Mission(object->Mission))
        return false;
    return object->AutocreateNo;
}

// The task force's types still missing from a team (0x006BD870): each
// line `Amount` times, then a member's type taken out once.
void Team_Missing_Types(TeamClass const *team, TypeList<TechnoTypeClass const *> &list)
{
    list.Clear();
    TaskForceClass const *force = team->Type != 0 ? team->Type->TaskForce : 0;
    if (force == 0)
        return;
    for (int i = 0; i < force->Count; i++)
        for (int n = 0; n < force->Entries[i].Amount; n++)
            list.Add(force->Entries[i].Type);
    for (int m = 0; m < team->Members.Count(); m++) {
        TechnoTypeClass const *type = team->Members[m]->Techno_Type_Class();
        for (int i = 0; i < list.Count(); i++) {
            if (list[i] == type) {
                list.Delete(i);
                break;
            }
        }
    }
}

// The objects of a kind (the unit, infantry and aircraft vectors).
template <class T> struct KindTraits;
template <> struct KindTraits<UnitClass> {
    static TypeList<UnitClass *> &Objects(void) { return Units; }
    static TypeList<UnitTypeClass *> &Types(void) { return UnitTypeClass::Array; }
    enum { RTTI = RTTI_UNITTYPE };
};
template <> struct KindTraits<InfantryClass> {
    static TypeList<InfantryClass *> &Objects(void) { return Infantry; }
    static TypeList<InfantryTypeClass *> &Types(void) { return InfantryTypeClass::Array; }
    enum { RTTI = RTTI_INFANTRYTYPE };
};
template <> struct KindTraits<AircraftClass> {
    static TypeList<AircraftClass *> &Objects(void) { return Aircraft; }
    static TypeList<AircraftTypeClass *> &Types(void) { return AircraftTypeClass::Array; }
    enum { RTTI = RTTI_AIRCRAFTTYPE };
};

enum { MAX_AI_TYPES = 100 };  // the exe's stack arrays (100 entries)

// 0x0079C280 (1 / 0x7FFFFFFE) and 0x0079C518 (0.01).
double const RandomScale = 4.656612877414201e-10;
double const Percent = 0.01;

// game.exe 0x004E9C90 / 0x004EA1B0 / 0x004EA4D0's common part: the type
// of `T` the house's teams need most (or the earliest team's), -1 none.
// The draw Random_Ranged(0, 0x7FFFFFFE) always comes; a second one picks
// among the most needed.
template <class T> int Choose_Team_Type(HouseClass *house)
{
    static int need[MAX_AI_TYPES];
    static int earliest[MAX_AI_TYPES];
    static int candidates[MAX_AI_TYPES];
    static TypeList<TechnoTypeClass const *> missing;
    for (int i = 0; i < MAX_AI_TYPES; i++) {
        need[i] = 0;
        earliest[i] = INT_MAX;
    }
    for (int t = 0; t < Teams.Count(); t++) {
        TeamClass const *team = Teams[t];
        if (team == 0 || team->House != house || team->Type == 0)
            continue;
        if (!((team->Type->Reinforce && !team->IsFullStrength) || (!team->IsForcedActive && !team->IsHasBeen)))
            continue;
        Team_Missing_Types(team, missing);
        for (int i = 0; i < missing.Count(); i++) {
            TechnoTypeClass const *type = missing[i];
            if (type == 0 || type->What_Am_I() != (RTTIType)KindTraits<T>::RTTI)
                continue;
            int index = Techno_Type_Index(type);
            if (index < 0 || index >= MAX_AI_TYPES)
                continue;
            need[index]++;
            if (team->CreationFrame < earliest[index])
                earliest[index] = team->CreationFrame;
        }
    }
    TypeList<T *> &objects = KindTraits<T>::Objects();
    for (int i = 0; i < objects.Count(); i++) {
        T const *object = objects[i];
        if (object == 0 || object->Type == 0 || !Is_Free_For(object, house))
            continue;
        int index = Techno_Type_Index(object->Type);
        if (index >= 0 && index < MAX_AI_TYPES && need[index] > 0)
            need[index]--;
    }
    int count = 0;
    int most = -1;
    int early = -1;
    int early_frame = INT_MAX;
    int types = KindTraits<T>::Types().Count();
    for (int i = 0; i < types && i < MAX_AI_TYPES; i++) {
        int n = need[i];
        if (n <= 0)
            continue;
        TechnoTypeClass const *type = KindTraits<T>::Types()[i];
        if (house->Can_Build(type, false, false) == 0)
            continue;
        if (Type_Cost_Of(type, house) > house->Available_Money())
            continue;
        if (most == -1 || most < n) {
            count = 0;
            most = n;
        }
        candidates[count++] = i;
        if (early == -1 || earliest[i] < early_frame) {
            early_frame = earliest[i];
            early = i;
        }
    }
    int r = Scen.Random.Random_Ranged(0, 0x7FFFFFFE);
    if ((double)r * RandomScale < (double)AIRule.FillEarliestTeamProbability[Diff(house)] * Percent)
        return early;
    if (count != 0)
        return candidates[Scen.Random.Random_Ranged(0, count - 1)];
    return -1;
}

// The first of the rules' harvester units the house's country owns
// (the inline loop over Rules +0x9F0).
UnitTypeClass *House_Harvester(HouseClass const *house)
{
    unsigned bit = Owner_Bit(house);
    for (int i = 0; i < Rule.HarvesterUnit.Count(); i++)
        if ((Rule.HarvesterUnit[i]->Owner & bit) != 0)
            return Rule.HarvesterUnit[i];
    return 0;
}

int Owned_Of_List(HouseClass const *house, TypeList<BuildingTypeClass *> const &list, int count)
{
    int total = 0;
    for (int i = 0; i < list.Count() && i < count; i++)
        total += house->Owned_Count(list[i]);
    return total;
}

#if RA2_YURI
// ---- Phase 9 m9.3: Yuri's economy ----
// HouseClass +0x158 / +0x15C (kept by gamemd.exe 0x00502A80 / 0x005025F0
// as objects join and leave the house): the house's units and buildings
// whose type has ResourceGatherer= / ResourceDestination= (the
// harvesters, the slave miner; the refineries). The port counts them.
void Resource_Counts(HouseClass const *house, int &gatherers, int &destinations)
{
    gatherers = 0;
    destinations = 0;
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass const *u = Units[i];
        if (u->House != house || u->Type == 0 || u->Strength <= 0 || !u->IsActive)
            continue;
        gatherers += u->Type->ResourceGatherer ? 1 : 0;
        destinations += u->Type->ResourceDestination ? 1 : 0;
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House != house || b->Type == 0 || b->Strength <= 0 || !b->IsActive)
            continue;
        gatherers += b->Type->ResourceGatherer ? 1 : 0;
        destinations += b->Type->ResourceDestination ? 1 : 0;
    }
}

// gamemd.exe 0x005051E0 (inferred name First_Ownable): the first type of
// the list the house's country may own (Owner=, RequiredHouses=,
// ForbiddenHouses=, AIBasePlanningSide=; the superweapon gate is not
// ported, as in Base.cpp's First_Owned).
BuildingTypeClass *First_Ownable(HouseClass const *house, TypeList<BuildingTypeClass *> const &list)
{
    if (house->Type == 0)
        return 0;
    unsigned bit = Owner_Bit(house);
    for (int i = 0; i < list.Count(); i++) {
        BuildingTypeClass *type = list[i];
        if (type == 0 || (type->Owner & bit) == 0)
            continue;
        if (type->RequiredHouses != 0xFFFFFFFFu && (type->RequiredHouses & bit) == 0)
            continue;
        if (type->ForbiddenHouses != 0xFFFFFFFFu && (type->ForbiddenHouses & bit) != 0)
            continue;
        if (type->AIBasePlanningSide == -1 || type->AIBasePlanningSide == house->Type->Side)
            return type;
    }
    return 0;
}

// BuildingTypeClass +0x408 UndeploysInto=: the port has no building
// undeploy; the unit whose DeploysInto= is `building` stands in for it
// (SMIN for YAREFN).
UnitTypeClass *Undeploys_Into(BuildingTypeClass const *building)
{
    if (building == 0)
        return 0;
    for (int i = 0; i < UnitTypeClass::Array.Count(); i++)
        if (UnitTypeClass::Array[i]->DeploysInto == building)
            return UnitTypeClass::Array[i];
    return 0;
}
// ---- end ----
#endif

// game.exe 0x004E8D80 (inferred name Money_Urgency, simplified): 1 when
// the house can pay neither its first refinery nor, with one, its first
// harvester (the factory parts read the remaining balance).
int Money_Urgency(HouseClass *house)
{
    if (Is_Human_Inline(house))
        return 0;
    TypeList<BuildingTypeClass *> const &refineries = Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY];
    int money = house->Available_Money();
    // finishing pass (skirmish-ai): 0x004E8DF0, nothing while a refinery
    // is the chosen building.
    for (int i = 0; i < refineries.Count(); i++)
        if (refineries[i] != 0 && house->AIData.BuildStructure == Techno_Type_Index(refineries[i]))
            return 0;
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x004FD9A0 asks the house's resource
    // destinations (+0x15C; the deployed or undeployed slave miner counts)
    // and prices its first ownable refinery.
    {
        int gatherers, destinations;
        Resource_Counts(house, gatherers, destinations);
        if (destinations < 1) {
            BuildingTypeClass *refinery = First_Ownable(house, refineries);
            if (refinery == 0)
                return 0;
            return Type_Cost_Of(refinery, house) > money ? 1 : 0;
        }
    }
#else
    if (Owned_Of_List(house, refineries, 2) < 1) {
        if (refineries.Count() == 0)
            return 0;
        return Type_Cost_Of(refineries[0], house) > money ? 1 : 0;
    }
#endif
    UnitTypeClass *harvester = House_Harvester(house);
    if (harvester == 0 || house->Owned_Count(harvester) > 0)
        return 0;
    return Type_Cost_Of(harvester, house) > money ? 1 : 0;
}

}  // namespace

// The [IQ], [AI] and [General] numbers of the AI (HouseAI.h).
void Read_AI_Rules(CCINIClass &ini)
{
    AIRulesStruct &r = AIRule;
    r.MaxIQLevels = ini.Get_Int("IQ", "MaxIQLevels", r.MaxIQLevels);
    r.IQSuperWeapons = ini.Get_Int("IQ", "SuperWeapons", r.IQSuperWeapons);
    r.IQProduction = ini.Get_Int("IQ", "Production", r.IQProduction);
    r.IQGuardArea = ini.Get_Int("IQ", "GuardArea", r.IQGuardArea);
    r.IQRepairSell = ini.Get_Int("IQ", "RepairSell", r.IQRepairSell);
    r.IQHarvester = ini.Get_Int("IQ", "Harvester", r.IQHarvester);
    r.IQSellBack = ini.Get_Int("IQ", "SellBack", r.IQSellBack);
    r.AIBaseSpacing = ini.Get_Int("AI", "AIBaseSpacing", r.AIBaseSpacing);
    r.CompEasyBonus = ini.Get_Bool("AI", "CompEasyBonus", r.CompEasyBonus);
    r.HarvestersPerRefinery = ini.Get_Int("General", "HarvestersPerRefinery", r.HarvestersPerRefinery);
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe reads the list (Rules +0x1358) by difficulty.
    Read_Three(ini, "General", "HarvestersPerRefinery", r.HarvestersPerRefineryYR);
#endif
    r.PlacementDelay = ini.Get_Double("General", "PlacementDelay", r.PlacementDelay);
    r.AIRestrictReplaceTime = ini.Get_Int("General", "AIRestrictReplaceTime", r.AIRestrictReplaceTime);
    r.AISafeDistance = ini.Get_Int("General", "AISafeDistance", r.AISafeDistance);
    r.Stray = ini.Get_Lepton("General", "Stray", r.Stray);
    r.RelaxedStray = ini.Get_Lepton("General", "RelaxedStray", r.RelaxedStray);
    Read_Three(ini, "General", "TeamDelays", r.TeamDelays);
    Read_Three(ini, "General", "AlliedBaseDefenseCounts", r.AlliedBaseDefenseCounts);
    Read_Three(ini, "General", "SovietBaseDefenseCounts", r.SovietBaseDefenseCounts);
    Read_Three(ini, "General", "AIPickWallDefensePercent", r.AIPickWallDefensePercent);
    Read_Three(ini, "General", "AIHateDelays", r.AIHateDelays);
    Read_Three(ini, "General", "FillEarliestTeamProbability", r.FillEarliestTeamProbability);
    Read_Three(ini, "General", "MinimumAIDefensiveTeams", r.MinimumAIDefensiveTeams);
    Read_Three(ini, "General", "MaximumAIDefensiveTeams", r.MaximumAIDefensiveTeams);
    Read_Three(ini, "General", "TotalAITeamCap", r.TotalAITeamCap);
    r.MaximumBaseDefenseValue = ini.Get_Int("AI", "MaximumBaseDefenseValue", r.MaximumBaseDefenseValue);
    r.UseMinDefenseRule = ini.Get_Bool("General", "UseMinDefenseRule", r.UseMinDefenseRule);
    r.AIMinorSuperReadyPercent = (float)ini.Get_Double("General", "AIMinorSuperReadyPercent", r.AIMinorSuperReadyPercent);
}

// game.exe 0x004E18C0's AI fields
HouseClass::AIStruct::AIStruct(void) :
    AutoBaseBuilding(false),
    NodeLogic(true),
    BaseSearch(false),
    Mode(0),
    AIMode(0),
    LastAttackFrame(0),
    EnemyHouse(-1),
    ExpertTimerStart(Frame),
    ExpertTimerLength(0),
    EnemyTimerStart(Frame),
    EnemyTimerLength(0),
    TeamTimerStart(Frame),
    TeamTimerLength(1),
    BuildStructure(-1),
    BuildUnit(-1),
    BuildInfantry(-1),
    BuildAircraft(-1),
    HasBaseCenter(false)
{
    BaseCenter.X = 0;
    BaseCenter.Y = 0;
}

// game.exe 0x004E18C0 (the anger nodes): every existing house gets a node
// for the new one and the new one a node for each (anger 0).
void HouseClass::AI_Link_Anger(void)
{
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *other = Houses[i];
        if (other == this)
            continue;
        AngerStruct a;
        a.House = this;
        a.Anger = 0;
        other->AIData.AngerNodes.Add(a);
        a.House = other;
        AIData.AngerNodes.Add(a);
    }
}

void HouseClass::AI_Unlink_Anger(void)
{
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *other = Houses[i];
        if (other == this)
            continue;
        TypeList<AngerStruct> &nodes = other->AIData.AngerNodes;
        for (int n = nodes.Count() - 1; n >= 0; n--)
            if (nodes[n].House == this)
                nodes.Delete(n);
        if (other->AIData.EnemyHouse == ArrayIndex)
            other->AIData.EnemyHouse = -1;
    }
}

// game.exe 0x004E2E40 (the IQ, the handicap of Rules [Easy]/[Normal]/
// [Difficult] (m5.3 finishing, Combat.cpp) and the team delay timer).
void HouseClass::Set_IQ(int iq)
{
    IQ = iq;
    Assign_Handicap(this, iq);
    AIData.TeamTimerStart = Frame;
    AIData.TeamTimerLength = AIRule.TeamDelays[Diff(this)] + ArrayIndex * 0xAF;
}

// game.exe 0x004EEBA0
void HouseClass::Update_Anger(int amount, HouseClass *house)
{
    TypeList<AngerStruct> &nodes = AIData.AngerNodes;
    for (int i = 0; i < nodes.Count(); i++)
        if (nodes[i].House == house)
            nodes[i].Anger += amount;
    int most = 0;
    HouseClass *enemy = 0;
    for (int i = 0; i < nodes.Count(); i++) {
        HouseClass *other = nodes[i].House;
        if (most < nodes[i].Anger && !other->IsDefeated && other != this && other->ArrayIndex != ArrayIndex
            && (other->ArrayIndex == -1 || (AllyMask & (1u << (other->ArrayIndex & 0x1F))) == 0)) {
            most = nodes[i].Anger;
            enemy = other;
        }
    }
    AIData.EnemyHouse = enemy != 0 ? enemy->ArrayIndex : -1;
}

// game.exe 0x004E8990
int HouseClass::Expert_AI(void)
{
    // The enemy: the nearest other house by start position (anger 1).
    if (Time_Left(AIData.EnemyTimerStart, AIData.EnemyTimerLength) == 0 && AIData.EnemyHouse == -1
        && SessionType != 0 && !Is_Passive(this)
        && (StartCoord.X != 0 || StartCoord.Y != 0 || StartCoord.Z != 0)) {
        HouseClass *nearest = 0;
        int best = INT_MAX;
        for (int i = 0; i < Houses.Count(); i++) {
            HouseClass *other = Houses[i];
            if (other == this || Is_Passive(other) || other->IsDefeated)
                continue;
            int dx = other->StartCoord.X - StartCoord.X;
            int dy = other->StartCoord.Y - StartCoord.Y;
            int dz = other->StartCoord.Z - StartCoord.Z;
            int d = Ftol_Int(Fast_Sqrt((double)dy * (double)dy + (double)dz * (double)dz + (double)dx * (double)dx));
            if (d < best) {
                nearest = other;
                best = d;
            }
        }
        if (nearest != 0)
            Update_Anger(1, nearest);
    }
    // A defeated enemy: its anger back, no enemy.
    if (AIData.EnemyHouse != -1 && AIData.EnemyHouse < Houses.Count() && Houses[AIData.EnemyHouse]->IsDefeated) {
        HouseClass *enemy = Houses[AIData.EnemyHouse];
        TypeList<AngerStruct> &nodes = AIData.AngerNodes;
        for (int i = 0; i < nodes.Count(); i++) {
            if (nodes[i].House == enemy) {
                Update_Anger(-nodes[i].Anger, enemy);
                break;
            }
        }
        AIData.EnemyHouse = -1;
    }
    // 0x004F3910 (the superweapons' AI): not ported for Red Alert 2.
#if RA2_YURI
    // gamemd.exe 0x005098F0, called here when skirmish or the AI's IQ
    // allows ([IQ] SuperWeapons).
    if (SessionType != 0 || AIRule.IQSuperWeapons <= IQLevel2)
        House_AI_Supers(this);
#endif
    if (AIData.AIMode == 4) {
        // finishing pass (skirmish-ai): IHouse +0x34 / +0x38.
        AI_Fire_Sale(this);
        AI_All_To_Hunt(this);
    } else {
        int money = Available_Money();
        if (AIData.AIMode == 0 && money < 25)
            AIData.AIMode = 1;
        if (AIData.AIMode == 1 && money > 24)
            AIData.AIMode = 0;
        bool keep = false;
        if (AIData.AIMode == 3) {
            if (AIData.LastAttackFrame + 900 < Frame)
                AIData.AIMode = 0;
            keep = AIData.AIMode == 3;
        }
        if (!keep && Frame < AIData.LastAttackFrame + 900)
            AIData.AIMode = 3;
    }
    if (SessionType != 0) {
        // The urgencies: the fire sale (4: buildings but no factory) and
        // raising money (0x004E8D80 / 0x004E90F0, the AI's sale).
        int fire = 0;
        if (AIData.AIMode != 3 && CurrentBuildingCount >= 1) {
            bool factory = false;
            for (int i = 0; i < Buildings.Count() && !factory; i++) {
                BuildingClass const *b = Buildings[i];
                if (b->House == this && b->IsActive && !b->IsInLimbo && b->Type != 0 && b->Type->FactoryType != 0)
                    factory = true;
            }
            fire = factory ? 0 : 4;
        }
        int money = Money_Urgency(this);
        // finishing pass (skirmish-ai): the urgencies acted on.
        for (int level = 4; level > 0; level--) {
            if (fire == level && CurrentBuildingCount > 0 && level == 4) {
                AI_Fire_Sale(this);
                AI_All_To_Hunt(this);
            }
            if (money == level) {
#if RA2_YURI
                // Phase 9 m9.3: the destinations (+0x15C), as Money_Urgency.
                int gatherers, destinations;
                Resource_Counts(this, gatherers, destinations);
                bool refinery = destinations > 0;
#else
                bool refinery = Owned_Of_List(this, Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY], 2) > 0;
#endif
                AI_Raise_Money(this, refinery ? House_Harvester(this) : 0);
            }
        }
    }
    return Scen.Random.Random_Ranged(1, 7) + 0x69;
}

// game.exe 0x004E9C90
void HouseClass::AI_Unit(void)
{
    if (AIData.BuildUnit != -1)
        return;
    UnitTypeClass *harvester = House_Harvester(this);
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x004FEA60 (the YR AI_Unit): the harvesters
    // per refinery come from HarvestersPerRefinery= by difficulty times
    // the resource destinations (+0x15C), the gatherers (+0x158) are
    // counted against it (AISlaveMinerNumber= with no ownable refinery);
    // a house without a harvester of its own builds its refinery's
    // UndeploysInto= (the slave miner) up to AISlaveMinerNumber=.
    {
        Read_Slave_Rules();
        int gatherers, destinations;
        Resource_Counts(this, gatherers, destinations);
        TypeList<BuildingTypeClass *> const &refineries = Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY];
        BuildingTypeClass *refinery = First_Ownable(this, refineries);
        if (harvester != 0) {
            int limit = AIRule.HarvestersPerRefineryYR[Diff(this)] * destinations;
            if (refinery == 0)
                limit = SlaveRules.AISlaveMinerNumber[Diff(this)];
            if (IQLevel2 >= AIRule.IQHarvester && !Economy.NoOreLeft && !Is_Human_Inline(this) &&
                gatherers < limit && (unsigned)harvester->TechLevel <= (unsigned)TechLevel) {
                AIData.BuildUnit = Techno_Type_Index(harvester);
                return;
            }
        } else if (gatherers < SlaveRules.AISlaveMinerNumber[Diff(this)]) {
            UnitTypeClass *miner = Undeploys_Into(refinery);
            if (miner != 0) {
                AIData.BuildUnit = Techno_Type_Index(miner);
                RA2Log("m9.3: %s builds %s (%d gatherers of %d) frame %d", Type != 0 ? Type->ID : "-",
                       miner->ID, gatherers, SlaveRules.AISlaveMinerNumber[Diff(this)], Frame);
                return;
            }
        }
        AIData.BuildUnit = Choose_Team_Type<UnitClass>(this);
        return;
    }
#endif
    if (harvester != 0 && IQLevel2 >= AIRule.IQHarvester && !Economy.NoOreLeft && !Is_Human_Inline(this)) {
        TypeList<BuildingTypeClass *> const &refineries = Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY];
        int harvesters = Owned_Count(harvester);
        if (harvesters < AIRule.HarvestersPerRefinery * Owned_Of_List(this, refineries, 2)
            && (unsigned)harvester->TechLevel <= (unsigned)TechLevel) {
            AIData.BuildUnit = Techno_Type_Index(harvester);
            return;
        }
    }
    AIData.BuildUnit = Choose_Team_Type<UnitClass>(this);
}

// game.exe 0x004EA1B0
void HouseClass::AI_Infantry(void)
{
    if (AIData.BuildInfantry != -1)
        return;
    AIData.BuildInfantry = Choose_Team_Type<InfantryClass>(this);
}

// game.exe 0x004EA4D0
void HouseClass::AI_Aircraft(void)
{
    if (AIData.BuildAircraft != -1)
        return;
    AIData.BuildAircraft = Choose_Team_Type<AircraftClass>(this);
}

// game.exe 0x004E74C0
int HouseClass::Suggest_New_Object(int rtti) const
{
    switch (rtti) {
    case RTTI_UNIT:
    case RTTI_UNITTYPE:
        return AIData.BuildUnit;
    case RTTI_AIRCRAFT:
    case RTTI_AIRCRAFTTYPE:
        return AIData.BuildAircraft;
    case RTTI_BUILDING:
    case RTTI_BUILDINGTYPE:
        return AIData.BuildStructure;
    case RTTI_INFANTRY:
    case RTTI_INFANTRYTYPE:
        return AIData.BuildInfantry;
    default:
        return -1;
    }
}

namespace {

// game.exe 0x0041D0F0 / 0x0041CD50 (the comparator): the count of the
// condition object `house` owns against the trigger's number.
bool Compare_Owned(AITriggerTypeClass const *trigger, HouseClass const *house)
{
    if (house == 0)
        return false;
    int count = trigger->ConditionObject != 0 ? house->Owned_Count(trigger->ConditionObject) : 0;
    unsigned char const *c = trigger->Comparator;
    int value = c[0] | (c[1] << 8) | (c[2] << 16) | (c[3] << 24);
    int op = c[4] | (c[5] << 8) | (c[6] << 16) | (c[7] << 24);
    switch (op) {
    case 0:
        return count < value;
    case 1:
        return count <= value;
    case 2:
        return count == value;
    case 3:
        return value <= count;
    case 4:
        return value < count;
    case 5:
        return count != value;
    default:
        return false;
    }
}

int Team_Count(HouseClass const *house, TeamTypeClass const *type)
{
    int count = 0;
    for (int i = 0; i < Teams.Count(); i++)
        if (Teams[i] != 0 && Teams[i]->House == house && Teams[i]->Type == type)
            count++;
    return count;
}

// game.exe 0x006C0010 (TeamTypeClass, inferred name Can_Recruit): `techno`
// of `house` could join a team of `team`.
static bool Team_Type_Can_Recruit(TeamTypeClass const *team, FootClass const *techno, HouseClass const *house)
{
    TeamClass const *old = Team_Of(techno);
    if (old != 0 && old->Type == team)
        return false;
    if (techno->Strength <= 0 || !techno->IsActive || techno->IsInLimbo)
        return false;
    if (techno->Has_Any_Link())
        return false;
    if (techno->House != house)
        return false;
    MissionType mission = techno->Get_Mission();
    if (mission != MISSION_NONE && !Is_Recruitable_Mission(mission))
        return false;
    if (!techno->AutocreateNo && !team->Autocreate)
        return false;
    if (!techno->AutocreateYes && team->Autocreate)
        return false;
    if (old != 0 && old->Type->Priority >= team->Priority)
        return false;
    if (techno->What_Am_I() == RTTI_AIRCRAFT) {
        WeaponStruct const *weapon = techno->Get_Weapon(0);
        if (weapon != 0 && weapon->WeaponType != 0 && techno->Ammo == 0)
            return false;
    }
    return true;
}

// game.exe 0x004F3630 (HouseClass, inferred name Can_Make_Team): every type
// of the task force can be built by a powered factory of `house`
// (TechnoTypeClass vtable +0x94 Who_Can_Build_Me(1, 1, 0, house)); in the
// campaign an existing recruitable object of the type will do instead.
static bool House_Can_Make_Team(HouseClass const *house, TeamTypeClass const *team)
{
    if (team == 0 || team->TaskForce == 0)
        return false;
    TaskForceClass const *force = team->TaskForce;
    for (int i = 0; i < force->Count; i++) {
        TechnoTypeClass const *type = force->Entries[i].Type;
        if (type != 0 && house->Who_Can_Build(type, true, false) != 0)
            continue;
        if (SessionType != 0)
            return false;
        // The exe walks every techno (0x00865F3C) from the last; only foot
        // objects can be of a task force's type.
        bool found = false;
        for (int u = Units.Count() - 1; !found && u >= 0; u--)
            found = Units[u]->House == house && Units[u]->Techno_Type_Class() == type &&
                    Team_Type_Can_Recruit(team, Units[u], house);
        for (int n = Infantry.Count() - 1; !found && n >= 0; n--)
            found = Infantry[n]->House == house && Infantry[n]->Techno_Type_Class() == type &&
                    Team_Type_Can_Recruit(team, Infantry[n], house);
        for (int a = Aircraft.Count() - 1; !found && a >= 0; a--)
            found = Aircraft[a]->House == house && Aircraft[a]->Techno_Type_Class() == type &&
                    Team_Type_Can_Recruit(team, Aircraft[a], house);
        if (!found)
            return false;
    }
    return true;
}

// game.exe 0x0041E130 (AITriggerTypeClass, inferred name Team_Zone_Valid):
// a team without naval members can reach `enemy`'s start from `house`'s in
// the team's MovementZone; an amphibious (transport) team is wanted only
// when the land route is missing and the amphibious zone (5) connects.
static bool Team_Zone_Valid(TeamTypeClass const *team, HouseClass const *house, HouseClass const *enemy)
{
    if (!team->NoNaval || enemy == 0)
        return true;
    CellStruct own = Make_Cell(house->StartCoord.X / 256, house->StartCoord.Y / 256);
    CellStruct far_cell = Make_Cell(enemy->StartCoord.X / 256, enemy->StartCoord.Y / 256);
    int mz = team->MovementZone;
    if (!team->HasAmphibious)
        return Map_Movement_Zone_Type(far_cell, mz, false) == Map_Movement_Zone_Type(own, mz, false);
    if (Map_Movement_Zone_Type(far_cell, mz, false) == Map_Movement_Zone_Type(own, mz, false))
        return false;
    return Map_Movement_Zone_Type(far_cell, 5, false) == Map_Movement_Zone_Type(own, 5, false);
}

// AI attack pass: game.exe 0x0041D330 / 0x0041D3E0 (conditions 5 and 6)
// and script action 0x37's test: the house's first super of the kind
// (SuperWeaponType +0xB4: 1 Iron Curtain, 3 Chronosphere), 0 none.
SuperClass *First_Super_Of_Kind(HouseClass const *house, int kind)
{
    if (house == 0)
        return 0;
    for (int i = 0; i < house->SuperList.Count(); i++)
        if (house->SuperList[i]->Type->Type == kind)
            return house->SuperList[i];
    return 0;
}

// The super is present and charged to AIMinorSuperReadyPercent (the time
// left over RechargeTime at most 1 - the percentage, in floats as the exe).
bool Super_Nearly_Ready(SuperClass const *super)
{
    if (super == 0 || !super->IsPresent)
        return false;
    float left = (float)super->Time_Left() / (float)super->Type->RechargeTime;
    return left <= 1.0f - AIRule.AIMinorSuperReadyPercent;
}

// game.exe 0x0041CEF0 (condition 7): the last house of the side
// "Civilian" (HouseType +0xBC) against the comparator; none: false.
bool Neutral_Owns(AITriggerTypeClass const *trigger)
{
    int side = SideClass::Find_Index("Civilian");
    HouseClass *neutral = 0;
    for (int i = 0; i < Houses.Count(); i++)
        if (Houses[i]->Type != 0 && Houses[i]->Type->Side == side)
            neutral = Houses[i];
    if (neutral == 0)
        return false;
    return Compare_Owned(trigger, neutral);
}

// game.exe 0x0041C990 (AITriggerTypeClass, inferred name Is_Valid): the
// trigger may make its teams for `house` against `enemy`; `no_defense`
// rejects the base defense triggers. With UseMinDefenseRule a house with
// fewer base defense teams (+0x555C) than MinimumAIDefensiveTeams takes
// only defense triggers (AI attack pass: the reference's first team is
// 'Soviet Base Defense Infantry', seed 0x017E9022).
bool Trigger_Valid(AITriggerTypeClass const *trigger, HouseClass *house, HouseClass *enemy, bool no_defense)
{
    TeamTypeClass const *team1 = trigger->Team1;
    TeamTypeClass const *team2 = trigger->Team2;
    if (team1 == 0)
        return false;
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x0041E720 counts a trigger as base defense
    // when either team is (game.exe: the first, and the second if any);
    // Yuri's guard triggers pair a defense team with a non-defense one.
    bool defense = team1->IsBaseDefense || (team2 != 0 && team2->IsBaseDefense);
#else
    bool defense = team1->IsBaseDefense && (team2 == 0 || team2->IsBaseDefense);
#endif
    if (enemy == 0
        || (AIRule.UseMinDefenseRule && house->BaseDefenseTeams < AIRule.MinimumAIDefensiveTeams[Diff(house)])) {
        if (!defense)
            return false;
        if (no_defense)
            return false;
    } else if (defense && no_defense) {
        return false;
    }
    if (!trigger->IsEnabled)
        return false;
    if (SessionType == 0) {
        if (!(Diff(house) == 0 ? trigger->Hard : (Diff(house) == 1 ? trigger->Normal : trigger->Easy)))
            return false;
    } else {
        if (!trigger->IsForSkirmish)
            return false;
        if (!(Diff(house) == 0 ? trigger->Hard : (Diff(house) == 1 ? trigger->Normal : trigger->Easy)))
            return false;
    }
    if (trigger->HouseKind == 0)
        return false;
    if (trigger->HouseKind == 1 && (house->Type == 0 || house->Type->ArrayIndex != trigger->HouseType))
        return false;
    if (trigger->Side == 1 && house->Side != 0)
        return false;
    if (trigger->Side == 2 && house->Side != 1)
        return false;
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x0041E720 (0x0041E885): Side 3 is Yuri's
    // (the house's side 2); without it every house took Yuri's teams and
    // Yuri none of its own kind.
    if (trigger->Side == 3 && house->Side != 2)
        return false;
#endif
    if (house->TechLevel < trigger->TechLevel)
        return false;
    bool ok;
    if (enemy == 0) {
        ok = trigger->ConditionType == 1 ? Compare_Owned(trigger, house) : trigger->ConditionType == -1;
    } else {
        switch (trigger->ConditionType) {
        case -1:
            ok = true;
            break;
        case 0:
            ok = Compare_Owned(trigger, enemy);
            break;
        case 1:
            ok = Compare_Owned(trigger, house);
            break;
        case 4: {
            // AITriggerTypeClass::HouseCredits: the enemy's money.
            unsigned char const *c = trigger->Comparator;
            int value = c[0] | (c[1] << 8) | (c[2] << 16) | (c[3] << 24);
            int op = c[4] | (c[5] << 8) | (c[6] << 16) | (c[7] << 24);
            int money = enemy->Available_Money();
            ok = op == 0 ? money < value
                 : op == 1 ? money <= value
                 : op == 2 ? money == value
                 : op == 3 ? value <= money
                 : op == 4 ? value < money
                 : op == 5 ? money != value
                           : false;
            break;
        }
        case 2:
        case 3: {
            // The enemy's power (IHouse +0x20 output - +0x24 drain) below
            // 100 (yellow) or below 0 (red).
            int surplus = enemy->Production.PowerOutput - enemy->Production.PowerDrain;
            ok = trigger->ConditionType == 2 ? surplus < 100 : surplus < 0;
            break;
        }
        case 5:
            ok = Super_Nearly_Ready(First_Super_Of_Kind(house, 1));
            break;
        case 6:
            ok = Super_Nearly_Ready(First_Super_Of_Kind(house, 3));
            break;
        case 7:
            ok = Neutral_Owns(trigger);
            break;
        default:
            ok = false;
            break;
        }
    }
    if (!ok)
        return false;
    if (!Team_Zone_Valid(team1, house, enemy))
        return false;
    if (team2 != 0 && !Team_Zone_Valid(team2, house, enemy))
        return false;
    if (!House_Can_Make_Team(house, team1))
        return false;
    if (team2 != 0 && !House_Can_Make_Team(house, team2))
        return false;
    if (team1->Max >= 0 && team1->Max <= Team_Count(house, team1))
        return false;
    if (team2 != 0 && team2->Max >= 0 && team2->Max <= Team_Count(house, team2))
        return false;
    return true;
}

struct WeightStruct {
    AITriggerTypeClass *Trigger;
    int Weight;
};

// game.exe 0x006BED50 (inferred name Suggested_Teams): the team types of
// one AITriggerType picked by weight (Random_Ranged(1, 100) against
// RatioAITriggerTeam first, then Random_Ranged(1, total)); empty when a
// team of a picked type is still being formed.
void Suggested_Teams(HouseClass *house, TypeList<TeamTypeClass *> &list)
{
    static TypeList<WeightStruct> weights;
    list.Clear();
    weights.Clear();
    HouseClass *enemy = 0;
    if (house->AIData.EnemyHouse != -1 && house->AIData.EnemyHouse < Houses.Count())
        enemy = Houses[house->AIData.EnemyHouse];
    int r = Scen.Random.Random_Ranged(1, 100);
    if (r <= house->RatioAITriggerTeam && house->AITriggersActive) {
        int d = Diff(house);
        int teams = 0;
        int defense = 0;
        for (int i = 0; i < Teams.Count(); i++) {
            if (Teams[i]->House != house)
                continue;
            teams++;
            if (Teams[i]->Type != 0 && Teams[i]->Type->IsBaseDefense)
                defense++;
        }
        bool no_defense = false;
        if (teams < AIRule.TotalAITeamCap[d] || defense < teams / 2) {
            if (AIRule.MaximumAIDefensiveTeams[d] < defense)
                no_defense = true;
        } else {
            // At the cap: the oldest base defense team disbands.
            TeamClass *oldest = 0;
            int frame = INT_MAX;
            for (int i = 0; i < Teams.Count(); i++) {
                TeamClass *t = Teams[i];
                if (t->House == house && t->Type != 0 && t->Type->IsBaseDefense && t->CreationFrame < frame) {
                    oldest = t;
                    frame = t->CreationFrame;
                }
            }
            if (oldest != 0) {
                teams--;
                no_defense = true;
                oldest->Remove();
            }
        }
        if (teams < AIRule.TotalAITeamCap[d]) {
            int total = 0;
            bool infinite = false;
            for (int i = 0; i < AITriggerTypes.Count(); i++) {
                AITriggerTypeClass *trigger = AITriggerTypes[i];
                if (trigger == 0 || !Trigger_Valid(trigger, house, enemy, no_defense))
                    continue;
                int weight = Ftol_Int(trigger->Weight);
                if (weight == 5000) {
                    if (!infinite) {
                        infinite = true;
                        total = 0;
                        weights.Clear();
                        if (AI_Verbose())
                            RA2Log("Infinite weight AIT hit, clearing others");
                    }
                } else if (infinite) {
                    continue;
                }
                WeightStruct w;
                w.Trigger = trigger;
                w.Weight = weight;
                weights.Add(w);
                total += weight;
            }
            if (total != 0 && weights.Count() != 0) {
                int pick = Scen.Random.Random_Ranged(1, total);
                int sum = 0;
                for (int i = 0; i < weights.Count(); i++) {
                    sum += weights[i].Weight;
                    if (pick <= sum) {
                        AITriggerTypeClass *trigger = weights[i].Trigger;
                        if (trigger->Team1 != 0)
                            list.Add(trigger->Team1);
                        if (trigger->Team2 != 0)
                            list.Add(trigger->Team2);
                        break;
                    }
                }
            }
        }
    }
    // Nothing while a team of a picked type is still forming.
    for (int i = 0; i < Teams.Count(); i++) {
        TeamClass const *t = Teams[i];
        if (t->House != house || !(t->IsReforming || !t->IsMoving))
            continue;
        for (int n = 0; n < list.Count(); n++) {
            if (t->Type == list[n]) {
                list.Clear();
                return;
            }
        }
    }
    for (int i = 0; i < list.Count(); i++)
        list[i]->Autocreate = true;
}

}  // namespace

// game.exe 0x004E4110 (the AI parts; see House.h)
void HouseClass::AI(void)
{
    // Every 100 frames the anger cools (down to 1).
    if (Frame % 100 == 0) {
        TypeList<AngerStruct> &nodes = AIData.AngerNodes;
        for (int i = 0; i < nodes.Count(); i++)
            if (nodes[i].Anger > 1)
                nodes[i].Anger--;
    }
    bool ai = !Is_Human_Inline(this);
    if (ai && (AIData.AutoBaseBuilding || IQLevel2 >= AIRule.IQProduction)) {
        AIData.AutoBaseBuilding = true;
        ProductionStarted = true;
        AutocreateAllowed = true;
    }
    // The team delay timer: the teams of a weighted AITriggerType.
    if (Time_Left(AIData.TeamTimerStart, AIData.TeamTimerLength) == 0 && ai && !Is_Passive(this)) {
        static TypeList<TeamTypeClass *> teams;
        Suggested_Teams(this, teams);
        for (int i = 0; i < teams.Count(); i++)
            teams[i]->Create_One_Of(this);
        AIData.TeamTimerStart = Frame;
        AIData.TeamTimerLength = AIRule.TeamDelays[Diff(this)];
    }
    // m5.9: the win/lose flags, the supers and the defeat check, right
    // before the trigger part as in main's house loop.
    House_Victory_AI(this);
    // 0x004E4B72: the house's triggers every 8 frames (m5.6).
    House_Triggers_AI(this);
    if (Time_Left(AIData.ExpertTimerStart, AIData.ExpertTimerLength) == 0 && ai && !Is_Passive(this)) {
        int delay = Expert_AI();
        AIData.ExpertTimerStart = Frame;
        AIData.ExpertTimerLength = delay;
    }
    if (ai && !Is_Passive(this)) {
        int mode = AIData.Mode;
        if (mode == 0 || SessionType == 0) {
            AI_Building();
            AI_Unit();
            AI_Infantry();
            AI_Aircraft();
        } else if (mode == 1) {
            AI_Building();
            int b = AIData.BuildStructure;
            if (b == -1 || Who_Can_Build(BuildingTypeClass::Array[b], true, true) == 0) {
                AI_Unit();
                AI_Infantry();
                AI_Aircraft();
            }
        } else if (mode == 2) {
            AI_Unit();
            UnitTypeClass *harvester = House_Harvester(this);
            if (harvester == 0 || AIData.BuildUnit != Techno_Type_Index(harvester)) {
                AI_Infantry();
                AI_Aircraft();
            }
            bool idle = AIData.BuildUnit == -1 && AIData.BuildInfantry == -1 && AIData.BuildAircraft == -1;
            if (AIData.BuildUnit != -1
                && Who_Can_Build(UnitTypeClass::Array[AIData.BuildUnit], true, true) == 0)
                idle = true;
            if (AIData.BuildInfantry != -1
                && Who_Can_Build(InfantryTypeClass::Array[AIData.BuildInfantry], true, true) == 0)
                idle = true;
            if ((AIData.BuildAircraft != -1
                 && Who_Can_Build(AircraftTypeClass::Array[AIData.BuildAircraft], true, true) == 0)
                || idle)
                AI_Building();
        }
    }
}

// LogicClass::AI step 15 (m5.5): every house's AI in house order.
void Logic_Houses_AI(void)
{
    for (int i = 0; i < Houses.Count(); i++)
        Houses[i]->AI();
    AI_Log_Frame();
    // AI attack pass: the reference's NEW/MIS lines (ra2crc) with
    // RA2_AI_MIS=1 (and RA2_AI_LOG), for comparing missions with ra2ref.
    static int mis = -1;
    if (mis == -1) {
        char const *e = RA2GetEnv("RA2_AI_MIS");
        mis = e != 0 && e[0] != 0 && e[0] != '0';
    }
    if (mis)
        AI_Log_Objects();
}

namespace {

int Teams_Of(HouseClass const *house)
{
    int count = 0;
    for (int i = 0; i < Teams.Count(); i++)
        if (Teams[i]->House == house)
            count++;
    return count;
}

}  // namespace

// RA2_AI_LOG: every 30 frames a line per computer house (compare with
// tools/ra2ref-peek/ra2crc.c's HOUSE lines).
bool AI_Verbose(void)
{
    static int enabled = -1;
    if (enabled == -1) {
        char const *e = RA2GetEnv("RA2_AI_LOG");
        enabled = e != 0 && e[0] != 0 && e[0] != '0';
    }
    return enabled != 0;
}

void AI_Log_Frame(void)
{
    if (!AI_Verbose() || Frame % 30 != 0)
        return;
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass const *h = Houses[i];
        RA2LogAlways("HOUSE frame %d index %d money %d buildings %d units %d infantry %d choice %d %d %d %d "
                     "nodes %d enemy %d teams %d",
                     Frame, h->ArrayIndex, h->Balance, h->CurrentBuildingCount, h->CurrentUnitCount,
                     h->CurrentInfantryCount, h->AIData.BuildStructure, h->AIData.BuildUnit,
                     h->AIData.BuildInfantry, h->AIData.BuildAircraft, h->AIData.Nodes.Count(),
                     h->AIData.EnemyHouse, Teams_Of(h));
    }
    // The computer houses' harvesters (m5.8's Mission_Harvest status).
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass const *u = Units[i];
        if (u->Type == 0 || !u->Type->Harvester || u->House == 0 || Is_Human_Inline(u->House) || u->IsInLimbo)
            continue;
        RA2LogAlways("AIHARVX frame %d %ld cell %d,%d mission %d queue %d status %d nav %d team %d",
                     Frame, (long)u->UniqueID, u->Get_Cell().X, u->Get_Cell().Y, u->Mission,
                     u->MissionQueue, u->Status, u->NavCom != 0 ? 1 : 0, Team_Of(u) != 0 ? 1 : 0);
    }
    // The running teams: the line, how many members are farther than the
    // stray distance from the target, the farthest's distance and mission.
    for (int i = 0; i < Teams.Count(); i++) {
        TeamClass const *t = Teams[i];
        if (t->Removed || !t->IsMoving || t->Script == 0 || !t->HasQueuedTarget)
            continue;
        CoordStruct target = Cell_Coord(t->QueuedTarget, 0);
        int far = 0;
        int farthest = 0;
        int mission = -1;
        int ordered = 0;
        int fx = 0, fy = 0;
        bool nav = false;
        char const *ftype = "-";
        int fqueue = -1;
        char tar[32] = "none";
        char navs[48] = "-";
        for (int m = 0; m < t->Members.Count(); m++) {
            CoordStruct c = t->Members[m]->Center_Coord();
            double dx = (double)(c.X - target.X);
            double dy = (double)(c.Y - target.Y);
            int d = Ftol_Int(Fast_Sqrt(dx * dx + dy * dy));
            if (d > AI_Team_Stray(t))
                far++;
            if (d > farthest) {
                farthest = d;
                mission = t->Members[m]->Mission;
                ordered = t->MemberOrdered[m];
                fx = t->Members[m]->Get_Cell().X;
                fy = t->Members[m]->Get_Cell().Y;
                nav = t->Members[m]->NavCom != 0;
                FootClass const *fm = t->Members[m];
                ftype = fm->Techno_Type_Class() != 0 ? fm->Techno_Type_Class()->ID : "?";
                fqueue = (int)fm->MissionQueue;
                if (fm->TarCom != 0) {
                    CellStruct tc = Coord_Cell(fm->TarCom->Center_Coord());
                    sprintf(tar, "%d@%d,%d", (int)fm->TarCom->What_Am_I(), tc.X, tc.Y);
                } else {
                    strcpy(tar, "none");
                }
                if (fm->NavCom != 0) {
                    CellStruct nc = Coord_Cell(fm->NavCom->Center_Coord());
                    sprintf(navs, "%d,%d mv %d pd %d", nc.X, nc.Y,
                            fm->Locomotor != 0 && fm->Locomotor->Is_Moving() ? 1 : 0, fm->PathDirections[0]);
                } else {
                    strcpy(navs, "-");
                }
            }
        }
        RA2LogAlways("TEAM frame %d %s line %d action %d target %d,%d members %d far %d farthest %d mission %d ordered %d step %d at %d,%d nav %d type %s queue %d tarcom %s navcom %s",
                     Frame, t->Type->ID, t->Script->CurrentMission, t->Script->Get_Current_Action().Action,
                     t->QueuedTarget.X, t->QueuedTarget.Y, t->Members.Count(), far, farthest, mission, ordered, t->Step, fx, fy, nav ? 1 : 0,
                     ftype, fqueue, tar, navs);
    }
}

// ---- Phase 5 finishing pass (skirmish-ai): the reference tool's lines ----
namespace {

// Seen objects and their last mission, keyed by unique ID (port only:
// an open-addressed table, no allocation per frame).
enum { AI_LOG_SLOTS = 8192 };
long AILogId[AI_LOG_SLOTS];
int AILogMission[AI_LOG_SLOTS];

int *AI_Log_Slot(long id, bool &fresh)
{
    unsigned slot = (unsigned)id * 2654435761u % AI_LOG_SLOTS;
    for (int tries = 0; tries < AI_LOG_SLOTS; tries++, slot = (slot + 1) % AI_LOG_SLOTS) {
        if (AILogId[slot] == id) {
            fresh = false;
            return &AILogMission[slot];
        }
        if (AILogId[slot] == 0) {
            AILogId[slot] = id;
            AILogMission[slot] = -99;
            fresh = true;
            return &AILogMission[slot];
        }
    }
    return 0;
}

void AI_Log_Techno(TechnoClass const *t, char const *kind, char const *type)
{
    bool fresh = false;
    int *last = AI_Log_Slot((long)t->UniqueID, fresh);
    if (last == 0)
        return;
    int house = t->House != 0 ? t->House->ArrayIndex : -1;
    if (fresh)
        RA2LogAlways("NEW frame %d %s %s house %d x %d y %d", Frame, kind, type, house, t->Coord.X / 256,
                     t->Coord.Y / 256);
    if (*last == (int)t->Mission)
        return;
    *last = (int)t->Mission;
    RA2LogAlways("MIS frame %d %s %s house %d cell %d,%d mission %d queue %d status %d", Frame, kind, type, house,
                 t->Coord.X / 256, t->Coord.Y / 256, (int)t->Mission, (int)t->MissionQueue, t->Status);
}

}  // namespace

void AI_Log_Objects(void)
{
    if (!AI_Verbose())
        return;
    for (int i = 0; i < Buildings.Count(); i++)
        AI_Log_Techno(Buildings[i], "bld", Buildings[i]->Type != 0 ? Buildings[i]->Type->ID : "?");
    for (int i = 0; i < Units.Count(); i++)
        AI_Log_Techno(Units[i], "unit", Units[i]->Type != 0 ? Units[i]->Type->ID : "?");
    for (int i = 0; i < Infantry.Count(); i++)
        AI_Log_Techno(Infantry[i], "inf", Infantry[i]->Type != 0 ? Infantry[i]->Type->ID : "?");
    if (Frame % 30 != 0)
        return;
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass const *u = Units[i];
        if (u->Type == 0 || !u->Type->Harvester || u->House == 0 || u->House == PlayerPtr)
            continue;
        double load = 0;
        for (int k = 0; k < 4; k++)
            load += u->Storage[k];
        RA2LogAlways("AIHARV frame %d house %d cell %d,%d mission %d status %d load %.2f", Frame,
                     u->House->ArrayIndex, u->Coord.X / 256, u->Coord.Y / 256, (int)u->Mission, u->Status, load);
    }
}
// ---- end ----

// --- the AI teams' script actions (TeamClass::AI 0x006B7AD0's cases) ---

namespace {

int Flat_Distance(CoordStruct const &a, CoordStruct const &b)
{
    double dx = (double)(a.X - b.X);
    double dy = (double)(a.Y - b.Y);
    return Ftol_Int(Fast_Sqrt(dx * dx + dy * dy));
}

// The team's leader for the gather and attack actions: the member with
// the fastest type (TechnoType +0x544); the exe's further tests (0x006BDD80,
// +0x579, vtable +0x2C) are not ported.
// AI attack pass: the exe's leader loop (0x006BDAA0, 0x006BE010 and the
// other AI lines): of the members that are alive (0x006BDD80: active,
// strength, out of limbo unless loading) and gathered (IsInitiated) or
// aircraft, the first with the highest LeadershipRating (TechnoType
// +0x544, which the port had taken for the speed); none: the first
// member of the list.
FootClass *Team_Leader(TeamClass *team)
{
    if (team->Members.Count() == 0)
        return 0;
    FootClass *leader = team->Members[0];
    int best = -1;
    for (int i = 0; i < team->Members.Count(); i++) {
        FootClass *m = team->Members[i];
        TechnoTypeClass const *type = m->Techno_Type_Class();
        int rating = type != 0 ? type->LeadershipRating : 0;
        if (!m->IsActive || m->Strength == 0 || (ScenarioLoading == 0 && m->IsInLimbo))
            continue;
        if (!m->IsInitiated && m->What_Am_I() != RTTI_AIRCRAFT)
            continue;
        if (best < rating) {
            leader = m;
            best = rating;
        }
    }
    return leader;
}

// The leader's SpeedType (+0x5A4) for the gather cells, -1 none.
int Leader_Speed(TeamClass *team)
{
    FootClass *leader = Team_Leader(team);
    TechnoTypeClass const *type = leader != 0 ? leader->Techno_Type_Class() : 0;
    return type != 0 ? type->SpeedType : -1;
}

HouseClass *Enemy_Of(HouseClass const *house)
{
    int e = house != 0 ? house->AIData.EnemyHouse : -1;
    return e >= 0 && e < Houses.Count() ? Houses[e] : 0;
}

bool Has_Start(HouseClass const *house)
{
    return house->StartCoord.X != 0 || house->StartCoord.Y != 0 || house->StartCoord.Z != 0;
}

// The point AISafeDistance cells from `from` in direction `radians` (y up,
// as the exe's atan2 of (-dy, dx)), then the nearest free cell there.
bool Gather_Point(CoordStruct const &from, double radians, int speed, CellStruct &cell, FootClass const *leader)
{
    double distance = (double)(AIRule.AISafeDistance * 256);
    CoordStruct c = from;
    c.X = from.X + Ftol_Int(cos(radians) * distance);
    c.Y = from.Y - Ftol_Int(sin(radians) * distance);
    // finishing pass (skirmish-ai): as the exe's NearByLocation calls
    // (0x006BDAA0, 0x006BDDB0), the cell lies in the leader's movement
    // zone; else members whose zone test fails drop their destination
    // on the way and the team waits for them forever.
    TechnoTypeClass const *type = leader != 0 ? leader->Techno_Type_Class() : 0;
    if (type != 0 && type->MovementZone != -1) {
        int mz = type->MovementZone;
        int zone = (int)Map_Movement_Zone_Type(leader->Get_Cell(), mz, leader->OnBridge);
        CellStruct near = Map_Nearby_Location(Coord_Cell(c), speed < 0 ? 0 : speed, zone, mz, false, 1, 1, false,
                                              false, false, true, Make_Cell(0, 0), false);
        if (!Is_No_Cell(near) && !(near.X == 0 && near.Y == 0)) {
            cell = near;
            return true;
        }
    }
    return AI_Near_Free_Cell(Coord_Cell(c), speed, cell);
}

// QuarryType (the script argument): 1 anything, 2 buildings, 3 harvesters,
// 4 infantry, 5 vehicles, 6 factories, 7 base defenses, 9 power plants;
// the rest count as anything.
bool Is_Quarry(TechnoClass const *t, int quarry)
{
    RTTIType rtti = t->What_Am_I();
    BuildingTypeClass const *b = rtti == RTTI_BUILDING ? ((BuildingClass const *)t)->Type : 0;
    switch (quarry) {
    case 2:
        return rtti == RTTI_BUILDING;
    case 3:
        return rtti == RTTI_UNIT && ((UnitClass const *)t)->Type != 0 && ((UnitClass const *)t)->Type->Harvester;
    case 4:
        return rtti == RTTI_INFANTRY;
    case 5:
        return rtti == RTTI_UNIT;
    case 6:
        return b != 0 && b->FactoryType != 0;
    case 7:
        return b != 0 && t->Get_Weapon(0) != 0 && t->Get_Weapon(0)->WeaponType != 0;
    case 9:
        return b != 0 && b->Power > 0;
    default:
        return true;
    }
}

struct QuarrySearch {
    HouseClass const *House;
    HouseClass const *Only;
    int Quarry;
    CoordStruct From;
    TechnoClass *Best;
    int BestDistance;
    bool DetectDisguise;  // the leader's type (ALL05)
};

void Quarry_Test(TechnoClass *t, QuarrySearch &s)
{
    if (!t->IsActive || t->IsInLimbo || t->Strength <= 0 || t->House == 0)
        return;
    if (t->House->Is_Ally(s.House) || Is_Passive(t->House) || (s.Only != 0 && t->House != s.Only))
        return;
    if (!Is_Quarry(t, s.Quarry))
        return;
    // ALL05: the exe's Greatest_Threat goes through Evaluate_Object
    // (0x006C5CB2): a target disguised to the house's eyes is passed over
    // without DetectDisguise= (Techno.cpp Threat_Candidate).
    if (!s.DetectDisguise && t->Is_Disguised_To(s.House))
        return;
    int d = Flat_Distance(t->Center_Coord(), s.From);
    if (s.Best == 0 || d < s.BestDistance) {
        s.Best = t;
        s.BestDistance = d;
    }
}

// TechnoClass::Greatest_Threat (vtable +0x36C) for a team, simplified: the
// nearest enemy techno of the quarry kind (only the house's enemy's with
// OnlyTargetHouseEnemy); the threat values and the zone test are not
// ported.
TechnoClass *Team_Quarry(TeamClass *team, FootClass *leader, int quarry)
{
    QuarrySearch s;
    s.House = team->House;
    s.Only = team->Type != 0 && team->Type->OnlyTargetHouseEnemy ? Enemy_Of(team->House) : 0;
    s.Quarry = quarry;
    s.From = leader->Center_Coord();
    s.Best = 0;
    s.BestDistance = 0;
    TechnoTypeClass const *type = leader->Techno_Type_Class();
    s.DetectDisguise = type != 0 && type->DetectDisguise;
    for (int i = 0; i < Buildings.Count(); i++)
        Quarry_Test(Buildings[i], s);
    for (int i = 0; i < Units.Count(); i++)
        Quarry_Test(Units[i], s);
    for (int i = 0; i < Infantry.Count(); i++)
        Quarry_Test(Infantry[i], s);
    return s.Best;
}

// 0x006BB480 with Coordinate_Attack (0x006B9BB0) simplified: every member
// gets the target and drives to it until in weapon range; the firing is
// TechnoClass::Combat_AI's (m5.3). When the target is gone a new one is
// chosen; none left: the line is done.
void Team_Attack(TeamClass *team, int quarry, bool first)
{
    TechnoClass *target = 0;
    if (!first) {
        for (int i = 0; i < team->Members.Count() && target == 0; i++) {
            AbstractClass *t = team->Members[i]->TarCom;
            if (t != 0 && Is_Object_RTTI(t->What_Am_I()) && ((ObjectClass *)t)->Is_Techno())
                target = (TechnoClass *)t;
        }
    }
    bool fresh = false;
    if (target == 0) {
        FootClass *leader = Team_Leader(team);
        if (leader != 0)
            target = Team_Quarry(team, leader, quarry);
        if (target == 0) {
            team->StepCompleted = true;
            return;
        }
        fresh = true;
        // The first attack always (phase5-ai waits for it), the rest with
        // RA2_AI_LOG.
        static bool attacked = false;
        if (AI_Verbose() || !attacked)
            RA2Log("m5.5: team %s (%s) attacks %s %ld at %d,%d (frame %d)", team->Type->ID, team->House->IniName,
                   target->Name(), (long)target->UniqueID, target->Get_Cell().X, target->Get_Cell().Y, Frame);
        attacked = true;
    }
    CoordStruct at = target->Center_Coord();
    for (int i = 0; i < team->Members.Count(); i++) {
        FootClass *m = team->Members[i];
        if (!m->IsActive || m->IsInLimbo || m->Strength <= 0)
            continue;
        if (m->TarCom != target)
            m->Assign_Target(target);
        WeaponStruct const *w = m->Get_Weapon(0);
        int range = w != 0 && w->WeaponType != 0 ? w->WeaponType->Range : 0;
        if (Flat_Distance(m->Center_Coord(), at) > range) {
            if (fresh || team->MemberOrdered[i] != team->Step || m->NavCom == 0) {
                if (m->Mission != MISSION_MOVE)
                    m->Assign_Mission(MISSION_MOVE);
                m->Assign_Destination_Cell(target->Get_Cell());
                team->MemberOrdered[i] = team->Step;
            }
        } else if (team->MemberOrdered[i] == team->Step) {
            m->Assign_Destination(0);
            team->MemberOrdered[i] = -2 - team->Step;
        }
    }
}

// 0x006BC980: the house's building of type `type` nearest the leader.
BuildingClass *Nearest_Own_Building(TeamClass *team, int type)
{
    BuildingTypeClass const *t = type >= 0 && type < BuildingTypeClass::Array.Count() ? BuildingTypeClass::Array[type] : 0;
    FootClass *leader = Team_Leader(team);
    BuildingClass *best = 0;
    int best_distance = 0;
    for (int i = 0; leader != 0 && t != 0 && i < Buildings.Count(); i++) {
        BuildingClass *b = Buildings[i];
        if (b->House != team->House || b->Type != t || b->IsInLimbo || !b->IsActive)
            continue;
        int d = Flat_Distance(b->Center_Coord(), leader->Center_Coord());
        if (best == 0 || d < best_distance) {
            best = b;
            best_distance = d;
        }
    }
    return best;
}

}  // namespace

// game.exe 0x006BA1A0's distance (see HouseAI.h)
int AI_Team_Stray(TeamClass const *team)
{
    if (team->Script == 0)
        return AIRule.Stray;
    int action = team->Script->Get_Current_Action().Action;
    return action == 0x35 || action == 0x36 ? AIRule.RelaxedStray : AIRule.Stray;
}

// game.exe 0x006B7AD0's AI cases (see HouseAI.h)
bool AI_Team_Script(TeamClass *team, int action, int argument, bool first)
{
    switch (action) {
    case 0:
        // 0x006BB480: attack the quarry.
        Team_Attack(team, argument, first);
        return true;
    case 0x31:
        // Success (+0x83, the AITriggerType's success count in 0x006B7770:
        // not ported).
        team->StepCompleted = true;
        return true;
    case 0x35:
        // 0x006BDAA0: gather AISafeDistance cells from the enemy's start
        // towards the house's own; no enemy or enemy start: done.
        if (first) {
            FootClass *leader = Team_Leader(team);
            HouseClass *house = leader != 0 ? leader->House : 0;
            HouseClass *enemy = Enemy_Of(house);
            if (enemy == 0 || !Has_Start(enemy)) {
                team->StepCompleted = true;
                return true;
            }
            CoordStruct own = Has_Start(house) ? house->StartCoord : leader->Center_Coord();
            double a = atan2((double)-(own.Y - enemy->StartCoord.Y), (double)(own.X - enemy->StartCoord.X));
            CellStruct cell;
            if (Gather_Point(enemy->StartCoord, a, Leader_Speed(team), cell, leader)) {
                team->Assign_Mission_Target(cell);
                if (AI_Verbose())
                    RA2Log("m5.5: team %s gathers at the enemy %d,%d (frame %d)", team->Type->ID, cell.X, cell.Y, Frame);
            }
        }
        Team_Coordinate_Move(team);
        return true;
    case 0x36:
        // 0x006BDDB0: gather AISafeDistance cells from the house's start
        // towards its enemy (no enemy: a random direction, one draw).
        if (first) {
            FootClass *leader = Team_Leader(team);
            HouseClass *house = leader != 0 ? leader->House : team->House;
            HouseClass *enemy = Enemy_Of(house);
            double a;
            if (enemy == 0) {
                int dir = Scen.Random.Random_Ranged(0, 255) << 8;
                a = (double)(dir - 0x3FFF) * (3.141592653589793 / 32768.0);
            } else {
                a = atan2((double)-(enemy->StartCoord.Y - house->StartCoord.Y),
                          (double)(enemy->StartCoord.X - house->StartCoord.X));
            }
            CellStruct cell;
            if (house != 0 && Gather_Point(house->StartCoord, a, Leader_Speed(team), cell, leader)) {
                team->Assign_Mission_Target(cell);
                if (AI_Verbose())
                    RA2Log("m5.5: team %s gathers at the base %d,%d (frame %d)", team->Type->ID, cell.X, cell.Y, Frame);
            }
        }
        Team_Coordinate_Move(team);
        return true;
    case 0x37: {
        // AI attack pass: game.exe 0x006BE010 (Iron Curtain the team). The
        // leader's house's first Iron Curtain: ready, it is placed on the
        // leader's cell (Place_Special with the kind as the index, as the
        // exe) and the line is done; charged to AIMinorSuperReadyPercent,
        // the team waits on the line; else (or no leader or super) done.
        FootClass *leader = Team_Leader(team);
        if (leader == 0) {
            team->StepCompleted = true;
            return true;
        }
        SuperClass *super = First_Super_Of_Kind(leader->House, 1);
        if (super != 0 && super->IsReady) {
            House_Place_Special(leader->House, super->Type->Type, leader->Get_Cell());
            if (AI_Verbose())
                RA2Log("AI: team %s iron curtain at %d,%d (frame %d)", team->Type->ID, leader->Get_Cell().X,
                       leader->Get_Cell().Y, Frame);
            team->StepCompleted = true;
            return true;
        }
        if (super == 0 || !Super_Nearly_Ready(super))
            team->StepCompleted = true;
        return true;
    }
    case 0x3A:
        // 0x006BC980: move to the house's nearest building of type
        // `argument`; none: done.
        if (first) {
            BuildingClass *b = Nearest_Own_Building(team, argument);
            CellStruct cell;
            if (b == 0 || !AI_Near_Free_Cell(b->Get_Cell(), Leader_Speed(team), cell)) {
                team->StepCompleted = true;
                return true;
            }
            team->Assign_Mission_Target(cell);
        }
        Team_Coordinate_Move(team);
        return true;
    default:
        return false;
    }
}
