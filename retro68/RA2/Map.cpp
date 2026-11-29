// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MapClass of game.exe 1.006 (Map.cpp): the cell store, its iterator and
// the IsoMapPack5 reader. DisplayClass::Read_INI, which drives them, is in
// Display.cpp.

#include "Map.h"
#include "Mouse.h"

#include <string.h>

#include "IsometricTileType.h"
#include "Lzostraw.h"
#include "Straw.h"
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
    if (MapSize.Width > 0x3F || MapSize.Height > 0x3F)
        RA2Log("unported: 0x00833968 = 2 (a large map)");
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
