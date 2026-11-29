// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ControlClass of game.exe 1.006 (Control.h). Ancestor: Westwood's
// CONTROL.CPP (EA's Red Alert source, GPL-3; docs/licenses.md).

#include "Control.h"

// game.exe 0x00483430
ControlClass::ControlClass(unsigned id, int x, int y, int w, int h, unsigned flags, bool sticky)
    : GadgetClass(x, y, w, h, flags, sticky), ID(id), Peer(0)
{
}

// game.exe 0x00483530
bool ControlClass::Draw_Me(bool forced)
{
    if (Peer != 0)
        Peer->Draw_Me(false);
    return GadgetClass::Draw_Me(forced);
}
