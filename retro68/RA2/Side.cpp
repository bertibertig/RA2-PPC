// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SideClass of game.exe 1.006 (Side.cpp; see Side.h).

#include "Side.h"

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Hdata.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<SideClass *> SideClass::Array;  // 0x008661B4

// game.exe 0x0067AE10
SideClass::SideClass(char const *name) :
    AbstractTypeClass(name)
{
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x0067B1F0
SideClass::~SideClass(void)
{
    Array.Remove(this);
}

// game.exe 0x0067AF90
int SideClass::Find_Index(char const *name)
{
    return Type_Find_Index(Array, name);
}

// game.exe 0x0064BC10
void Rules_Read_Sides(CCINIClass &ini)
{
    int count = ini.Entry_Count("Sides");
    for (int i = 0; i < count; i++) {
        char const *name = ini.Get_Entry("Sides", i);
        int index = SideClass::Find_Index(name);
        SideClass *side = index == -1 ? new SideClass(name) : SideClass::Array[index];
        // 0x0046BC00: the value's house names (HouseTypeClass::Find_Index
        // 0x004F94D0; unknown names are left out).
        side->Houses.Clear();
        char buffer[0x80];
        ini.Get_String("Sides", name, "", buffer, sizeof(buffer));
        for (char *house = strtok(buffer, ","); house != 0; house = strtok(0, ",")) {
            int house_index = HouseTypeClass::Find_Index(house);
            if (house_index >= 0)
                side->Houses.Add(house_index);
        }
        for (int k = 0; k < side->Houses.Count(); k++)
            HouseTypeClass::Get(side->Houses[k])->Side = side->ArrayIndex;
    }
}
