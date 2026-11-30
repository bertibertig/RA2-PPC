// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TEMPORARY TEST HARNESS (port only, not game.exe code; m5.7). Places
// units of types the skirmish start does not give the player (hover and
// teleport units) and orders them to move, so that the host autotests
// can run those locomotors before the factories build them. Off unless
// RA2_SPAWN_TEST is set; remove once the factories (m5.4) and the
// campaign maps exercise the locomotors.
//
//   RA2_SPAWN_TEST="TYPE@x,y;TYPE@x,y;..."   placed at the game loop's
//       start for the player's house (unit or infantry type IDs; the cell
//       or, when taken, the nearest free cell around it). "probe" alone
//       logs the water and shore cells around the player's first unit.
//   RA2_SPAWN_ORDER="frame:index@x,y;..."   from game frame `frame` on,
//       spawned object `index` (0 = the first above) gets the player's
//       move order to cell (x,y) (Player_Assign_Mission, a MEGAMISSION
//       event as from a click).
//
// The orders go into the event queue between frames (Spawn_Test_Frame
// from the game loop), so they run through the real logic path.

#include "SpawnTest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Cell.h"
#include "Combat.h"
#include "Foot.h"
#include "House.h"
#include "Infantry.h"
#include "Locomotion.h"
#include "Map.h"
#include "Mouse.h"
#include "Rules.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

namespace {

enum { MAX_SPAWNS = 16, MAX_ORDERS = 32 };

struct SpawnOrder {
    int Frame;
    int Index;
    CellStruct Cell;
    bool Done;
};

FootClass *Spawned[MAX_SPAWNS];
int SpawnCount = 0;
SpawnOrder Orders[MAX_ORDERS];
int OrderCount = 0;
bool Active = false;

FootClass *Make_Foot(char const *name)
{
    UnitTypeClass *ut = UnitTypeClass::Find(name);
    if (ut != 0)
        return new UnitClass(ut, PlayerPtr);
    InfantryTypeClass *it = InfantryTypeClass::Find(name);
    if (it != 0)
        return new InfantryClass(it, PlayerPtr);
    return 0;
}

bool Place(FootClass *foot, CellStruct const &want)
{
    for (int radius = 0; radius <= 4; radius++) {
        for (int dy = -radius; dy <= radius; dy++) {
            for (int dx = -radius; dx <= radius; dx++) {
                if (abs(dx) != radius && abs(dy) != radius)
                    continue;
                CellStruct c = Make_Cell(want.X + dx, want.Y + dy);
                if (!Map.Is_Within_Usable_Area(c, true))
                    continue;
                CellClass *cell = Map[c];
                if (cell == 0 || cell->OccupierPtr != 0 || foot->Can_Enter_Cell(cell) != MOVE_OK)
                    continue;
                if (foot->Unlimbo(Cell_Coord(c), 0x40))
                    return true;
            }
        }
    }
    return false;
}

void Probe(void)
{
    TechnoClass *anchor = 0;
    for (int i = 0; i < Units.Count() && anchor == 0; i++)
        if (Units[i]->House == PlayerPtr)
            anchor = Units[i];
    for (int i = 0; i < Infantry.Count() && anchor == 0; i++)
        if (Infantry[i]->House == PlayerPtr)
            anchor = Infantry[i];
    if (anchor == 0) {
        RA2Log("Spawn test probe: the player has no units");
        return;
    }
    CellStruct a = anchor->Get_Cell();
    RA2Log("Spawn test probe: anchor %s at (%d,%d)", anchor->Name(), a.X, a.Y);
    int shown = 0;
    for (int radius = 1; radius <= 160 && shown < 12; radius++) {
        for (int dy = -radius; dy <= radius && shown < 12; dy++) {
            for (int dx = -radius; dx <= radius && shown < 12; dx++) {
                if (abs(dx) != radius && abs(dy) != radius)
                    continue;
                CellStruct c = Make_Cell(a.X + dx, a.Y + dy);
                if (!Map.Is_Within_Usable_Area(c, true))
                    continue;
                CellClass *cell = Map[c];
                if (cell == 0 || cell->LandType == LAND_WATER)
                    continue;
                // A land cell with a water neighbour: a shore.
                for (int f = 0; f < 8; f += 2) {
                    static int const ax[8] = {0, 1, 1, 1, 0, -1, -1, -1};
                    static int const ay[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
                    CellClass *n = Map[Make_Cell(c.X + ax[f], c.Y + ay[f])];
                    if (n != 0 && n->LandType == LAND_WATER) {
                        RA2Log("Spawn test probe: shore (%d,%d) land %d, water (%d,%d) facing %d", c.X,
                               c.Y, cell->LandType, c.X + ax[f], c.Y + ay[f], f);
                        shown++;
                        break;
                    }
                }
            }
        }
    }
    // The land types around the anchor ('~' water, '.' clear, 'r' road,
    // '#' rock, '_' beach, digits the others; '@' an occupied cell).
    for (int y = a.Y - 16; y <= a.Y + 8; y++) {
        char row[64];
        int n = 0;
        for (int x = a.X - 24; x <= a.X + 24 && n < 62; x++) {
            CellClass *cell = Map[Make_Cell(x, y)];
            char ch = '?';
            if (cell != 0) {
                int land = cell->LandType;
                ch = land == LAND_WATER ? '~' : land == LAND_CLEAR ? '.' : land == LAND_ROAD ? 'r'
                     : land == LAND_ROCK ? '#' : land == LAND_BEACH ? '_' : (char)('0' + land % 10);
                if (cell->OccupierPtr != 0)
                    ch = '@';
            }
            row[n++] = ch;
        }
        row[n] = 0;
        RA2Log("Spawn test probe: y=%3d x=%d.. %s", y, a.X - 24, row);
    }
}

} // namespace

void Spawn_Test_Setup(void)
{
    char const *spec = RA2GetEnv("RA2_SPAWN_TEST");
    if (spec == 0 || spec[0] == 0 || PlayerPtr == 0)
        return;
    Active = true;
    if (strcmp(spec, "probe") == 0) {
        Probe();
        return;
    }
    char buffer[512];
    strncpy(buffer, spec, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = 0;
    for (char *item = strtok(buffer, ";"); item != 0 && SpawnCount < MAX_SPAWNS;
         item = strtok(0, ";")) {
        char name[32];
        int x = 0;
        int y = 0;
        if (sscanf(item, "%31[^@]@%d,%d", name, &x, &y) != 3) {
            RA2Log("Spawn test: bad item '%s'", item);
            continue;
        }
        FootClass *foot = Make_Foot(name);
        if (foot == 0) {
            RA2Log("Spawn test: no type %s", name);
            continue;
        }
        if (!Place(foot, Make_Cell(x, y))) {
            RA2Log("Spawn test: %s found no cell around (%d,%d)", name, x, y);
            continue;
        }
        CellStruct c = foot->Get_Cell();
        RA2Log("Spawn test: #%d %s at (%d,%d) coord (%d,%d,%d) locomotor %d", SpawnCount, name, c.X,
               c.Y, foot->Coord.X, foot->Coord.Y, foot->Coord.Z,
               foot->Locomotor != 0 ? (int)foot->Locomotor->Kind() : -1);
        Spawned[SpawnCount++] = foot;
    }
    char const *orders = RA2GetEnv("RA2_SPAWN_ORDER");
    if (orders == 0)
        return;
    strncpy(buffer, orders, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = 0;
    for (char *item = strtok(buffer, ";"); item != 0 && OrderCount < MAX_ORDERS;
         item = strtok(0, ";")) {
        SpawnOrder &o = Orders[OrderCount];
        int x = 0;
        int y = 0;
        if (sscanf(item, "%d:%d@%d,%d", &o.Frame, &o.Index, &x, &y) != 4) {
            RA2Log("Spawn test: bad order '%s'", item);
            continue;
        }
        o.Cell = Make_Cell(x, y);
        o.Done = false;
        OrderCount++;
    }
}

void Spawn_Test_Frame(void)
{
    if (!Active)
        return;
    for (int i = 0; i < OrderCount; i++) {
        SpawnOrder &o = Orders[i];
        if (o.Done || Frame < o.Frame)
            continue;
        o.Done = true;
        if (o.Index < 0 || o.Index >= SpawnCount)
            continue;
        FootClass *foot = Spawned[o.Index];
        if (foot == 0 || !foot->IsActive || foot->IsInLimbo)
            continue;
        RA2Log("Spawn test: order %s to (%d,%d) at frame %d", foot->Name(), o.Cell.X, o.Cell.Y,
               Frame);
        foot->Player_Assign_Mission(MISSION_MOVE, 0, Map[o.Cell], 0);
    }
}
