// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TriggerTypeClass of game.exe 1.006 (Trigtype.cpp; see Trigger.h).

#include "Trigger.h"
#include "Persist.h"  // Phase 7

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Hdata.h"
#include "TAction.h"
#include "TEvent.h"
#include "ra2_platform.h"

TypeList<TriggerTypeClass *> TriggerTypes;

// game.exe 0x006EDEB0
TriggerTypeClass::TriggerTypeClass(char const *name) :
    AbstractTypeClass(name),
    ArrayIndex(-1),
    Easy(true),
    Normal(true),
    Hard(true),
    Enabled(true),
    Field8(false),
    House(0),
    Linked(0),
    FirstEvent(0),
    FirstAction(0)
{
    ArrayIndex = TriggerTypes.Add(this);
}

TriggerTypeClass::~TriggerTypeClass(void)
{
    while (FirstEvent != 0) {
        TEventClass *next = FirstEvent->Next;
        delete FirstEvent;
        FirstEvent = next;
    }
    while (FirstAction != 0) {
        TActionClass *next = FirstAction->Next;
        delete FirstAction;
        FirstAction = next;
    }
    TriggerTypes.Remove(this);
}

// game.exe 0x006EE470
bool TriggerTypeClass::Read_INI(CCINIClass &ini)
{
    char line[0x200];
    if (ini.Get_String("Triggers", ID, "", line, sizeof(line)) == 0)
        return false;
    TriggerTokens tokens(line);
    char const *token = tokens.Next();
    if (token == 0 || _stricmp(token, "<none>") == 0) {
        House = HouseTypeClass::Get(0);
    } else {
        // The exe indexes HouseTypes with the result unchecked (-1 reads
        // the word before the vector); none here.
        House = HouseTypeClass::Get(HouseTypeClass::Find_Index(token));
    }
    token = tokens.Next();
    Linked = 0;
    if (token != 0 && _stricmp(token, "<none>") != 0 && _stricmp(token, "none") != 0)
        Linked = Find_Or_Make(token);
    token = tokens.Next();
    char name[0x31];
    if (token == 0) {
        name[0] = 0;
    } else {
        strncpy(name, token, 0x30);
        name[0x30] = 0;
    }
    memcpy(Name, name, sizeof(Name));
    token = tokens.Next();
    Enabled = token != 0 && atoi(token) == 0;
    token = tokens.Next();
    Easy = token != 0 && atoi(token) != 0;
    token = tokens.Next();
    Normal = token != 0 && atoi(token) != 0;
    token = tokens.Next();
    Hard = token != 0 && atoi(token) != 0;
    token = tokens.Next();
    if (token != 0 && atoi(token) != 0)
        Field8 = true;

    // [Events]: "count,..." with each new event put at the head.
    if (ini.Get_String("Events", ID, "", line, sizeof(line)) != 0) {
        TriggerTokens events(line);
        int count = events.Next_Int();
        for (; count != 0; count--) {
            TEventClass *event = new TEventClass;
            event->Read_INI(events);
            event->Next = FirstEvent;
            FirstEvent = event;
        }
    }
    // [Actions]: in order.
    if (ini.Get_String("Actions", ID, "", line, sizeof(line)) != 0) {
        TriggerTokens actions(line);
        int count = actions.Next_Int();
        FirstAction = 0;
        TActionClass *last = 0;
        for (; count != 0; count--) {
            TActionClass *action = new TActionClass;
            action->Read_INI(actions);
            if (FirstAction == 0)
                FirstAction = action;
            else
                last->Next = action;
            last = action;
        }
    }
    return true;
}

// game.exe 0x006EE410
unsigned TriggerTypeClass::Attaches(void) const
{
    unsigned bits = 0;
    for (TEventClass const *event = FirstEvent; event != 0; event = event->Next)
        bits |= TEventClass::Attaches(event->Kind);
    for (TActionClass const *action = FirstAction; action != 0; action = action->Next)
        bits |= TActionClass::Attaches(action->Kind);
    // The linked trigger types' (the exe follows +0xA8; a chain that loops
    // back would not end there either, the maps have none).
    int guard = 0;
    for (TriggerTypeClass const *link = Linked; link != 0 && guard < TriggerTypes.Count(); link = link->Linked, guard++) {
        for (TEventClass const *event = link->FirstEvent; event != 0; event = event->Next)
            bits |= TEventClass::Attaches(event->Kind);
        for (TActionClass const *action = link->FirstAction; action != 0; action = action->Next)
            bits |= TActionClass::Attaches(action->Kind);
    }
    return bits;
}

// game.exe 0x006EE240
bool TriggerTypeClass::Has_Global_Event(int index) const
{
    for (TEventClass const *event = FirstEvent; event != 0; event = event->Next)
        if ((event->Kind == TEVENT_GLOBAL_SET || event->Kind == TEVENT_GLOBAL_CLEARED) && event->Value == index)
            return true;
    return false;
}

// game.exe 0x006EE280
bool TriggerTypeClass::Has_Local_Event(int index) const
{
    for (TEventClass const *event = FirstEvent; event != 0; event = event->Next)
        if ((event->Kind == TEVENT_LOCAL_SET || event->Kind == TEVENT_LOCAL_CLEARED) && event->Value == index)
            return true;
    return false;
}

bool TriggerTypeClass::Has_Allow_Win(void) const
{
    for (TActionClass const *action = FirstAction; action != 0; action = action->Next)
        if (action->Kind == TACTION_ALLOW_WIN)
            return true;
    return false;
}

TriggerTypeClass *TriggerTypeClass::Find(char const *name)
{
    for (int i = 0; i < TriggerTypes.Count(); i++)
        if (_stricmp(TriggerTypes[i]->ID, name) == 0)
            return TriggerTypes[i];
    return 0;
}

// game.exe 0x006EECC0
TriggerTypeClass *TriggerTypeClass::Find_Or_Make(char const *name)
{
    if (name == 0 || _stricmp(name, "<none>") == 0 || _stricmp(name, "none") == 0)
        return 0;
    TriggerTypeClass *type = Find(name);
    if (type == 0)
        type = new TriggerTypeClass(name);
    return type;
}

// game.exe 0x006EE7F0
void TriggerTypeClass::Read_All(CCINIClass &ini)
{
    static char const section[] = "Triggers";
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        TriggerTypeClass *type = Find_Or_Make(ini.Get_Entry(section, i));
        if (type != 0)
            type->Read_INI(ini);
    }
}

void TriggerTypeClass::Clear_All(void)
{
    while (TriggerTypes.Count() > 0)
        delete TriggerTypes[TriggerTypes.Count() - 1];
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TriggerTypeClass::TriggerTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    ArrayIndex(-1),
    Easy(true),
    Normal(true),
    Hard(true),
    Enabled(true),
    Field8(false),
    House(0),
    Linked(0),
    FirstEvent(0),
    FirstAction(0)
{
}

// game.exe 0x006EEE10 / 0x006EEEA0: static (the ID only). The pointers
// (+0xA4 country, +0xA8 linked type, +0xAC first event, +0xB0 first
// action) lead to objects the port re-creates with the scenario.
void TriggerTypeClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
}

PERSIST_TYPE_FACTORY(TriggerTypeClass, RTTI_TRIGGERTYPE, TriggerTypes);
