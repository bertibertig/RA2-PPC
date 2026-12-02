// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TaskForceClass (TaskForce.cpp; size 0xD4, What_Am_I 33), TeamTypeClass
// (Teamtype.cpp; size 0xF0, What_Am_I 35) and TeamClass (Team.cpp; size
// 0x9C, What_Am_I 34) of game.exe 1.006. A team type names its house, task
// force (up to 6 lines "count,type" of infantry, vehicle or aircraft
// types), script and waypoint; a team made from it (trigger action 4,
// "create team") recruits the house's objects of the task force's types
// (same group first) and runs the script; a reinforcement (actions 7 and
// 0x50) makes the members itself. Hand-written from the analysis of the
// exe (docs/findings.md "Triggers, teams, scripts and the campaign
// start").

#ifndef RA2_TEAM_H
#define RA2_TEAM_H

#include "Abstract.h"
#include "Cell.h"
#include "Coord.h"
#include "Trigger.h"
#include "Typelist.h"

class CCINIClass;
class FootClass;
class HouseClass;
class ScriptClass;
class ScriptTypeClass;
class TagClass;
class TagTypeClass;
class TeamClass;
class TechnoTypeClass;

struct TaskForceEntry
{
    int Amount;                  // +0xA4 + i * 8
    TechnoTypeClass *Type;       // +0xA8 + i * 8
};

class TaskForceClass : public AbstractTypeClass
{
public:
    enum { MAX_ENTRIES = 6 };

    // game.exe 0x006B6850
    explicit TaskForceClass(char const *name);
    virtual ~TaskForceClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_TASKFORCE; }
    virtual int Size_Of(void) const { return 0xD4; }

    // ---- Phase 7: save games (TaskForce.cpp; Load 0x006B7060, Save 0x006B7040, no extras).
    // Re-created from the INI files and matched by ID (+0x24); the load
    // constructor only builds a scratch object for an unmatched record.
    explicit TaskForceClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x006B6DF0 (vtable +0x64): keys "0".."5" "count,type"
    // (0x004B4860: an infantry, vehicle or aircraft type, in that order;
    // a line with no such type is overwritten by the next), Group=.
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x006B6BF0 (__fastcall ini, global)
    static void Read_All(CCINIClass &ini, bool global);
    // game.exe 0x006B6FB0
    static TaskForceClass *Find_Or_Make(char const *name);
    static void Clear_All(void);
    // game.exe 0x006B7140 (inferred name Max_Tech_Level): the highest
    // TechLevel of the lines' types (-1 counts as 11 in a multiplayer
    // session).
    int Max_Tech_Level(void) const;

    int Group;                   // +0x98 Group= (-1)
    int Count;                   // +0x9C the lines
    bool IsGlobal;               // +0xA0
    TaskForceEntry Entries[MAX_ENTRIES];  // +0xA4
};

class TeamTypeClass : public AbstractTypeClass
{
public:
    // game.exe 0x006BE9B0
    explicit TeamTypeClass(char const *name);
    virtual ~TeamTypeClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_TEAMTYPE; }
    virtual int Size_Of(void) const { return 0xF0; }

    // ---- Phase 7: save games (Teamtype.cpp; Load 0x006BFDA0, Save 0x006BFD80, no extras; the
    // running game changes the instance count and the house).
    // Re-created from the INI files and matched by ID (+0x24); the load
    // constructor only builds a scratch object for an unmatched record.
    explicit TeamTypeClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x006BF330 (vtable +0x64)
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x006BFBA0 (__fastcall ini, global)
    static void Read_All(CCINIClass &ini, bool global);
    // game.exe 0x006BFB10 (Find_Or_Make) / 0x006BF260 (find only)
    static TeamTypeClass *Find_Or_Make(char const *name);
    static TeamTypeClass *Find(char const *name);
    static void Clear_All(void);
    // game.exe 0x006C0180 (0x006C0220 calls it for every team type): the
    // naval flags from the task force.
    void Process_Task_Force(void);

    // game.exe 0x006BEC80 (Create_One_Of): a new team, unless the maximum
    // stands (only while no scenario is loading).
    TeamClass *Create_One_Of(HouseClass *house = 0);
    // game.exe 0x006BED10 (DestroyAllInstances)
    void Destroy_All_Instances(void);
    // game.exe 0x006BFA60 (GetGroup): Group, else the task force's.
    int Get_Group(void) const;
    // game.exe 0x006BFA90: the team's waypoint's cell (the "no cell" when
    // it has none).
    CellStruct Waypoint_Cell(void) const;

    int ArrayIndex;              // +0x98
    int Group;                   // +0x9C (-1)
    int VeteranLevel;            // +0xA0 (1)
    bool Loadable;               // +0xA4
    bool Full;                   // +0xA5
    bool Annoyance;              // +0xA6
    bool GuardSlower;            // +0xA7
    bool Recruiter;              // +0xA8
    bool Autocreate;             // +0xA9
    bool Prebuild;               // +0xAA
    bool Reinforce;              // +0xAB
    bool Whiner;                 // +0xAC
    bool Aggressive;             // +0xAD
    bool LooseRecruit;           // +0xAE
    bool Suicide;                // +0xAF
    bool Droppod;                // +0xB0
    bool UseTransportOrigin;     // +0xB1
    bool OnTransOnly;            // +0xB3
    int Priority;                // +0xB4 (7)
    int Max;                     // +0xB8 (-1)
    HouseClass *House;           // +0xC0 the house of House= (a country)
    int TechLevel;               // +0xC4
    TagTypeClass *Tag;           // +0xC8
    int Waypoint;                // +0xCC (-1)
    int TransportWaypoint;       // +0xD0 (-1)
    int InstanceCount;           // +0xD4 the teams made from it
    ScriptTypeClass *Script;     // +0xD8
    TaskForceClass *TaskForce;   // +0xDC
    bool IsGlobal;               // +0xE0
    int MovementZone;            // +0xE4 (9; 0x006C0180)
    bool NoNaval;                // +0xE8 (1; 0x006C0180: no naval member)
    bool HasAmphibious;          // +0xE9 (0x006C0180)
    bool AvoidThreats;           // +0xEA
    bool IonImmune;              // +0xEB
    bool TransportsReturnOnUnload;  // +0xEC
    bool AreTeamMembersRecruitable;  // +0xED (1)
    bool IsBaseDefense;          // +0xEE
    bool OnlyTargetHouseEnemy;   // +0xEF
};

class TeamClass : public AbstractClass
{
public:
    // game.exe 0x006B7430 (type, house, the third argument kept at +0x44)
    TeamClass(TeamTypeClass *type, HouseClass *house, int unknown);
    virtual ~TeamClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_TEAM; }
    virtual int Size_Of(void) const { return 0x9C; }

    // ---- Phase 7: save games (Team.cpp; Load 0x006BAAE0, Save
    // 0x006BABD0, no extras). Load swizzles +0x24..+0x44, +0x54, +0x70.
    explicit TeamClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // Into Teams; the members from the exe's chain (FirstMember +0x54,
    // FootClass +0x4C8: Team_Persist_Member); the cells of the zone and
    // the targets.
    virtual void Persist_Loaded(void);
    // The exe's pointers the port keeps as cells or a list (valid between
    // Persist and Persist_Loaded only).
    AbstractClass *PersistZone;     // +0x34
    AbstractClass *PersistTarget;   // +0x3C
    AbstractClass *PersistQueued;   // +0x40
    FootClass *PersistFirstMember;  // +0x54
    // ---- end Phase 7 ----

    // game.exe 0x006B7AD0 (vtable +0x5C; partial: see Team.cpp).
    void AI(void);
    // game.exe 0x006B8CC0 (AddMember)
    bool Add_Member(FootClass *object);
    // game.exe 0x006B8FB0 (LiberateMember; partial)
    void Liberate_Member(FootClass *object, bool dying = false);
    // game.exe 0x006B8DC0 (inferred name Can_Recruit): the object may join;
    // `slot` the task force line of its type.
    bool Can_Recruit(FootClass const *object, int *slot) const;
    // game.exe 0x006B91C0 (inferred name Recruit): the nearest free object
    // of task force line `slot` joins.
    bool Recruit(int slot);
    // game.exe 0x006B79E0 (AssignMissionTarget, partial)
    void Assign_Mission_Target(CellStruct const &cell);
    // Queued for deletion (the exe's vtable +0x20 remove).
    void Remove(void);
    int Member_Count(void) const { return Members.Count(); }
    bool Is_Member(FootClass const *object) const;

    TeamTypeClass *Type;         // +0x24
    ScriptClass *Script;         // +0x28
    HouseClass *House;           // +0x2C
    int Unknown30;               // +0x30
    CellStruct Zone;             // +0x34 the team's centre (a CellClass * in the exe; 0x006B9610)
    bool HasZone;
    CellStruct Target;           // +0x3C the mission target cell (AssignMissionTarget)
    bool HasTarget;
    CellStruct QueuedTarget;     // +0x40
    bool HasQueuedTarget;
    int Unknown44;               // +0x44 (the constructor's third argument)
    int TotalObjects;            // +0x48
    int TotalThreatValue;        // +0x4C
    int CreationFrame;           // +0x50
    TriggerTimer GuardTimer;     // +0x58 (script action 5)
    TriggerTimer SuspendTimer;   // +0x64 (with IsSuspended)
    TagClass *Tag;               // +0x70 a new tag of the type's tag type (not Get_Instance)
    bool IsTransient;            // +0x74
    bool NeedsReGrouping;        // +0x75
    bool GuardSlowerIsNotUnderStrength;  // +0x76
    bool IsForcedActive;         // +0x77
    bool IsHasBeen;              // +0x78
    bool IsFullStrength;         // +0x79
    bool IsUnderStrength;        // +0x7A (1)
    bool IsReforming;            // +0x7B
    bool IsLagging;              // +0x7C
    bool NeedsToRecalc;          // +0x7D (1: 0x006B8BB0 recounts)
    bool JustDisappeared;        // +0x7E
    bool IsMoving;               // +0x7F the script runs
    bool StepCompleted;          // +0x80 (1: the next line starts)
    bool TargetNotAssigned;      // +0x81 (event 0x17 is sprung when the team dissolves)
    bool IsSuspended;            // +0x82
    int CountObjects[TaskForceClass::MAX_ENTRIES];  // +0x84 the members per task force line
    // The members (the exe chains them through FootClass +0x4C8 from
    // FirstMember +0x54, the newest first; kept in this list here, the
    // newest first as well).
    TypeList<FootClass *> Members;
    // Port: the script line each member last got its orders for (the
    // exe asks the member's NavCom, m5.2).
    TypeList<int> MemberOrdered;
    bool Removed;                // port: queued for deletion
    int Step;                    // port: the script lines started (the log)
};

extern TypeList<TaskForceClass *> TaskForces;  // 0x00A40894
extern TypeList<TeamTypeClass *> TeamTypes;    // 0x00A40C4C
extern TypeList<TeamClass *> Teams;            // 0x0086617C

// The team of a member, 0 when none (FootClass +0x4C4 in the exe).
TeamClass *Team_Of(FootClass const *object);
// game.exe 0x00639970 (inferred name Do_Reinforcements, partial): the team
// type's task force is made at the waypoint (`waypoint`, or the team
// type's) and put on the map as a team; drop pods, paradrops and
// transports are logged stubs.
bool Do_Reinforcements(TeamTypeClass *type, int waypoint);
// LogicClass::AI's team part (0x0053D890): each team's AI (vtable +0x5C),
// over a copy of the list; the removed teams are then deleted.
void Teams_AI(void);
void Clear_Teams(void);

// ---- Phase 7: the member chain of the exe's teams: FootClass +0x4C4
// (the team) and +0x4C8 (the next member, FirstMember +0x54 the newest).
// FootClass::Persist calls this for both directions (save: the team of
// the foot and the next one in its Members; load: the links are kept
// until the teams' Persist_Loaded walk them).
class PersistImage;
void Team_Persist_Member(PersistImage &image, FootClass *foot);
// The kept links freed (after every Persist_Loaded of a load).
void Team_Persist_Links_Clear(void);
// ---- end Phase 7 ----

// --- m5.5: the AI's script actions (HouseAI.cpp) move the team with
// Coordinate_Move (0x006BA1A0) ---
void Team_Coordinate_Move(TeamClass *team);
// --- end m5.5 ---

#endif
