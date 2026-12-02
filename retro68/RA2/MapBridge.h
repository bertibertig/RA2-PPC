// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The high bridges of game.exe 1.006 for movement (campaign pass): the
// bridge flags an overlay sets on its cells (CellClass, Cdfile.cpp
// 0x004732D0) and the map's ZoneConnection list (Map.cpp 0x0054FDA0,
// map+0x4C, DynamicVectorClass of 16-byte records) that links the two
// ramps of each bridge for the zones and the path finder
// (MapZones.cpp, AStar.cpp). Tunnels (the list's other kind) are not
// ported. docs/findings.md "Campaign playthrough (m5.6, finishing pass)".

#ifndef RA2_MAPBRIDGE_H
#define RA2_MAPBRIDGE_H

#include "CoordTypes.h"

class CellClass;

// CellClass +0x140 bridge bits (0x004732D0): 0x80 the overlay's own cell,
// 0x100 an intact deck, 0x200, 0x400 destroyed, 0x800 an overlay of
// direction 0 (the deck runs east-west), 0x1000, 0x10000.
enum {
    CELL_BRIDGE_OWNER = 0x80,
    CELL_BRIDGE_DECK = 0x100,
    CELL_BRIDGE_DESTROYED = 0x400,
    CELL_BRIDGE_EAST_WEST = 0x800
};

// A ZoneConnection (16 bytes in the exe): +0 From (the ramp the scan
// started at, west or north), +4 To (the other ramp), +8 the bridge is
// intact, +0xC 1 for a tunnel (never here).
struct ZoneConnection
{
    CellStruct From;
    CellStruct To;
    bool Intact;
    int IsTunnel;
};

extern ZoneConnection ZoneConnections[];
extern int ZoneConnectionCount;

// game.exe 0x004732D0 (CellClass::Place_Bridge, inferred name; also
// 0x00473700, the same code): a bridge overlay (0x18/0xED direction 0,
// 0x19/0xEE direction 6) on `cell` sets the bridge flags of the cell and
// of its neighbours along `dir` and against it; the overlay frame 0 or 9.
// The destroyed variant (BlowUpBridge 0x00473000) and the owner pointer
// +0x2C are not ported.
void Cell_Place_Bridge(CellClass *cell, int dir, bool intact);

// The bridge ramp tests (0x0047B960 BridgeSet, 0x0047B980 WoodBridgeSet:
// the tile within the set's 16 tiles).
bool Cell_Is_Bridge_Ramp(CellClass const *cell);

// game.exe 0x0054FDA0 (MapClass::Build_Zone_Connections, inferred name):
// the list from every ramp tile that starts a bridge.
void Map_Build_Zone_Connections(void);

// game.exe 0x005500D0 (Find_Bridge_Connection): the first bridge
// connection from index `from` whose span holds `cell` within `maxdist`
// cells of its axis; -1 without one.
int Find_Bridge_Connection(CellStruct const &cell, int maxdist, int from);

// The bridge connection's lane direction (0x007E0454 by the From ramp's
// tile; 0x00564B60).
int Bridge_Lane_Direction(ZoneConnection const &connection);

// ---- campaign pass 2: destroyed bridges ----
// game.exe 0x005501A0: the intact connections within 3 cells of `cell`
// broken and their subzone links removed; true when one broke.
bool Map_Break_Bridge_Connections(CellStruct const &cell);

// game.exe 0x00569090 (high bridge decks; MapBridge.cpp): one hit on the
// bridge at `cell`; true when it collapsed.
bool Map_Destroy_Bridge_At(CellStruct const &cell);
// game.exe 0x00550230: the broken connections within 3 cells of `cell`
// intact again and linked; true when their ends were apart.
bool Map_Restore_Bridge_Connections(CellStruct const &cell);
// game.exe 0x00555A60 (partial, MapBridge.cpp): the engineer in the
// bridge repair hut at `hut` repairs the bridge beside it; true when one
// was repaired.
bool Map_Repair_Bridge_Near(CellStruct const &hut);
// Port: forget the fallen bridges of the last scenario.
void Map_Forget_Fallen_Bridges(void);
// ---- end ----

#endif
