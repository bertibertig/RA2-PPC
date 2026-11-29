// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ShapeButtonClass of game.exe 1.006 (Shapebtn.cpp): a toggle drawn from
// a shape file. Frames: 0 up, 1 pressed (or on), 2 disabled, 3/4 the
// flash frames of a button that reflects its on state. The draw goes to
// the sidebar surface or to the logic surface, at the gadget's position
// plus a draw offset (the sidebar buttons keep screen positions and draw
// into the sidebar surface's own coordinates). Ancestor: Westwood's
// SHAPEBTN.H (EA's Red Alert source, GPL-3; docs/licenses.md).

#ifndef RA2_SHAPEBTN_H
#define RA2_SHAPEBTN_H

#include "Toggle.h"

class ConvertClass;
struct SHPStruct;

class ShapeButtonClass : public ToggleClass
{
public:
    // game.exe 0x00675020
    ShapeButtonClass(void);
    // game.exe 0x00675060
    ShapeButtonClass(unsigned id, SHPStruct const *shape, int x, int y, int w = 0, int h = 0,
                     bool alpha = false);
    virtual ~ShapeButtonClass(void);

    // game.exe 0x00675130 (vtable +0x88): the shape (an owned one is
    // freed first); the size from the shape unless given.
    virtual void Set_Shape(SHPStruct const *shape, int w = 0, int h = 0);
    // game.exe 0x006751A0 (inferred name ClearShape): free an owned shape.
    void Clear_Shape(void);
    // game.exe 0x006751D0 (inferred name): the shape is owned (freed by
    // Clear_Shape / Set_Shape).
    void Set_Loaded(bool allocated) { IsAllocated = allocated; }
    // game.exe 0x006751E0 (vtable +0x6C)
    virtual bool Draw_Me(bool forced = false);
    // game.exe 0x006752D0 / 0x00675300
    bool Start_Flashing(int rate, int delay, bool on);
    bool Stop_Flashing(void);
    // game.exe 0x00675320: the flash countdown; true when the frame
    // changed (a disabled button stops flashing).
    bool AI(void);

    bool IsFlashOn;            // +0x34 the flash frames (3/4) are shown
    int FlashRate;             // +0x38 frames per flash phase (0: no flashing)
    int FlashCountdown;        // +0x3C
    bool IsReflectingState;    // +0x40 frame from IsOn instead of IsPressed
    int DrawX;                 // +0x44 added to X when drawn
    int DrawY;                 // +0x48 added to Y when drawn
    bool IsOnSidebar;          // +0x4C drawn into SidebarSurface (else TempSurface)
    ConvertClass *Drawer;      // +0x50
    bool IsDrawn;              // +0x54 set by each draw
    bool IsAlpha;              // +0x55 drawn with the alpha flag (0x800)
    SHPStruct const *Shape;    // +0x58
    bool IsAllocated;          // +0x5C
};

// The shape drawer the buttons start with (0x008323C4, inferred name).
extern ConvertClass *NormalDrawer;

#endif
