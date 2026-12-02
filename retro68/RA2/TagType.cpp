// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TagTypeClass of game.exe 1.006 (TagType.cpp; see Tag.h).

#include "Tag.h"
#include "Persist.h"  // Phase 7

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Trigger.h"
#include "ra2_platform.h"

TypeList<TagTypeClass *> TagTypes;

// game.exe 0x006B4570
TagTypeClass::TagTypeClass(char const *name) :
    AbstractTypeClass(name),
    ArrayIndex(-1),
    Persistence(TAG_VOLATILE),
    FirstTrigger(0)
{
    ArrayIndex = TagTypes.Count();
    TagTypes.Add(this);
}

TagTypeClass::~TagTypeClass(void)
{
    TagTypes.Remove(this);
}

// game.exe 0x006B4A90: "persistence,name,trigger type".
bool TagTypeClass::Read_INI(CCINIClass &ini)
{
    char line[0x80];
    if (ini.Get_String("Tags", ID, "", line, sizeof(line)) == 0)
        return false;
    TriggerTokens tokens(line);
    Persistence = (TagPersistence)tokens.Next_Int();
    char const *token = tokens.Next();
    char name[0x31];
    if (token == 0) {
        name[0] = 0;
    } else {
        strncpy(name, token, 0x30);
        name[0x30] = 0;
    }
    memcpy(Name, name, sizeof(Name));
    FirstTrigger = TriggerTypeClass::Find_Or_Make(tokens.Next());
    return true;
}

// game.exe 0x006B4C00
unsigned TagTypeClass::Attaches(void) const
{
    unsigned bits = 0;
    int guard = 0;
    for (TriggerTypeClass const *type = FirstTrigger; type != 0 && guard <= TriggerTypes.Count();
         type = type->Linked, guard++)
        bits |= type->Attaches();
    return bits;
}

// game.exe 0x006B4C30
bool TagTypeClass::Has_Allow_Win(void) const
{
    int guard = 0;
    for (TriggerTypeClass const *type = FirstTrigger; type != 0 && guard <= TriggerTypes.Count();
         type = type->Linked, guard++)
        if (type->Has_Allow_Win())
            return true;
    return false;
}

// game.exe 0x006B4880
TagTypeClass *TagTypeClass::Find_By_Name_Or_ID(char const *name)
{
    if (name == 0)
        return 0;
    for (int i = 0; i < TagTypes.Count(); i++) {
        TagTypeClass *type = TagTypes[i];
        if (_stricmp(type->ID, name) == 0 || _stricmp(type->Name, name) == 0)
            return type;
    }
    return 0;
}

// game.exe 0x006B4D20
TagTypeClass *TagTypeClass::Find_Or_Make(char const *name)
{
    if (name == 0 || _stricmp(name, "<none>") == 0 || _stricmp(name, "none") == 0)
        return 0;
    for (int i = 0; i < TagTypes.Count(); i++)
        if (_stricmp(TagTypes[i]->ID, name) == 0)
            return TagTypes[i];
    return new TagTypeClass(name);
}

// game.exe 0x006B48E0
void TagTypeClass::Read_All(CCINIClass &ini)
{
    static char const section[] = "Tags";
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char const *key = ini.Get_Entry(section, i);
        char value[0x18];
        if (ini.Get_String(section, key, "", value, sizeof(value)) == 0)
            continue;
        TagTypeClass *type = Find_Or_Make(key);
        if (type != 0)
            type->Read_INI(ini);
    }
}

void TagTypeClass::Clear_All(void)
{
    while (TagTypes.Count() > 0)
        delete TagTypes[TagTypes.Count() - 1];
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TagTypeClass::TagTypeClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    ArrayIndex(-1),
    Persistence(TAG_VOLATILE),
    FirstTrigger(0)
{
}

// game.exe 0x006B4E20 / 0x006B4E80: static (the ID only; Load swizzles the
// first trigger type +0xA0).
void TagTypeClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
}

PERSIST_TYPE_FACTORY(TagTypeClass, RTTI_TAGTYPE, TagTypes);
