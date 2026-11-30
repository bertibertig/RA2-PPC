// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass of game.exe 1.006 (Foot.cpp; see Foot.h).

#include "Foot.h"

#include "Team.h"  // m5.6

// game.exe 0x004C2930
FootClass::FootClass(HouseClass *house) :
    TechnoClass(house),
    AutocreateNo(false),
    AutocreateYes(false)
{
}

// m5.6
FootClass::~FootClass(void)
{
}

// m5.6: every team, the removed ones too (they are deleted after the
// loop), lets the dying object go.
void FootClass::Leave_Teams(void)
{
    for (int i = 0; i < Teams.Count(); i++)
        if (Teams[i]->Is_Member(this))
            Teams[i]->Liberate_Member(this, true);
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
