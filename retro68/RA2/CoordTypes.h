// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The coordinate structs of game.exe 1.006 (m5.2: moved out of Cell.h so
// that AbstractClass can return coordinates).

#ifndef RA2_COORDTYPES_H
#define RA2_COORDTYPES_H

// The cell coordinate of the exe (two shorts; packed into one dword as
// x | y << 16 where the exe compares them).
struct CellStruct
{
    short X;
    short Y;
};

// A world coordinate in leptons (256 per cell; heights 104 per level).
struct CoordStruct
{
    int X;
    int Y;
    int Z;
};

#endif
