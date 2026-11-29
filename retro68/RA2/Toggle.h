// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ToggleClass of game.exe 1.006 (Toggle.cpp): a button that is pressed
// and can stay on. Input (vf1F 0x006EB180) follows with the game loop.
// Ancestor: Westwood's TOGGLE.H (EA's Red Alert source, GPL-3;
// docs/licenses.md).

#ifndef RA2_TOGGLE_H
#define RA2_TOGGLE_H

#include "Control.h"

class ToggleClass : public ControlClass
{
public:
    // game.exe 0x006EB120 (flags LEFTPRESS | LEFTRELEASE, sticky)
    ToggleClass(unsigned id, int x, int y, int w, int h);

    // game.exe 0x006EB160 / 0x006EB170
    void Turn_On(void);
    void Turn_Off(void);

    bool IsPressed;   // +0x2C
    bool IsOn;        // +0x2D
    int ToggleType;   // +0x30: 0 none, 1 toggles on release, 2 stays on
};

#endif
