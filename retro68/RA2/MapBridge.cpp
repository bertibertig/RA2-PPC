// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The high bridges for movement (campaign pass): MapBridge.h.

#include "MapBridge.h"

#include "Cell.h"
#include "IsometricTileType.h"
#include "Map.h"
#include "Mouse.h"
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
