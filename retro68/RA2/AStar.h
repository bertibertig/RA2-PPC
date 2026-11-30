// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The path finder of game.exe 1.006 (AStarClass, 0x00427060..0x0042ADD0;
// file name inferred: the module lies between Anim and Base; the instance
// 0x008315C8) and the map's movement zones. m5.2: being reconstructed.

#ifndef RA2_ASTAR_H
#define RA2_ASTAR_H

#include "Coord.h"

class FootClass;

// PathFinderData (0x20 bytes; the static result 0x0084C810).
struct PathType
{
    CellStruct Start;   // +0x00
    int Cost;           // +0x04
    int Length;         // +0x08 the number of directions
    int *Command;       // +0x0C the directions (FacingType 0..7, 8 tube)
    int Unknown10;      // +0x10
    int *Levels;        // +0x14
    CellStruct Unknown18;  // +0x18
    int Unknown1C;      // +0x1C
};

// game.exe 0x0054F7C0 (inferred name): `to` can be reached from `from` in
// the movement zone `zone` (the map's zone tables); true while the zone
// tables are not built.
bool Map_Zone_Reachable(CellStruct const &from, CellStruct const &to, int zone, bool bridge);

#endif
