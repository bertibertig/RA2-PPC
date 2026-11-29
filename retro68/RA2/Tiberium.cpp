// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TiberiumClass of game.exe 1.006 (Tiberium.cpp; see Tiberium.h).

#include "Tiberium.h"

#include <stdlib.h>
#include <string.h>

#include "Ccini.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<TiberiumClass *> TiberiumClass::Array;  // 0x00AC0B30

namespace {

// The OverlayTypes slot a TiberiumClass's images start at (0x006E8D30's
// switch on Image= + 1).
int Image_Slot(int image)
{
    switch (image) {
    case 2:
        return 27;
    case 3:
        return 127;
    case 4:
        return 147;
    default:
        return 102;
    }
}

} // namespace

// game.exe 0x006E89A0
TiberiumClass::TiberiumClass(char const *name) :
    ArrayIndex(Array.Count()),
    Image(0),
    ImageCount(0),
    FlatCount(0),
    SlopeCount(0)
{
    Copy_Type_Name(ID, name, sizeof(ID));
    Array.Add(this);
}

// game.exe 0x006E8D30 (Image= only)
bool TiberiumClass::Read_INI(CCINIClass &ini)
{
    if (ini.Find_Section(ID) == 0)
        return false;
    int image = ini.Get_Int(ID, "Image", -1);
    if (image == -1)
        return true;
    int slot = Image_Slot(image);
    // The exe reads the slot unchecked; the port leaves a short list alone.
    Image = slot < OverlayTypeClass::Array.Count() ? OverlayTypeClass::Array[slot] : 0;
    ImageCount = 12;
    FlatCount = 12;
    if (image != 2)
        SlopeCount = 8;
    return true;
}

// game.exe 0x006E8FF0
void TiberiumClass::Read_All(CCINIClass &ini)
{
    int count = ini.Entry_Count("Tiberiums");
    for (int i = 0; i < count; i++) {
        char const *key = ini.Get_Entry("Tiberiums", i);
        char name[0x18];
        if (key == 0 || ini.Get_String("Tiberiums", key, "", name, sizeof(name)) <= 0)
            continue;
        int index = atoi(key);
        TiberiumClass *tiberium = index < Array.Count() ? Array[index] : new TiberiumClass(name);
        tiberium->Read_INI(ini);
    }
}

// game.exe 0x005DC0B0 (OverlayClass::GetTiberiumType)
int TiberiumClass::From_Overlay(int overlay)
{
    if (overlay < 0 || overlay >= OverlayTypeClass::Array.Count()
        || !OverlayTypeClass::Array[overlay]->Tiberium) {
        return -1;
    }
    for (int i = 0; i < Array.Count(); i++) {
        TiberiumClass const *tiberium = Array[i];
        if (tiberium->Image == 0)
            continue;
        int first = tiberium->Image->ArrayIndex;
        if (overlay >= first && overlay < first + tiberium->FlatCount + tiberium->SlopeCount)
            return tiberium->ArrayIndex;
    }
    RA2Log("Overlay %s not really tiberium", OverlayTypeClass::Array[overlay]->ID);
    return 0;
}
