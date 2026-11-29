// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SmudgeClass of game.exe 1.006 (Smudge.cpp; see Smudge.h).

#include "Smudge.h"

#include <stdlib.h>
#include <string.h>

#include "Ccini.h"
#include "Map.h"
#include "Mouse.h"
#include "Type.h"
#include "ra2_platform.h"

// game.exe 0x00688B40. The exe marks each cell for redraw
// (CellClass::MarkForRedraw); the load redraws everything anyway.
void SmudgeClass::Place(SmudgeTypeClass const &type, CellStruct const &cell)
{
    for (int row = 0; row < type.Height; row++) {
        for (int column = 0; column < type.Width; column++) {
            CellStruct where;
            where.X = (short)(cell.X + column);
            where.Y = (short)(cell.Y + row);
            CellClass *ptr = Map.Cell_Ptr(where.X, where.Y);
            if (ptr == 0)
                continue;  // the exe writes the work cell then
            ptr->SmudgeTypeIndex = type.ArrayIndex;
            ptr->SmudgeData = (unsigned char)(row * type.Width + column);
        }
    }
}

// game.exe 0x006877F0. The exe makes a SmudgeClass at the cell's centre
// and unlimbos it; Mark then places the type (0x00687750: without the
// placement test 0x00688A40 while the scenario loads).
int SmudgeClass::Read_INI(CCINIClass &ini)
{
    int placed = 0;
    int count = ini.Entry_Count("Smudge");
    for (int i = 0; i < count; i++) {
        char const *key = ini.Get_Entry("Smudge", i);
        char buffer[0x80];
        if (key == 0)
            continue;
        ini.Get_String("Smudge", key, "", buffer, sizeof(buffer));
        char *name = strtok(buffer, ",");
        int index = name != 0 ? SmudgeTypeClass::Find_Index(name) : -1;
        if (index == -1)
            continue;
        char *x = strtok(0, ",");
        if (x == 0)
            continue;
        char *y = strtok(0, ",");
        char *flag = strtok(0, ",");
        if (flag != 0 && atoi(flag) != 0)
            continue;
        CellStruct cell;
        cell.X = (short)atoi(x);
        cell.Y = (short)(y != 0 ? atoi(y) : 0);
        if (!Map.Coordinates_Legal(cell))
            continue;  // the exe's Unlimbo fails off the map
        Place(*SmudgeTypeClass::Array[index], cell);
        placed++;
    }
    return placed;
}
