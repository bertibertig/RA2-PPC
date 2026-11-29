// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// CellClass of game.exe 1.006 (Cell.cpp; vtable 0x0079DB04, 0x148 bytes):
// one cell of the isometric map. Standalone for now; in the exe it derives
// from AbstractClass (the first 0x24 bytes) with the COM interfaces of
// IPersistStream. Only the fields the map load fills are here; the
// original offsets are in the comments, names after YRpp where they match.

#ifndef RA2_CELL_H
#define RA2_CELL_H

// The cell coordinate of the exe (two shorts; packed into one dword as
// x | y << 16 where the exe compares them).
struct CellStruct
{
    short X;
    short Y;
};

inline bool operator==(CellStruct const &a, CellStruct const &b) { return a.X == b.X && a.Y == b.Y; }
inline bool operator!=(CellStruct const &a, CellStruct const &b) { return !(a == b); }

enum {
    ISOTILE_NONE = 0xFFFF   // IsoTileTypeIndex of a cell without tile
};

// The LandType of the exe (TS/RA2 order).
enum LandType {
    LAND_CLEAR, LAND_ROAD, LAND_WATER, LAND_ROCK, LAND_WALL, LAND_TIBERIUM, LAND_BEACH,
    LAND_ROUGH, LAND_ICE, LAND_RAILROAD, LAND_TUNNEL, LAND_WEEDS
};

class CellClass
{
public:
    // game.exe 0x00470F10; the exe also runs it again on an existing cell
    // to clear it (Init_Clear, the IsoMapPack readers' work cell).
    CellClass(void);
    void Clear(void);

    // game.exe 0x0047A450
    void Set_Map_Coords(CellStruct const &cell) { MapCoords = cell; }
    // game.exe 0x004767A0 (inferred name): which of a tile's `count`
    // variants this cell shows (by its coordinates; tiles with 5 or more
    // variants use a random 8x8 pattern made once).
    int Tile_Variant(int tile, int count) const;
    // game.exe 0x00472540 (CellClass::RecalcAttributes), part: the land
    // type, ramp and height from the tile; `level` (-1 keep) sets the
    // level. Overlays, LAT, tubes, tile animations and the radar are not
    // ported yet (logged once).
    void Recalc_Attributes(int level);

    CellStruct MapCoords;           // +0x24
    int IsoTileTypeIndex;           // +0x38 (ISOTILE_NONE)
    int OverlayTypeIndex;           // +0x44 (-1) the raw OverlayPack value
    int SmudgeTypeIndex;            // +0x48 (-1)
    int Passability;                // +0x4C
    int LandType;                   // +0xEC
    short TubeIndex;                // +0x116 (-1)
    unsigned char Unknown118;       // +0x118 (0xFF)
    unsigned char IsIceGrowthAllowed;  // +0x119 the 11th byte of an IsoMapPack5 record
    unsigned char SubTile;          // +0x11A the cell of the tile's TMP block (YRpp "Height")
    signed char Level;              // +0x11B height level
    unsigned char SlopeIndex;       // +0x11C ramp type of the TMP cell
    signed char Height;             // +0x11D (block height - 30) / 15 of the TMP cell
    unsigned char OverlayData;      // +0x11E
    unsigned Flags;                 // +0x140 (bit 2 waypoint, bit 13 damaged tile, bit 16 shadow, bit 17 tile animation)
};

#endif
