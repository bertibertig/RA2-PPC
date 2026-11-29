// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The coordinates of game.exe 1.006: a CoordStruct is three ints in
// leptons (256 per cell; X and Y along the map's cell axes, Z the height,
// 104 per height level); a CellStruct two shorts. The exe converts with
// signed division by 256 (truncation toward zero: x + (x >> 31 & 0xFF)
// >> 8).

#ifndef RA2_COORD_H
#define RA2_COORD_H

#include "Cell.h"

struct CoordStruct
{
    int X;
    int Y;
    int Z;
};

enum {
    LEPTONS_PER_CELL = 256,
    CELL_HEIGHT = 104          // 0x00850C40 (Rules: the leptons of one height level)
};

inline CoordStruct Make_Coord(int x, int y, int z)
{
    CoordStruct c;
    c.X = x;
    c.Y = y;
    c.Z = z;
    return c;
}

inline CellStruct Make_Cell(int x, int y)
{
    CellStruct c;
    c.X = (short)x;
    c.Y = (short)y;
    return c;
}

inline bool operator==(CoordStruct const &a, CoordStruct const &b)
{
    return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

inline short Lepton_Cell(int value)
{
    return (short)(value / LEPTONS_PER_CELL);
}

// The cell of a coordinate.
inline CellStruct Coord_Cell(CoordStruct const &coord)
{
    return Make_Cell(Lepton_Cell(coord.X), Lepton_Cell(coord.Y));
}

// The centre of a cell (x * 256 + 128).
inline CoordStruct Cell_Coord(CellStruct const &cell, int z = 0)
{
    return Make_Coord(cell.X * LEPTONS_PER_CELL + LEPTONS_PER_CELL / 2,
                      cell.Y * LEPTONS_PER_CELL + LEPTONS_PER_CELL / 2, z);
}

#endif
