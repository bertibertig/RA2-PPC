// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MouseClass of game.exe 1.006 (vtable 0x0079A954), Mouse.cpp: the mouse cursor over the map (the end of the chain; the map object 0x008324E0).
// Skeleton of the display chain (Phase 4): the class exists so that the
// layers can be filled in independently; members follow with their
// reconstruction.

#ifndef RA2_MOUSE_H
#define RA2_MOUSE_H

#include "Scroll.h"

class MouseClass : public ScrollClass
{
public:
    MouseClass(void) {}
};

extern MouseClass Map;  // 0x008324E0

#endif
