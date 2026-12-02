// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TaskForceClass of game.exe 1.006 (TaskForce.cpp; see Team.h).

#include "Team.h"
#include "Persist.h"  // Phase 7

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Session.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<TaskForceClass *> TaskForces;

// game.exe 0x006B6850
TaskForceClass::TaskForceClass(char const *name) :
    AbstractTypeClass(name),
    Group(-1),
    Count(0),
    IsGlobal(false)
{
    for (int i = 0; i < MAX_ENTRIES; i++) {
        Entries[i].Amount = 0;
        Entries[i].Type = 0;
    }
    TaskForces.Add(this);
}

TaskForceClass::~TaskForceClass(void)
{
    TaskForces.Remove(this);
}

namespace {

// game.exe 0x004B4860: "count,type" (sscanf "%d,%s"); the type an
// infantry, a vehicle or an aircraft type, in that order.
TaskForceEntry Parse_Entry(char const *text)
{
    TaskForceEntry entry;
    entry.Amount = 0;
    entry.Type = 0;
    int amount = 0;
    char name[0x40];
    name[0] = 0;
    if (sscanf(text, "%d,%63s", &amount, name) < 1)
        return entry;
    entry.Amount = amount;
    int index = InfantryTypeClass::Find_Index(name);
    if (index != -1) {
        entry.Type = InfantryTypeClass::Array[index];
        return entry;
    }
    index = UnitTypeClass::Find_Index(name);
    if (index != -1) {
        entry.Type = UnitTypeClass::Array[index];
        return entry;
    }
    index = AircraftTypeClass::Find_Index(name);
    if (index != -1)
        entry.Type = AircraftTypeClass::Array[index];
    return entry;
}

}  // namespace

// game.exe 0x006B6DF0
bool TaskForceClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;
    Count = 0;
    for (int i = 0; i < MAX_ENTRIES; i++) {
        char key[0x20];
        sprintf(key, "%d", i);
        char line[0x80];
        if (ini.Get_String(ID, key, "", line, sizeof(line)) <= 0)
            continue;
        // A line without a known type is overwritten by the next one.
        Entries[Count] = Parse_Entry(line);
        if (Entries[Count].Type != 0)
            Count++;
    }
    Group = ini.Get_Int(ID, "Group", Group);
    return true;
}

// game.exe 0x006B6FB0
TaskForceClass *TaskForceClass::Find_Or_Make(char const *name)
{
    if (name == 0 || _stricmp(name, "<none>") == 0 || _stricmp(name, "none") == 0)
        return 0;
    for (int i = 0; i < TaskForces.Count(); i++)
        if (_stricmp(TaskForces[i]->ID, name) == 0)
            return TaskForces[i];
    return new TaskForceClass(name);
}

// game.exe 0x006B6BF0
void TaskForceClass::Read_All(CCINIClass &ini, bool global)
{
    static char const section[] = "TaskForces";
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char name[0x18];
        if (ini.Get_String(section, ini.Get_Entry(section, i), "", name, sizeof(name)) <= 0)
            continue;
        TaskForceClass *type = Find_Or_Make(name);
        if (type == 0)
            continue;
        type->Read_INI(ini);
        type->IsGlobal = global;
    }
}

void TaskForceClass::Clear_All(void)
{
    while (TaskForces.Count() > 0)
        delete TaskForces[TaskForces.Count() - 1];
}

// game.exe 0x006B7140
int TaskForceClass::Max_Tech_Level(void) const
{
    int level = 0;
    for (int i = 0; i < Count; i++) {
        int type = Entries[i].Type != 0 ? Entries[i].Type->TechLevel : 0;
        if (level < type)
            level = type;
        else if (type == -1 && SessionType != 0)
            level = 11;
    }
    return level;
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TaskForceClass::TaskForceClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    Group(-1),
    Count(0),
    IsGlobal(false)
{
    for (int i = 0; i < MAX_ENTRIES; i++) {
        Entries[i].Amount = 0;
        Entries[i].Type = 0;
    }
}

// game.exe 0x006B7060 / 0x006B7040: static (the ID only; Load swizzles the
// six entries' types at +0xA8 + i * 8).
void TaskForceClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
}

PERSIST_TYPE_FACTORY(TaskForceClass, RTTI_TASKFORCE, TaskForces);
