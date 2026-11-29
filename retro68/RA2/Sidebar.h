// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SidebarClass of game.exe 1.006 (vtable 0x007AB408), Sidebar.CPP: the
// sidebar column below the radar: the side's frame art (SIDE1, SIDE2 per
// cameo row, SIDE3, ADDON), the repair and sell buttons, the four build
// tabs, the scroll buttons and the four cameo strips (StripClass), one
// shown at a time. Everything is drawn into SidebarSurface (168 x screen
// height, blitted right of the tactical view) through SidebarDrawer
// (SIDEBAR.PAL). The buttons keep screen positions (input) and draw with
// DrawX = -SidebarRect.X into the sidebar surface.
//
// Reconstructed: construction, One_Time, Init_Clear, Init_IO, the side's
// art (Init_For_House / Free_Side_Art), Reposition_Buttons, Activate and
// the draw. Not yet: the input (vfa 0x0067DC90), the factory/cameo code
// (0x0067C530 and the rest, which need houses and the techno types) and
// the cameo draw of a filled strip (0x0067F800 draws nothing for an
// empty one, the state at game start).

#ifndef RA2_SIDEBAR_H
#define RA2_SIDEBAR_H

#include "Power.h"

class SidebarClass : public PowerClass
{
public:
    // StripClass (Sidebar.CPP; the exe embeds four at +0x1540, stride
    // 0xE64): one build column pair of cameos.
    class StripClass
    {
    public:
        enum { MAX_BUILDABLES = 75 };

        // game.exe 0x0067E660
        StripClass(void);
        // game.exe 0x0067E770
        void Init_Clear(void);
        // game.exe 0x0067E7E0: the strip's select gadgets.
        void Init_IO(int id);
        // game.exe 0x0067F800 (partial): the cameos; an empty strip draws
        // nothing.
        void Draw_It(bool complete);

        struct BuildType
        {
            int BuildableID;     // +0x00 (strip +0x54)
            int BuildableType;   // +0x04 RTTI (0x1F: a special weapon)
            int Progress;        // +0x08..
            int State;           // +0x10 (1, 2: on hold / ready)
            int FlashUntil;      // +0x2C frame until which the cameo flashes
        };

        bool IsActive;           // +0x18 the shown strip
        int X;                   // +0x1C screen position
        int Y;                   // +0x20
        Rect Area;               // +0x24 {0, 0, 0x3C, StripHeight}
        int ID;                  // +0x34 0..3
        bool IsToRedraw;         // +0x38
        bool IsBuilding;         // +0x39
        bool IsScrollingDown;    // +0x3A
        bool IsScrolling;        // +0x3B
        int Flasher;             // +0x3C (-1)
        int TopIndex;            // +0x40 first shown row * 2
        int Scroller;            // +0x44
        int Slid;                // +0x48 scroll offset in lines
        int BuildableCount;      // +0x50
        BuildType Buildables[MAX_BUILDABLES];  // +0x54, stride 0x30
    };

    // SelectClass (Sidebar.CPP; 0x00AB9740, 60 per strip, stride 0x38):
    // the input area of one cameo.
    class SelectClass : public ControlClass
    {
    public:
        // game.exe 0x0067B660 (the static initialiser's constructor call)
        SelectClass(void);

        StripClass *Strip;   // +0x2C
        int Index;           // +0x30 the cameo index in the strip
    };

    enum {
        STRIP_COUNT = 4,
        SELECT_PER_STRIP = 60,
        TAB_COUNT = 4
    };

    // game.exe 0x0067B700
    SidebarClass(void);

    // game.exe 0x0067B890: DARKEN.SHP.
    virtual void One_Time(void);
    // game.exe 0x0067B8B0
    virtual void Init_Clear(void);
    // game.exe 0x0067BAD0: the layout, the buttons, the strips.
    virtual void Init_IO(void);
    // game.exe 0x0067CF80 (SidebarClass::Draw): the side art and buttons
    // when the whole sidebar is to be redrawn, the shown strip, the power
    // bar and radar, then the blit.
    virtual void Draw_It(bool complete);
    // game.exe 0x006819A0
    virtual void Reposition_Buttons(void);
    // game.exe 0x0067BFC0
    virtual void Free_Side_Art(void);
    // game.exe 0x0067BD90: SidebarDrawer, GCLOCK2, the buttons' shapes,
    // SIDE1..3 and ADDON.
    virtual void Init_For_House(void);
    // game.exe 0x0067E210 (slot 54): on (1), off (0) or toggled (-1);
    // the buttons in or out of the list. True when the state changed.
    virtual bool Activate(int control);

    // game.exe 0x0067B910 (inferred name): the sidebar's layout values.
    static void Set_Layout(void);
    // The visible cameo rows (the exe repeats the expression inline).
    static int Max_Visible_Rows(void);
    // game.exe 0x0067D420 (partial): SidebarSurface onto the primary
    // right of the tactical view, when anything changed or `forced`.
    void Blit_Sidebar(bool forced);

    int ShapeFrame;          // +0x4ED0 frame of the ABCD30/34/38 animation
    int ShapeDirection;      // +0x4ED4 (1, -1; 0: not shown)
    int ActiveStrip;         // +0x4ED8
    int field_4EDC;          // +0x4EDC
    bool field_4EE0;         // +0x4EE0
    bool IsActive;           // +0x4EE1 (0x008373C1)
    bool IsToRedraw;         // +0x4EE2 (0x008373C2) buttons and strip
    bool IsToFullRedraw;     // +0x4EE3 (0x008373C3) the side art too
    bool IsToBlitTop;        // +0x4EE4
    bool IsPowerLow;         // +0x4EE5 (the AI's power state; inferred)
    bool field_4EE6;         // +0x4EE6
    StripClass Column[STRIP_COUNT];  // +0x1540
};

extern ShapeButtonClass SidebarSellButton;       // 0x00AB96B8 ID 0x66 SELL.SHP
extern ShapeButtonClass SidebarRepairButton;     // 0x00ABCC58 ID 0x65 REPAIR.SHP
extern ShapeButtonClass SidebarTabButtons[SidebarClass::TAB_COUNT];  // 0x00AB9508 ID 0xCB.. TAB%02d.SHP
extern ShapeButtonClass SidebarScrollDownButton; // 0x00ABCBE8 ID 0xC9 R-DN.SHP
extern ShapeButtonClass SidebarScrollUpButton;   // 0x00ABCCC0 ID 200 R-UP.SHP
extern GadgetClass SidebarGadget;                // 0x00AB9718 the sidebar's input area
extern SidebarClass::SelectClass SidebarSelect[SidebarClass::STRIP_COUNT * SidebarClass::SELECT_PER_STRIP];  // 0x00AB9740
extern SHPStruct *DarkenShape;                   // 0x00AB9480 DARKEN.SHP
extern SHPStruct *ClockShape;                    // 0x00ABCD3C GCLOCK2.SHP

#endif
