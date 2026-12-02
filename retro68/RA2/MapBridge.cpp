// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The high bridges for movement (campaign pass): MapBridge.h.

#include "MapBridge.h"

#include "Cell.h"
#include "IsometricTileType.h"
#include "Map.h"
#include "MapZones.h"  // campaign pass 2
#include "Mouse.h"
#include "Object.h"    // campaign pass 2
#include "Rules.h"     // campaign pass 2
#include "ra2_platform.h"

namespace {

enum {
    MAX_CONNECTIONS = 256,  // the exe's vector grows; SOV01 and ALL01 need a handful
    RAMP_TILES = 16         // 0x0047B960: [set start, set start + 0x10)
};

// Per tile of a bridge ramp set (index = tile - set start): 0x007E0244 the
// sub-tile that starts a bridge, 0x007E0284 the direction the deck runs
// from it, 0x007E02C4 the sub-tile that ends a bridge, 0x007E0454 the
// direction of the deck's side lanes (-1: none).
int const RampStartSubTile[RAMP_TILES] = {7, 7, -1, 7, 7, -1, 4, 4, 4, 4, 4, 2, 2, 2, 2, 2};
int const RampDirection[RAMP_TILES] = {2, 2, -1, 4, 4, -1, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4};
int const RampEndSubTile[RAMP_TILES] = {-1, -1, 4, -1, -1, 2, 4, 4, 4, 4, 4, 2, 2, 2, 2, 2};
int const RampLaneDirection[RAMP_TILES] = {0, 0, -1, 2, 2, -1, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2};

// The set start of `cell`'s ramp tile, -1 when it is none (0x0047B960
// first, then 0x0047B980).
int Ramp_Set_Start(CellClass const *cell)
{
    int tile = cell->IsoTileTypeIndex;
    int sets[2] = {TheaterTileSets[TS_BRIDGE_SET], TheaterTileSets[TS_WOOD_BRIDGE_SET]};
    for (int i = 0; i < 2; i++)
        if (sets[i] >= 0 && tile >= sets[i] && tile < sets[i] + RAMP_TILES)
            return sets[i];
    return -1;
}

// The map diamond test of 0x0054FDA0's walk (W, H = map+0xF0 / +0xF4).
bool Outside_Diamond(CellStruct const &c)
{
    int w = Map.MapSize.Width;
    int h = Map.MapSize.Height;
    return c.X + c.Y <= w || w <= c.X - c.Y || w <= c.Y - c.X || w + 2 * h < c.X + c.Y;
}

// The bits one cell of 0x004732D0 gets: `clear` the mask kept, then the set.
void Set_Bits(CellClass *cell, unsigned keep, unsigned set)
{
    if (cell != 0)
        cell->Flags = (cell->Flags & keep) | set;
}

void Set_Frame(CellClass *cell, int dir, bool intact)
{
    if (cell != 0)
        cell->OverlayData = (unsigned char)(intact && dir != 0 ? 9 : 0);
}

}  // namespace

ZoneConnection ZoneConnections[MAX_CONNECTIONS];
int ZoneConnectionCount;

bool Cell_Is_Bridge_Ramp(CellClass const *cell)
{
    return cell != 0 && Ramp_Set_Start(cell) >= 0;
}

// game.exe 0x004732D0
void Cell_Place_Bridge(CellClass *cell, int dir, bool intact)
{
    if (cell == 0)
        return;
    unsigned on = intact ? 1u : 0u;
    unsigned deck = on << 8 | on << 9 | on << 12 | on << 16;
    unsigned broken = intact ? 0u : (unsigned)CELL_BRIDGE_DESTROYED;
    unsigned eastwest = dir == 0 ? (unsigned)CELL_BRIDGE_EAST_WEST : 0u;
    // The overlay's cell.
    Set_Bits(cell, 0xFFFEE07Fu, deck | broken | on << 7 | eastwest);
    Set_Frame(cell, dir, intact);
    // Two cells along `dir` (the first with 0x200), the third 0x1000 only.
    CellClass *b = cell->Adjacent_Cell(dir);
    Set_Bits(b, 0xFFFEE8FFu & 0xFFFFF7FFu, deck | broken | eastwest);
    Set_Frame(b, dir, intact);
    CellClass *c = b->Adjacent_Cell(dir);
    Set_Bits(c, 0xFFFEE8FFu & 0xFFFFF7FFu, (deck & ~0x200u) | broken | eastwest);
    Set_Frame(c, dir, intact);
    CellClass *d = c->Adjacent_Cell(dir);
    Set_Bits(d, 0xFFFFEFFFu, on << 12);
    // One cell against `dir`.
    CellClass *e = cell->Adjacent_Cell((dir - 4) & 7);
    Set_Bits(e, 0xFFFFF8FFu & 0xFFFEE7FFu, (on << 8 | on << 9) | broken | on << 16 | eastwest);
    Set_Frame(e, dir, intact);
    if (dir == 6) {
        // 0x00851A78: the east neighbour (the same cell as `e`).
        CellClass *f = cell->Adjacent_Cell(2);
        Set_Bits(f, 0xFFFEFFFFu, on << 16);
    }
}

// game.exe 0x0054FDA0
void Map_Build_Zone_Connections(void)
{
    ZoneConnectionCount = 0;
    int tunnels = 0;
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
        int base = Ramp_Set_Start(cell);
        if (base < 0) {
            // A tunnel's entrance (LandType 10 with a tube index): the
            // tunnel connections are not ported.
            if (cell->TubeIndex >= 0 && cell->LandType == 10)
                tunnels++;
            continue;
        }
        int k = cell->IsoTileTypeIndex - base;
        if (RampStartSubTile[k] != (int)cell->SubTile)
            continue;
        int dir = RampDirection[k];
        bool found = false;
        bool intact = true;
        CellClass *cur = cell;
        for (;;) {
            CellClass *next = cur->Adjacent_Cell(dir);
            if (Outside_Diamond(next->MapCoords)) {
                if (found)
                    cur = next;
                break;
            }
            if (found) {
                cur = next;
                break;
            }
            int nbase = Ramp_Set_Start(next);
            if (nbase >= 0) {
                if (RampEndSubTile[next->IsoTileTypeIndex - nbase] == (int)next->SubTile)
                    found = true;
            } else if ((next->Flags & CELL_BRIDGE_DECK) == 0) {
                intact = false;
            }
            cur = next;
        }
        if (!found)
            continue;
        // The ramp that ends it: one cell back from the cell past it.
        CellClass *end = cur->Adjacent_Cell((dir - 4) & 7);
        if (ZoneConnectionCount < MAX_CONNECTIONS) {
            ZoneConnection &z = ZoneConnections[ZoneConnectionCount++];
            z.From = cell->MapCoords;
            z.To = end->MapCoords;
            z.Intact = intact;
            z.IsTunnel = 0;
        }
    }
    RA2Log("Map zones: %d bridge connections%s", ZoneConnectionCount,
           tunnels != 0 ? " (tunnel connections not ported)" : "");
    for (int i = 0; i < ZoneConnectionCount; i++)
        RA2Log("  bridge %d: %d,%d - %d,%d %s", i, ZoneConnections[i].From.X, ZoneConnections[i].From.Y,
               ZoneConnections[i].To.X, ZoneConnections[i].To.Y, ZoneConnections[i].Intact ? "intact" : "broken");
}

// game.exe 0x005500D0
int Find_Bridge_Connection(CellStruct const &cell, int maxdist, int from)
{
    for (int i = from < 0 ? 0 : from; i < ZoneConnectionCount; i++) {
        ZoneConnection const &z = ZoneConnections[i];
        if (z.IsTunnel != 0)
            continue;
        int d;
        if (z.From.X == z.To.X) {
            if (cell.Y < z.From.Y || cell.Y > z.To.Y)
                continue;
            d = cell.X - z.From.X;
        } else {
            if (cell.X > z.To.X || cell.X < z.From.X)
                continue;
            d = cell.Y - z.From.Y;
        }
        if (d < 0)
            d = -d;
        if (d <= maxdist)
            return i;
    }
    return -1;
}

int Bridge_Lane_Direction(ZoneConnection const &connection)
{
    CellClass *cell = Map[connection.From];
    int base = Ramp_Set_Start(cell);
    if (base < 0)
        return -1;
    return RampLaneDirection[cell->IsoTileTypeIndex - base];
}

// ---- campaign pass 2: destroyed bridges (trigger action 63) ----
namespace {

bool Is_High_Bridge_Overlay(int overlay)
{
    return overlay == 0x18 || overlay == 0x19 || overlay == 0xED || overlay == 0xEE;
}

// game.exe 0x00473000 (CellClass::BlowUpBridge), the object part: every
// object of the cell's +0xE4 list takes its full strength with Rule's
// C4Warhead (forced). Not ported: the +0xE8 objects' vtable +0xE4 call,
// the redraw list 0x008325B0 and the debris anims (Rule +0x154/+0x138,
// with their Scen draws).
void Blow_Up_Bridge_Cell(CellClass *cell)
{
    if (cell == 0)
        return;
    ObjectClass *object = cell->OccupierPtr;
    while (object != 0) {
        ObjectClass *next = object->Next;
        int damage = object->Strength;
        object->Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
        object = next;
    }
}

// The owner overlay cells of the bridge through `owner` along its axis
// (direction 2/6 for an east-west deck, 0/4 otherwise), in both
// directions: the cells a chain collapse reaches.
int Bridge_Span(CellClass *owner, CellClass **cells, int max)
{
    int count = 0;
    cells[count++] = owner;
    int axis = (owner->Flags & CELL_BRIDGE_EAST_WEST) != 0 ? 2 : 0;
    for (int side = 0; side < 2; side++) {
        int dir = side == 0 ? axis : (axis + 4) & 7;
        CellClass *cur = owner;
        for (int step = 0; step < 64 && count < max; step++) {
            cur = cur->Adjacent_Cell(dir);
            if (cur == 0 || (cur->Flags & CELL_BRIDGE_OWNER) == 0
                || !Is_High_Bridge_Overlay(cur->OverlayTypeIndex))
                break;
            cells[count++] = cur;
        }
    }
    return count;
}

// Port bookkeeping for the repair: the owner cells of each collapsed
// span with their overlays (the exe finds them again from the broken
// ramp tiles, which the port does not set; see Map_Repair_Bridge_Near).
enum { MAX_FALLEN = 32, MAX_FALLEN_PIECES = 64 };
struct FallenBridge
{
    int Count;
    CellStruct Owner[MAX_FALLEN_PIECES];
    short Overlay[MAX_FALLEN_PIECES];
};
FallenBridge Fallen[MAX_FALLEN];
int FallenCount;

// One owner cell collapses (0x00559000 / 0x005539B0 cases 6..8 and
// 15..17): the deck cells of its four-cell span blown up, the flags of
// a destroyed bridge (0x004732D0 / 0x00473700 with intact 0: direction
// 0 for the frames 0..8, 6 for 9..17), frame 0, no overlay.
void Collapse_Owner(CellClass *owner)
{
    int dir = owner->OverlayData > 8 ? 6 : 0;
    Blow_Up_Bridge_Cell(owner);
    CellClass *b = owner->Adjacent_Cell(dir);
    Blow_Up_Bridge_Cell(b);
    if (b != 0)
        Blow_Up_Bridge_Cell(b->Adjacent_Cell(dir));
    Blow_Up_Bridge_Cell(owner->Adjacent_Cell((dir - 4) & 7));
    Cell_Place_Bridge(owner, dir, false);
    owner->OverlayData = 0;
    owner->OverlayTypeIndex = -1;
    owner->NeedsRedraw = true;
}

}  // namespace

// game.exe 0x005501A0: every intact connection within 3 cells of `cell`
// is broken (0x00566C30 unlinks its subzones); the list is rebuilt once
// when none is found. True when one broke (the caller rebuilds the areas,
// 0x0054EBD0).
bool Map_Break_Bridge_Connections(CellStruct const &cell)
{
    int i = Find_Bridge_Connection(cell, 3, 0);
    if (i == -1) {
        Map_Build_Zone_Connections();
        i = Find_Bridge_Connection(cell, 3, 0);
        if (i == -1)
            return false;
    }
    bool broke = false;
    for (; i != -1; i = Find_Bridge_Connection(cell, 3, i + 1)) {
        if (!ZoneConnections[i].Intact)
            continue;
        Map_Unlink_Bridge_Subzones(ZoneConnections[i]);
        ZoneConnections[i].Intact = false;
        broke = true;
        RA2Log("Bridge %d: %d,%d - %d,%d destroyed", i, ZoneConnections[i].From.X, ZoneConnections[i].From.Y,
               ZoneConnections[i].To.X, ZoneConnections[i].To.Y);
    }
    return broke;
}

// game.exe 0x00569090 (MapClass::Destroy_Bridge_At, inferred name), the
// high-bridge deck branch of 0x00559000 (BRIDGE1/2) and 0x005539B0
// (BRIDGEB1/B2). The owner's frame steps 0..5 -> 6 (9..14 -> 15) on the
// first hit; the next hit collapses it. Port: the chain collapse that the
// exe's neighbour functions (0x00554750 .. 0x00555690, 0x00551260 ..
// 0x005521A0) and the falling pieces run over the following frames is
// done at once over the whole span, and the broken ramp tiles they set
// (0x005510A0, 0x00550EB0) are not ported. The low bridges (0x0055DCA0,
// 0x0055EDB0) and the ramp branch log once.
bool Map_Destroy_Bridge_At(CellStruct const &where)
{
    CellClass *cell = Map[where];
    if (cell == 0)
        return false;
    int overlay = cell->OverlayTypeIndex;
    if ((overlay > 0x49 && overlay < 100) || (overlay > 0xCC && overlay < 0xE7)) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported: low bridges destroyed (0x0055DCA0, 0x0055EDB0)");
        }
        return false;
    }
    if ((cell->Flags & CELL_BRIDGE_DECK) == 0) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported: a bridge destroyed at its ramp (0x00559000 / 0x005539B0 tile branch)");
        }
        return false;
    }
    // The owner (+0x2C not ported): the cell itself or the owner cell
    // within two cells against the deck's direction.
    CellClass *owner = cell;
    if ((cell->Flags & CELL_BRIDGE_OWNER) == 0) {
        owner = 0;
        static int const dirs[4] = {0, 2, 4, 6};
        for (int k = 0; k < 4 && owner == 0; k++) {
            CellClass *c = cell;
            for (int s = 0; s < 2 && owner == 0; s++) {
                c = c->Adjacent_Cell(dirs[k]);
                if (c != 0 && (c->Flags & CELL_BRIDGE_OWNER) != 0 && Is_High_Bridge_Overlay(c->OverlayTypeIndex))
                    owner = c;
            }
        }
        if (owner == 0)
            return false;
    }
    if (!Is_High_Bridge_Overlay(owner->OverlayTypeIndex))
        return false;
    int frame = owner->OverlayData;
    if (frame <= 5 || (frame >= 9 && frame <= 14)) {
        owner->OverlayData = (unsigned char)(frame <= 5 ? 6 : 15);
        return false;
    }
    if (frame > 17)
        return false;
    static CellClass *span[128];
    int count = Bridge_Span(owner, span, 128);
    FallenBridge *record = FallenCount < MAX_FALLEN ? &Fallen[FallenCount++] : 0;
    if (record != 0)
        record->Count = 0;
    for (int i = 0; i < count; i++) {
        if (record != 0 && record->Count < MAX_FALLEN_PIECES) {
            record->Owner[record->Count] = span[i]->MapCoords;
            record->Overlay[record->Count] = (short)span[i]->OverlayTypeIndex;
            record->Count++;
        }
        Collapse_Owner(span[i]);
    }
    if (Map_Break_Bridge_Connections(owner->MapCoords))
        Map_Rebuild_Areas();
    RA2Log("Bridge at %d,%d destroyed: %d deck pieces", owner->MapCoords.X, owner->MapCoords.Y, count);
    return true;
}

// Port: a new scenario forgets the fallen bridges (Map_Init_Zones).
void Map_Forget_Fallen_Bridges(void)
{
    FallenCount = 0;
}

// game.exe 0x00550230: every broken connection within 3 cells of `cell`
// is intact again and its subzones linked (0x00566F90); the list is
// rebuilt once when none is found. True when the two ends were in
// different zones before (the caller rebuilds the areas, 0x0054EBD0).
bool Map_Restore_Bridge_Connections(CellStruct const &cell)
{
    int i = Find_Bridge_Connection(cell, 3, 0);
    if (i == -1) {
        Map_Build_Zone_Connections();
        i = Find_Bridge_Connection(cell, 3, 0);
        if (i == -1)
            return false;
    }
    bool joined = false;
    for (; i != -1; i = Find_Bridge_Connection(cell, 3, i + 1)) {
        ZoneConnection &z = ZoneConnections[i];
        if (z.Intact)
            continue;
        z.Intact = true;
        Map_Link_Bridge_Subzones(z);
        // 0x0054F7C0 (movement zone 0, no alternative levels).
        if (!Map_Is_Same_Zone(z.From, z.To, 0, false, false, false))
            joined = true;
        RA2Log("Bridge %d: %d,%d - %d,%d repaired", i, z.From.X, z.From.Y, z.To.X, z.To.Y);
    }
    return joined;
}

// game.exe 0x00555A60 (MapClass::Repair_Bridge, inferred name; called by
// the engineer in a BridgeRepairHut, InfantryClass 0x00500AA0), partial.
// A low bridge within two cells of the hut goes to 0x00561340 (not
// ported). Else the first cell with deck or destroyed-deck bits 1..3
// cells from the hut in the directions 0..7 (or the hut's cell itself)
// marks the bridge. The exe walks from there to the broken ramp tiles,
// puts the intact ramps back (0x00550EB0, 0x005510A0), raises the deck
// cells' levels by 4, restores the connections (0x00550230) and
// recomputes the cells' subzones (Update_Pathfinding_2 0x005688A0),
// the span two cells at a time by recursion. Port: the ramp tiles and
// levels were never changed (Map_Destroy_Bridge_At), so the recorded
// span's deck overlays are placed again (0x004732D0 intact), the
// connections restored and the areas rebuilt. True when a bridge was
// repaired.
bool Map_Repair_Bridge_Near(CellStruct const &hut)
{
    for (int dx = -2; dx < 3; dx++)
        for (int dy = -2; dy < 3; dy++) {
            CellClass *c = Map[Make_Cell(hut.X + dx, hut.Y + dy)];
            if (c != 0 && c->OverlayTypeIndex > 0xCC && c->OverlayTypeIndex < 0xE9) {
                RA2Log("unported: a low bridge repaired (0x00561340) near %d,%d", hut.X, hut.Y);
                return false;
            }
        }
    static short const ax[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static short const ay[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    unsigned const bits = CELL_BRIDGE_DECK | CELL_BRIDGE_DESTROYED;
    CellStruct mark = hut;
    CellClass *cell = Map[hut];
    if (cell == 0 || (cell->Flags & bits) == 0) {
        bool found = false;
        for (int d = 0; d < 8 && !found; d++)
            for (int step = 1; step <= 3 && !found; step++) {
                CellStruct at = Make_Cell(hut.X + ax[d] * step, hut.Y + ay[d] * step);
                CellClass *c = Map[at];
                if (c != 0 && (c->Flags & bits) != 0) {
                    mark = at;
                    found = true;
                }
            }
        if (!found)
            return false;
    }
    // The recorded span nearest to the marked cell.
    int best = -1;
    int best_d = 0x7FFF;
    for (int i = 0; i < FallenCount; i++)
        for (int k = 0; k < Fallen[i].Count; k++) {
            int ddx = Fallen[i].Owner[k].X - mark.X;
            int ddy = Fallen[i].Owner[k].Y - mark.Y;
            int d = (ddx < 0 ? -ddx : ddx) > (ddy < 0 ? -ddy : ddy) ? (ddx < 0 ? -ddx : ddx) : (ddy < 0 ? -ddy : ddy);
            if (d < best_d) {
                best_d = d;
                best = i;
            }
        }
    if (best < 0 || best_d > 4)
        return false;
    FallenBridge &record = Fallen[best];
    for (int k = 0; k < record.Count; k++) {
        CellClass *owner = Map[record.Owner[k]];
        if (owner == 0)
            continue;
        int overlay = record.Overlay[k];
        int dir = overlay == 0x19 || overlay == 0xEE ? 6 : 0;
        owner->OverlayTypeIndex = overlay;
        Cell_Place_Bridge(owner, dir, true);
        owner->NeedsRedraw = true;
    }
    CellStruct first = record.Owner[0];
    int pieces = record.Count;
    Fallen[best] = Fallen[--FallenCount];
    if (Map_Restore_Bridge_Connections(first))
        Map_Rebuild_Areas();
    RA2Log("Bridge at %d,%d repaired: %d deck pieces", first.X, first.Y, pieces);
    return true;
}
// ---- end ----
