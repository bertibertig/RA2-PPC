// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// IsometricTileTypeClass of game.exe 1.006 (IsometricTileType.cpp, vtable
// 0x007A517C, 0x2DC bytes): one tile of the theater's tile sets
// (<Root>.INI [TileSetNNNN]) and its TMP file (re/formats/tmp.md).
// Standalone for now: the exe derives it from ObjectTypeClass
// (AbstractTypeClass name at +0x64 is the "%.28s %02d" set name); the
// original offsets are in the comments.
//
// The exe keeps a tile's TMP file as one block in memory and turns the
// cell offsets of its header into pointers in place. The port keeps the
// file block (pixels and Z data are bytes, used as they are) and a parsed
// copy of the little-endian headers (TMPImage below).

#ifndef RA2_ISOMETRICTILETYPE_H
#define RA2_ISOMETRICTILETYPE_H

#include "Theater.h"

class CCINIClass;
class ConvertClass;
class Surface;
struct Rect;

// One cell of a TMP block: the 52-byte header (re/formats/tmp.md), field by
// field, and pointers into the file block.
struct TMPCell
{
    int X;                          // +0x00 pixel position in the block
    int Y;                          // +0x04
    int ExtraX;                     // +0x14
    int ExtraY;                     // +0x18
    int ExtraWidth;                 // +0x1C
    int ExtraHeight;                // +0x20
    unsigned Flags;                 // +0x24 bit 0 extra image, bit 1 Z data, bit 2 damaged variant
    signed char Height;             // +0x28
    signed char TerrainType;        // +0x29 (LandType through LandTypes[], 0x007DE4EC)
    signed char RampType;           // +0x2A
    unsigned char RadarLeft[3];     // +0x2B
    unsigned char RadarRight[3];    // +0x2E
    unsigned char const *Pixels;    // header + 52: 900 bytes, rows of 4, 8 .. 60 .. 8, 4
    unsigned char const *ZData;     // +0x0C offset (relative to the header), 0 if none
    unsigned char const *ExtraPixels;  // +0x08 offset, 0 if none
    unsigned char const *ExtraZData;   // +0x10 offset, 0 if none
};

// A loaded TMP file.
struct TMPImage
{
    int Width;           // file +0x00 cells across (the exe reads its low byte)
    int Height;          // file +0x04 cells down
    int BlockWidth;      // file +0x08 cell width (60)
    int BlockHeight;     // file +0x0C cell height (30)
    TMPCell **Cells;     // Width * Height, 0 for an empty cell
    unsigned char *Data; // the file block
    long Size;
};

// Parses a TMP file block (taken over; freed with Free_TMP_Image).
TMPImage *Parse_TMP_Image(unsigned char *data, long size);
void Free_TMP_Image(TMPImage *image);

class IsometricTileTypeClass
{
public:
    // game.exe 0x00528EE0: index, file name; variants are not added to the
    // global list (they hang off NextTile).
    IsometricTileTypeClass(int index, char const *filename, bool variant);
    ~IsometricTileTypeClass(void);

    // vtable +0x9C (game.exe 0x005293D0, IsometricTileTypeClass's vf27):
    // the TMP image, loaded first when it is an on-demand tile that is not
    // in memory (so a tile Load_Used_Tiles freed comes back as soon as
    // Has_Cell, Draw or the cell code ask for it); 0 without one.
    TMPImage *Get_Image(void) const
    {
        if (Image == 0 && LoadOnDemand)
            const_cast<IsometricTileTypeClass *>(this)->Load_Image();
        return Image;
    }
    // game.exe 0x005293A0 (inferred name Ensure_Image): the same as a
    // test (SetupLAT, 0x004712C0).
    bool Ensure_Image(void) const { return Get_Image() != 0; }
    // game.exe 0x0052B560 (inferred name): reads FileName whole and parses
    // it; returns the file size.
    long Load_Image(void);
    void Free_Image(void);
    // game.exe 0x00529340 (inferred name): the TMP has cell `subtile`
    // (with `load` an on-demand tile is loaded first).
    bool Has_Cell(int subtile, bool load);
    // game.exe 0x00529300 (inferred name): the LandType of cell `subtile`
    // (LandTypes[] of its TMP terrain type).
    int Land_Type(int subtile) const;
    // game.exe 0x0052B6F0 (inferred name): the ramp type of cell `subtile`.
    int Ramp_Type(int subtile) const;
    // game.exe 0x0052B690 (inferred name): the cell's block size; the
    // height grows by the extra image above the cell.
    bool Cell_Size(int subtile, int *width, int *height) const;
    TMPCell const *Get_Cell(int subtile) const;
    // game.exe 0x0052C230 (inferred name Draw): cell `subtile` of variant
    // `variant` (along NextTile) at x, y of `surface` (16 bits), clipped to
    // `clip`, through `convert` (a LightConvertClass's shade tables) lit by
    // `intensity` (0..2000) and the alpha buffer; with `zbuffer` the cell's
    // Z data is tested against and written to the Z buffer, its base taken
    // from y and `level`. Then the extra image (always drawn, Z tested when
    // `zbuffer`). The exe's last four arguments (Z-only modes) are always 0
    // for the tile layer and left out.
    void Draw(ConvertClass *convert, int subtile, Surface *surface, int x, int y,
              Rect const &clip, int level, int intensity, bool zbuffer, int variant);

    int ArrayIndex;              // +0x264
    char Name[0x31];             // +0x64 "%.28s %02d" (SetName, tile number)
    TMPImage *Image;             // +0xA4 (+0xA8: allocated)
    int MarbleMadness;           // +0x268 (0xFFFF none; a set index in the INI, a tile index after Init)
    int NonMarbleMadness;        // +0x26C
    int TileSetStart;            // +0x270 index of the first tile of its set
    // +0x274 DynamicVectorClass<radar colour ramps> (0x0052E3D0, not ported)
    IsometricTileTypeClass *NextTile;  // +0x28C the next variant (a, b, ...)
    int ToSnowTheater;           // +0x290
    int ToTemperateTheater;      // +0x294
    char AnimName[0x20];         // +0x298 is an AnimTypeClass index in the exe ("Tile%02dAnim")
    int AnimXOffset;             // +0x29C
    int AnimYOffset;             // +0x2A0
    int AnimAttachesTo;          // +0x2A4 the subtile the animation sits on (-1)
    int AnimZAdjust;             // +0x2A8
    bool Morphable;              // +0x2B0
    bool ShadowCaster;           // +0x2B1 (set only with ShadowTiles)
    bool AllowToPlace;           // +0x2B2
    bool RequiredForRMG;         // +0x2B3
    int Width;                   // +0x2B4 cells across (0 until loaded)
    int Height;                  // +0x2B8
    int VariantCount;            // +0x2C0
    bool LoadOnDemand;           // +0x2C4 (the exe's second Init argument)
    char FileName[0x10];         // +0x2C5 e.g. "CLEAR01.TEM"
    bool AllowBurrowing;         // +0x2D5
    bool AllowTiberium;          // +0x2D6
    int UsageCount;              // +0x2D8 cells using it (0x0052B2E0)
};

// The theater's tiles (DynamicVectorClass at 0x00A40CD0: items 0x00A40CD4,
// count 0x00A40CE0), indexed by the tile number of IsoMapPack5.
extern IsometricTileTypeClass **IsoTileTypes;
extern int IsoTileTypeCount;

// The [General] sets of the theater INI as tile indices (-1 when the set
// is not there); each is a global of its own in the exe (address in
// IsometricTileType.cpp).
enum TheaterTileSet {
    TS_RAMP_BASE, TS_RAMP_SMOOTH, TS_MM_RAMP_BASE, TS_CLEAR_TILE, TS_ROUGH_TILE, TS_SAND_TILE,
    TS_GREEN_TILE, TS_PAVE_TILE, TS_MISC_PAVE_TILE, TS_CLEAR_TO_ROUGH_LAT, TS_CLEAR_TO_SAND_LAT,
    TS_CLEAR_TO_GREEN_LAT, TS_CLEAR_TO_PAVE_LAT, TS_HEIGHT_BASE, TS_BLACK_TILE, TS_BRIDGE_SET,
    TS_WOOD_BRIDGE_SET, TS_CLIFF_SET, TS_SHORE_PIECES, TS_WATER_SET, TS_SLOPE_SET_PIECES,
    TS_SLOPE_SET_PIECES2, TS_MONORAIL_SLOPES, TS_TUNNELS, TS_TRACK_TUNNELS, TS_DIRT_TUNNELS,
    TS_DIRT_TRACK_TUNNELS, TS_WATERFALL_EAST, TS_WATERFALL_WEST, TS_WATERFALL_NORTH,
    TS_WATERFALL_SOUTH, TS_CLIFF_RAMPS, TS_PAVED_ROADS, TS_PAVED_ROAD_ENDS, TS_MEDIANS,
    TS_ROUGH_GROUND, TS_DIRT_ROAD_JUNCTION, TS_DIRT_ROAD_CURVE, TS_DIRT_ROAD_STRAIGHT,
    TS_DESTROYABLE_CLIFFS, TS_WATER_CAVES, TS_WATER_CLIFFS, TS_PAVED_ROAD_SLOPES,
    TS_DIRT_ROAD_SLOPES, TS_ROCKS, TS_WATER_BRIDGE,
    TS_COUNT
};
extern int TheaterTileSets[TS_COUNT];
// The bridge keys of [General] (read as numbers, not mapped to tiles).
extern int BridgeTopLeft[2], BridgeBottomRight[2], BridgeTopRight[2], BridgeBottomLeft[2], BridgeMiddle[2];

// The first tile index of each tile set (0x00A52F90, count 0x00A6E390).
extern int TileSetStarts[];
extern int TileSetCount;

// The theater's ISO<Suffix>.PAL (0x00A6DD10, 8-bit components).
extern unsigned char IsoPalette[768];

// The LandType of the TMP terrain types (0x007DE4EC).
extern int const LandTypes[16];

// game.exe 0x00529870 (inferred name Init_All): the tile sets of the
// theater's INI; with `on_demand` (the game) the tile files are only
// looked up, and loaded later by Load_Used_Tiles.
void IsometricTileType_Init(TheaterType theater, bool on_demand);
// game.exe 0x0052B650 (inferred name): the usage counts to zero (same
// theater as before).
void IsometricTileType_Reset_Usage(void);
// game.exe 0x0052B2E0 (inferred name): counts the cells that use each tile
// (and variant), loads the used on-demand tiles and frees the unused ones.
void IsometricTileType_Load_Used_Tiles(bool keep_all, bool random_map);
// game.exe 0x00529550 (inferred name): a map's tile number to a tile
// index, past the tiles that LastTilesInSet sets left out.
int IsometricTileType_Remap(int index);

#endif
