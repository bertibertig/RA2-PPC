// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ControlClass of game.exe 1.006 (Control.cpp): a gadget with an ID and
// an optional peer that is redrawn with it. Input (vf1F, the ID returned
// as KN_BUTTON | ID) follows with the game loop. Ancestor: Westwood's
// CONTROL.H (EA's Red Alert source, GPL-3; docs/licenses.md).

#ifndef RA2_CONTROL_H
#define RA2_CONTROL_H

#include "Gadget.h"

class ControlClass : public GadgetClass
{
public:
    // game.exe 0x00483430
    ControlClass(unsigned id, int x, int y, int w, int h, unsigned flags, bool sticky = false);

    // game.exe 0x00483510 (inferred: Make_Peer)
    void Make_Peer(GadgetClass &gadget) { Peer = &gadget; }
    // game.exe 0x00483520 (vtable +0x24)
    virtual unsigned Get_ID(void) const { return ID; }
    // game.exe 0x00483530 (vtable +0x6C): the peer first, then the gadget.
    virtual bool Draw_Me(bool forced = false);

    unsigned ID;          // +0x24
    GadgetClass *Peer;    // +0x28
};

#endif
