// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ProgressScreenClass of game.exe 1.006 (ProgressScreen.cpp; one object at
// 0x00A769E8): the loading progress of each player and its bars, drawn
// over the loading screen of LoadProgressMgr (LdPrgMgr.cpp). Offsets of
// the exe's object in the comments.

#ifndef RA2_PROGRESSSCREEN_H
#define RA2_PROGRESSSCREEN_H

#include "Surface.h"

class ConvertClass;
class LoadProgressManager;
struct SHPStruct;

class ProgressScreenClass
{
public:
    ProgressScreenClass(void);

    // game.exe 0x0061ED80 (inferred name Init): `total` is 100, one bar
    // per player (1 for the campaign and the skirmish).
    void Init(double total, int players);
    // game.exe 0x0061EDF0: the bars are no longer drawn.
    void Done(void) { Active = false; }
    // game.exe 0x006203F0: the player's progress as a fraction of Total.
    double Get_Percent(int player) const;
    // game.exe 0x006201C0: the player's progress to `percent` (of 100);
    // redraws when it changed (x, y -1: the bars' own position).
    void Set_Percent(int player, double percent, int x = -1, int y = -1);
    // game.exe 0x00620050: the bars at (x, y) (-1: Position), then the
    // screen shown.
    void Draw(int x, int y);
    // game.exe 0x0061EF40: the bar shape (PROGBARM.SHP, SPLDBR.SHP) and
    // its palette.
    void Set_Bar_Shape(char const *name, ConvertClass *convert, int flag);
    // game.exe 0x0061EFA0: where the bars go.
    void Set_Position(int x, int y) { PositionX = x; PositionY = y; }
    // game.exe 0x0061F150
    void Set_Width(int width) { BarWidth = width; }

    LoadProgressManager *Manager;   // +0x04
    double Percent[8];              // +0x08
    double Total;                   // +0x48
    SHPStruct *BarShape;            // +0x54
    bool BarShapeAllocated;         // +0x58
    ConvertClass *BarConvert;       // +0x5C
    bool Active;                    // +0x60
    int PlayerCount;                // +0x61 (a char)
    int PositionX;                  // +0x68
    int PositionY;                  // +0x6C
    int BarFlag;                    // +0x74
    int BarWidth;                   // +0x78
};

extern ProgressScreenClass ProgressScreen;  // 0x00A769E8

#endif
