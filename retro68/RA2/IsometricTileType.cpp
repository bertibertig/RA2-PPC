// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// IsometricTileTypeClass of game.exe 1.006 (IsometricTileType.cpp): the
// theater's tile sets from <Root>.INI and their TMP files
// (re/formats/tmp.md, re/formats/theater.md).

#include "IsometricTileType.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Convert.h"
#include "Externs.h"
#include "LightConvert.h"
#include "Map.h"
#include "Zbuffer.h"
#include "Mouse.h"
#include "Mixfile.h"
#include "ra2_platform.h"
#include "Dirtyrec.h"  // port (Phase 8 spike): render_dirty

IsometricTileTypeClass **IsoTileTypes;
int IsoTileTypeCount;
namespace {
int IsoTileTypeRoom;
}

// The globals of the [General] sets (addresses in the order of the enum):
// RampBase 0x00A6E018, RampSmooth 0x00A52EA8, MMRampBase 0x00A52EEC,
// ClearTile 0x00A52F00, RoughTile 0x00A6E0E8, SandTile 0x00A6CF4C,
// GreenTile 0x00A52C60, PaveTile 0x00A6E0E0, MiscPaveTile 0x00A52EF4,
// ClearToRoughLat 0x00A52F84, ClearToSandLat 0x00A52C70, ClearToGreenLat
// 0x00A52590, ClearToPaveLat 0x00A52EF8, HeightBase 0x00A5258C, BlackTile
// 0x00A6E0FC, BridgeSet 0x00A52C74, WoodBridgeSet 0x00A6CB68, CliffSet
// 0x00A52E68, ShorePieces 0x00A6CB74, WaterSet 0x00A52580, SlopeSetPieces
// 0x00A6E038, SlopeSetPieces2 0x00A52EE8, MonorailSlopes 0x00A52E6C,
// Tunnels 0x00A52EA4, TrackTunnels 0x00A6CF50, DirtTunnels 0x00A52F04,
// DirtTrackTunnels 0x00A6CB78, WaterfallEast 0x00A52584, WaterfallWest
// 0x00A6CF58, WaterfallNorth 0x00A52EF0, WaterfallSouth 0x00A52EA0,
// CliffRamps 0x00A6DD00, PavedRoads 0x00A6DD0C, PavedRoadEnds 0x00A6DD08,
// Medians 0x00A52C68, RoughGround 0x00A52C64, DirtRoadJunction 0x00A6CB6C,
// DirtRoadCurve 0x00A6E014, DirtRoadStraight 0x00A52EFC, DestroyableCliffs
// 0x00A6E0F8, WaterCaves 0x00A6CB70, WaterCliffs 0x00A52E64,
// PavedRoadSlopes 0x00A52EE4, DirtRoadSlopes 0x00A6DD04, Rocks 0x00A6CF54,
// WaterBridge 0x00A52EE0. BSS: 0 until the first theater is read (the
// map's [Map] Fill uses ClearTile before that, as in the exe).
int TheaterTileSets[TS_COUNT];
// 0x00A6E0E4/0x00A52F80, 0x00A6E028/0x00A52C80, 0x00A53394/0x00A52588,
// 0x00A6E010/0x00A53390, 0x00A6CB7C/0x00A52E70
int BridgeTopLeft[2], BridgeBottomRight[2], BridgeTopRight[2], BridgeBottomLeft[2], BridgeMiddle[2];

enum { TILESET_MAX = 0x400 };
int TileSetStarts[TILESET_MAX];  // 0x00A52F90
int TileSetCount;                // 0x00A6E390
unsigned char IsoPalette[768];   // 0x00A6DD10

// 0x007DE4EC
int const LandTypes[16] = {LAND_CLEAR, 8, 8, 8, 8, LAND_TUNNEL, LAND_RAILROAD, LAND_ROCK,
                           LAND_ROCK, LAND_WATER, LAND_BEACH, LAND_ROAD, LAND_ROAD, LAND_CLEAR,
                           LAND_ROUGH, LAND_ROCK};

namespace {

// The [General] keys in the enum's order, with their defaults.
struct GeneralKey {
    char const *Name;
    int Default;
};
GeneralKey const GeneralKeys[TS_COUNT] = {
    {"RampBase", -1}, {"RampSmooth", -1}, {"MMRampBase", -1}, {"ClearTile", -1}, {"RoughTile", -1},
    {"SandTile", -1}, {"GreenTile", -1}, {"PaveTile", -1}, {"MiscPaveTile", -1},
    {"ClearToRoughLat", -1}, {"ClearToSandLat", -1}, {"ClearToGreenLat", -1},
    {"ClearToPaveLat", -1}, {"HeightBase", -1}, {"BlackTile", -1}, {"BridgeSet", -1},
    {"WoodBridgeSet", -1}, {"CliffSet", -1}, {"ShorePieces", -1}, {"WaterSet", -1},
    {"SlopeSetPieces", -1}, {"SlopeSetPieces2", -1}, {"MonorailSlopes", -1}, {"Tunnels", -1},
    {"TrackTunnels", -1}, {"DirtTunnels", -1}, {"DirtTrackTunnels", -1}, {"WaterfallEast", -1},
    {"WaterfallWest", -1}, {"WaterfallNorth", -1}, {"WaterfallSouth", -1}, {"CliffRamps", -1},
    {"PavedRoads", -1}, {"PavedRoadEnds", -1}, {"Medians", -1}, {"RoughGround", -1},
    {"DirtRoadJunction", -1}, {"DirtRoadCurve", -1}, {"DirtRoadStraight", -1},
    {"DestroyableCliffs", -2}, {"WaterCaves", -1}, {"WaterCliffs", -1}, {"PavedRoadSlopes", -1},
    {"DirtRoadSlopes", -1}, {"Rocks", -1}, {"WaterBridge", -1},
};

// The sets LastTilesInSet shortens (0x00A52ECC, count 0x00A52ED8): the map
// numbering leaves out `Count` tiles from tile number `Start` on.
struct TileInsert {
    int Start;
    int Count;
};
TileInsert TileInserts[TILESET_MAX];
int TileInsertCount;

// The shapes Init loads (C_SHADOW.SHP 0x00A6E38C, SLOP01Z..SLOP04Z
// 0x00A52EB0..0x00A52EBC); their users are the renderer's.
void *ShadowShape;
void *SlopeZShapes[4];

void *Read_Whole(char const *name, long *size)
{
    CCFileClass file(name);
    *size = 0;
    if (!file.Is_Available())
        return 0;
    long length = file.Size();
    unsigned char *data = new unsigned char[length > 0 ? length : 1];
    file.Read(data, length);
    *size = length;
    return data;
}

int Le32(unsigned char const *p)
{
    return (int)((unsigned)p[0] | (unsigned)p[1] << 8 | (unsigned)p[2] << 16 | (unsigned)p[3] << 24);
}

void Add_Tile(IsometricTileTypeClass *tile)
{
    if (IsoTileTypeCount == IsoTileTypeRoom) {
        int room = IsoTileTypeRoom == 0 ? 256 : IsoTileTypeRoom * 2;
        IsometricTileTypeClass **list = new IsometricTileTypeClass *[room];
        for (int i = 0; i < IsoTileTypeCount; i++)
            list[i] = IsoTileTypes[i];
        delete[] IsoTileTypes;
        IsoTileTypes = list;
        IsoTileTypeRoom = room;
    }
    IsoTileTypes[IsoTileTypeCount++] = tile;
}

// The file name of a tile without extension: <FileName><nn>[a-z].
void Tile_Base_Name(char *buffer, char const *filename, int number, int variant)
{
    sprintf(buffer, "%s%02d", filename, number);
    if (variant != 0) {
        size_t length = strlen(buffer);
        buffer[length] = (char)('`' + variant);
        buffer[length + 1] = 0;
    }
}

} // namespace

// Parses the 16-byte file header, the offset table and each cell's
// 52-byte header (re/formats/tmp.md). The exe turns the offsets into
// pointers in place (0x0052B560); offsets past the file stay 0 here.
TMPImage *Parse_TMP_Image(unsigned char *data, long size)
{
    if (data == 0 || size < 16)
        return 0;
    TMPImage *image = new TMPImage;
    image->Data = data;
    image->Size = size;
    // The exe reads the low bytes of the two counts (+0x2B4, +0x2B8).
    image->Width = data[0];
    image->Height = data[4];
    image->BlockWidth = Le32(data + 8);
    image->BlockHeight = Le32(data + 12);
    int count = image->Width * image->Height;
    image->Cells = new TMPCell *[count > 0 ? count : 1];
    for (int i = 0; i < count; i++) {
        image->Cells[i] = 0;
        if (16 + i * 4 + 4 > size)
            continue;
        int offset = Le32(data + 16 + i * 4);
        if (offset <= 0 || offset + 52 > size)
            continue;
        unsigned char const *header = data + offset;
        TMPCell *cell = new TMPCell;
        cell->X = Le32(header);
        cell->Y = Le32(header + 4);
        int extra = Le32(header + 8);
        int z = Le32(header + 12);
        int extraz = Le32(header + 16);
        cell->ExtraX = Le32(header + 0x14);
        cell->ExtraY = Le32(header + 0x18);
        cell->ExtraWidth = Le32(header + 0x1C);
        cell->ExtraHeight = Le32(header + 0x20);
        cell->Flags = (unsigned)Le32(header + 0x24);
        cell->Height = (signed char)header[0x28];
        cell->TerrainType = (signed char)header[0x29];
        cell->RampType = (signed char)header[0x2A];
        memcpy(cell->RadarLeft, header + 0x2B, 3);
        memcpy(cell->RadarRight, header + 0x2E, 3);
        cell->Pixels = header + 52;
        cell->ZData = (cell->Flags & 2) != 0 && z > 0 && offset + z < size ? header + z : 0;
        cell->ExtraPixels = (cell->Flags & 1) != 0 && extra > 0 && offset + extra < size ? header + extra : 0;
        cell->ExtraZData = (cell->Flags & 3) == 3 && extraz > 0 && offset + extraz < size ? header + extraz : 0;
        image->Cells[i] = cell;
    }
    return image;
}

void Free_TMP_Image(TMPImage *image)
{
    if (image == 0)
        return;
    for (int i = 0; i < image->Width * image->Height; i++)
        delete image->Cells[i];
    delete[] image->Cells;
    delete[] image->Data;
    delete image;
}

// game.exe 0x00528EE0
IsometricTileTypeClass::IsometricTileTypeClass(int index, char const *filename, bool variant) :
    ArrayIndex(index),
    Image(0),
    MarbleMadness(0xFFFF),
    NonMarbleMadness(0xFFFF),
    TileSetStart(0),
    NextTile(0),
    ToSnowTheater(-1),
    ToTemperateTheater(-1),
    AnimXOffset(0),
    AnimYOffset(0),
    AnimAttachesTo(-1),
    AnimZAdjust(0),
    Morphable(false),
    ShadowCaster(false),
    AllowToPlace(true),
    RequiredForRMG(false),
    Width(0),
    Height(0),
    VariantCount(1),
    LoadOnDemand(false),
    AllowBurrowing(true),
    AllowTiberium(false),
    UsageCount(0)
{
    // AbstractTypeClass::ID (0x005D57F0) is the file name; the "%.28s
    // %02d" name follows from Init.
    strncpy(Name, filename, sizeof(Name) - 1);
    Name[sizeof(Name) - 1] = 0;
    AnimName[0] = 0;
    FileName[0] = 0;
    if (!variant)
        Add_Tile(this);
}

IsometricTileTypeClass::~IsometricTileTypeClass(void)
{
    Free_Image();
}

// game.exe 0x0052B560
long IsometricTileTypeClass::Load_Image(void)
{
    Free_Image();
    long size = 0;
    unsigned char *data = (unsigned char *)Read_Whole(FileName, &size);
    Image = Parse_TMP_Image(data, size);
    if (Image == 0) {
        delete[] data;
        Width = Height = 0;
        return size;
    }
    Width = Image->Width;
    Height = Image->Height;
    // 0x0052E3D0: the radar colour ramps of the cells (not ported).
    return size;
}

void IsometricTileTypeClass::Free_Image(void)
{
    Free_TMP_Image(Image);
    Image = 0;
}

// The cell lookup of 0x00529300, 0x0052B6F0 and 0x0052B690 (all through
// vf27, so an on-demand tile is loaded).
TMPCell const *IsometricTileTypeClass::Get_Cell(int subtile) const
{
    TMPImage *image = Get_Image();
    if (image == 0)
        return 0;
    int count = image->Width * image->Height;
    if (count <= 0)
        return 0;
    return image->Cells[subtile % count];
}

// The rows of a 60 x 30 tile cell's diamond: 29 rows of 4, 8 .. 60 .. 8, 4
// pixels, centred (the exe builds its clipping tables once from the mask
// at 0x007A4A28, flag 0x00A6E395).
static int DiamondStart[29];   // first column
static int DiamondWidth[29];
static int DiamondOffset[29];  // the row's first pixel in the 900 bytes

static void Make_Diamond_Tables(void)
{
    int offset = 0;
    for (int row = 0; row < 29; row++) {
        int width = row <= 14 ? 4 * (row + 1) : 4 * (29 - row);
        DiamondStart[row] = (60 - width) / 2;
        DiamondWidth[row] = width;
        DiamondOffset[row] = offset;
        offset += width;
    }
}

// game.exe 0x0052C230. The exe's clipping tables (0x00A6CF68, 0x00A52594,
// 0x00A53398) give, per first row and column, each row's source offset,
// start and width; the port clips each diamond row directly (same
// pixels). The exe has MMX copies of the Z loops (flag 0x00A6E394) that
// do the same. Z and alpha pointers wrap at the end of their ring buffer.
void IsometricTileTypeClass::Draw(ConvertClass *convert, int subtile, Surface *surface, int x,
                                  int y, Rect const &clip, int level, int intensity, bool zbuffer,
                                  int variant)
{
    if (convert == 0)
        return;
    IsometricTileTypeClass *tile = this;
    while (variant != 0) {
        if (variant > tile->VariantCount - 1)
            variant %= tile->VariantCount;
        if (variant == 0)
            break;
        IsometricTileTypeClass *next = tile;
        do {
            next = next->NextTile;
        } while (--variant != 0 && next != 0);
        if (next == 0 || next == tile)
            break;
        variant = 0;
        tile = next;
    }
    unsigned short const *remap = Alpha_Lighting_Remap(convert->Get_Shade_Count());
    int row = (intensity < 0 ? 0 : intensity) * 0x105 >> 11;
    if (row > 0xFE)
        row = 0xFE;
    remap += row * 256;
    unsigned short const *colors = (unsigned short const *)convert->Get_Full_Color_Data();
    if (DiamondWidth[0] == 0)
        Make_Diamond_Tables();

    TMPImage *image = tile->Get_Image();
    if (surface->Get_Bytes_Per_Pixel() != 2 || image == 0)
        return;
    int count = image->Width * image->Height;
    if (count <= 0)
        return;
    TMPCell const *cell = image->Cells[subtile % count];
    if (cell == 0)
        return;
    bool usez = zbuffer && ZBuffer != 0;
    // 0x00A52F54: the cell's depth base.
    unsigned short zbase = 0;
    if (usez) {
        zbase = (unsigned short)((short)(ZBuffer->MaxValue + ZBuffer->Bounds.Y) - (short)y
                                 - (short)image->BlockHeight)
                - image->BlockHeight * level / 2;
    }
    int pitch = surface->Get_Pitch() / 2;

    // The diamond.
    int left = clip.X - x;                // columns before the clip
    int right = clip.X + clip.Width - x;  // first column after it
    int top = clip.Y - y;
    int bottom = clip.Y + clip.Height - y;
    int r0 = top > 0 ? top : 0;
    int r1 = bottom < 29 ? bottom : 29;
    bool cellz = usez && (cell->Flags & 2) != 0 && cell->ZData != 0;
    if (r0 < r1 && left < 60 && right > 0) {
        Dirty_Note(surface, x + (left > 0 ? left : 0), y + r0,
                   (right < 60 ? right : 60) - (left > 0 ? left : 0), r1 - r0);  // port (render_dirty)
        unsigned short *base = (unsigned short *)surface->Lock(0, 0);
        if (base != 0) {
            for (int r = r0; r < r1; r++) {
                int c0 = DiamondStart[r];
                int c1 = c0 + DiamondWidth[r];
                if (c0 < left)
                    c0 = left;
                if (c1 > right)
                    c1 = right;
                if (c0 >= c1)
                    continue;
                int sx = x + c0;
                int sy = y + r;
                unsigned short *dest = base + sy * pitch + sx;
                int src = DiamondOffset[r] + c0 - DiamondStart[r];
                unsigned char const *pixels = cell->Pixels + src;
                unsigned short *abuf = ABuffer != 0 ? ABuffer->Get_Buffer(sx, sy - TacticalRect.Y) : 0;
                int n = c1 - c0;
                // Port: the row in runs up to the ring buffers' ends, so
                // the wrap is tested once per run instead of per pixel
                // (same pixels and Z values as the exe's per-pixel wrap).
                if (cellz) {
                    unsigned char const *zdata = cell->ZData + src;
                    unsigned short *zbuf = ZBuffer->Get_Buffer(sx, sy - TacticalRect.Y);
                    int i = 0;
                    while (i < n) {
                        int run = n - i;
                        int zleft = (int)(ZBuffer->BufferEnd - zbuf);
                        if (zleft < run)
                            run = zleft;
                        if (abuf != 0) {
                            int aleft = (int)(ABuffer->BufferEnd - abuf);
                            if (aleft < run)
                                run = aleft;
                            for (int end = i + run; i < end; i++, zbuf++, abuf++) {
                                unsigned short z = (unsigned short)(zdata[i] + zbase);
                                if (z <= *zbuf) {
                                    *zbuf = z;
                                    dest[i] = colors[remap[*abuf] | pixels[i]];
                                }
                            }
                            abuf = ABuffer->Wrap(abuf);
                        } else {
                            unsigned short const *lit = colors;
                            unsigned short shade = remap[0x7F];
                            for (int end = i + run; i < end; i++, zbuf++) {
                                unsigned short z = (unsigned short)(zdata[i] + zbase);
                                if (z <= *zbuf) {
                                    *zbuf = z;
                                    dest[i] = lit[shade | pixels[i]];
                                }
                            }
                        }
                        zbuf = ZBuffer->Wrap(zbuf);
                    }
                } else if (abuf != 0) {
                    int i = 0;
                    while (i < n) {
                        int run = n - i;
                        int aleft = (int)(ABuffer->BufferEnd - abuf);
                        if (aleft < run)
                            run = aleft;
                        for (int end = i + run; i < end; i++, abuf++)
                            dest[i] = colors[remap[*abuf] | pixels[i]];
                        abuf = ABuffer->Wrap(abuf);
                    }
                } else {
                    unsigned short shade = remap[0x7F];
                    for (int i = 0; i < n; i++)
                        dest[i] = colors[shade | pixels[i]];
                }
            }
            surface->Unlock();
        }
    }

    // The extra image (index 0 transparent).
    if ((cell->Flags & 1) == 0 || cell->ExtraPixels == 0)
        return;
    int ex = x + cell->ExtraX - cell->X;
    int ey = y + cell->ExtraY - cell->Y;
    int ew = cell->ExtraWidth;
    int eh = cell->ExtraHeight;
    int skipx = 0;
    int skipy = 0;
    if (ex < clip.X) {
        ew += ex - clip.X;
        skipx = clip.X - ex;
        ex = clip.X;
        if (ew < 1)
            return;
    }
    if (ey < clip.Y) {
        eh += ey - clip.Y;
        skipy = clip.Y - ey;
        ey = clip.Y;
        if (eh < 1)
            return;
    }
    if (ex + ew > clip.X + clip.Width) {
        ew = clip.X + clip.Width - ex;
        if (ew < 1)
            return;
    }
    if (ey + eh > clip.Y + clip.Height) {
        eh = clip.Y + clip.Height - ey;
        if (eh < 1)
            return;
    }
    Dirty_Note(surface, ex, ey, ew, eh);  // port (render_dirty)
    unsigned short *base = (unsigned short *)surface->Lock(0, 0);
    if (base == 0)
        return;
    bool extraz = usez && cell->ExtraZData != 0;
    for (int r = 0; r < eh; r++) {
        int sy = ey + r;
        unsigned short *dest = base + sy * pitch + ex;
        int src = (skipy + r) * cell->ExtraWidth + skipx;
        unsigned char const *pixels = cell->ExtraPixels + src;
        unsigned char const *zdata = extraz ? cell->ExtraZData + src : 0;
        unsigned short *abuf = ABuffer != 0 ? ABuffer->Get_Buffer(ex, sy - TacticalRect.Y) : 0;
        unsigned short *zbuf = extraz ? ZBuffer->Get_Buffer(ex, sy - TacticalRect.Y) : 0;
        for (int i = 0; i < ew; i++) {
            unsigned char pixel = pixels[i];
            if (pixel != 0) {
                if (zbuf == 0) {
                    dest[i] = colors[remap[abuf != 0 ? *abuf : 0x7F] | pixel];
                } else {
                    unsigned short z = (unsigned short)(zdata[i] + zbase);
                    if (z <= *zbuf) {
                        dest[i] = colors[remap[abuf != 0 ? *abuf : 0x7F] | pixel];
                        *zbuf = z;
                    }
                }
            }
            if (zbuf != 0)
                zbuf = ZBuffer->Wrap(zbuf + 1);
            if (abuf != 0)
                abuf = ABuffer->Wrap(abuf + 1);
        }
    }
    surface->Unlock();
}

// game.exe 0x00529340
bool IsometricTileTypeClass::Has_Cell(int subtile, bool load)
{
    if (load && Image == 0 && LoadOnDemand)
        Load_Image();
    // Through vf27 (Get_Image), which loads an on-demand tile anyway.
    TMPImage *image = Get_Image();
    if (image == 0 || subtile >= image->Width * image->Height)
        return false;
    return image->Cells[subtile] != 0;
}

// game.exe 0x00529300
int IsometricTileTypeClass::Land_Type(int subtile) const
{
    TMPCell const *cell = Get_Cell(subtile);
    if (cell == 0)
        return LAND_CLEAR;
    return LandTypes[cell->TerrainType & 15];
}

// game.exe 0x0052B6F0
int IsometricTileTypeClass::Ramp_Type(int subtile) const
{
    TMPCell const *cell = Get_Cell(subtile);
    return cell != 0 ? cell->RampType : 0;
}

// game.exe 0x0052B690
bool IsometricTileTypeClass::Cell_Size(int subtile, int *width, int *height) const
{
    TMPImage *image = Get_Image();
    if (image == 0)
        return false;
    TMPCell const *cell = Get_Cell(subtile);
    *width = image->BlockWidth;
    *height = image->BlockHeight;
    if (cell != 0 && (cell->Flags & 1) != 0)
        *height = cell->Y - cell->ExtraY + image->BlockHeight;
    return true;
}

// game.exe 0x00529550
int IsometricTileType_Remap(int index)
{
    if (index == 0xFFFF)
        return 0xFFFF;
    int result = index;
    for (int i = 0; i < TileInsertCount; i++) {
        if (index < TileInserts[i].Start)
            return result;
        result += TileInserts[i].Count;
    }
    return result;
}

// game.exe 0x0052B650
void IsometricTileType_Reset_Usage(void)
{
    for (int i = 0; i < IsoTileTypeCount; i++)
        for (IsometricTileTypeClass *tile = IsoTileTypes[i]; tile != 0; tile = tile->NextTile)
            tile->UsageCount = 0;
}

// game.exe 0x00529870 (partial: the radar ramps 0x0052E3D0, the iso
// palette's LightConvertClass 0x00529720, the shadow caster list
// 0x00A52E74 and the tile animations' AnimTypeClass are not ported).
void IsometricTileType_Init(TheaterType theater, bool on_demand)
{
    TheaterDataType const &data = Theaters[theater];
    long size = 0;
    delete[] (unsigned char *)ShadowShape;
    ShadowShape = Read_Whole("C_SHADOW.SHP", &size);
    TileInsertCount = 0;
    char name[64];
    for (int i = 0; i < 4; i++) {
        delete[] (unsigned char *)SlopeZShapes[i];
        sprintf(name, "SLOP0%dZ.%s", i + 1, data.Suffix);
        SlopeZShapes[i] = Read_Whole(name, &size);
    }
    while (IsoTileTypeCount != 0) {
        IsometricTileTypeClass *tile = IsoTileTypes[--IsoTileTypeCount];
        while (tile != 0) {
            IsometricTileTypeClass *next = tile->NextTile;
            delete tile;
            tile = next;
        }
    }
    sprintf(name, "ISO%s.PAL", data.Suffix);
    {
        CCFileClass file(name);
        if (file.Is_Available()) {
            file.Read(IsoPalette, sizeof(IsoPalette));
            for (int i = 0; i < 768; i++)
                IsoPalette[i] = (unsigned char)(IsoPalette[i] << 2);
        }
    }
    // 0x0052999D: the light converts for the new palette.
    Reset_Light_Converts();

    sprintf(name, "%s.INI", data.Root);
    CCFileClass inifile(name);
    CCINIClass ini;
    ini.Load(inifile, false);
    int keys[TS_COUNT];
    for (int i = 0; i < TS_COUNT; i++) {
        keys[i] = ini.Get_Int("General", GeneralKeys[i].Name, GeneralKeys[i].Default);
        TheaterTileSets[i] = GeneralKeys[i].Default == -2 ? -2 : -1;
    }
    BridgeTopLeft[0] = ini.Get_Int("General", "BridgeTopLeft1", -1);
    BridgeTopLeft[1] = ini.Get_Int("General", "BridgeTopLeft2", -1);
    BridgeBottomRight[0] = ini.Get_Int("General", "BridgeBottomRight1", -1);
    BridgeBottomRight[1] = ini.Get_Int("General", "BridgeBottomRight2", -1);
    BridgeTopRight[0] = ini.Get_Int("General", "BridgeTopRight1", -1);
    BridgeTopRight[1] = ini.Get_Int("General", "BridgeTopRight2", -1);
    BridgeBottomLeft[0] = ini.Get_Int("General", "BridgeBottomLeft1", -1);
    BridgeBottomLeft[1] = ini.Get_Int("General", "BridgeBottomLeft2", -1);
    BridgeMiddle[0] = ini.Get_Int("General", "BridgeMiddle1", -1);
    BridgeMiddle[1] = ini.Get_Int("General", "BridgeMiddle2", -1);
    TileSetCount = 0;

    int index = 0;        // the next tile's index (iStack_8d8)
    int mapnumber = 0;    // the map's numbering, past LastTilesInSet
    int shadowcasters = 0;
    DWORD lastcall = GetTickCount();
    for (int set = 0;; set++) {
        // The exe calls Game::CallBack every 4 ms of this loop.
        if (GetTickCount() - lastcall >= 4) {
            Call_Back();
            lastcall = GetTickCount();
        }
        if (TileSetCount < TILESET_MAX)
            TileSetStarts[TileSetCount++] = index;
        for (int i = 0; i < TS_COUNT; i++)
            if (set == keys[i])
                TheaterTileSets[i] = index;
        char section[32];
        sprintf(section, "TileSet%04d", set);
        int tiles = ini.Get_Int(section, "TilesInSet", -1);
        if (tiles == -1)
            break;
        int last = ini.Get_Int(section, "LastTilesInSet", -1);
        if (last == -1 || last == tiles) {
            mapnumber += tiles;
        } else {
            if (TileInsertCount < TILESET_MAX) {
                TileInserts[TileInsertCount].Start = mapnumber + last;
                TileInserts[TileInsertCount].Count = tiles - last;
                TileInsertCount++;
            }
            mapnumber += last;
        }
        char setname[64];
        char filename[64];
        ini.Get_String(section, "SetName", "No Name", setname, sizeof(setname));
        ini.Get_String(section, "FileName", "TILE", filename, sizeof(filename));
        int marble = ini.Get_Int(section, "MarbleMadness", 0xFFFF);
        int nonmarble = ini.Get_Int(section, "NonMarbleMadness", 0xFFFF);
        bool morphable = ini.Get_Bool(section, "Morphable", false);
        bool allowtoplace = ini.Get_Bool(section, "AllowToPlace", true);
        bool allowburrowing = ini.Get_Bool(section, "AllowBurrowing", true);
        bool allowtiberium = ini.Get_Bool(section, "AllowTiberium", false);
        bool requiredforrmg = ini.Get_Bool(section, "RequiredForRMG", false);
        int tosnow = ini.Get_Int(section, "ToSnowTheater", -1);
        int totemperate = ini.Get_Int(section, "ToTemperateTheater", -1);
        bool shadowcaster = ini.Get_Bool(section, "ShadowCaster", false);
        if (shadowcaster)
            shadowcasters++;
        int shadowtiles = shadowcaster ? ini.Get_Int(section, "ShadowTiles", 0) : 0;
        bool animsection = ini.Find_Section(setname) != 0;

        for (int t = 0; t < tiles; t++) {
            IsometricTileTypeClass *main = 0;
            IsometricTileTypeClass *previous = 0;
            int variant = 0;
            for (;; variant++) {
                char base[64];
                char full[64];
                Tile_Base_Name(base, filename, t + 1, variant);
                IsometricTileTypeClass *tile = 0;
                if (variant == 0) {
                    tile = new IsometricTileTypeClass(index++, base, false);
                    main = tile;
                } else {
                    // Looked up below; made only if the file is there.
                }
                // <base>.<Suffix>, then (NonMarbleMadness != 0) <base>.<MMSuffix>.
                sprintf(full, "%s.%s", base, data.Suffix);
                bool found = false;
                unsigned char const *block = 0;
                if (on_demand) {
                    CCFileClass file(full);
                    found = file.Is_Available();
                } else {
                    block = (unsigned char const *)MixFileClass::Retrieve(full);
                    found = block != 0;
                }
                if (!found && nonmarble != 0) {
                    sprintf(full, "%s.%s", base, data.MMSuffix);
                    if (on_demand) {
                        CCFileClass file(full);
                        found = file.Is_Available();
                    } else {
                        block = (unsigned char const *)MixFileClass::Retrieve(full);
                        found = block != 0;
                    }
                }
                if (variant != 0) {
                    if (!found)
                        break;
                    tile = new IsometricTileTypeClass(main->ArrayIndex, base, true);
                    previous->NextTile = tile;
                }
                // "%.28s %02d" of the set name and the tile number.
                char tilename[0x40];
                sprintf(tilename, "%.28s %02d", setname, t + 1);
                strncpy(tile->Name, tilename, 0x30);
                tile->Name[0x30] = 0;
                tile->MarbleMadness = marble;
                tile->NonMarbleMadness = nonmarble;
                tile->AllowToPlace = allowtoplace;
                tile->Morphable = morphable;
                tile->RequiredForRMG = requiredforrmg;
                tile->AllowBurrowing = allowburrowing;
                tile->AllowTiberium = allowtiberium;
                tile->ToSnowTheater = tosnow;
                tile->ToTemperateTheater = totemperate;
                if (shadowcaster && shadowtiles != 0)
                    tile->ShadowCaster = true;
                tile->LoadOnDemand = on_demand;
                tile->TileSetStart = TileSetStarts[TileSetCount - 1];
                if (on_demand && found) {
                    strncpy(tile->FileName, full, 0xE);
                    tile->FileName[0xE] = 0;
                }
                if (variant == 0 && animsection) {
                    char key[32];
                    sprintf(key, "Tile%02dAnim", t + 1);
                    char anim[0x80];
                    if (ini.Get_String(setname, key, "", anim, sizeof(anim)) != 0) {
                        // The exe keeps the AnimTypeClass (0x004264A0, not
                        // ported) and reads the offsets only when it exists.
                        strncpy(tile->AnimName, anim, sizeof(tile->AnimName) - 1);
                        tile->AnimName[sizeof(tile->AnimName) - 1] = 0;
                        sprintf(key, "Tile%02dXOffset", t + 1);
                        tile->AnimXOffset = ini.Get_Int(setname, key, tile->AnimXOffset);
                        sprintf(key, "Tile%02dYOffset", t + 1);
                        tile->AnimYOffset = ini.Get_Int(setname, key, tile->AnimYOffset);
                        sprintf(key, "Tile%02dAttachesTo", t + 1);
                        tile->AnimAttachesTo = ini.Get_Int(setname, key, tile->AnimAttachesTo);
                        sprintf(key, "Tile%02dZAdjust", t + 1);
                        tile->AnimZAdjust = ini.Get_Int(setname, key, tile->AnimZAdjust);
                    }
                }
                if (block != 0) {
                    // The exe works on the cached archive's bytes in place;
                    // the port parses a copy.
                    unsigned char *copy = 0;
                    long length = 0;
                    void *realptr = 0;
                    if (MixFileClass::Offset(full, &realptr, 0, 0, &length) && length > 0) {
                        copy = new unsigned char[length];
                        memcpy(copy, block, length);
                    }
                    tile->Image = Parse_TMP_Image(copy, length);
                    if (tile->Image == 0)
                        delete[] copy;
                    else {
                        tile->Width = tile->Image->Width;
                        tile->Height = tile->Image->Height;
                    }
                }
                previous = tile;
                if (!found)
                    break;
            }
            // The variant count down the chain (the last variant keeps 1).
            if (variant > 1) {
                IsometricTileTypeClass *tile = main;
                for (int n = variant; n > 1; n--) {
                    tile->VariantCount = n;
                    tile = tile->NextTile;
                }
            }
        }
    }
    // MarbleMadness/NonMarbleMadness from set numbers to tile indices.
    for (int i = 0; i < IsoTileTypeCount; i++) {
        IsometricTileTypeClass *tile = IsoTileTypes[i];
        int offset = tile->ArrayIndex - tile->TileSetStart;
        if (tile->MarbleMadness != 0xFFFF && tile->MarbleMadness >= 0 && tile->MarbleMadness < TileSetCount)
            tile->MarbleMadness = TileSetStarts[tile->MarbleMadness] + offset;
        if (tile->NonMarbleMadness != 0xFFFF && tile->NonMarbleMadness >= 0 &&
            tile->NonMarbleMadness < TileSetCount)
            tile->NonMarbleMadness = TileSetStarts[tile->NonMarbleMadness] + offset;
    }
    RA2Log("%s: %d tile sets, %d tiles, %d inserts, %d shadow caster sets", name, TileSetCount - 1,
           IsoTileTypeCount, TileInsertCount, shadowcasters);
}

// game.exe 0x0052B2E0
void IsometricTileType_Load_Used_Tiles(bool keep_all, bool random_map)
{
    if (!keep_all) {
        Map.Iterator_Reset();
        for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
            int index = cell->IsoTileTypeIndex;
            IsometricTileTypeClass *tile;
            int variant = 0;
            if (index == ISOTILE_NONE || index >= IsoTileTypeCount) {
                int clear = TheaterTileSets[TS_CLEAR_TILE];
                if (clear < 0 || clear >= IsoTileTypeCount)
                    continue;
                tile = IsoTileTypes[clear];
                variant = cell->Tile_Variant(clear, tile->VariantCount);
            } else {
                tile = IsoTileTypes[index];
                if (tile->VariantCount > 1) {
                    TMPCell const *tmp = tile->Get_Cell(cell->SubTile);
                    if (tmp == 0 || (tmp->Flags >> 2 & 1) == 0)
                        variant = cell->Tile_Variant(index, tile->VariantCount);
                    else
                        variant = cell->Flags >> 13 & 1;
                }
            }
            if (tile->VariantCount - 1 < variant)
                variant %= tile->VariantCount;
            for (; variant != 0 && tile->NextTile != 0; variant--)
                tile = tile->NextTile;
            tile->UsageCount++;
        }
    }
    int loaded = 0;
    long bytes = 0;
    DWORD lastcall = GetTickCount();
    for (int i = 0; i < IsoTileTypeCount; i++) {
        if (GetTickCount() - lastcall >= 4) {
            Call_Back();
            lastcall = GetTickCount();
        }
        for (IsometricTileTypeClass *tile = IsoTileTypes[i]; tile != 0; tile = tile->NextTile) {
            if (!tile->LoadOnDemand || tile->FileName[0] == 0)
                continue;
            if (!keep_all && tile->UsageCount == 0 && (!random_map || !tile->RequiredForRMG)) {
                tile->Free_Image();
            } else if (tile->Image == 0) {
                bytes += tile->Load_Image();
                loaded++;
            }
        }
    }
    RA2Log("Loaded %d isometric tiles consuming %d Kb", loaded, (int)(bytes / 1024));
}
