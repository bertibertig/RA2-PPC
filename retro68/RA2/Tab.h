// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TabClass of game.exe 1.006 (vtable 0x007A64E4), Tab.cpp: the credits
// tab at the top of the sidebar (CREDITS.SHP with the player's money,
// counted towards the house's value by TabDataClass) and the advanced
// command bar at the bottom of the screen (LSPACER, the left end cap,
// one BTTNBKGD per button slot, the command buttons Button%02d.SHP in
// the slots UI.INI's [AdvancedCommandBar] gives them, RENDCAP). The bar
// is drawn into the logic surface (TempSurface, the tactical view's
// composite), the tab into SidebarSurface.
//
// Not yet: the command buttons' actions (vfa 0x006A0F30 dispatches to
// 0x006F5940.., UICmnds), the tool tips and the bar's redraw when the
// mouse moves over it.

#ifndef RA2_TAB_H
#define RA2_TAB_H

#include "Sidebar.h"

// TabDataClass (game.exe 0x00494510.., the credits display; the file
// area is CStream.cpp by neighbours): the shown value counts towards the
// house's money in steps of an eighth of the difference (1..0x8F).
class TabDataClass
{
public:
    // game.exe 0x00494510
    TabDataClass(void);
    // game.exe 0x00494530: the value into the credits tab (centred, two
    // lines from the top of SidebarSurface) when forced or changed.
    void Draw(bool forced);
    // game.exe 0x00494650: one step of the count; `init` jumps to the
    // house's value.
    void AI(bool init);

    int Credits;      // +0x00 the house's money
    int Current;      // +0x04 the shown value
    bool IsToRedraw;  // +0x08
    bool IsUp;        // +0x09 the last step counted up
    bool IsAudible;   // +0x0A play the count sound with the next draw
    int Countdown;    // +0x0C
};

class TabClass : public SidebarClass
{
public:
    enum {
        COMMAND_BUTTON_COUNT = 25,  // button types and slots (0x19)
        COMMAND_TYPE_COUNT = 11     // the names of 0x007F67F8
    };

    // game.exe 0x006A06E0
    TabClass(void);

    // One_Time: game.exe 0x006A0B20 jumps to SidebarClass::One_Time.
    // game.exe 0x006A0C50: the command bar's buttons and thumbs.
    virtual void Init_IO(void);
    // game.exe 0x006A12D0: the credits tab, the command bar, then the
    // sidebar.
    virtual void Draw_It(bool complete);
    // game.exe 0x006A0F30 (TabClass vfa, AI), partial: the credit
    // count's AI, then SidebarClass's. The timed tab redraw, the mouse
    // over the tab and the sidebar key commands (0x80D6..0x80F0) are not
    // ported yet.
    virtual void AI(unsigned &input, Point2D const &mouse);
    // game.exe 0x006A0B30
    virtual void Free_Side_Art(void);
    // game.exe 0x006A0B70: Button00..24.SHP and the bar's metrics.
    virtual void Init_For_House(void);
    // game.exe 0x006A0DA0: the command bar's buttons follow the sidebar.
    virtual bool Activate(int control);

    // game.exe 0x006A1880 (inferred name): the buttons into their slots.
    void Init_Command_Bar(void);
    static void Layout_Command_Buttons(void);
    // game.exe 0x006A1AB0 (inferred name): the bar's buttons into the
    // button list (the open bar).
    void Add_Command_Buttons(void);

    // UI.INI [AdvancedCommandBar] (RulesClass::Read_AdvancedCommandBar).
    // game.exe 0x006A05E0: the slot of a button type (-1: not shown).
    static void Set_Button_Slot(int type, int slot);
    // The type of a ButtonList name (0x007F67F8: Team01, Team02, Team03,
    // TypeSelect, Deploy, AttackMove, Guard, Beacon, Stop, PlanningMode,
    // Cheer), -1 for an unknown one (the exe's inline loops).
    static int Find_Button_Type(char const *name);
    // game.exe 0x006A0670: the number of listed slots.
    static void Set_Button_Count(int count);

    TabDataClass CreditDisplay;  // +0x4EEC
    int TimerStart;              // +0x4EFC (Frame)
    int TimerRate;               // +0x4F04
    int TimerLeft;               // +0x4F10 the bar is redrawn when it runs out
    bool IsBarOpen;              // +0x4F14 the advanced command bar is open
    bool IsToRedrawBar;          // +0x4F15
    bool IsBarDrawn;             // +0x4F16 the last draw drew the bar
};

// The command bar's buttons (0x00ABD918, stride 0x60, by slot) and
// thumbs (the left end cap as a button: 0xF0 closes the open bar, 0xF1
// opens the closed one).
extern ShapeButtonClass CommandButtons[TabClass::COMMAND_BUTTON_COUNT];
extern ShapeButtonClass CommandBarOpenThumb;    // 0x00ABE400 ID 0xF0
extern ShapeButtonClass CommandBarClosedThumb;  // 0x00ABE390 ID 0xF1

// The player's money for the credits tab. Port getter: the exe reads the
// player's house (PlayerPtr 0x00A35DB4, its money through the vtable of
// +0x24); until houses exist the skirmish start credits are returned.
int Tab_Player_Credits(void);

// Port only (Sidetest.cpp): the sidebar's host test, RA2_SIDEBAR_TEST.
void Sidebar_Host_Test(void);

#endif
