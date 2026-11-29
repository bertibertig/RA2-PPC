// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ToggleClass of game.exe 1.006 (Toggle.h). Ancestor: Westwood's
// TOGGLE.CPP (EA's Red Alert source, GPL-3; docs/licenses.md).

#include "Toggle.h"

// game.exe 0x006EB120
ToggleClass::ToggleClass(unsigned id, int x, int y, int w, int h)
    : ControlClass(id, x, y, w, h, LEFTPRESS | LEFTRELEASE, true), IsPressed(false), IsOn(false),
      ToggleType(0)
{
}

// game.exe 0x006EB160
void ToggleClass::Turn_On(void)
{
    IsOn = true;
    Flag_To_Redraw();
}

// game.exe 0x006EB170
void ToggleClass::Turn_Off(void)
{
    IsOn = false;
    Flag_To_Redraw();
}
