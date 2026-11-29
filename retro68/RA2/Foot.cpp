// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass of game.exe 1.006 (Foot.cpp; see Foot.h).

#include "Foot.h"

// game.exe 0x004C2930
FootClass::FootClass(HouseClass *house) :
    TechnoClass(house),
    AutocreateNo(false),
    AutocreateYes(false)
{
}

// game.exe 0x004C5E40
bool FootClass::Unlimbo(CoordStruct const &coord, int dir)
{
    return TechnoClass::Unlimbo(coord, dir);
}

LayerType FootClass::In_Which_Layer(void) const
{
    return LAYER_GROUND;
}
