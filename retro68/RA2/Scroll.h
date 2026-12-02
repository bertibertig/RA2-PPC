// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ScrollClass of game.exe 1.006 (vtable 0x007A9444), Scroll.cpp: edge
// scrolling. The pointer at the screen's edge scrolls the tactical view
// toward that edge; the speed starts slow and accelerates frame by frame
// up to the options' scroll rate (Options.ScrollRate 0x00A40B24), faster
// while the right button is held.

#ifndef RA2_SCROLL_H
#define RA2_SCROLL_H

#include "Tab.h"

class ScrollClass : public TabClass
{
public:
    ScrollClass(void) : SpeedCounter(0), AutoScroll(true), Scrolling(false) {}

    // vtable +0x28 (game.exe 0x00669630 -> 0x0066A290, partial): the
    // pointer over the map (DecideAction and Mouse_Left_Up's pointer shape,
    // Display_Mouse_Over), edge scrolling, then TabClass's AI. The tool tip
    // test (0x00617900) and the right-drag scroll are not ported.
    virtual void AI(unsigned &input, Point2D const &mouse);

    // vtable +0x4C (MouseClass 0x0059F250, see Mouse.h).
    virtual bool Override_Mouse_Shape(int mouse, bool small) { return false; }

    // game.exe 0x00669EC0 (inferred name Edge_Scroll): scroll when the
    // pointer touches the screen's edge.
    void Edge_Scroll(Point2D const &mouse);

    int SpeedCounter;   // +0x4F18 (index 0x13C6) 0 slow .. 8 - (ScrollRate + 1) fast
    bool AutoScroll;    // +0x4F29 edge scrolling on (inferred name)
    bool Scrolling;     // +0x4F2A (inferred name; the exe's 1 = the
                        // right-drag scroll mode, not ported)
};

#endif
