// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The computer house's AI of game.exe 1.006 (Phase 5 m5.5; House.CPP):
// HouseClass::AI's AI parts, Expert_AI, the production choices and the
// teams from the AITriggerTypes. Base.cpp holds the base plan, the
// placement and the AI's factories. Hand-written from the analysis of
// the exe (docs/findings.md "Skirmish AI (m5.5)").

#include "HouseAI.h"

#include <limits.h>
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
#include "Session.h"
#include "Team.h"
#include "Trigger.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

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
    AIRestrictReplaceTime(0)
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

// game.exe 0x004E8D80 (inferred name Money_Urgency, simplified): 1 when
// the house can pay neither its first refinery nor, with one, its first
// harvester (the factory parts read the remaining balance).
int Money_Urgency(HouseClass *house)
{
    if (Is_Human_Inline(house))
        return 0;
    TypeList<BuildingTypeClass *> const &refineries = Rule.AIBuildings[RulesClass::AI_BUILD_REFINERY];
    int money = house->Available_Money();
    if (Owned_Of_List(house, refineries, 2) < 1) {
        if (refineries.Count() == 0)
            return 0;
        return Type_Cost_Of(refineries[0], house) > money ? 1 : 0;
    }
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
    r.PlacementDelay = ini.Get_Double("General", "PlacementDelay", r.PlacementDelay);
    r.AIRestrictReplaceTime = ini.Get_Int("General", "AIRestrictReplaceTime", r.AIRestrictReplaceTime);
    Read_Three(ini, "General", "TeamDelays", r.TeamDelays);
    Read_Three(ini, "General", "AlliedBaseDefenseCounts", r.AlliedBaseDefenseCounts);
    Read_Three(ini, "General", "SovietBaseDefenseCounts", r.SovietBaseDefenseCounts);
    Read_Three(ini, "General", "AIPickWallDefensePercent", r.AIPickWallDefensePercent);
    Read_Three(ini, "General", "AIHateDelays", r.AIHateDelays);
    Read_Three(ini, "General", "FillEarliestTeamProbability", r.FillEarliestTeamProbability);
    Read_Three(ini, "General", "MinimumAIDefensiveTeams", r.MinimumAIDefensiveTeams);
    Read_Three(ini, "General", "MaximumAIDefensiveTeams", r.MaximumAIDefensiveTeams);
    Read_Three(ini, "General", "TotalAITeamCap", r.TotalAITeamCap);
}

// game.exe 0x004E18C0's AI fields
HouseClass::AIStruct::AIStruct(void) :
    AutoBaseBuilding(false),
    NodeLogic(true),
    BaseSearch(false),
    HarvesterIgnore(false),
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

// game.exe 0x004E2E40 (the IQ and the team delay timer; the [Easy]/
// [Normal]/[Difficult] multipliers are not ported).
void HouseClass::Set_IQ(int iq)
{
    IQ = iq;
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
    // 0x004F3910 (the superweapons' AI): not ported.
    if (AIData.AIMode == 4) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported (m5.5): the AI's fire sale and all-to-hunt (AIMode 4)");
        }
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
        for (int level = 4; level > 0; level--) {
            if (fire == level && CurrentBuildingCount > 0 && level == 4) {
                static bool logged = false;
                if (!logged) {
                    logged = true;
                    RA2Log("unported (m5.5): the AI's fire sale (no factory left)");
                }
            }
            if (money == level) {
                static bool logged = false;
                if (!logged) {
                    logged = true;
                    RA2Log("unported (m5.5): 0x004E90F0, the AI selling to raise money");
                }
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
    if (harvester != 0 && IQLevel2 >= AIRule.IQHarvester && !AIData.HarvesterIgnore && !Is_Human_Inline(this)) {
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

// game.exe 0x0041C990 (AITriggerTypeClass, inferred name Is_Valid): the
// trigger may make its teams for `house` against `enemy`; `no_defense`
// rejects the base defense triggers. Not ported: the enemy power and
// superweapon conditions (2, 3, 5, 6; false), the neutral house's count
// (7; false), the movement zone test of the teams (0x0041E130; true),
// the prerequisites of the task force's types (0x004F3630; true).
bool Trigger_Valid(AITriggerTypeClass const *trigger, HouseClass *house, HouseClass *enemy, bool no_defense)
{
    TeamTypeClass const *team1 = trigger->Team1;
    TeamTypeClass const *team2 = trigger->Team2;
    if (team1 == 0)
        return false;
    bool defense = team1->IsBaseDefense && (team2 == 0 || team2->IsBaseDefense);
    if (enemy == 0) {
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
        default:
            ok = false;
            break;
        }
    }
    if (!ok)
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
void AI_Log_Frame(void)
{
    static int enabled = -1;
    if (enabled == -1) {
        char const *e = RA2GetEnv("RA2_AI_LOG");
        enabled = e != 0 && e[0] != 0 && e[0] != '0';
    }
    if (!enabled || Frame % 30 != 0)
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
}
