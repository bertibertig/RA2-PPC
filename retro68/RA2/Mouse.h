// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MouseClass of game.exe 1.006 (vtable 0x0079A954), Mouse.cpp: the mouse cursor over the map (the end of the chain; the map object 0x008324E0).
// The game's pointer shapes: MOUSE.SHP frames chosen through the
// MouseControl table (0x007E2AF8, one row per shape: start frame, frame
// count, rate, the small (radar) start frame, the hot spot), animated by
// AI on the system timer.

#ifndef RA2_MOUSE_H
#define RA2_MOUSE_H

#include "Scroll.h"

// The pointer shapes (the MouseControl rows; names from the exe's use
// where it is known, the rest by number).
enum MouseType {
    MOUSE_NORMAL = 0x00,
    MOUSE_N = 0x01,           // 0x01..0x08 scroll N, NE, E, SE, S, SW, W, NW
    MOUSE_NO_N = 0x09,        // 0x09..0x10 the same, "cannot scroll"
    MOUSE_SELECT = 0x11,      // ACTION_SELECT, TOGGLE_SELECT
    MOUSE_CAN_MOVE = 0x12,    // ACTION_MOVE
    MOUSE_NO_MOVE = 0x13,     // ACTION_NOMOVE
    MOUSE_CAN_ATTACK = 0x14,  // ACTION_ATTACK in range
    MOUSE_FAR_ATTACK = 0x15,  // ACTION_ATTACK out of range, ACTION_HARVEST
    MOUSE_CAN_ENTER = 0x19,   // ACTION_ENTER, CAPTURE, REPAIR (0x0B), 0x23
    MOUSE_NO_ENTER = 0x1A,
    MOUSE_DEPLOY = 0x1B,      // ACTION_SELF
    MOUSE_NO_DEPLOY = 0x1C,   // ACTION_NODEPLOY
    MOUSE_SELL = 0x1E,
    MOUSE_SELL_UNIT = 0x1F,
    MOUSE_NO_SELL = 0x20,
    MOUSE_COUNT = 0x4F
};

class MouseClass : public ScrollClass
{
public:
    MouseClass(void) : IsSmall(false), CurrentMouseShape(MOUSE_NORMAL), NormalMouseShape(MOUSE_NORMAL),
                       MouseFrame(0) {}

    // vtable +0x14 (game.exe 0x0059F4F0, MouseClass::vf5): TabClass's
    // One_Time, then the map's own copy of MOUSE.SHP (0x00A70F64; the
    // secondary MIX files are open by now, unlike at Init_Mouse).
    virtual void One_Time(void);
    // vtable +0x28 (game.exe 0x0059F390): the pointer's animation (the
    // next frame when the shape has a rate and its timer ran out), then
    // ScrollClass's AI.
    virtual void AI(unsigned &input, Point2D const &mouse);
    // vtable +0x48 (game.exe 0x0059F060): the shape the pointer returns to,
    // and shown now.
    void Set_Default_Mouse(int mouse, bool small);
    // vtable +0x4C (game.exe 0x0059F250): show `mouse` (its small frames
    // when `small` and the row has them) from its first frame; nothing when
    // it is shown already. True when the shape changed.
    virtual bool Override_Mouse_Shape(int mouse, bool small);
    // vtable +0x50 (game.exe 0x0059F080): back to the default shape.
    void Revert_Mouse_Shape(void);
    // vtable +0x54 (game.exe 0x0059F090): the small frames on or off.
    void Mouse_Small(bool small);

    bool IsSmall;           // +0x4F2C
    int CurrentMouseShape;  // +0x4F30
    int NormalMouseShape;   // +0x4F34
    int MouseFrame;         // +0x4F38 the frame within the shape's animation
};

extern MouseClass Map;  // 0x008324E0

#endif
