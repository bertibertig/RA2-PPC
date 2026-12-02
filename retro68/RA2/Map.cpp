// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MapClass of game.exe 1.006 (Map.cpp): the cell store, its iterator and
// the IsoMapPack5 reader. DisplayClass::Read_INI, which drives them, is in
// Display.cpp.

#include "Map.h"
#include "Mouse.h"

#include <string.h>

#include "Coord.h"
#include "House.h"
#include "IsometricTileType.h"
#include "Matrix3d.h"
#include "Lzostraw.h"
#include "Straw.h"
#include "Tactical.h"
#include "ra2_platform.h"

CellClass WorkCell;
int MapRightEdge;
int MapBottomEdge;

MapClass::MapClass(void) :
    IterX(0),
    IterY(0),
    IterLeft(0),
    IterCell(0),
    ArrayX(0),
    ArrayY(0),
    ArrayWidth(0),
    ArrayHeight(0),
    Cells(0),
    CellArraySize(0),
    IsoMapPackCells(0)
{
    MapSize.X = MapSize.Y = MapSize.Width = MapSize.Height = 0;
    LocalSize = MapSize;
}

// game.exe 0x00548070
CellClass *MapClass::operator[](CellStruct const &cell)
{
    CellClass *ptr = Cell_Ptr(cell.X, cell.Y);
    if (ptr == 0) {
        WorkCell.MapCoords = cell;
        return &WorkCell;
    }
    return ptr;
}

CellClass *MapClass::Cell_Ptr(int x, int y)
{
    int index = y * MAP_CELL_W + x;
    if (Cells == 0 || index < 0 || index >= MAP_CELL_TOTAL)
        return 0;
    return Cells[index];
}

// game.exe 0x0054AAB0
bool MapClass::Coordinates_Legal(CellStruct const &cell) const
{
    int x = cell.X;
    int y = cell.Y;
    int w = MapSize.Width;
    return w < x + y && x - y < w && y - x < w && x + y <= w + MapSize.Height * 2;
}

int MapClass::Cell_Count(void) const
{
    int count = 0;
    if (Cells != 0)
        for (int i = 0; i < CellArraySize; i++)
            if (Cells[i] != 0 && Coordinates_Legal(Cells[i]->MapCoords))
                count++;
    return count;
}

// game.exe 0x00548490 (MapClass vtable +0x60)
void MapClass::Init_Cells(void)
{
    // +0x130 = 0 (not ported).
    if (Cells == 0)
        return;
    for (int i = 0; i < MAP_CELL_TOTAL && i < CellArraySize; i++)
        if (Cells[i] != 0)
            Cells[i]->Clear();
}

// game.exe 0x005483D0. The exe first clears two fields of every cell
// (+0x2C, +0x30: object links, not kept by the port) and calls 0x00529710
// (returns 0); the array is kept at 0x40000 pointers.
void MapClass::Free_Cells(void)
{
    if (Cells == 0)
        return;
    for (int i = 0; i < CellArraySize; i++) {
        delete Cells[i];
        Cells[i] = 0;
    }
}

// game.exe 0x005484E0 (vtable +0x70)
void MapClass::Set_Map_Dimensions(Rect const &size, bool discard, int level)
{
    // The exe allocates the pointer array once (MapClass::One_Time).
    if (Cells == 0) {
        Cells = new CellClass *[MAP_CELL_TOTAL];
        memset(Cells, 0, sizeof(CellClass *) * MAP_CELL_TOTAL);
        CellArraySize = MAP_CELL_TOTAL;
    }
    RA2Log("unported: Set_Map_Dimensions: the layers' vtable +0x11C (0x00A4036C list)");
    // Cells that fall outside the new size keep their objects and get
    // the level.
    int w = MapSize.Width;
    int h = MapSize.Height;
    for (int i = 0; i < CellArraySize; i++) {
        int x = (short)(i % MAP_CELL_W);
        int y = (short)(i / MAP_CELL_W);
        if ((x + y <= w || w <= x - y || w <= y - x || w + h * 2 < x + y) && Cells[i] != 0)
            Cells[i]->Level = (signed char)level;
    }
    if (!discard)
        RA2Log("unported: Set_Map_Dimensions keeping the old cells (the map editor's resize)");

    MapSize = size;
    MapSize.X = 0;
    MapSize.Y = 0;
    // 0x005484E0 (the store at 0x00548BC1..): 0x00833968 = 2 when the map is wider or higher than
    // 0x3F cells. Phase 7 m7.4: nothing in game.exe reads that address
    // (only this store references it), so the port keeps no flag.
    MapRightEdge = MapSize.Width;
    MapBottomEdge = MapSize.Width + MapSize.Height * 2;
    ArrayX = 1;
    ArrayY = 1;
    ArrayWidth = size.Height - 1 + size.Width;
    ArrayHeight = ArrayWidth;
    w = MapSize.Width;
    h = MapSize.Height;
    for (int y = 0; y < ArrayHeight * 2 + 2; y++)
        for (int x = 0; x < ArrayWidth + 2; x++) {
            if (!(w < x + y && x - y < w && y - x < w && x + y <= w + h * 2))
                continue;
            int index = y * MAP_CELL_W + x;
            if (index >= MAP_CELL_TOTAL)
                continue;
            CellStruct cell;
            cell.X = (short)x;
            cell.Y = (short)y;
            if (Cells[index] == 0)
                Cells[index] = new CellClass;
            else
                Cells[index]->Clear();
            Cells[index]->Set_Map_Coords(cell);
            Cells[index]->Level = (signed char)level;
        }
}

// game.exe 0x0055A550
void MapClass::Iterator_Reset(void)
{
    IterX = 1;
    IterY = MapSize.Width;
    IterLeft = MapSize.Width - 1;
    IterCell = Cells + MapSize.Width * MAP_CELL_W + 1;
}

// game.exe 0x0055A490
CellClass *MapClass::Iterator_Next(void)
{
    if (IterCell == 0 || IterCell < Cells || IterCell >= Cells + MAP_CELL_TOTAL)
        return 0;
    CellClass *cell = *IterCell;
    if (IterLeft != 0) {
        IterX++;
        IterLeft--;
        IterY--;
        IterCell -= MAP_CELL_W - 1;
        return cell;
    }
    int oldx = IterX;
    int oldy = IterY;
    IterX = oldy;
    IterY = oldx;
    if (((oldy - MapSize.Width - 1 + oldx) & 1) == 0) {
        IterLeft = MapSize.Width - 2;
        IterX = oldy + 1;
    } else {
        IterLeft = MapSize.Width - 1;
        IterY = oldx + 1;
    }
    IterCell = Cells + (IterY * MAP_CELL_W + IterX);
    return cell;
}

// game.exe 0x0054E1E0. The records are 11 bytes, little-endian: x, y
// (16 bits each), tile (32), subtile, level, ice growth; x = y = 0 ends.
int MapClass::Read_IsoMapPack5(Straw &straw)
{
    LZOStraw lzo(LZOStraw::DECOMPRESS, 0x2000);
    lzo.Get_From(straw);
    int count = 0;
    for (;;) {
        unsigned char record[11];
        if (lzo.Get(record, 4) != 4)
            break;
        CellStruct where;
        where.X = (short)(record[0] | record[1] << 8);
        where.Y = (short)(record[2] | record[3] << 8);
        if (where.X == 0 && where.Y == 0)
            break;
        CellClass *cell = Cell_Ptr(where.X, where.Y);
        if (cell == 0) {
            WorkCell.MapCoords = where;
            lzo.Get(record + 4, 7);
            continue;
        }
        if (lzo.Get(record + 4, 7) != 7)
            break;
        int tile = (int)((unsigned)record[4] | (unsigned)record[5] << 8 | (unsigned)record[6] << 16 |
                         (unsigned)record[7] << 24);
        cell->IsoTileTypeIndex = IsometricTileType_Remap(tile);
        cell->SubTile = record[8];
        cell->Level = (signed char)record[9];
        cell->IsIceGrowthAllowed = record[10];
        count++;
    }
    WorkCell.Clear();
    return count;
}

// ---------------------------------------------------------------------
// m4.4: floor heights, the usable area and the sight.

// game.exe 0x0055A280
int MapClass::Get_Cell_Floor_Height(CoordStruct const &coord)
{
    CellStruct cell = Coord_Cell(coord);
    CellClass *ptr = (*this)[cell];
    if (ptr == 0)
        ptr = &WorkCell;
    return ptr->Floor_Height(coord.X, coord.Y);
}

// game.exe 0x0055A660
bool MapClass::Is_Within_Usable_Area(CellStruct const &cell, bool level)
{
    int x = cell.X;
    int y = cell.Y;
    int h = 0;
    if (level) {
        CellClass *ptr = (*this)[cell];
        if (ptr == 0)
            ptr = &WorkCell;
        h = ptr->Level;
        if (ptr->SlopeIndex != 0 && x + y < MapSize.Width + 4 + LocalSize.Y * 2 + h)
            h++;
    }
    int w = MapSize.Width;
    return w + LocalSize.Y * 2 + h < x + y && x + y <= w + 2 + (LocalSize.Height + LocalSize.Y) * 2 + h &&
           x - y < (LocalSize.Width + LocalSize.X) * 2 - w && y - x < w - LocalSize.X * 2;
}

// ---- perf (combat, Phase 5 finishing) ----
// Is_Within_Usable_Area(cell->MapCoords, true) for a cell of the map:
// (*this)[MapCoords] is the cell itself, so the lookup is left out.
bool MapClass::Is_Within_Usable_Area(CellClass const *cell)
{
    int x = cell->MapCoords.X;
    int y = cell->MapCoords.Y;
    int w = MapSize.Width;
    int h = cell->Level;
    if (cell->SlopeIndex != 0 && x + y < w + 4 + LocalSize.Y * 2 + h)
        h++;
    return w + LocalSize.Y * 2 + h < x + y && x + y <= w + 2 + (LocalSize.Height + LocalSize.Y) * 2 + h &&
           x - y < (LocalSize.Width + LocalSize.X) * 2 - w && y - x < w - LocalSize.X * 2;
}
// ---- end ----

namespace {

// The sight rings (0x00A6F248, 369 cell offsets built by 0x005441E0; the
// counts per radius 0x007A5908). Ring r holds the cells first seen at
// radius r: every (+-a, +-b) and (+-b, +-a) of its octant points below.
// The rings are the exe's hand-made digital circles (rings 0..7 are the
// cells with x*x + y*y up to 0, 2, 5, 10, 18, 26, 37, 50); ring 11 is cut
// at the table's end and listed cell by cell. Only the sets matter: the
// users mark cells, nothing depends on the order within a ring.
struct Octant
{
    signed char A;
    signed char B;
};
Octant const Ring0[] = {{0, 0}};
Octant const Ring1[] = {{1, 0}, {1, 1}};
Octant const Ring2[] = {{2, 0}, {2, 1}};
Octant const Ring3[] = {{2, 2}, {3, 0}, {3, 1}};
Octant const Ring4[] = {{3, 2}, {3, 3}, {4, 0}, {4, 1}};
Octant const Ring5[] = {{4, 2}, {4, 3}, {5, 0}, {5, 1}};
Octant const Ring6[] = {{4, 4}, {5, 2}, {5, 3}, {6, 0}, {6, 1}};
Octant const Ring7[] = {{5, 4}, {5, 5}, {6, 2}, {6, 3}, {7, 0}, {7, 1}};
Octant const Ring8[] = {{6, 4}, {6, 5}, {7, 2}, {7, 3}, {8, 0}, {8, 1}};
Octant const Ring9[] = {{6, 6}, {7, 4}, {7, 5}, {8, 2}, {8, 3}, {9, 0}, {9, 1}};
Octant const Ring10[] = {{7, 6}, {7, 7}, {8, 4}, {8, 5}, {9, 2}, {9, 3}, {10, 0}, {10, 1}};
struct RingInfo
{
    Octant const *Points;
    int Count;
};
RingInfo const Rings[11] = {
    {Ring0, 1}, {Ring1, 2}, {Ring2, 2}, {Ring3, 3}, {Ring4, 4}, {Ring5, 4},
    {Ring6, 5}, {Ring7, 6}, {Ring8, 6}, {Ring9, 7}, {Ring10, 8}};
// Ring 11 (60 cells; (-3, 11) twice, (3, -11) missing, as in the exe).
signed char const Ring11[60][2] = {
    {0, 11}, {0, -11}, {-1, 11}, {1, 11}, {-1, -11}, {1, -11}, {-2, 11}, {2, 11}, {-2, -11}, {2, -11},
    {-3, 11}, {3, 11}, {-3, -11}, {-3, 11}, {-4, 9}, {4, 9}, {-4, -9}, {4, -9}, {-5, 9}, {5, 9},
    {-5, -9}, {5, -9}, {-6, 8}, {6, 8}, {-6, -8}, {6, -8}, {-7, 8}, {7, 8}, {-7, -8}, {7, -8},
    {-8, 7}, {8, 7}, {-8, -7}, {8, -7}, {-8, 6}, {8, 6}, {-8, -6}, {8, -6}, {-9, 5}, {9, 5},
    {-9, -5}, {9, -5}, {-9, 4}, {9, 4}, {-9, -4}, {9, -4}, {-10, 3}, {10, 3}, {-10, -3}, {10, -3},
    {-10, 2}, {10, 2}, {-10, -2}, {10, -2}, {-11, 1}, {11, 1}, {-11, -1}, {11, -1}, {11, 0}, {-11, 0}};

int const RingStart[13] = {0, 1, 9, 21, 37, 61, 89, 121, 161, 205, 253, 309, 369};

CellStruct SightOffsets[369];
bool SightOffsetsMade = false;

void Make_Sight_Offsets(void)
{
    int n = 0;
    for (int r = 0; r < 11; r++) {
        // The distinct cells of the ring's octant points.
        for (int i = 0; i < Rings[r].Count; i++) {
            int a = Rings[r].Points[i].A;
            int b = Rings[r].Points[i].B;
            int cand[8][2] = {{a, b}, {-a, b}, {a, -b}, {-a, -b}, {b, a}, {-b, a}, {b, -a}, {-b, -a}};
            for (int k = 0; k < 8; k++) {
                bool dup = false;
                for (int j = RingStart[r]; j < n; j++)
                    if (SightOffsets[j].X == cand[k][0] && SightOffsets[j].Y == cand[k][1])
                        dup = true;
                if (!dup)
                    SightOffsets[n++] = Make_Cell(cand[k][0], cand[k][1]);
            }
        }
        if (n != RingStart[r + 1])
            RA2Log("sight ring %d has %d cells, expected %d", r, n - RingStart[r],
                   RingStart[r + 1] - RingStart[r]);
    }
    for (int i = 0; i < 60; i++)
        SightOffsets[n++] = Make_Cell(Ring11[i][0], Ring11[i][1]);
    SightOffsetsMade = true;
}

// game.exe 0x006A2970 (TacticalClass::AdjustForZ, YRpp name): the screen
// pixels of a height: z * 60 / Fast_Sqrt(2 * 256^2) * Fast_Sin(60 deg)
// (0x00ABE490, built by 0x006A2440), +1 from 728 leptons, +0.5,
// truncated (the game's x87 control word 0x0E7F truncates).
int Adjust_For_Z(int z)
{
    static double factor = 0.0;
    if (factor == 0.0) {
        Init_Fast_Math();
        double scale = 60.0 / (double)Fast_Sqrt(2.0 * 65536.0);
        factor = (double)Fast_Sin(60.0 * 0.017453292519943295) * scale;
    }
    return (int)((double)z * factor + (double)(z >= 0x2D8 ? 1 : 0) + 0.5);
}

// The sight's centre: the coordinate moved up the screen by its height
// (a cell is 30 pixels high: -(pixels / 30) cells in X and Y).
CoordStruct Sight_Centre(CoordStruct const &coord)
{
    int cells = -(Adjust_For_Z(coord.Z) / 30);
    return Make_Coord(coord.X + cells * LEPTONS_PER_CELL, coord.Y + cells * LEPTONS_PER_CELL, coord.Z);
}

}  // namespace

// m5.3 (Combat.cpp, Explosion_Damage 0x0047E2C0 scans the same rings):
// the ring offsets (0x00A6F248) and the cell count up to `radius`
// (0x007A5908[radius], radius 0..11).
CellStruct const *Ring_Offsets(int radius, int &count)
{
    if (!SightOffsetsMade)
        Make_Sight_Offsets();
    if (radius < 0)
        radius = 0;
    if (radius > 11)
        radius = 11;
    count = RingStart[radius + 1];
    return SightOffsets;
}

// game.exe 0x00549C50
int MapClass::Sight_From(CoordStruct const &coord, int sight, HouseClass *house)
{
    if (!SightOffsetsMade)
        Make_Sight_Offsets();
    CoordStruct centre = Sight_Centre(coord);
    int cx = Lepton_Cell(centre.X);
    int cy = Lepton_Cell(centre.Y);
    int w = MapSize.Width;
    if (cx + cy <= w || w <= cx - cy || w <= cy - cx || w + MapSize.Height * 2 < cx + cy)
        return 0;
    if (sight == 0)
        return 0;
    if (sight > 10)
        sight = 10;
    // Only the player's look (or an ally's, the exe's Rules +0x142B
    // option aside) unshrouds. Rules +0x1432 with the incremental flag
    // looks at the outer ring only; the unlimbo look takes the disc.
    if (house == 0 || PlayerPtr == 0)
        return 0;
    if (house != PlayerPtr && !house->Is_Ally(PlayerPtr))
        return 0;
    int revealed = 0;
    for (int i = 0; i < RingStart[sight + 1]; i++) {
        int x = cx + SightOffsets[i].X;
        int y = cy + SightOffsets[i].Y;
        if (!(w < x + y && x - y < w && y - x < w && x + y <= w + MapSize.Height * 2))
            continue;
        int ax = x - cx < 0 ? cx - x : x - cx;
        if (ax > sight)
            continue;
        double d = (double)(y - cy) * (double)(y - cy) + (double)(x - cx) * (double)(x - cx);
        if ((short)(int)Fast_Sqrt(d) > sight)
            continue;
        CellClass *cell = Cell_Ptr(x, y);
        if (cell == 0)
            continue;
        cell->Flags &= ~0x40u;
        if (!cell->Is_Revealed())
            revealed++;
        cell->Unshroud();
    }
    Reveal_Area3(coord, 0, sight + 3);
    return revealed;
}

// game.exe 0x0054A550
void MapClass::Reveal_Area3(CoordStruct const &coord, int inner, int radius)
{
    if (!SightOffsetsMade)
        Make_Sight_Offsets();
    if (radius >= 12)
        radius = 11;
    else if (radius < 3)
        radius = 3;
    int start = 0;
    int end = RingStart[radius + 1];
    if (inner > 0)
        start = RingStart[inner > 8 ? 8 : inner];
    CoordStruct centre = Sight_Centre(coord);
    int cx = Lepton_Cell(centre.X);
    int cy = Lepton_Cell(centre.Y);
    for (int i = start; i < end; i++) {
        CellStruct c = Make_Cell(cx + SightOffsets[i].X, cy + SightOffsets[i].Y);
        CellClass *cell = Cell_Ptr(c.X, c.Y);
        if (cell == 0)
            continue;
        signed char mask = (signed char)TacticalClass::Get_Occlusion(c, false);
        if (mask != cell->ShroudMask) {
            cell->ShroudMask = mask;
            cell->NeedsRedraw = true;
        }
    }
}

int MapClass::Revealed_Count(void)
{
    int count = 0;
    Iterator_Reset();
    for (CellClass *cell = Iterator_Next(); cell != 0; cell = Iterator_Next())
        if (cell->Is_Revealed())
            count++;
    return count;
}
