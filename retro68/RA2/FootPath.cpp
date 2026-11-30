// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FootClass path glue of game.exe 1.006 (Foot.cpp in the exe: UpdatePathfinding
// 0x004C3000, FindPath 0x004BB350). m5.2: being reconstructed.

#include "Foot.h"

#include "AStar.h"

bool FootClass::Update_Pathfinding(CellStruct dest, int keep, int mode)
{
    return false;
}

PathType *FootClass::Find_Path(CellStruct dest, int *buffer, int maxsteps, int unused, int keep, int mode)
{
    return 0;
}
