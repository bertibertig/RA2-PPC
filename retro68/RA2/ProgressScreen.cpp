// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ProgressScreenClass of game.exe 1.006 (ProgressScreen.cpp): the loading
// progress and its bars.

#include "ProgressScreen.h"

#include "Externs.h"
#include "LdPrgMgr.h"
#include "ra2_platform.h"

ProgressScreenClass ProgressScreen;

ProgressScreenClass::ProgressScreenClass(void) :
    Manager(0),
    Total(100.0),
    BarShape(0),
    BarShapeAllocated(false),
    BarConvert(0),
    Active(false),
    PlayerCount(0),
    PositionX(0),
    PositionY(0),
    BarFlag(0),
    BarWidth(0)
{
    for (int i = 0; i < 8; i++)
        Percent[i] = 0.0;
}

// game.exe 0x0061ED80. The exe also takes a window (+0x64, the network
// dialogs' progress) and fills the hidden surface without one.
void ProgressScreenClass::Init(double total, int players)
{
    Total = total;
    PlayerCount = players;
    for (int i = 0; i < players && i < 8; i++)
        Percent[i] = 0.0;
    Active = true;
}

// game.exe 0x006203F0
double ProgressScreenClass::Get_Percent(int player) const
{
    if (player < PlayerCount)
        return Percent[player] / Total;
    return Total;
}

// game.exe 0x006201C0
void ProgressScreenClass::Set_Percent(int player, double percent, int x, int y)
{
    double old = Percent[player];
    double value = Total * 0.01 * percent;
    Percent[player] = value;
    if (Total < value)
        Percent[player] = Total;
    if (old != Percent[player])
        Draw(x, y);
    // The manager's vf0 with 0x11AE (and the step's times): the loading
    // screen back onto the hidden surface.
    if (Manager != 0 && Active)
        Manager->Restore_Hidden();
}

// game.exe 0x0061EF40
void ProgressScreenClass::Set_Bar_Shape(char const *name, ConvertClass *convert, int flag)
{
    if (name == 0)
        return;
    if (BarShape != 0 && BarShapeAllocated)
        operator delete(BarShape);
    BarShape = 0;
    BarShapeAllocated = false;
    bool allocated = false;
    BarShape = (SHPStruct *)Load_Whole_File_Ex(name, &allocated);
    BarShapeAllocated = allocated;
    if (BarShape != 0) {
        if (convert != 0)
            BarConvert = convert;
        BarFlag = flag;
    }
}

// game.exe 0x00620050 (partial: the dialog window variant is not ported)
void ProgressScreenClass::Draw(int x, int y)
{
    if (!Active || BarShape == 0)
        return;
    if (x == -1 && y == -1) {
        x = PositionX;
        y = PositionY;
    }
    if (LoadProgress != 0)
        LoadProgress->Draw_Bars(*this, x, y);
}
