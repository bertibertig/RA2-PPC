// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// HouseTypeClass of game.exe 1.006 (Hdata.cpp; see Hdata.h). Partial: the
// list, the name, the UI name and the multiplayer flags.

#include "Hdata.h"

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Stringtable.h"
#include "ra2_platform.h"

namespace {

// The exe keeps a DynamicVectorClass<HouseTypeClass *> (0x00A35D0C,
// count 0x00A35D18); [Countries] has 13 entries.
int const kMaxHouses = 64;
HouseTypeClass *Houses[kMaxHouses];
int HouseCount = 0;

} // namespace

// Part of game.exe 0x004F8E40 (the constructor: AbstractTypeClass with the
// ID, the defaults of the fields the port keeps).
HouseTypeClass::HouseTypeClass(char const *name) :
    UINameText(0),
    Multiplay(false),
    MultiplayPassive(false)
{
    strncpy(Name, name, sizeof(Name) - 1);
    Name[sizeof(Name) - 1] = 0;
    UIName[0] = 0;
}

// Part of game.exe 0x004F9550 and of AbstractTypeClass::Read_INI
// (UIName, its CSF string).
bool HouseTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ini.Is_Present(Name))
        return false;
    char label[sizeof(UIName)];
    ini.Get_String(Name, "UIName", UIName, label, sizeof(label));
    strcpy(UIName, label);
    if (UIName[0] != 0)
        UINameText = StringTable::LoadString(UIName, 0, "D:\\Ra2\\AbstractType.cpp", 0);
    Multiplay = ini.Get_Bool(Name, "Multiplay", Multiplay);
    MultiplayPassive = ini.Get_Bool(Name, "MultiplayPassive", MultiplayPassive);
    return true;
}

int HouseTypeClass::Count(void)
{
    return HouseCount;
}

HouseTypeClass *HouseTypeClass::Get(int index)
{
    return index >= 0 && index < HouseCount ? Houses[index] : 0;
}

// game.exe 0x004F94D0
int HouseTypeClass::Find_Index(char const *name)
{
    if (name == 0)
        return -1;
    if (_stricmp(name, "<random>") == 0)
        return -2;
    for (int i = 0; i < HouseCount; i++)
        if (_stricmp(Houses[i]->Name, name) == 0)
            return i;
    return -1;
}

int HouseTypeClass::Find_Or_Make_Index(char const *name)
{
    int index = Find_Index(name);
    if (index != -1)
        return index;
    if (HouseCount >= kMaxHouses)
        return -1;
    Houses[HouseCount] = new HouseTypeClass(name);
    return HouseCount++;
}

// Part of game.exe 0x0064BAC0: [Countries] in the section's order, each
// name made once (HouseTypeClass::Find_Or_Make).
void Rules_Read_Countries(CCINIClass &ini)
{
    int count = ini.Entry_Count("Countries");
    for (int i = 0; i < count; i++) {
        char value[0x80];
        ini.Get_String("Countries", ini.Get_Entry("Countries", i), "", value, sizeof(value));
        if (value[0] == 0 || HouseTypeClass::Find_Index(value) >= 0)
            continue;
        if (HouseCount >= kMaxHouses) {
            RA2Log("Rules_Read_Countries: more than %d countries", kMaxHouses);
            break;
        }
        Houses[HouseCount++] = new HouseTypeClass(value);
    }
}

void Read_House_Types(CCINIClass &ini)
{
    for (int i = 0; i < HouseCount; i++)
        Houses[i]->Read_INI(ini);
}
