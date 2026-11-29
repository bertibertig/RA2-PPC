// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The shared parts of the map's object readers ([Units] 0x00706AE0,
// [Infantry] 0x00506960, [Structures] 0x0044AB80, [Aircraft] 0x0041A840):
// each entry is a comma list read with strtok(","), the cell as "x,y"
// (NewINIFormat >= 4) or one packed number (x = n % 128, y = n / 128),
// and the strength scaled from 0..256. Port-only header (the exe repeats
// the code in each reader).

#ifndef RA2_OBJECTINI_H
#define RA2_OBJECTINI_H

#include <stdlib.h>
#include <string.h>

#include "Coord.h"
#include "Scenario.h"

class ObjectINITokens
{
public:
    explicit ObjectINITokens(char const *text)
    {
        strncpy(Buffer, text, sizeof(Buffer) - 1);
        Buffer[sizeof(Buffer) - 1] = 0;
        Rest = Buffer;
    }
    // strtok(",") (0 at the end).
    char const *Next(void)
    {
        if (Rest == 0)
            return 0;
        while (*Rest == ',')
            Rest++;
        if (*Rest == 0) {
            Rest = 0;
            return 0;
        }
        char *start = Rest;
        char *comma = strchr(Rest, ',');
        if (comma != 0) {
            *comma = 0;
            Rest = comma + 1;
        } else
            Rest = 0;
        return start;
    }
    int Next_Int(void)
    {
        char const *token = Next();
        return token != 0 ? atoi(token) : 0;
    }
    // The cell (the packed number in the old format).
    CellStruct Next_Cell(void)
    {
        if (NewINIFormat < 4) {
            int value = Next_Int();
            return Make_Cell(value % 128, value / 128);
        }
        int x = Next_Int();
        int y = Next_Int();
        return Make_Cell(x, y);
    }

private:
    char Buffer[0x80];
    char *Rest;
};

// The strength of a map object: health 0..256 of the type's Strength
// (truncated; within 3 of full counts as full).
inline int Scaled_Strength(int health, int strength)
{
    int value = (int)((double)health * (double)strength * 0.00390625);
    if (value > strength - 3)
        value = strength;
    return value;
}

#endif
