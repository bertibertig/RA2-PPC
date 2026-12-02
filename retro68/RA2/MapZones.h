// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The map's movement zones of game.exe 1.006 (Map.cpp in the exe; the
// tables are MapClass members, map+0x14 .. map+0xE4 of the map object
// 0x008324E0). The port keeps them outside MapClass, in this module, with
// the exe's member offsets in the comments. m5.2 (movement).
//
// Three layers, all indexed by the cell number n = R * y + x (R = map
// width + height + 1; raw cell coordinates):
// - the per-cell passability and level (Cell4, map+0x64) and the fine
//   "areas" (4-connected runs of cells of the same passability and a
//   level step below 2, Fill_Area);
// - per MovementZone the connected components of the areas it can pass
//   (MovementZoneZone, map+0x18; GetMovementZoneType): two cells can be
//   joined by a path only when their values are equal;
// - the subzone graph of three levels (2x2, 4x4, 8x8 cell blocks; map+0x6C
//   per cell, map+0x88 the nodes) the hierarchical path finder walks
//   (AStar.cpp).
// Bridges and tunnels (the ZoneConnection list, map+0x4C) are not ported
// yet: the list stays empty (no links across bridges, decks never
// resolved). The incremental updaters (walls, trees, bridges destroyed:
// ResetZones, RecalculateSubZones) follow with the objects that need them.

#ifndef RA2_MAPZONES_H
#define RA2_MAPZONES_H

#include "CoordTypes.h"

class CellClass;

// The PassabilityType values (CellClass +0x4C, Cell4 byte 0).
enum {
    PASSABLE = 0,
    PASSABLE_CRUSHABLE = 1,
    PASSABLE_DESTROYABLE = 2,
    PASSABLE_BEACH = 3,
    PASSABLE_WATER = 4,
    PASSABLE_FREE_SPOTS = 5,
    PASSABLE_IMPASSABLE = 6,
    PASSABLE_OUTSIDE = 7
};

enum {
    MOVEMENT_ZONE_COUNT = 12,   // RA2: Normal .. WaterBeach (no CrusherAll)
    SUBZONE_LEVELS = 3
};

// 0x007E00C4 int[12][8]: per MovementZone and passability 1 passable,
// 2 blocked, 3 never (outside the map).
extern int const MovementAdjust[MOVEMENT_ZONE_COUNT][8];

// Rec10 (map+0x6C, 10 bytes per cell number).
struct ZoneCellRecord
{
    short Zone[SUBZONE_LEVELS];   // +0 the subzone node at level 0, 1, 2 (0 none)
    short Area;                   // +6 the fine area
    unsigned char Level;          // +8 the cell's level
    unsigned char Unused;         // +9
};

// SubzoneConnection (8 bytes).
struct SubzoneConnection
{
    int Target;                 // +0 the neighbour node
    unsigned char Diagonal;     // +4 1: a diagonal corner link
};

// SubzoneNode (0x24 bytes; SubzoneTracking[L] at map+0x88 + L * 0x18).
// The connection vector is a DynamicVectorClass in the exe; plain
// storage here (grown at build time only).
struct SubzoneNode
{
    SubzoneConnection *Conns;   // +0x04 (DVC Items)
    int ConnCount;              // +0x10 (DVC Count)
    int ConnMax;
    unsigned short Parent;      // +0x18 the node of level L + 1 containing it
    int Type;                   // +0x1C the passability of the cell that started the fill
    int Pos;                    // +0x20 (y / 4) * 0x82 + x / 4 + 0x83
};

extern ZoneCellRecord *ZoneCells;           // map+0x6C
extern int ZoneCellCount;                   // map+0x68 R * R
extern int SubzoneCount[SUBZONE_LEVELS];    // map+0x70
extern SubzoneNode *SubzoneNodes[SUBZONE_LEVELS];   // map+0x88 + L * 0x18 Items

// The full build (port name). The exe builds the tables in Init_Zones
// 0x005499C0 (Set_Map_Dimensions) and again in Start_Scenario_Rest
// 0x0065CDD0 after every object, overlay and tree is placed (that state
// is the one the game starts with): the passability of every cell
// (0x00478F40 from RecalcAttributes), the ZoneConnections 0x0054FDA0,
// the areas and MovementZoneZone 0x0054EBD0, the subzones 0x00563D40
// (levels 2, 1, 0), and the path finder's arrays (0x004284E0,
// 0x00429A90). Call it once the map and its objects are read.
void Map_Init_Zones(void);

// game.exe 0x0054FAB0 (Cell_Number, inferred name): R * y + x clamped to
// the table.
int Map_Cell_Number(CellStruct const &cell);

// game.exe 0x0056A900 (inferred name Combine_Movement_Zones): the
// MovementZone a group of `type_mz` and `group_mz` moves in: of the twelve
// the one that passes nothing either of them is blocked by and passes
// the most passability types both pass; -1 when none fits.
int Combine_Movement_Zones(int type_mz, int group_mz);

// game.exe 0x0054F8F0 (MapClass::GetMovementZoneType): the zone of a cell
// for MovementZone `mz`: 0xFFFF outside, 1 blocked, >= 2 a connected
// component. `alt`: on a bridge deck (not ported: the cell itself).
unsigned Map_Movement_Zone_Type(CellStruct const &cell, int mz, bool alt);

// game.exe 0x0054F7C0 (Is_Same_Zone, inferred name): `b` can be reached
// from `a` for MovementZone `mz` (-1: always); cells inside the map
// diamond but outside the usable area count as reachable.
bool Map_Is_Same_Zone(CellStruct const &a, CellStruct const &b, int mz, bool alta, bool altb,
                      bool outside);

// game.exe 0x00478F40 (CellClass::Setup_Passability, inferred name): the
// cell's PassabilityType (+0x4C) from its usable area, overlay, land
// type and terrain object. The exe runs it at the end of
// RecalcAttributes; the port from Map_Init_Zones.
void Cell_Setup_Passability(CellClass *cell);

// ---- campaign pass 2: a bridge destroyed ----
struct ZoneConnection;
// game.exe 0x00566C30: the connection's subzone links (three lanes per
// level, both directions) removed from the nodes.
void Map_Unlink_Bridge_Subzones(ZoneConnection const &connection);
// game.exe 0x00566F90: the same links added again (a bridge repaired).
void Map_Link_Bridge_Subzones(ZoneConnection const &connection);
// game.exe 0x0054EBD0 (Update_Pathfinding_1) run again: the areas.
void Map_Rebuild_Areas(void);
// ---- end ----

#endif
