// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Port only (Phase 5 m5.7): the rocket harness RA2_ROCKET_TEST. No
// game.exe function; it goes away once a mission or skirmish makes the
// V3 and the Dreadnought fire on their own.
//
//   RA2_ROCKET_TEST=v3     a V3 launcher of the first human house is put
//                          RA2_ROCKET_FROM cells (default 4,0) from that
//                          house's first unit; a Rhino tank (HTNK) of the
//                          first enemy house RA2_ROCKET_RANGE cells
//                          (default 12) east of the launcher; the
//                          launcher attacks it.
//   RA2_ROCKET_TEST=dred   the same with a Dreadnought (its Ship
//                          locomotor is a stub: it stands on land here).
//
// The objects are made after the map load, so they draw Scen.Random and
// take UniqueIDs the game would not: a test only. RA2_ROCKET_TRACE=1
// logs each rocket frame (RocketLocomotion.cpp) and the spawn manager's
// launches (SpawnManager.cpp).

#include "SpawnManager.h"

#include <stdio.h>
#include <string.h>

#include "Cell.h"
#include "House.h"
#include "Map.h"
#include "Scenario.h"
#include "Mouse.h"
#include "Techno.h"
#include "Type.h"
#include "Hdata.h"
#include "Unit.h"
#include "ra2_platform.h"

namespace {

// The first free cell around `base` (rings of up to 4) the unit can
// stand on; true when it was unlimboed there. `force` (the Dreadnought
// on land) skips the passability test (Unlimbo as during the map load).
bool Place(UnitClass *unit, CellStruct const &base, int dir, bool force = false)
{
    for (int r = 0; r <= 4; r++)
        for (int y = -r; y <= r; y++)
            for (int x = -r; x <= r; x++) {
                if (x != -r && x != r && y != -r && y != r)
                    continue;
                CellStruct c = Make_Cell(base.X + x, base.Y + y);
                CellClass *cell = Map[c];
                if (cell == 0 || cell->OccupierPtr != 0 ||
                    (!force && unit->Can_Enter_Cell(cell) != MOVE_OK))
                    continue;
                if (force)
                    ScenarioLoading++;
                bool placed = unit->Unlimbo(Cell_Coord(c), dir);
                if (force)
                    ScenarioLoading--;
                if (placed)
                    return true;
            }
    return false;
}

void Read_Pair(char const *name, int &x, int &y)
{
    char const *v = RA2GetEnv(name);
    int a = 0, b = 0;
    if (v != 0 && sscanf(v, "%d,%d", &a, &b) == 2) {
        x = a;
        y = b;
    }
}

}  // namespace

void Rocket_Test_Setup(void)
{
    char const *mode = RA2GetEnv("RA2_ROCKET_TEST");
    if (mode == 0 || *mode == 0 || strcmp(mode, "0") == 0)
        return;
    char const *launcher = strcmp(mode, "dred") == 0 ? "DRED" : "V3";
    UnitTypeClass *ltype = UnitTypeClass::Find(launcher);
    UnitTypeClass *ttype = UnitTypeClass::Find("HTNK");
    UnitClass *anchor = 0;
    HouseClass *enemy = 0;
    for (int i = 0; i < Units.Count() && anchor == 0; i++)
        if (Units[i]->House != 0 && Units[i]->House->IsHuman)
            anchor = Units[i];
    for (int i = 0; i < Houses.Count() && enemy == 0; i++)
        if (!Houses[i]->IsHuman && anchor != 0 && !Houses[i]->Is_Ally(anchor->House) &&
            Houses[i]->Type != 0 && !Houses[i]->Type->MultiplayPassive)
            enemy = Houses[i];
    if (ltype == 0 || ttype == 0 || anchor == 0 || enemy == 0) {
        RA2Log("Rocket test: no %s, HTNK, player unit or enemy house", launcher);
        return;
    }
    int fx = 4, fy = 0, range = 12, dummy = 0;
    Read_Pair("RA2_ROCKET_FROM", fx, fy);
    Read_Pair("RA2_ROCKET_RANGE", range, dummy);
    CellStruct ac = anchor->Get_Cell();
    UnitClass *v3 = new UnitClass(ltype, anchor->House);
    if (!Place(v3, Make_Cell(ac.X + fx, ac.Y + fy), 0x40, ltype != UnitTypeClass::Find("V3"))) {
        RA2Log("Rocket test: no cell for the %s", launcher);
        delete v3;
        return;
    }
    CellStruct lc = v3->Get_Cell();
    UnitClass *target = new UnitClass(ttype, enemy);
    if (!Place(target, Make_Cell(lc.X + range, lc.Y), 0xC0)) {
        RA2Log("Rocket test: no cell for the target");
        delete target;
        return;
    }
    // The target holds still (its own guard mission would fire back).
    target->Assign_Target(0);
    v3->Assign_Target(target);
    CellStruct tc = target->Get_Cell();
    RA2Log("Rocket test: %s %ld at %d,%d (%d,%d,%d) -> %s %ld at %d,%d (%d,%d,%d) strength %d "
           "frame %d",
           v3->Name(), v3->UniqueID, lc.X, lc.Y, v3->Coord.X, v3->Coord.Y, v3->Coord.Z,
           target->Name(), target->UniqueID, tc.X, tc.Y, target->Coord.X, target->Coord.Y,
           target->Coord.Z, target->Strength, Frame);
}
