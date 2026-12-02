// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ScriptTypeClass and ScriptClass of game.exe 1.006 (Script.cpp; see
// Script.h).

#include "Script.h"
#include "Persist.h"  // Phase 7

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "ra2_platform.h"

TypeList<ScriptClass *> Scripts;
TypeList<ScriptTypeClass *> ScriptTypes;

// game.exe 0x00668BA0 (the constructor inlined in 0x00668CE0)
ScriptTypeClass::ScriptTypeClass(char const *name) :
    AbstractTypeClass(name),
    ArrayIndex(-1),
    IsGlobal(false),
    ActionCount(0)
{
    for (int i = 0; i < MAX_ACTIONS; i++) {
        Actions[i].Action = -1;
        Actions[i].Argument = 0;
    }
    ArrayIndex = ScriptTypes.Count();
    ScriptTypes.Add(this);
}

ScriptTypeClass::~ScriptTypeClass(void)
{
    ScriptTypes.Remove(this);
}

// game.exe 0x00668C10: keys "0".."49" "action,argument" (0x006EAF60,
// sscanf "%d,%d"); each line present is appended.
bool ScriptTypeClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;
    ActionCount = 0;
    for (int i = 0; i < MAX_ACTIONS; i++) {
        char key[0x10];
        sprintf(key, "%d", i);
        char line[0x80];
        if (ini.Get_String(ID, key, "", line, sizeof(line)) <= 0)
            continue;
        int action = 0;
        int argument = 0;
        if (sscanf(line, "%d,%d", &action, &argument) < 1)
            continue;
        if (ActionCount < MAX_ACTIONS) {
            Actions[ActionCount].Action = action;
            Actions[ActionCount].Argument = argument;
            ActionCount++;
        }
    }
    return true;
}

// game.exe 0x00668F70 (FindOrAllocate)
ScriptTypeClass *ScriptTypeClass::Find_Or_Make(char const *name)
{
    if (name == 0 || _stricmp(name, "<none>") == 0 || _stricmp(name, "none") == 0)
        return 0;
    for (int i = 0; i < ScriptTypes.Count(); i++)
        if (_stricmp(ScriptTypes[i]->ID, name) == 0)
            return ScriptTypes[i];
    return new ScriptTypeClass(name);
}

// game.exe 0x00668CE0: [ScriptTypes] "n=ID", each ID's section read.
void ScriptTypeClass::Read_All(CCINIClass &ini, bool global)
{
    static char const section[] = "ScriptTypes";
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char name[0x18];
        if (ini.Get_String(section, ini.Get_Entry(section, i), "", name, sizeof(name)) <= 0)
            continue;
        ScriptTypeClass *type = Find_Or_Make(name);
        if (type == 0)
            continue;
        type->Read_INI(ini);  // vtable +0x64
        type->IsGlobal = global;
    }
}

void ScriptTypeClass::Clear_All(void)
{
    while (Scripts.Count() > 0)
        delete Scripts[Scripts.Count() - 1];
    while (ScriptTypes.Count() > 0)
        delete ScriptTypes[ScriptTypes.Count() - 1];
}

// game.exe 0x00668730
ScriptClass::ScriptClass(ScriptTypeClass *type) :
    Type(type),
    Unknown28(0),
    CurrentMission(-1)
{
    Scripts.Add(this);
}

ScriptClass::~ScriptClass(void)
{
    Scripts.Remove(this);
}

// game.exe 0x00668870 (GetCurrentAction)
ScriptActionStruct ScriptClass::Get_Current_Action(void) const
{
    ScriptActionStruct action;
    action.Action = -1;
    action.Argument = 0;
    if (Type != 0 && CurrentMission >= 0 && CurrentMission < Type->ActionCount)
        action = Type->Actions[CurrentMission];
    return action;
}

// game.exe 0x006688B0 (GetNextAction)
ScriptActionStruct ScriptClass::Get_Next_Action(void) const
{
    ScriptActionStruct action;
    action.Action = -1;
    action.Argument = 0;
    if (Type != 0 && CurrentMission + 1 >= 0 && CurrentMission + 1 < Type->ActionCount)
        action = Type->Actions[CurrentMission + 1];
    return action;
}

// game.exe 0x00668920 (HasNextMission; unsigned compare)
bool ScriptClass::Next_Mission(void)
{
    CurrentMission++;
    return Is_Valid_Mission();
}

// game.exe 0x00668940
bool ScriptClass::Is_Valid_Mission(void) const
{
    return Type != 0 && (unsigned)CurrentMission < (unsigned)Type->ActionCount;
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

// The load constructors: nothing listed.
ScriptTypeClass::ScriptTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    ArrayIndex(-1),
    IsGlobal(false),
    ActionCount(0)
{
    for (int i = 0; i < MAX_ACTIONS; i++) {
        Actions[i].Action = -1;
        Actions[i].Argument = 0;
    }
}

// game.exe 0x00669100 / 0x00669150: a script type is static (the ID only).
void ScriptTypeClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
}

PERSIST_TYPE_FACTORY(ScriptTypeClass, RTTI_SCRIPTTYPE, ScriptTypes);

ScriptClass::ScriptClass(NoInitClass const &x) :
    AbstractClass(x),
    Type(0),
    Unknown28(0),
    CurrentMission(-1)
{
}

// game.exe 0x006689A0 / 0x00668A00: the type (+0x24, swizzled), +0x28 and
// the current line (+0x2C).
void ScriptClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Type);
    image.I32(0x28, Unknown28);
    image.I32(0x2C, CurrentMission);
}

void ScriptClass::Persist_Loaded(void)
{
    if (Scripts.Index_Of(this) < 0)
        Scripts.Add(this);
}

PERSIST_FACTORY(ScriptClass, RTTI_SCRIPT);
