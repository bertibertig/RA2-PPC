// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TEMPORARY TEST HARNESS (port only, not game.exe code; m5.7). Places
// units of types the skirmish start does not give the player (hover and
// teleport units) and orders them to move, so that the host autotests
// can run those locomotors before the factories build them. Off unless
// RA2_SPAWN_TEST is set; remove once the factories (m5.4) and the
// campaign maps exercise the locomotors.
//
//   RA2_SPAWN_TEST="TYPE@x,y;TYPE@x,y;..."   (items without '@' are
//       m5.7-jumpjet's "TYPE,x,y,house,tx,ty", Spawn_Comma_Entry)
//       placed at the game loop's
//       start for the player's house (unit or infantry type IDs; the cell
//       or, when taken, the nearest free cell around it). "probe" alone
//       logs the water and shore cells around the player's first unit.
//   RA2_SPAWN_ORDER="frame:index@x,y;..."   from game frame `frame` on,
//       spawned object `index` (0 = the first above) gets the player's
//       move order to cell (x,y) (Player_Assign_Mission, a MEGAMISSION
//       event as from a click).
//
// ---- m5.7-transport ----
//   RA2_SPAWN_ACTION="frame:index:e:j;frame:index:u;frame:index:s;..."
//       (or enter/unload/scatter)   from game frame `frame` on, spawned
//       object `index` gets the player's Enter order into spawned object
//       `j` (MEGAMISSION Enter), the deploy key (DEPLOY event: a
//       transport unloads) or the scatter key (SCATTER event).
// ---- end ----
//
// The orders go into the event queue between frames (Spawn_Test_Frame
// from the game loop), so they run through the real logic path.

#include "SpawnTest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Aircraft.h"  // m5.7
#include "Cell.h"
#include "Combat.h"
#include "Event.h"  // m5.7-transport
#include "Foot.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Locomotion.h"
#include "Map.h"
#include "Mouse.h"
#include "Rules.h"
#include "Scenario.h"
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

// ---- m5.7-transport ----
enum { MAX_ACTIONS = 16 };
enum SpawnActionKind { ACTION_ENTER_INTO, ACTION_UNLOAD, ACTION_SCATTER, ACTION_ATTACK };
struct SpawnAction {
    int Frame;
    int Index;
    int Kind;
    int Other;
    bool Done;
};
SpawnAction Actions[MAX_ACTIONS];
int ActionCount = 0;

void Parse_Actions(void)
{
    char const *spec = RA2GetEnv("RA2_SPAWN_ACTION");
    if (spec == 0)
        return;
    char buffer[512];
    strncpy(buffer, spec, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = 0;
    for (char *item = strtok(buffer, ";"); item != 0 && ActionCount < MAX_ACTIONS; item = strtok(0, ";")) {
        SpawnAction &a = Actions[ActionCount];
        char kind[16];
        a.Other = -1;
        a.Done = false;
        int n = sscanf(item, "%d:%d:%15[a-z]:%d", &a.Frame, &a.Index, kind, &a.Other);
        if (n < 3) {
            RA2Log("Spawn test: bad action '%s'", item);
            continue;
        }
        // The first letter decides (the host script's env values are
        // short): e(nter), u(nload), s(catter).
        if (kind[0] == 'e' && n == 4)
            a.Kind = ACTION_ENTER_INTO;
        else if (kind[0] == 'u')
            a.Kind = ACTION_UNLOAD;
        else if (kind[0] == 's')
            a.Kind = ACTION_SCATTER;
        else if (kind[0] == 'a' && n == 4)  // m5.7: a(ttack) spawned object j
            a.Kind = ACTION_ATTACK;
        else {
            RA2Log("Spawn test: bad action '%s'", item);
            continue;
        }
        ActionCount++;
    }
}

void Run_Actions(void)
{
    for (int i = 0; i < ActionCount; i++) {
        SpawnAction &a = Actions[i];
        if (a.Done || Frame < a.Frame)
            continue;
        a.Done = true;
        if (a.Index < 0 || a.Index >= SpawnCount)
            continue;
        FootClass *foot = Spawned[a.Index];
        if (foot == 0 || !foot->IsActive || foot->IsInLimbo)
            continue;
        switch (a.Kind) {
        case ACTION_ENTER_INTO: {
            if (a.Other < 0 || a.Other >= SpawnCount || Spawned[a.Other] == 0)
                break;
            FootClass *into = Spawned[a.Other];
            RA2Log("Spawn test: %s %ld enters %s %ld at frame %d", foot->Name(), foot->UniqueID, into->Name(),
                   into->UniqueID, Frame);
            foot->Player_Assign_Mission(MISSION_ENTER, 0, into, 0);
            break;
        }
        case ACTION_UNLOAD:
            RA2Log("Spawn test: %s %ld unloads (%d passengers) at frame %d", foot->Name(), foot->UniqueID,
                   foot->Passengers.NumPassengers, Frame);
            foot->Queue_Event(EVENT_DEPLOY);
            break;
        case ACTION_ATTACK: {  // m5.7
            if (a.Other < 0 || a.Other >= SpawnCount || Spawned[a.Other] == 0)
                break;
            FootClass *target = Spawned[a.Other];
            RA2Log("Spawn test: %s %ld attacks %s %ld at frame %d", foot->Name(), foot->UniqueID,
                   target->Name(), target->UniqueID, Frame);
            foot->Player_Assign_Mission(MISSION_ATTACK, target, 0, 0);
            break;
        }
        case ACTION_SCATTER:
            RA2Log("Spawn test: %s %ld scatters at frame %d", foot->Name(), foot->UniqueID, Frame);
            foot->Queue_Event(EVENT_SCATTER);
            break;
        default:
            break;
        }
    }
}
// ---- end ----

FootClass *Make_Foot(char const *name)
{
    UnitTypeClass *ut = UnitTypeClass::Find(name);
    if (ut != 0)
        return new UnitClass(ut, PlayerPtr);
    InfantryTypeClass *it = InfantryTypeClass::Find(name);
    if (it != 0)
        return new InfantryClass(it, PlayerPtr);
    // m5.7: an aircraft starts in the air (SpawnedInAir: Unlimbo puts it
    // at its flight level).
    AircraftTypeClass *at = AircraftTypeClass::Find(name);
    if (at != 0) {
        AircraftClass *air = new AircraftClass(at, PlayerPtr);
        air->SpawnedInAir = true;
        return air;
    }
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

// m5.7-jumpjet's entry form "TYPE,x,y,house,tx,ty" (phase5-jumpjet):
// Scatter_Unlimbo near (x,y) for Houses[house] (-1 the player), guard,
// and with (tx,ty) a player move order at once.
void Spawn_Comma_Entry(char *entry)
{
    char id[32];
    int x = 0, y = 0, house = -1, tx = 0, ty = 0;
    int n = sscanf(entry, "%31[^,],%d,%d,%d,%d,%d", id, &x, &y, &house, &tx, &ty);
    if (n < 3) {
        RA2Log("Spawn test: bad entry '%s'", entry);
        return;
    }
    HouseClass *owner = house >= 0 && house < Houses.Count() ? Houses[house] : PlayerPtr;
    if (owner == 0) {
        RA2Log("Spawn test: no house for '%s'", entry);
        return;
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
        return;
    }
    if (!Scatter_Unlimbo(techno, Make_Cell(x, y), 0)) {
        RA2Log("Spawn test: %s does not fit at (%d,%d)", id, x, y);
        delete techno;
        return;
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
        if (strchr(item, '@') == 0) {
            Spawn_Comma_Entry(item);  // m5.7-jumpjet's form
            continue;
        }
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
    Parse_Actions();  // m5.7-transport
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
    Run_Actions();  // m5.7-transport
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
