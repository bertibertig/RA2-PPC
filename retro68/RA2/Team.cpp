// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TeamClass of game.exe 1.006 (Team.cpp; see Team.h): recruiting, the
// script lines the campaign start needs (moves, guard, missions, jumps,
// variables, script and team changes, sounds), the reinforcements. The
// object side (the moves themselves, the missions' AI, transports,
// attacks) belongs to m5.1-m5.3: the team calls Assign_Mission and
// Assign_Destination(_Cell) and checks the distance; the combat lines log
// and stay on their line.

#include "Team.h"
#include "Persist.h"  // Phase 7

#include <string.h>

#include <windows.h>

#include "Aircraft.h"
#include "Building.h"  // campaign pass 2
#include "Combat.h"    // campaign pass 3
#include "Hdata.h"     // campaign pass 2
#include "Foot.h"
#include "House.h"
#include "HouseAI.h"  // m5.5
#include "Infantry.h"
#include "Locomotion.h"  // campaign pass (Coordinate_Move)
#include "Production.h"  // campaign pass (Building_Type_Fits)
#include "Map.h"
#include "Mouse.h"
#include "Movie.h"  // m6.1
#include "Matrix3d.h"
#include "Rules.h"
#include "Scenario.h"
#include "Script.h"
#include "Session.h"
#include "TEvent.h"
#include "Tag.h"
#include "Trigger.h"  // Phase 7 m7.4: House_By_Country
#include "Theme.h"
#include "Type.h"
#include "Unit.h"
#include "Vocclass.h"
#include "ra2_platform.h"

TypeList<TeamClass *> Teams;

namespace {

// Rules +0x1384 [General] CloseEnough (leptons): a member that near its
// destination has arrived (0x006BA1A0). 2.25 cells, Rules' default.
// m5.5: +0x1384 is [General] Stray= (0x00647F40), and the gather lines
// (0x35, 0x36) use +0x1388 RelaxedStray= (HouseAI.cpp AI_Team_Stray).
int Close_Enough(TeamClass const *team)
{
    int stray = AI_Team_Stray(team);
    if (stray > 0)
        return stray;
    return TriggerRules.CloseEnough > 0 ? TriggerRules.CloseEnough : 576;
}

int Distance(CoordStruct const &a, CoordStruct const &b)
{
    double dx = (double)(a.X - b.X);
    double dy = (double)(a.Y - b.Y);
    double dz = (double)(a.Z - b.Z);
    return (int)Fast_Sqrt(dx * dx + dy * dy + dz * dz);
}

void Log_Script_Unported(int action)
{
    static unsigned char logged[0x40];
    if (action < 0 || action >= 0x40 || logged[action] != 0)
        return;
    logged[action] = 1;
    RA2Log("unported: team script action %d (the object AI, m5.1-m5.3; the team stays on the line)", action);
}

// The task force line's type made for the house (the type's vtable +0x8C,
// Create_One_Of).
FootClass *Make_Member(TechnoTypeClass *type, HouseClass *house)
{
    if (type == 0 || house == 0)
        return 0;
    switch (type->What_Am_I()) {
    case RTTI_UNITTYPE:
        return new UnitClass(static_cast<UnitTypeClass *>(type), house);
    case RTTI_INFANTRYTYPE:
        return new InfantryClass(static_cast<InfantryTypeClass *>(type), house);
    case RTTI_AIRCRAFTTYPE:
        return new AircraftClass(static_cast<AircraftTypeClass *>(type), house);
    default:
        return 0;
    }
}

}  // namespace

TeamClass *Team_Of(FootClass const *object)
{
    if (object == 0)
        return 0;
    for (int i = 0; i < Teams.Count(); i++)
        if (!Teams[i]->Removed && Teams[i]->Is_Member(object))
            return Teams[i];
    return 0;
}

// game.exe 0x006B7430
TeamClass::TeamClass(TeamTypeClass *type, HouseClass *house, int unknown) :
    PersistZone(0),  // Phase 7
    PersistTarget(0),
    PersistQueued(0),
    PersistFirstMember(0),
    Type(type),
    Script(0),
    House(house),
    Unknown30(0),
    HasZone(false),
    HasTarget(false),
    HasQueuedTarget(false),
    Unknown44(unknown),
    TotalObjects(0),
    TotalThreatValue(0),
    CreationFrame(Frame),
    Tag(0),
    IsTransient(false),
    NeedsReGrouping(false),
    GuardSlowerIsNotUnderStrength(false),
    IsForcedActive(false),
    IsHasBeen(false),
    IsFullStrength(false),
    IsUnderStrength(true),
    IsReforming(false),
    IsLagging(false),
    NeedsToRecalc(true),
    JustDisappeared(false),
    IsMoving(false),
    StepCompleted(true),
    TargetNotAssigned(false),
    IsSuspended(false),
    Removed(false),
    Step(0)
{
    Zone = No_Cell();
    Target = No_Cell();
    QueuedTarget = No_Cell();
    GuardTimer.Start = Frame;
    GuardTimer.Unused = 0;
    GuardTimer.Left = 0;
    SuspendTimer.Start = Frame;
    SuspendTimer.Unused = 0;
    SuspendTimer.Left = 0;
    for (int i = 0; i < TaskForceClass::MAX_ENTRIES; i++)
        CountObjects[i] = 0;
    Teams.Add(this);
    if (Type == 0)
        return;
    if (House != 0 && Type->IsBaseDefense)
        House->BaseDefenseTeams++;  // +0x555C
    CellStruct cell = Type->Waypoint_Cell();
    if (!Is_No_Cell(cell)) {
        Zone = cell;
        HasZone = true;
    }
    Type->InstanceCount++;
    // A tag of its own (not Get_Instance).
    if (Type->Tag != 0)
        Tag = new TagClass(Type->Tag);
    Script = new ScriptClass(Type->Script);
}

// game.exe 0x006B7770 (the AI trigger types' success/failure count is the
// house AI's, not ported)
TeamClass::~TeamClass(void)
{
    if (House != 0 && Type != 0 && Type->IsBaseDefense)
        House->BaseDefenseTeams--;
    if (Type != 0) {
        while (Members.Count() > 0)
            Liberate_Member(Members[0], true);
        Type->InstanceCount--;
        if (Tag != 0) {
            if (Tag->InstanceCount == 0)
                Tag->Destroy();
            Tag = 0;
        }
    }
    delete Script;
    Script = 0;
    Teams.Remove(this);
    if (IsTransient && Type != 0)
        RA2Log("unported: the transient team type %s is kept (0x006B7770 deletes it)", Type->ID);
}

void TeamClass::Remove(void)
{
    Removed = true;
}

bool TeamClass::Is_Member(FootClass const *object) const
{
    for (int i = 0; i < Members.Count(); i++)
        if (Members[i] == object)
            return true;
    return false;
}

// game.exe 0x006B8DC0
bool TeamClass::Can_Recruit(FootClass const *object, int *slot) const
{
    if (object == 0 || Type == 0 || Type->TaskForce == 0)
        return false;
    TeamClass const *team = Team_Of(object);
    if (team == this)
        return false;
    if (!object->IsActive || object->Strength == 0)
        return false;
    if (ScenarioLoading == 0 && object->IsInLimbo)
        return false;
    if (object->House != House)
        return false;
    // The radio links, the recruitable missions (0x005B3A00) and the
    // transports' passengers are m5.1's; every mission counts here.
    if (!object->AutocreateNo && !Type->Autocreate)
        return false;
    bool unload = false;
    if (Script != 0 && Script->Get_Current_Action().Action == SCRIPT_UNLOAD)
        unload = true;
    if (object->What_Am_I() == RTTI_AIRCRAFT)
        unload = true;
    if (!(object->AutocreateYes || !Type->Autocreate || unload))
        return false;
    if (team != 0 && !(team->Type->Priority < Type->Priority))
        return false;
    TaskForceClass const *force = Type->TaskForce;
    TechnoTypeClass const *type = object->Techno_Type_Class();
    int i = 0;
    for (; i < force->Count; i++)
        if (force->Entries[i].Type == type)
            break;
    *slot = i;
    if (i == force->Count)
        return false;
    return CountObjects[i] < force->Entries[i].Amount;
}

// game.exe 0x006B8CC0
bool TeamClass::Add_Member(FootClass *object)
{
    if (object == 0)
        return false;
    int slot = 0;
    if (!Can_Recruit(object, &slot))
        return false;
    TeamClass *old = Team_Of(object);
    if (old != 0)
        old->Liberate_Member(object);
    CountObjects[slot]++;
    Members.Insert(0, object);  // the newest first
    MemberOrdered.Insert(0, -1);
    object->Group = Type->Get_Group();
    if (Tag != 0) {
        // OnTransOnly: only the transports carry the team's tag.
        TechnoTypeClass const *type = object->Techno_Type_Class();
        if (!Type->OnTransOnly || (type != 0 && type->Passengers > 0))
            object->Attach_Tag(Tag);
    }
    TotalObjects++;
    // vtable +0x2A0 (the threat value) is the AI's: not counted.
    JustDisappeared = true;
    NeedsToRecalc = true;
    object->AutocreateYes = Type->AreTeamMembersRecruitable;  // +0x37A
    return true;
}

// game.exe 0x006B8FB0 (`dying`: from the member's destructor, which the
// exe handles through AnnounceExpiredPointer)
void TeamClass::Liberate_Member(FootClass *object, bool dying)
{
    int at = Members.Index_Of(object);
    if (at < 0)
        return;
    if (!dying && object->AttachedTag == Tag && Tag != 0 && object->House != 0 && !object->House->IsHuman)
        object->Attach_Tag(0);
    if (Type != 0 && Type->TaskForce != 0) {
        TechnoTypeClass const *type = object->Techno_Type_Class();
        for (int i = 0; i < Type->TaskForce->Count; i++)
            if (Type->TaskForce->Entries[i].Type == type) {
                CountObjects[i]--;
                break;
            }
    }
    Members.Delete(at);
    MemberOrdered.Delete(at);
    TotalObjects--;
    if (!dying && ScenarioLoading == 0 && object->IsActive && !object->IsInLimbo)
        object->Enter_Idle_Mode(false);  // vtable +0x414
    JustDisappeared = true;
    NeedsToRecalc = true;
}

// game.exe 0x006B91C0: the nearest recruitable object of the line's type
// (of the team's group, or any with Recruiter=; another group counts
// 0x3200 leptons farther) joins.
bool TeamClass::Recruit(int slot)
{
    if (Type == 0 || Type->TaskForce == 0 || slot < 0 || slot >= Type->TaskForce->Count)
        return false;
    TaskForceEntry const &entry = Type->TaskForce->Entries[slot];
    if (CountObjects[slot] >= entry.Amount || entry.Type == 0)
        return false;
    CellStruct centre = HasZone ? Zone : No_Cell();
    CellStruct waypoint = Type->Waypoint_Cell();
    if (!Is_No_Cell(waypoint))
        centre = waypoint;
    CoordStruct from = Cell_Coord(centre, 0);
    int group = Type->Get_Group();
    FootClass *best = 0;
    int best_distance = -1;
    int count = 0;
    RTTIType kind = entry.Type->What_Am_I();
    if (kind == RTTI_UNITTYPE)
        count = Units.Count();
    else if (kind == RTTI_AIRCRAFTTYPE)
        count = Aircraft.Count();
    else if (kind == RTTI_INFANTRYTYPE)
        count = Infantry.Count();
    for (int i = 0; i < count; i++) {
        FootClass *object = 0;
        if (kind == RTTI_UNITTYPE)
            object = Units[i];
        else if (kind == RTTI_AIRCRAFTTYPE)
            object = Aircraft[i];
        else
            object = Infantry[i];
        if (group != -2 && object->Group != group && !Type->Recruiter)
            continue;
        if (object->House != House || object->Techno_Type_Class() != entry.Type)
            continue;
        int distance = Distance(object->Center_Coord(), from);
        if (object->Group != group)
            distance += 0x3200;
        if (best_distance != -1 && distance >= best_distance)
            continue;
        int line = 0;
        if (!Can_Recruit(object, &line))
            continue;
        best = object;
        best_distance = distance;
    }
    if (best == 0)
        return false;
    // vtable +0x370 (the target cleared) is m5.3's.
    return Add_Member(best);
}

// game.exe 0x006B79E0 (the members' old orders on the target are m5.2's)
void TeamClass::Assign_Mission_Target(CellStruct const &cell)
{
    bool none = Is_No_Cell(cell);
    if (!HasQueuedTarget || (HasTarget && QueuedTarget.X == Target.X && QueuedTarget.Y == Target.Y)) {
        QueuedTarget = cell;
        HasQueuedTarget = !none;
    }
    Target = cell;
    HasTarget = !none;
    if (HasTarget) {
        // A target off the usable map makes the team leave it (event 0x17).
        CellStruct c = cell;
        TargetNotAssigned = !Map.Is_Within_Usable_Area(c, true);
    }
    for (int i = 0; i < MemberOrdered.Count(); i++)
        MemberOrdered[i] = -1;
}

namespace {

// game.exe 0x006B6B30: the task force's total.
int Task_Force_Total(TeamTypeClass const *type)
{
    int total = 0;
    if (type != 0 && type->TaskForce != 0)
        for (int i = 0; i < type->TaskForce->Count; i++)
            total += type->TaskForce->Entries[i].Amount;
    return total;
}

// Event 0x17 (a team leaves the map) on the logic tags.
void Spring_Team_Left(void)
{
    CellStruct none = No_Cell();
    for (int i = 0; i < LogicTriggers.Count(); i++)
        LogicTriggers[i]->Spring(TEVENT_TEAM_LEAVES_MAP, 0, none, false, 0);
}

}  // namespace

// game.exe 0x006B8BB0 (Recalc, inferred name); false when the team is gone.
static bool Recalculate(TeamClass *team)
{
    bool under = team->IsUnderStrength;
    int total = Task_Force_Total(team->Type);
    if (team->TotalObjects < 1) {
        team->GuardSlowerIsNotUnderStrength = false;
        team->IsUnderStrength = true;
        team->IsFullStrength = false;
        team->HasZone = false;
        if (team->IsHasBeen) {
            if (team->TargetNotAssigned)
                Spring_Team_Left();
            team->Remove();
            return false;
        }
    } else {
        team->IsFullStrength = team->TotalObjects == total;
        if (team->IsFullStrength)
            team->IsHasBeen = true;
        if (!team->Type->Reinforce)
            team->IsUnderStrength = !team->IsHasBeen;
        else if (total < 3)
            team->IsUnderStrength = team->TotalObjects < total;
        else
            team->IsUnderStrength = team->TotalObjects <= total / 3;
        if (team->Type->GuardSlower)
            team->GuardSlowerIsNotUnderStrength = !team->IsUnderStrength;
        team->NeedsToRecalc = false;
        team->JustDisappeared = false;
    }
    if (under != team->IsUnderStrength)
        team->IsReforming = true;
    return true;
}

namespace {

// game.exe 0x006BA1A0 (Coordinate_Move, partial). Campaign pass: the
// arrival part as in the exe. A member farther than Stray (Close_Enough)
// from the target cell is sent there (Queue_Mission MOVE and Commence
// when ready, the destination unless it has one, the destination again
// when it has another one and is a BalloonHover type or a unit whose
// NavCom is its own cell); near the target a moving member without a
// NavCom (and without a TarCom) is idled, and so is a unit whose NavCom
// is within CloseEnough while its locomotor stands. The line is done
// when no member still has a NavCom (a unit's NavCom on its own cell
// counts as none): infantry walk all the way to the cell (SOV01's
// paratroopers reach the "Unlock Input 1" cell tag). Not ported: the
// gathering at the team's zone first (0x006BA600 and the members' +0x579
// flag; the port counts every member as gathered), the height and
// +0x1B8 tests that keep a member going, the doubled distance of vtable
// +0x54, the Aggressive (+0xAD) skip of members with a TarCom.
void Coordinate_Move(TeamClass *team)
{
    if (team->Members.Count() == 0)
        return;
    if (!team->HasQueuedTarget) {
        team->QueuedTarget = team->Target;
        team->HasQueuedTarget = team->HasTarget;
    }
    if (!team->HasQueuedTarget)
        return;
    CoordStruct target = Cell_Coord(team->QueuedTarget, 0);
    target.Z = Map.Get_Cell_Floor_Height(target);
    AbstractClass *cell = Map[team->QueuedTarget];
    bool all = true;
    bool any = false;
    for (int i = 0; i < team->Members.Count(); i++) {
        FootClass *member = team->Members[i];
        if (!member->IsActive || member->Strength == 0 || (ScenarioLoading == 0 && member->IsInLimbo))
            continue;
        if (member->Get_Mission() == MISSION_UNLOAD || member->MissionQueue == MISSION_UNLOAD) {
            all = false;
            continue;
        }
        any = true;
        bool unit = member->What_Am_I() == RTTI_UNIT;
        int close = Close_Enough(team);
        int distance = Distance(member->Center_Coord(), target);
        TechnoTypeClass const *type = member->Techno_Type_Class();
        if (distance > close) {
            // finishing pass (skirmish-ai): a member without a NavCom that
            // cannot reach the target's zone (the walk locomotor drops such
            // a destination without a path failure) leaves the team, as on
            // a failed path (LiberateMember 0x006B8FB0); else the team
            // waits for it forever. Guard (idle) or Move (the dropped
            // destination leaves it moving without a NavCom; seed
            // 0x017E9022: two HTNK and an HTK in MOVE, nav none). Members
            // still under way keep their NavCom and stay (liberating those
            // too took 6 of 8 from a team on its way, seed 0x0017F21C).
            MissionType mission = member->Get_Mission();
            if (member->NavCom == 0 && (mission == MISSION_GUARD || mission == MISSION_MOVE)
                && !member->Is_Destination_Reachable(target)) {
                team->Liberate_Member(member);
                return;
            }
            if (member->Get_Mission() != MISSION_MOVE) {
                member->Queue_Mission(MISSION_MOVE, false);
                if (member->Ready_To_Commence())
                    member->Commence();
            }
            if (member->NavCom == 0)
                member->Assign_Destination(cell);
            AbstractClass *nav = member->NavCom;
            if (nav != cell && ((type != 0 && type->BalloonHover) || (unit && nav == Map[member->Get_Cell()])))
                member->Assign_Destination(cell);
            all = false;
            continue;
        }
        if (member->Get_Mission() == MISSION_MOVE) {
            bool idle = false;
            if (member->NavCom == 0)
                idle = true;
            else if (Distance(member->Center_Coord(), member->NavCom->Center_Coord()) <= Rule.CloseEnough
                     && (member->Locomotor == 0 || !member->Locomotor->Is_Moving()))
                idle = true;
            if (idle && member->TarCom == 0) {
                member->Assign_Destination(0);
                member->Enter_Idle_Mode(false);
            }
        }
        bool own_cell = unit && member->NavCom != 0 && member->NavCom == Map[member->Get_Cell()];
        if (member->NavCom != 0 && !own_cell)
            all = false;
    }
    if (any && all && team->IsMoving)
        team->StepCompleted = true;
}

}  // namespace

// ---- campaign pass 2: team script actions 1 and 46 ----
namespace {

// The flat distance (as HouseAI.cpp's for the AI teams).
int Team_Flat_Distance(CoordStruct const &a, CoordStruct const &b)
{
    double dx = (double)(a.X - b.X);
    double dy = (double)(a.Y - b.Y);
    return (int)Fast_Sqrt(dx * dx + dy * dy);
}

// game.exe 0x006BB020's / 0x006BC6D0's test whether the attack goes on:
// a member with limited ammunition (the type's Ammo above 0) that has none
// left ends it; so does no target.
bool Team_Can_Attack(TeamClass *team)
{
    for (int i = 0; i < team->Members.Count(); i++) {
        FootClass *m = team->Members[i];
        TechnoTypeClass const *type = m->Techno_Type_Class();
        if (type == 0 || type->Ammo < 1 || m->Ammo > 0)
            return true;
    }
    return false;
}

// game.exe 0x006B9BB0 (Coordinate_Attack), simplified as the AI teams'
// (HouseAI.cpp Team_Attack, m5.5): every member gets the target and
// drives to it until in weapon range; Combat_AI fires (m5.3).
void Team_Coordinate_Attack(TeamClass *team, AbstractClass *target, bool fresh)
{
    CoordStruct at = target->Center_Coord();
    CellStruct cell = Coord_Cell(at);
    for (int i = 0; i < team->Members.Count(); i++) {
        FootClass *m = team->Members[i];
        if (!m->IsActive || m->IsInLimbo || m->Strength <= 0)
            continue;
        if (m->TarCom != target)
            m->Assign_Target(target);
        WeaponStruct const *w = m->Get_Weapon(0);
        int range = w != 0 && w->WeaponType != 0 ? w->WeaponType->Range : 0;
        if (Team_Flat_Distance(m->Center_Coord(), at) > range) {
            if (fresh || team->MemberOrdered[i] != team->Step || m->NavCom == 0) {
                if (m->Mission != MISSION_MOVE)
                    m->Assign_Mission(MISSION_MOVE);
                m->Assign_Destination_Cell(cell);
                team->MemberOrdered[i] = team->Step;
            }
        } else if (team->MemberOrdered[i] == team->Step) {
            m->Assign_Destination(0);
            team->MemberOrdered[i] = -2 - team->Step;
        }
    }
}

// The team's current target: the first member's TarCom.
AbstractClass *Team_Current_Target(TeamClass *team)
{
    for (int i = 0; i < team->Members.Count(); i++)
        if (team->Members[i]->TarCom != 0)
            return team->Members[i]->TarCom;
    return 0;
}

void Team_Attack_Done(TeamClass *team)
{
    for (int i = 0; i < team->Members.Count(); i++)
        if (team->Members[i]->TarCom != 0)
            team->Members[i]->Assign_Target(0);
    team->StepCompleted = true;
}

}  // namespace

// game.exe 0x006BB020 (script action 1): the waypoint's cell, or the
// object on it when there is one (CellClass 0x0047C5A0's first object),
// becomes the target (AssignMissionTarget 0x006B79E0); the members attack
// while any of them has ammunition.
static void Script_Attack_Waypoint(TeamClass *team, int waypoint, bool first)
{
    AbstractClass *target = 0;
    if (first) {
        CellStruct cell = Scen.Get_Waypoint(waypoint);
        CellClass *c = Is_No_Cell(cell) ? 0 : Map.Cell_Ptr(cell.X, cell.Y);
        target = c;
        if (c != 0 && c->OccupierPtr != 0)
            target = c->OccupierPtr;
        if (target != 0)
            RA2Log("Team %s: attacks waypoint %d at %d,%d (frame %d)", team->Type->ID, waypoint, cell.X, cell.Y,
                   Frame);
    } else {
        target = Team_Current_Target(team);
    }
    if (target == 0 || !Team_Can_Attack(team)) {
        Team_Attack_Done(team);
        return;
    }
    Team_Coordinate_Attack(team, target, first);
}

// game.exe 0x006BCF70 (inferred name Find_Enemy_Building): the building
// of `type` the method picks (0 least threat, 1 most threat: MapClass
// 0x0054B7A0 threat, not ported, taken as nearest; 2 nearest, 3
// farthest to the leader), the enemy house's first, allies' buildings
// skipped (unless their country is MultiplayPassive, HouseType +0x1A6);
// with `only_enemy` nothing else.
static BuildingClass *Find_Enemy_Building(BuildingTypeClass const *type, HouseClass *enemy, FootClass *leader,
                                          int method, bool only_enemy)
{
    BuildingClass *best_enemy = 0;
    BuildingClass *best_any = 0;
    int enemy_value = -1;
    int any_value = -1;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass *b = Buildings[i];
        if (b->Type != type)
            continue;
        HouseClass *owner = b->House;
        if (owner != enemy && leader->House->Is_Ally(owner) && !owner->Type->MultiplayPassive)
            continue;
        CoordStruct a = b->Center_Coord();
        CoordStruct l = leader->Center_Coord();
        double dx = a.X - l.X, dy = a.Y - l.Y, dz = a.Z - l.Z;
        int distance = (int)Fast_Sqrt(dx * dx + dy * dy + dz * dz);  // 0x004BA410, 0x0077F110
        int value = method == 3 ? distance : 0x7FFFFFFF - distance;
        if (value > enemy_value && owner == enemy) {
            enemy_value = value;
            best_enemy = b;
        }
        if (value > any_value) {
            any_value = value;
            best_any = b;
        }
    }
    if (best_enemy != 0 && any_value < enemy_value)
        return best_enemy;
    return only_enemy ? best_enemy : best_any;
}

// game.exe 0x006BC6D0 (script action 46): BuildingTypes[low word] of the
// leader's enemy house by the method in the high word becomes the target;
// the members attack it until it is gone or the ammunition is.
static void Script_Attack_Enemy_Building(TeamClass *team, int argument, bool first)
{
    AbstractClass *target = first ? 0 : Team_Current_Target(team);
    if (first && team->Members.Count() > 0) {
        int index = argument & 0xFFFF;
        BuildingTypeClass const *type =
            index < BuildingTypeClass::Array.Count() ? BuildingTypeClass::Array[index] : 0;
        FootClass *leader = team->Members[0];
        int enemy_index = leader->House != 0 ? leader->House->AIData.EnemyHouse : -1;
        HouseClass *enemy = enemy_index >= 0 && enemy_index < Houses.Count() ? Houses[enemy_index] : 0;
        BuildingClass *b = type != 0 ? Find_Enemy_Building(type, enemy, leader, (argument >> 16) & 0xFFFF,
                                                            team->Type->OnlyTargetHouseEnemy)
                                     : 0;
        target = b;
        RA2Log("Team %s: attacks building %s: %s (frame %d)", team->Type->ID, type != 0 ? type->ID : "-",
               b != 0 ? b->Name() : "none", Frame);
    }
    if (target == 0 || !Team_Can_Attack(team)) {
        Team_Attack_Done(team);
        return;
    }
    Team_Coordinate_Attack(team, target, first);
}
// ---- end ----

// game.exe 0x006B7AD0 (vtable +0x5C; partial)
// ---- campaign pass 3: script action 8 ----
namespace {

bool Has_Air_Transport(TeamTypeClass const *type);  // below

// CellClass::GetBuilding (0x0047C5A0): a building among the occupiers.
bool Cell_Has_Building(CellStruct const &cell)
{
    CellClass *c = Map.Cell_Ptr(cell.X, cell.Y);
    for (ObjectClass *o = c != 0 ? c->OccupierPtr : 0; o != 0; o = o->Next)
        if (o->What_Am_I() == RTTI_BUILDING)
            return true;
    return false;
}

// game.exe 0x006BD4B0 (Script_Unload, inferred name): first every member
// not yet gathered (IsInitiated) goes to the team's zone until within
// Stray (RelaxedStray on lines 0x35/0x36); a gathered member (or an
// aircraft) with passengers off a building cell gets UNLOAD. While one
// still carries passengers the line waits. Then the argument says who
// leaves the team: 1 the passengers (the members without Passengers=, or
// without an aircraft when the task force has an air transport), 2 the
// transports, 3 both; a transport of a TransportsReturnOnUnload= team
// always leaves and drives back to its archive target.
void Script_Unload(TeamClass *team, int argument)
{
    bool done = true;
    for (int i = 0; i < team->Members.Count(); i++) {
        FootClass *member = team->Members[i];
        if (!member->IsActive || member->Strength == 0 || (ScenarioLoading == 0 && member->IsInLimbo))
            continue;
        if (!member->IsInitiated) {
            AbstractClass *zone = Map[team->Zone];
            int distance = Distance(member->Center_Coord(), zone->Center_Coord());
            if (distance > AI_Team_Stray(team)) {
                if (member->NavCom == 0) {
                    member->Queue_Mission(MISSION_MOVE, false);
                    member->Assign_Target(0);
                    member->Assign_Destination(zone);
                }
            } else {
                member->IsInitiated = true;
            }
        }
        if ((member->IsInitiated || member->What_Am_I() == RTTI_AIRCRAFT) && member->Passengers.First != 0) {
            done = false;
            if (!Cell_Has_Building(member->Get_Cell()) && member->Get_Mission() != MISSION_UNLOAD) {
                member->Assign_Destination(0);
                member->Assign_Target(0);
                member->Queue_Mission(MISSION_UNLOAD, false);
            }
        }
    }
    if (!done)
        return;
    bool air = Has_Air_Transport(team->Type);
    for (int i = team->Members.Count() - 1; i >= 0; i--) {
        if (i >= team->Members.Count())
            continue;
        FootClass *member = team->Members[i];
        TechnoTypeClass const *type = member->Techno_Type_Class();
        bool passenger = type == 0 || type->Passengers == 0 || (air && member->What_Am_I() != RTTI_AIRCRAFT);
        if (passenger) {
            if (argument != 1 && argument != 3)
                continue;
        } else if (team->Type->TransportsReturnOnUnload) {
            AbstractClass *home = member->ArchiveTarget;
            team->Liberate_Member(member);
            member->Assign_Target(0);
            member->Assign_Destination(home);
            member->Queue_Mission(MISSION_MOVE, false);
            if (member->Ready_To_Commence())
                member->Commence();
            member->ArchiveTarget = 0;
            continue;
        } else if (argument != 2 && argument != 3) {
            continue;
        }
        team->Liberate_Member(member);
        member->Assign_Target(0);
        member->Assign_Destination(0);
    }
    team->StepCompleted = true;
}

// game.exe 0x006BBBB0 (script action 11, see TeamClass::AI). The exe
// moves a gathered member that is farther than twice Stray from the zone
// (any mission but Area Guard) to a cell near the zone (0x004C8AF0); the
// port sends it to the zone cell.
// The team's centre (game.exe 0x006B9610, simplified; the exe recomputes
// +0x34 every frame while the script runs): the cell of the gathered
// (IsInitiated, or aircraft) living members' mean position, else of all
// living members'; the waypoint zone when there are none.
CellStruct Team_Centre(TeamClass *team)
{
    for (int pass = 0; pass < 2; pass++) {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
        int n = 0;
        for (int i = 0; i < team->Members.Count(); i++) {
            FootClass *m = team->Members[i];
            if (!m->IsActive || m->Strength == 0 || (ScenarioLoading == 0 && m->IsInLimbo))
                continue;
            if (pass == 0 && !m->IsInitiated && m->What_Am_I() != RTTI_AIRCRAFT)
                continue;
            CoordStruct c = m->Center_Coord();
            x += c.X;
            y += c.Y;
            z += c.Z;
            n++;
        }
        if (n > 0) {
            CoordStruct mean;
            mean.X = (int)(x / n);
            mean.Y = (int)(y / n);
            mean.Z = (int)(z / n);
            return Coord_Cell(mean);
        }
    }
    return team->Zone;
}

void Script_Assign_Mission(TeamClass *team, MissionType mission)
{
    CellStruct centre = Team_Centre(team);
    if (Is_No_Cell(centre) || !Map.Coordinates_Legal(centre))
        return;
    AbstractClass *zone = Map[centre];
    int stray = AI_Team_Stray(team);
    for (int i = 0; i < team->Members.Count(); i++) {
        FootClass *member = team->Members[i];
        if (!member->IsActive)
            continue;
        bool alive = member->Strength != 0 && (ScenarioLoading != 0 || !member->IsInLimbo);
        if (alive && !member->IsInitiated) {
            if (Distance(member->Center_Coord(), zone->Center_Coord()) > stray) {
                if (member->NavCom == 0) {
                    member->Queue_Mission(MISSION_MOVE, false);
                    member->Assign_Target(0);
                    member->Assign_Destination(zone);
                }
            } else {
                member->IsInitiated = true;
            }
        }
        if (!member->IsActive || !alive)
            continue;
        if (!member->IsInitiated && member->What_Am_I() != RTTI_AIRCRAFT)
            continue;
        if (member->TarCom != 0)
            continue;
        if (member->NavCom == 0 && mission != MISSION_AREA_GUARD
            && Distance(member->Center_Coord(), zone->Center_Coord()) > stray * 2) {
            member->Queue_Mission(MISSION_MOVE, false);
            member->Assign_Destination(zone);
            continue;
        }
        if (member->NavCom != 0)
            continue;
        MissionType now = member->Get_Mission();
        if (now == mission || (mission == MISSION_GUARD && now == MISSION_UNLOAD))
            continue;
        member->Set_Archive_Target(0);
        member->Queue_Mission(mission, false);
        member->Assign_Target(0);
        member->Assign_Destination(0);
    }
}

}  // namespace
// ---- end ----

void TeamClass::AI(void)
{
    if (Removed || Type == 0)
        return;
    if (IsSuspended) {
        if (SuspendTimer.Remaining() != 0)
            return;
        IsSuspended = false;
    }
    if (NeedsToRecalc && !Recalculate(this))
        return;
    if (!IsMoving) {
        if (IsFullStrength || IsForcedActive) {
            IsMoving = true;
            IsHasBeen = true;
            IsUnderStrength = false;
            Script->Clear_Mission();
            StepCompleted = true;
        }
    } else if (IsUnderStrength) {
        // 0x006B88B0 (the team falls back to gathering) is m5.2's.
    }
    // The recruits: a team not yet moving, or a reinforcing one not at
    // full strength (a human's team once it ran: no more).
    bool human = House != 0 && House->IsHuman;
    if ((!IsMoving || (!IsFullStrength && Type->Reinforce)) && (!human || !IsHasBeen)) {
        TaskForceClass const *force = Type->TaskForce;
        for (int i = 0; force != 0 && i < force->Count; i++)
            if (CountObjects[i] < force->Entries[i].Amount)
                Recruit(i);
    }
    if (Members.Count() == 0) {
        if (IsHasBeen
            || (SessionType != 0 && Frame - CreationFrame > TriggerRules.DissolveUnfilledTeamDelay)) {
            if (TargetNotAssigned)
                Spring_Team_Left();
            Remove();
        }
        return;
    }
    if (!IsMoving) {
        Coordinate_Move(this);
        return;
    }
    if (IsReforming || IsUnderStrength) {
        // 0x006B9F40 (Coordinate_Regroup) is m5.2's: the team is together.
        IsReforming = false;
        return;
    }
    bool first = false;
    if (StepCompleted) {
        first = true;
        StepCompleted = false;
        Script->Next_Mission();
        Step++;
        // The members' archive targets (vtable SetArchiveTarget) are m5.3's.
        if (!Script->Is_Valid_Mission()) {
            RA2Log("Team %s: script %s done", Type->ID, Script->Type != 0 ? Script->Type->ID : "<none>");
            Remove();
            return;
        }
        Assign_Mission_Target(No_Cell());
        HasQueuedTarget = false;
        ScriptActionStruct line = Script->Get_Current_Action();
        // Port log only, thinned out: scripts that loop every frame (SOV01's
        // panic + jump teams) wrote 80,000 lines and cost the G3 logic time.
        if (Step <= 16 || (Step & 0xFF) == 0)
            RA2Log("Team %s: frame %d line %d action %d,%d (%d members, step %d)", Type->ID, Frame,
                   Script->CurrentMission, line.Action, line.Argument, Members.Count(), Step);
    } else if (!HasQueuedTarget) {
        QueuedTarget = Target;
        HasQueuedTarget = HasTarget;
    }
    ScriptActionStruct line = Script->Get_Current_Action();
    switch (line.Action) {
    case SCRIPT_MOVE_TO_WAYPOINT:
        // 0x006BAE60
        if (first) {
            CellStruct cell = No_Cell();
            if (line.Argument >= 0 && line.Argument < WAYPOINT_COUNT)
                cell = Scen.Get_Waypoint(line.Argument);
            Assign_Mission_Target(cell);
        }
        Coordinate_Move(this);
        break;
    case SCRIPT_MOVE_TO_CELL:
        if (first)
            Assign_Mission_Target(Make_Cell(line.Argument % 128, line.Argument / 128));
        Coordinate_Move(this);
        break;
    case SCRIPT_GUARD:
        if (first) {
            GuardTimer.Start = Frame;
            GuardTimer.Unused = line.Argument;
            GuardTimer.Left = line.Argument * 15;
            for (int i = 0; i < Members.Count(); i++)
                if (Members[i]->Mission != MISSION_GUARD && Members[i]->Mission != MISSION_AREA_GUARD)
                    Members[i]->Assign_Mission(MISSION_GUARD);
        }
        if (GuardTimer.Remaining() == 0)
            StepCompleted = true;
        break;
    // ---- campaign pass: game.exe 0x006BB8B0 (script action 9, Deploy;
    // the zone gathering not ported, as in Coordinate_Move). A unit that
    // deploys into a building (the MCV) gets UNLOAD when the building
    // fits at its cell (the unit lifted, Try_To_Deploy's foundation
    // corner); the line waits while such a unit is in the team (it leaves
    // the team as a building).
    case SCRIPT_DEPLOY: {
        bool done = true;
        for (int i = 0; i < Members.Count(); i++) {
            FootClass *member = Members[i];
            if (!member->IsActive || member->Strength == 0 || (ScenarioLoading == 0 && member->IsInLimbo))
                continue;
            if (member->What_Am_I() == RTTI_UNIT && ((UnitClass *)member)->Type != 0
                && ((UnitClass *)member)->Type->DeploysInto != 0) {
                UnitClass *unit = (UnitClass *)member;
                done = false;
                if (unit->Get_Mission() == MISSION_UNLOAD)
                    continue;
                CellStruct cell = unit->Get_Cell();
                cell.X -= 1;
                cell.Y -= 1;
                unit->Mark(MARK_UP);
                bool fits = Building_Type_Fits(unit->Type->DeploysInto, cell);
                unit->Mark(MARK_DOWN);
                if (fits) {
                    if (unit->MissionQueue != MISSION_UNLOAD)
                        RA2Log("Team %s: %s deploys at %d,%d (frame %d)", Type->ID, unit->Name(), cell.X, cell.Y,
                               Frame);
                    unit->Assign_Destination(0);
                    unit->Assign_Target(0);
                    unit->Queue_Mission(MISSION_UNLOAD, false);
                }
            }
        }
        if (done)
            StepCompleted = true;
        break;
    }
    // ---- end ----
    case SCRIPT_JUMP_TO_LINE:
        Script->Set_Mission(line.Argument - 2);
        StepCompleted = true;
        break;
    case SCRIPT_PLAYER_WINS:
        // m5.9: HouseClass::Flag_To_Win (0x004E7EE0) on the player.
        RA2Log("Team %s: the player wins", Type->ID);
        if (PlayerPtr != 0)
            PlayerPtr->Flag_To_Win(false);
        StepCompleted = true;
        break;
    case SCRIPT_ASSIGN_MISSION:
        // game.exe 0x006BBBB0 (AI attack pass: as the exe). The line never
        // completes: the team stays together on it (the AI's base defense
        // teams, 'Soviet Refinery Guards' 58,15 / 11,11, keep their
        // members, and the trigger's Max holds). A member not yet gathered
        // drives to the team's zone until within Stray; a gathered one
        // without target and destination takes the mission (Guard keeps
        // an Unload). Was: every member got the mission and the script
        // ended, the members were free and the team was made again.
        Script_Assign_Mission(this, (MissionType)line.Argument);
        break;
    case SCRIPT_SET_GLOBAL:
        Set_Global_Variable(line.Argument, true);
        StepCompleted = true;
        break;
    case 0x26:
        Set_Global_Variable(line.Argument, false);
        StepCompleted = true;
        break;
    case 0x27:
        Set_Local_Variable(line.Argument, true);
        StepCompleted = true;
        break;
    case 0x28:
        Set_Local_Variable(line.Argument, false);
        StepCompleted = true;
        break;
    case SCRIPT_CHANGE_SCRIPT:
        delete Script;
        Script = new ScriptClass(line.Argument >= 0 && line.Argument < ScriptTypes.Count() ? ScriptTypes[line.Argument]
                                                                                          : 0);
        Script->Clear_Mission();
        StepCompleted = true;
        break;
    case SCRIPT_CHANGE_TEAM: {
        TeamTypeClass *type = line.Argument >= 0 && line.Argument < TeamTypes.Count() ? TeamTypes[line.Argument] : 0;
        if (type != 0) {
            TeamClass *team = new TeamClass(type, House, 0);
            while (Members.Count() > 0) {
                FootClass *member = Members[0];
                Liberate_Member(member);
                team->Add_Member(member);
            }
        }
        Remove();
        break;
    }
    case SCRIPT_PLAY_SOUND:
        VocClass::Play_Global(line.Argument, 0, 1.0f);
        StepCompleted = true;
        break;
    case SCRIPT_PLAY_MUSIC:
        Theme.Queue(line.Argument);
        StepCompleted = true;
        break;
    case SCRIPT_PLAY_MOVIE:
        // m6.1, game.exe 0x006B8288: the movie Argument full screen.
        Play_Movie(line.Argument, true, true, true);
        StepCompleted = true;
        break;
    case SCRIPT_PLAY_SPEECH:
        RA2Log("unported: team script action %d (movie/speech)", line.Action);
        StepCompleted = true;
        break;
    case 0x1D:
        if (Type->House != 0)
            Type->House->ProductionStarted = true;
        StepCompleted = true;
        break;
    // ---- campaign pass 2: script actions 1, 19, 46 ----
    case SCRIPT_ATTACK_WAYPOINT:
        Script_Attack_Waypoint(this, line.Argument, first);
        break;
    case SCRIPT_PANIC:
        // game.exe 0x006B81B2: every member's vtable +0x49C (infantry
        // panics; the other kinds do nothing), the line done.
        for (int i = 0; i < Members.Count(); i++)
            if (Members[i]->What_Am_I() == RTTI_INFANTRY)
                ((InfantryClass *)Members[i])->Panic();
        StepCompleted = true;
        break;
    case 46:
        Script_Attack_Enemy_Building(this, line.Argument, first);
        break;
    // ---- Phase 7 m7.4 (campaigns) ----
    case SCRIPT_CHANGE_HOUSE: {
        // game.exe 0x006B7FEC: every member's vtable +0x378 (Set_Owner)
        // to the house of country Argument (0x004ED760); the next member
        // is read before the call. The line done.
        HouseClass *house = House_By_Country(line.Argument);
        for (int i = Members.Count() - 1; i >= 0; i--)
            if (house != 0)
                Members[i]->Set_Owner(house, false);
        RA2Log("Team %s: script action 20, %d members to country %d (%s)", Type->ID, Members.Count(), line.Argument,
               house != 0 ? house->IniName : "none");
        StepCompleted = true;
        break;
    }
    // ---- end ----
    // ---- end ----
    // ---- campaign pass 3: script actions 8 and 37 ----
    case SCRIPT_UNLOAD:
        Script_Unload(this, line.Argument);
        break;
    case 37:
        // game.exe 0x006B7EB6: every member Limbo (vtable +0xD0) and
        // deleted (+0xF0); the line done (the script's end removes the
        // team).
        for (int i = Members.Count() - 1; i >= 0; i--) {
            FootClass *member = Members[i];
            member->Limbo();
            Combat_Remove(member);
        }
        StepCompleted = true;
        break;
    // ---- end ----
    // ---- Phase 9 m9.4 (YR campaigns): script action 42 ----
    case 42:
        // game.exe 0x006BC070 / gamemd.exe 0x006EDCA0 (Change Facing):
        // every member whose locomotor stands (vtable +0x10 Is_Moving)
        // turns (+0x4C Do_Turn) to (Argument & 7) << 13 unless its body
        // faces Argument << 13 already; the line is done once no member
        // moves (YR ALL01's French dreadnoughts start with it).
        {
            bool done = true;
            for (int i = 0; i < Members.Count(); i++) {
                FootClass *member = Members[i];
                if (member->Locomotor == 0)
                    continue;
                if (member->Locomotor->Is_Moving()) {
                    done = false;
                    continue;
                }
                if (member->PrimaryFacing.Current() != (short)(line.Argument << 13))
                    member->Locomotor->Do_Turn((short)((line.Argument & 7) << 13));
            }
            if (done)
                StepCompleted = true;
        }
        break;
    case 50:
        // game.exe 0x006B7AD0 case 0x32 (Flash): on the line's first pass
        // every member gets its flash count (TechnoClass +0xD8) set to
        // Argument frames and the line is done. The port does not draw
        // the flash yet (docs/todo.md m9.4); the step completes as in the
        // exe (YR SOV01's "Boris Intro" 50,200 then sets local 23).
        if (first && Members.Count() > 0)
            StepCompleted = true;
        break;
    // ---- end ----
    default:
        // m5.5: the AI teams' actions (HouseAI.cpp)
        if (AI_Team_Script(this, line.Action, line.Argument, first))
            break;
        Log_Script_Unported(line.Action);
        break;
    }
}

// --- m5.5: Coordinate_Move for the AI's script actions (HouseAI.cpp) ---
void Team_Coordinate_Move(TeamClass *team)
{
    Coordinate_Move(team);
}
// --- end m5.5 ---

// ---- campaign pass 3: the reinforcements' group and placement ----
namespace {

// The exe's neighbour offsets (0x00851A70, the FacingType order; the
// same as CellClass::Adjacent_Cell's).
short const ReinforceAdjacentX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
short const ReinforceAdjacentY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// game.exe 0x006BD810 (inferred name Has_Air_Transport): a line of the
// team's task force is an aircraft type with Passengers= > 0.
bool Has_Air_Transport(TeamTypeClass const *type)
{
    TaskForceClass const *force = type != 0 ? type->TaskForce : 0;
    for (int i = 0; force != 0 && i < force->Count; i++) {
        TechnoTypeClass const *t = force->Entries[i].Type;
        if (t != 0 && t->What_Am_I() == RTTI_AIRCRAFTTYPE && t->Passengers > 0)
            return true;
    }
    return false;
}

// game.exe 0x00639DA0 (Create_Group, inferred name): a team of the type
// and every object of its task force, made in limbo. With Full= a type
// with Passengers= is a transport (a unit, or an aircraft when the task
// force has an air transport); the transports are chained through
// ObjectClass::Next (the latest first) and the first one takes the chain
// of the others as passengers; an aircraft with passengers of a team
// whose script unloads starts in the air. Returns the transports, else
// the others, else 0 (the team deleted).
FootClass *Create_Group(TeamTypeClass *type)
{
    HouseClass *house = type->House;
    TeamClass *team = new TeamClass(type, house, 0);
    team->IsForcedActive = true;
    team->IsUnderStrength = false;
    bool unloads = false;
    ScriptTypeClass const *script = type->Script;
    for (int i = 0; script != 0 && i < script->ActionCount; i++)
        if (script->Actions[i].Action == SCRIPT_UNLOAD)
            unloads = true;
    bool air = Has_Air_Transport(type);
    FootClass *transports = 0;
    FootClass *others = 0;
    for (int line = 0; line < type->TaskForce->Count; line++) {
        TaskForceEntry const &entry = type->TaskForce->Entries[line];
        if (entry.Type == 0)
            continue;
        for (int n = 0; n < entry.Amount; n++) {
            ScenarioLoading++;
            FootClass *member = Make_Member(entry.Type, house);
            ScenarioLoading--;
            if (member == 0)
                continue;
            if (entry.Type->Storage > 0 && type->Full)
                member->Storage_Add((float)entry.Type->Storage, 0);
            // VeterancyStruct (0x007134E0 / 0x00713520 / 0x00713550).
            if (type->VeteranLevel == 0)
                member->Veterancy = -0.25;
            else if (type->VeteranLevel == 2)
                member->Veterancy = 1.0;
            else if (type->VeteranLevel == 3)
                member->Veterancy = 2.0;
            ScenarioLoading++;
            team->Add_Member(member);
            ScenarioLoading--;
            member->IsInitiated = true;
            bool transport = false;
            if (entry.Type->Passengers > 0 && type->Full) {
                RTTIType rtti = member->What_Am_I();
                transport = air ? rtti == RTTI_AIRCRAFT : rtti == RTTI_UNIT;
            }
            if (transport) {
                member->Next = transports;
                transports = member;
            } else {
                member->Next = others;
                others = member;
            }
        }
    }
    if (transports != 0) {
        if (others != 0 && type->Full) {
            transports->Passengers.Add(others);
            if (unloads && transports->What_Am_I() == RTTI_AIRCRAFT)
                transports->SpawnedInAir = true;
        }
        return transports;
    }
    if (others != 0)
        return others;
    team->Remove();
    return 0;
}

void Delete_Group(FootClass *group)
{
    while (group != 0) {
        FootClass *next = static_cast<FootClass *>(group->Next);
        group->Next = 0;
        delete group;
        group = next;
    }
}

// game.exe 0x0063A050 (inferred name Place_Group): the group onto the
// map at `cell`, every object into the same cell (an infantry group shares
// it). Outside the usable area (the house's edge) the objects face the
// edge's direction (Edge * 2, an aircraft turned half round); inside it,
// or for a group of tunnel locomotors, the cell moves to the nearest free
// one of the first object's SpeedType. Unlimbo runs as at the map load
// (ScenarioLoading). An object that cannot be put down tries the
// neighbour cells off the legal map (Coordinates_Legal false) it can
// enter; with none the cell is lost and the rest of the group deleted.
// Placed ground objects get GUARD. True when one was placed. Not ported:
// the tunnel locomotors' rise from below (the group comes up as a ground
// group; no RA2 campaign map has one).
bool Place_Group(TeamTypeClass *type, FootClass *group, CellStruct cell, bool usable)
{
    bool tunnel = true;
    for (FootClass *f = group; f != 0; f = static_cast<FootClass *>(f->Next)) {
        TechnoTypeClass const *t = f->Techno_Type_Class();
        if (t == 0 || Locomotor_Kind(t->Locomotor) != LOCO_TUNNEL) {
            tunnel = false;
            break;
        }
    }
    int dir = 0;
    if (!type->Droppod && !tunnel && !usable) {
        HouseClass *house = type->House;
        dir = house != 0 && house->Edge != -1 ? house->Edge * 2 : 0;
    } else {
        TechnoTypeClass const *t = group->Techno_Type_Class();
        cell = Map_Nearby_Location(cell, t != 0 ? t->SpeedType : 0, -1, 0, false, 1, 1, false, false, false, true,
                                   Make_Cell(0, 0), false);
    }
    if (tunnel)
        RA2Log("unported: tunnel reinforcements (team %s) placed as ground units", type->ID);
    bool placed = false;
    FootClass *member = group;
    FootClass *rest = static_cast<FootClass *>(member->Next);
    member->Next = 0;
    while (member != 0 && !Is_No_Cell(cell)) {
        unsigned short facing = (unsigned short)(dir << 13);
        if (member->What_Am_I() == RTTI_AIRCRAFT)
            facing = (unsigned short)((dir << 13) - 0x8000);
        int facing8 = (((facing >> 7) + 1) >> 1) & 0xFF;
        ScenarioLoading++;
        bool down = member->Unlimbo(Map[cell]->Center_Coord(), facing8);
        if (down) {
            placed = true;
            if (member->What_Am_I() != RTTI_AIRCRAFT) {
                member->Queue_Mission(MISSION_GUARD, false);
                member->Commence();
            }
        } else {
            bool found = false;
            for (int i = 0; i < 8; i++) {
                CellStruct next = Make_Cell(cell.X + ReinforceAdjacentX[i], cell.Y + ReinforceAdjacentY[i]);
                if (!Map.Coordinates_Legal(next) && member->Can_Enter_Cell(Map[next], i, -1, 0, true) == MOVE_OK) {
                    cell = next;
                    found = true;
                    break;
                }
            }
            ScenarioLoading--;
            if (found)
                continue;  // the same object again at the new cell
            cell = No_Cell();
            delete member;
            member = 0;
            break;
        }
        ScenarioLoading--;
        member = rest;
        if (member != 0) {
            rest = static_cast<FootClass *>(member->Next);
            member->Next = 0;
        }
    }
    if (member != 0) {
        member->Next = rest;
        rest = member;
    }
    Delete_Group(rest);
    return placed;
}

}  // namespace
// ---- end ----

// game.exe 0x00639970: a team made of the task force (Create_Group,
// 0x00639DA0) put on the map at the waypoint (0x0063A050), or brought by
// paradrop (Droppod=, m5.7). Campaign pass 3: the transports come loaded
// from the house's edge as in the exe. Not ported: the load of an
// infantry-only group into an adjacent transport or building, and the
// call 0x0063C6C0 that follows when 0x004E5540(0x00A35DB4) holds.
bool Do_Reinforcements(TeamTypeClass *type, int waypoint)
{
    if (type == 0 || type->TaskForce == 0 || type->TaskForce->Count == 0)
        return false;
    if (type->Script == 0 || type->Script->ActionCount == 0) {
        // A script with one line: guard (5,0).
        if (type->Script == 0)
            type->Script = new ScriptTypeClass(0);
        ScriptTypeClass *script = type->Script;
        if (script->ActionCount < ScriptTypeClass::MAX_ACTIONS) {
            script->Actions[script->ActionCount].Action = SCRIPT_GUARD;
            script->Actions[script->ActionCount].Argument = 0;
            script->ActionCount++;
        }
    }
    HouseClass *house = type->House;
    if (house == 0)
        return false;
    CellStruct cell = waypoint == -1 ? type->Waypoint_Cell() : Scen.Get_Waypoint(waypoint);
    // ---- m5.7: Droppod= teams come by paradrop (a PDPLANE from the
    // house's edge, or from the TransportWaypoint with UseTransportOrigin).
    // The members are made in limbo and linked through ObjectClass::Next
    // (the exe's Create_Group chain).
    if (type->Droppod) {
        TeamClass *team = new TeamClass(type, house, 0);
        team->IsForcedActive = true;
        team->IsUnderStrength = false;
        FootClass *first = 0;
        FootClass *last = 0;
        ScenarioLoading++;
        for (int line = 0; line < type->TaskForce->Count; line++) {
            TaskForceEntry const &entry = type->TaskForce->Entries[line];
            for (int n = 0; n < entry.Amount; n++) {
                FootClass *member = Make_Member(entry.Type, house);
                if (member == 0)
                    continue;
                team->Add_Member(member);
                if (last != 0)
                    last->Next = member;
                else
                    first = member;
                last = member;
            }
        }
        ScenarioLoading--;
        CellStruct origin;
        origin.X = origin.Y = 0;
        bool transport_origin = type->UseTransportOrigin && type->TransportWaypoint != -1;
        if (transport_origin)
            origin = Scen.Get_Waypoint(type->TransportWaypoint);
        return Paradrop_Reinforcements(first, cell, transport_origin, origin);
    }
    // ---- end m5.7 ----
    // ---- campaign pass 3: Create_Group and the placement ----
    FootClass *group = Create_Group(type);
    if (group == 0)
        return false;
    bool usable = waypoint != -1 && Map.Is_Within_Usable_Area(cell, true);
    bool placed = Place_Group(type, group, cell, usable);
    RA2Log("Reinforcements: team %s at (%d,%d) frame %d: %s", type->ID, cell.X, cell.Y, Frame,
           placed ? "placed" : "not placed");
    return placed;
    // ---- end ----
}

// LogicClass::AI's team part (0x0053D890): every team's AI; the removed
// ones are deleted after the loop.
void Teams_AI(void)
{
    for (int i = 0; i < Teams.Count(); i++)
        if (!Teams[i]->Removed)
            Teams[i]->AI();
    for (int i = Teams.Count() - 1; i >= 0; i--)
        if (i < Teams.Count() && Teams[i]->Removed)
            delete Teams[i];
}

void Clear_Teams(void)
{
    while (Teams.Count() > 0)
        delete Teams[Teams.Count() - 1];
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

// game.exe 0x006BAAE0's load constructor.
TeamClass::TeamClass(NoInitClass const &x) :
    AbstractClass(x),
    PersistZone(0),
    PersistTarget(0),
    PersistQueued(0),
    PersistFirstMember(0),
    Type(0),
    Script(0),
    House(0),
    Unknown30(0),
    HasZone(false),
    HasTarget(false),
    HasQueuedTarget(false),
    Unknown44(0),
    TotalObjects(0),
    TotalThreatValue(0),
    CreationFrame(0),
    Tag(0),
    IsTransient(false),
    NeedsReGrouping(false),
    GuardSlowerIsNotUnderStrength(false),
    IsForcedActive(false),
    IsHasBeen(false),
    IsFullStrength(false),
    IsUnderStrength(true),
    IsReforming(false),
    IsLagging(false),
    NeedsToRecalc(true),
    JustDisappeared(false),
    IsMoving(false),
    StepCompleted(true),
    TargetNotAssigned(false),
    IsSuspended(false),
    Removed(false),
    Step(0)
{
    Zone = No_Cell();
    Target = No_Cell();
    QueuedTarget = No_Cell();
    GuardTimer.Clear();
    SuspendTimer.Clear();
    for (int i = 0; i < TaskForceClass::MAX_ENTRIES; i++)
        CountObjects[i] = 0;
}

// game.exe 0x006BAAE0 / 0x006BABD0. Load swizzles +0x24 type, +0x28 script,
// +0x2C house, +0x30 (a house), +0x34 the zone object, +0x38 (a member),
// +0x3C / +0x40 the targets, +0x44, +0x54 the first member, +0x70 tag.
// The port keeps the zone and the targets as cells and +0x30/+0x38/+0x44
// not at all (0 in every port team; not used by the port).
void TeamClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Type);
    image.Ptr(0x28, Script);
    image.Ptr(0x2C, House);
    if (!image.Loading) {
        PersistZone = HasZone ? (AbstractClass *)Map[Zone] : 0;
        PersistTarget = HasTarget ? (AbstractClass *)Map[Target] : 0;
        PersistQueued = HasQueuedTarget ? (AbstractClass *)Map[QueuedTarget] : 0;
        PersistFirstMember = Members.Count() > 0 ? Members[0] : 0;
    }
    image.Ptr(0x34, PersistZone);
    image.Ptr(0x3C, PersistTarget);
    image.Ptr(0x40, PersistQueued);
    image.I32(0x48, TotalObjects);
    image.I32(0x4C, TotalThreatValue);
    image.I32(0x50, CreationFrame);
    image.Ptr(0x54, PersistFirstMember);
    image.I32(0x58, GuardTimer.Start);  // CDTimerClass: start, -, left
    image.I32(0x5C, GuardTimer.Unused);
    image.I32(0x60, GuardTimer.Left);
    image.I32(0x64, SuspendTimer.Start);
    image.I32(0x68, SuspendTimer.Unused);
    image.I32(0x6C, SuspendTimer.Left);
    image.Ptr(0x70, Tag);
    image.Bool(0x74, IsTransient);
    image.Bool(0x75, NeedsReGrouping);
    image.Bool(0x76, GuardSlowerIsNotUnderStrength);
    image.Bool(0x77, IsForcedActive);
    image.Bool(0x78, IsHasBeen);
    image.Bool(0x79, IsFullStrength);
    image.Bool(0x7A, IsUnderStrength);
    image.Bool(0x7B, IsReforming);
    image.Bool(0x7C, IsLagging);
    image.Bool(0x7D, NeedsToRecalc);
    image.Bool(0x7E, JustDisappeared);
    image.Bool(0x7F, IsMoving);
    image.Bool(0x80, StepCompleted);
    image.Bool(0x81, TargetNotAssigned);
    image.Bool(0x82, IsSuspended);
    for (int i = 0; i < TaskForceClass::MAX_ENTRIES; i++)
        image.I32(0x84 + 4 * i, CountObjects[i]);
}

namespace {

// The members' links read by Team_Persist_Member (FootClass +0x4C4/+0x4C8),
// in heap nodes so the swizzle slots stay put.
struct TeamMemberLink {
    FootClass *Foot;
    TeamClass *Team;
    FootClass *Next;
    TeamMemberLink *Link;
};
TeamMemberLink *TeamMemberLinks = 0;

FootClass *Next_Team_Member(FootClass const *foot)
{
    for (TeamMemberLink const *l = TeamMemberLinks; l != 0; l = l->Link)
        if (l->Foot == foot)
            return l->Next;
    return 0;
}

CellStruct Persist_Cell_Of(AbstractClass const *object)
{
    return Coord_Cell(object->Center_Coord());
}

}  // namespace

void Team_Persist_Member(PersistImage &image, FootClass *foot)
{
    if (!image.Loading) {
        TeamClass *team = Team_Of(foot);
        FootClass *next = 0;
        if (team != 0) {
            int at = team->Members.Index_Of(foot);
            if (at >= 0 && at + 1 < team->Members.Count())
                next = team->Members[at + 1];
        }
        image.Put32(0x4C4, Swizzle_Id(team));
        image.Put32(0x4C8, Swizzle_Id(next));
        return;
    }
    if (image.Get32(0x4C4) == 0)
        return;
    TeamMemberLink *link = new TeamMemberLink;
    link->Foot = foot;
    link->Team = 0;
    link->Next = 0;
    link->Link = TeamMemberLinks;
    TeamMemberLinks = link;
    image.Ptr(0x4C4, link->Team);
    image.Ptr(0x4C8, link->Next);
}

void Team_Persist_Links_Clear(void)
{
    while (TeamMemberLinks != 0) {
        TeamMemberLink *next = TeamMemberLinks->Link;
        delete TeamMemberLinks;
        TeamMemberLinks = next;
    }
}

void TeamClass::Persist_Loaded(void)
{
    if (Teams.Index_Of(this) < 0)
        Teams.Add(this);
    HasZone = PersistZone != 0;
    Zone = HasZone ? Persist_Cell_Of(PersistZone) : No_Cell();
    HasTarget = PersistTarget != 0;
    Target = HasTarget ? Persist_Cell_Of(PersistTarget) : No_Cell();
    HasQueuedTarget = PersistQueued != 0;
    QueuedTarget = HasQueuedTarget ? Persist_Cell_Of(PersistQueued) : No_Cell();
    // The exe's chain, the newest member first (as Members).
    Members.Clear();
    MemberOrdered.Clear();
    int guard = 0;
    for (FootClass *foot = PersistFirstMember; foot != 0 && guard < 0x10000;
         foot = Next_Team_Member(foot), guard++) {
        Members.Add(foot);
        MemberOrdered.Add(-1);
    }
    PersistZone = PersistTarget = PersistQueued = 0;
    PersistFirstMember = 0;
}

PERSIST_FACTORY(TeamClass, RTTI_TEAM);
