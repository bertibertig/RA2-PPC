// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SideClass of game.exe 1.006 (Side.cpp; see Side.h).

#include "Side.h"
#include "Persist.h"  // Phase 7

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

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

#include "PersistVector.h"

SideClass::SideClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    ArrayIndex(-1)
{
}

// game.exe 0x0067B040 / 0x0067B160: static (the ID only).
void SideClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
}

// The house type indices (+0x98: data +0x9C, count +0xA8): count + ints;
// read and dropped (the port's list comes from rules), written from it.
bool SideClass::Persist_Extra(PersistStream &stream)
{
    if (stream.Loading) {
        Persist_Skip_Vector(stream, 4);
        return !stream.Failed;
    }
    return Persist_Int_Vector(stream, Houses);
}

PERSIST_TYPE_FACTORY(SideClass, RTTI_SIDE, SideClass::Array);
