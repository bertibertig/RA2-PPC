// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// m5.7-jumpjet: TEMPORARY port-only test harness (not game code; remove
// once the factories build these units and the autotests can order them
// by mouse). With RA2_SPAWN_TEST set, Spawn_Test_Setup (called after
// "Game loop started", Conquer.cpp) creates objects and orders them to
// move:
//
//   RA2_SPAWN_TEST=TYPE,x,y,house,tx,ty[;TYPE,x,y,house,tx,ty...]
//
// TYPE a [VehicleTypes] or [InfantryTypes] ID, (x,y) the cell it is put
// in (Scatter_Unlimbo: the nearest free cell), house an index into
// Houses or -1 for the player, (tx,ty) the cell of the move order (a
// MEGAMISSION event as from a click; omitted or 0,0: no order). Creating
// the objects draws Scen.Random (the techno constructor, the infantry
// spot): the game is no longer the reference's.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Map.h"
#include "Mouse.h"
#include "Scenario.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

void Spawn_Test_Setup(void);

void Spawn_Test_Setup(void)
{
    char const *spec = RA2GetEnv("RA2_SPAWN_TEST");
    if (spec == 0 || spec[0] == '\0')
        return;
    char buffer[512];
    strncpy(buffer, spec, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    for (char *entry = strtok(buffer, ";"); entry != 0; entry = strtok(0, ";")) {
        char id[32];
        int x = 0, y = 0, house = -1, tx = 0, ty = 0;
        int n = sscanf(entry, "%31[^,],%d,%d,%d,%d,%d", id, &x, &y, &house, &tx, &ty);
        if (n < 3) {
            RA2Log("Spawn test: bad entry '%s'", entry);
            continue;
        }
        HouseClass *owner = house >= 0 && house < Houses.Count() ? Houses[house] : PlayerPtr;
        if (owner == 0) {
            RA2Log("Spawn test: no house for '%s'", entry);
            continue;
        }
        TechnoClass *techno = 0;
        UnitTypeClass *utype = UnitTypeClass::Find(id);
        if (utype != 0) {
            techno = new UnitClass(utype, owner);
        } else {
            InfantryTypeClass *itype = InfantryTypeClass::Find(id);
            if (itype != 0)
                techno = new InfantryClass(itype, owner);
        }
        if (techno == 0) {
            RA2Log("Spawn test: no unit or infantry type %s", id);
            continue;
        }
        if (!Scatter_Unlimbo(techno, Make_Cell(x, y), 0)) {
            RA2Log("Spawn test: %s does not fit at (%d,%d)", id, x, y);
            delete techno;
            continue;
        }
        techno->Assign_Mission(MISSION_GUARD);
        CellStruct at = techno->Get_Cell();
        RA2Log("Spawn test: %s %ld of %s at (%d,%d) coord (%d,%d,%d)", id, techno->UniqueID,
               owner->Type != 0 ? owner->Type->ID : "?", at.X, at.Y, techno->Coord.X, techno->Coord.Y,
               techno->Coord.Z);
        if (n >= 6 && (tx != 0 || ty != 0)) {
            techno->Player_Assign_Mission(MISSION_MOVE, 0, Map[Make_Cell(tx, ty)], 0);
            RA2Log("Spawn test: %s %ld ordered to (%d,%d)", id, techno->UniqueID, tx, ty);
        }
    }
}
