// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AbstractTypeClass of game.exe 1.006 (AbsType.cpp; see Abstract.h).

#include "Abstract.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Stringtable.h"

namespace {

// 0x00839D4C: the empty wide string a type without UIName points at.
wchar_t const EmptyText[1] = {0};

void Copy_Name(char *dest, char const *source, int size)
{
    strncpy(dest, source, (size_t)(size - 1));
    dest[size - 1] = 0;
}

} // namespace

// game.exe 0x00410580
AbstractTypeClass::AbstractTypeClass(char const *name) :
    UINameText(EmptyText)
{
    char id[0x40];
    if (name == 0) {
        // The exe formats the object's address (0x007CE280).
        sprintf(id, "%08X", (unsigned)(unsigned long)this);
        name = id;
    }
    Copy_Name(ID, name, sizeof(ID));
    Copy_Name(Name, ID, sizeof(Name));
    UIName[0] = 0;
}

// game.exe 0x00410740 (the destructor; the exe also takes the type out of
// the global vector of all abstract types, 0x00A4092C, which the port does
// not keep).
AbstractTypeClass::~AbstractTypeClass(void)
{
}

// game.exe 0x004107E0
bool AbstractTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ini.Is_Present(ID))
        return false;

    char buffer[0x400];
    ini.Get_String(ID, "Name", Name, buffer, 0x31);
    Copy_Name(Name, buffer, sizeof(Name));

    ini.Get_String(ID, "UIName", UIName, buffer, 0x20);
    Copy_Name(UIName, buffer, sizeof(UIName));

    if (UIName[0] == 0) {
        UINameText = EmptyText;
        return true;
    }
    UINameText = StringTable::LoadString(UIName, 0, "D:\\Ra2\\AbsType.cpp", 0xCD);
    return true;
}

// game.exe 0x004107C0
bool AbstractTypeClass::Is_Named(char const *name) const
{
    return _stricmp(name, ID) == 0;
}
