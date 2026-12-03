// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TabClass and TabDataClass of game.exe 1.006 (Tab.h), Tab.cpp.

#include "Tab.h"
#include "ra2_platform.h"

#include <stdio.h>
#include <string.h>

#include "Dialog.h"
#include "Dsurface.h"
#include "Externs.h"
#include "House.h"  // m5.6
#include "Mouse.h"
#include "Session.h"
#include "Shape.h"
#include "Theater.h"
#include "UICmnds.h"

ShapeButtonClass CommandButtons[TabClass::COMMAND_BUTTON_COUNT];  // 0x00ABD918
ShapeButtonClass CommandBarOpenThumb;                              // 0x00ABE400
ShapeButtonClass CommandBarClosedThumb;                            // 0x00ABE390

namespace {

// The button type names (0x007F67F8; the count 0x007F67F4 is -1, the
// "not found" result of the exe's inline searches).
char const *const CommandButtonNames[TabClass::COMMAND_TYPE_COUNT] = {
    "Team01", "Team02", "Team03", "TypeSelect", "Deploy", "AttackMove",
    "Guard", "Beacon", "Stop", "PlanningMode", "Cheer"};

SHPStruct *CommandButtonShapes[TabClass::COMMAND_BUTTON_COUNT];  // 0x00ABD8A0 Button%02d.SHP
bool CommandButtonAllocated[TabClass::COMMAND_BUTTON_COUNT];    // 0x00ABE32C
int CommandButtonSlot[TabClass::COMMAND_BUTTON_COUNT];          // 0x00ABE2C8 slot by type
int CommandButtonCount = 0;   // 0x00ABE2AC the listed slots
int CommandButtonWidth = 0;   // 0x00ABE478 Button00's size
int CommandButtonHeight = 0;  // 0x00ABE2A8
int CommandButtonGap = 0;     // 0x00ABE460 BTTNBKGD width - button width
int CommandButtonY = 0;       // 0x00ABE374 the bar's top
int CommandButtonStep = 0;    // 0x00ABE388 BTTNBKGD width
int CommandBarEndX = 0;       // 0x00ABE37C right end cap X - the listed slots

// The surfaces the bar was last drawn into (0x00ABE350, up to four,
// newest first; 0x00ABE484 the count): a surface that has the bar
// already does not need it again until something changes.
Surface *BarSurfaces[4];
int BarSurfaceCount = 0;

ShapeButtonClass *Button_Of_Type(int type)
{
    if (type < 0 || type >= TabClass::COMMAND_BUTTON_COUNT)
        return 0;
    int slot = CommandButtonSlot[type];
    if (slot < 0 || slot >= TabClass::COMMAND_BUTTON_COUNT)
        return 0;
    return &CommandButtons[slot];
}

// game.exe 0x006A1710 (inferred name): CREDITS.SHP at the top of the
// sidebar surface.
void Draw_Credits_Tab(void)
{
    Point2D point = {0, 0};
    if (UICredits != 0)
        CC_Draw_Shape(SidebarSurface, SidebarDrawer, UICredits, 0, point,
                      SidebarSurface->Get_Rect(), 0);
    SidebarNeedsBlit = true;
}

} // namespace

int Tab_Player_Credits(void)
{
    // m5.6: the player house's money (the exe's PlayerPtr vtable +0x18,
    // Available_Money; the harvested ore is not counted yet).
    if (PlayerPtr != 0)
        return PlayerPtr->Available_Money();  // m5.4: vtable +0x18
    return SkirmishPrefs.Credits;
}

// game.exe 0x00494510
TabDataClass::TabDataClass(void)
    : Credits(0), Current(0), IsToRedraw(false), IsUp(false), IsAudible(false), Countdown(0)
{
}

// game.exe 0x00494530
void TabDataClass::Draw(bool forced)
{
    if (!forced && !IsToRedraw)
        return;
    int width = SidebarSurface->Get_Width();
    // IsAudible with more than one credit sound loaded (0x00839848
    // +0x5FC): the count-up or count-down sound (0x00713DB0, not ported).
    Draw_Credits_Tab();
    Point2D point;
    point.X = width / 2;
    point.Y = 2;
    Fancy_Text_Print_Wide(L"%ld", SidebarSurface, SidebarSurface->Get_Rect(), point, UI_Text_Pixel(),
                          0, (TextPrintType)0x4108, (long)Current);
    IsToRedraw = false;
    IsAudible = false;
}

// game.exe 0x00494650
void TabDataClass::AI(bool init)
{
    int credits = Tab_Player_Credits();
    Credits = credits > 0 ? credits : 0;
    // A running mission timer (ScenarioClass +0x7C8/+0x7D0) redraws the
    // tab every frame: not ported.
    if (Current == Credits)
        return;
    if (!init) {
        if (Countdown != 0)
            Countdown--;
        int diff = Credits - Current;
        Countdown = diff >= 1 ? 1 : 3;
        int step = (diff < 0 ? -diff : diff) >> 3;
        if (step < 1)
            step = 1;
        else if (step > 0x8F)
            step = 0x8F;
        if (Credits < Current)
            step = -step;
        Current += step;
        if (step != 0) {
            IsAudible = true;
            IsUp = step > 0;
        }
    } else {
        IsAudible = false;
        Current = Credits;
    }
    IsToRedraw = true;
    Map.Redraw_Sidebar(0);
    Map.IsToBlitTop = true;
}

// game.exe 0x006A06E0
TabClass::TabClass(void)
    : TimerStart(0), TimerRate(0), TimerLeft(0), IsBarOpen(true), IsToRedrawBar(true),
      IsBarDrawn(true)
{
    // The exe also looks up the type indices of AttackMove (0x00ABE464),
    // Beacon (0x00ABE294), Cheer (0x00ABD910), Deploy (0x00ABE278), Guard
    // (0x00ABE2B8), PlanningMode (0x00ABE36C), Team01..Team03
    // (0x00ABE370..0x00ABE468) and the rest; the port asks
    // Find_Button_Type where they are used.
    for (int i = 0; i < COMMAND_BUTTON_COUNT; i++)
        CommandButtonSlot[i] = -1;
}

// game.exe 0x006A05E0
void TabClass::Set_Button_Slot(int type, int slot)
{
    if (type >= 0 && type < COMMAND_BUTTON_COUNT)
        CommandButtonSlot[type] = slot;
}

int TabClass::Find_Button_Type(char const *name)
{
    for (int i = 0; i < COMMAND_TYPE_COUNT; i++)
        if (strcmp(CommandButtonNames[i], name) == 0)
            return i;
    return -1;
}

// game.exe 0x006A0670
void TabClass::Set_Button_Count(int count)
{
    CommandButtonCount = count;
    if (UIRightEndCapRect == 0 || UIButtonBackgroundRect == 0 || UILeftEndCapOpenRect == 0)
        return;  // the exe reads the rectangles unchecked
    CommandBarEndX = UIRightEndCapRect->X - UIButtonBackgroundRect->Width * count;
    if (CommandBarEndX <= UILeftEndCapOpenRect->Width + UILeftEndCapOpenRect->X)
        CommandBarEndX = UILeftEndCapOpenRect->Width + UILeftEndCapOpenRect->X;
}

// game.exe 0x006A1880
void TabClass::Layout_Command_Buttons(void)
{
    for (int i = 0; i < COMMAND_BUTTON_COUNT; i++)
        CommandButtons[i].Set_Shape(0);
    int limit = UILeftEndCapClosedRect->X + UILeftEndCapClosedRect->Width;
    for (int type = 0; type < COMMAND_BUTTON_COUNT; type++) {
        int slot = CommandButtonSlot[type];
        if (slot < 0 || slot >= COMMAND_BUTTON_COUNT)
            continue;
        int x = slot * CommandButtonStep + UIButtonBackgroundRect->X;
        if (UIButtonBackgroundRect->Width + x > limit)
            continue;
        ShapeButtonClass &button = CommandButtons[slot];
        button.ID = type + 0xD6;
        button.Drawer = SidebarDrawer;
        button.IsOn = false;
        button.ToggleType = 0;
        button.Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE;
        button.Set_Position(x, CommandButtonY);
        button.Set_Shape(CommandButtonShapes[type]);
    }
    ShapeButtonClass *planning = Button_Of_Type(Find_Button_Type("PlanningMode"));
    if (planning != 0) {
        planning->ToggleType = 1;
        planning->IsReflectingState = true;
    }
    // Team01..Team03 take right clicks as well.
    for (int type = Find_Button_Type("Team01"); type <= Find_Button_Type("Team03"); type++) {
        ShapeButtonClass *team = Button_Of_Type(type);
        if (team != 0)
            team->Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE
                          | GadgetClass::RIGHTPRESS | GadgetClass::RIGHTRELEASE;
    }
}

// game.exe 0x006A1AB0 (the tool tips of the buttons are not ported)
void TabClass::Add_Command_Buttons(void)
{
    for (int i = 0; i < COMMAND_BUTTON_COUNT; i++) {
        CommandButtons[i].Zap();
        Add_A_Button(CommandButtons[i]);
    }
    Add_A_Button(CommandBarOpenThumb);
}

// game.exe 0x006A0C50
void TabClass::Init_IO(void)
{
    SidebarClass::Init_IO();
    if (ScenarioInit || !UI_Art_Loaded())
        return;
    Init_Command_Bar();
}

// The command bar's part of Init_IO (0x006A0C50): the buttons and the
// two thumbs with the current shapes and SidebarDrawer. Port: also after
// a load (Saveload.cpp), whose scenario re-read (Init_Side_Art ->
// Init_For_House) replaced the drawer and the shapes the buttons held.
void TabClass::Init_Command_Bar(void)
{
    Layout_Command_Buttons();
    CommandBarOpenThumb.ID = 0xF0;
    CommandBarOpenThumb.Drawer = SidebarDrawer;
    CommandBarOpenThumb.IsOn = false;
    CommandBarOpenThumb.ToggleType = 0;
    CommandBarOpenThumb.Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE;
    CommandBarOpenThumb.Set_Position(UILeftEndCapOpenRect->X, UILeftEndCapOpenRect->Y);
    CommandBarOpenThumb.Set_Shape(UILeftEndCap);
    CommandBarClosedThumb.ID = 0xF1;
    CommandBarClosedThumb.Drawer = SidebarDrawer;
    CommandBarClosedThumb.IsOn = false;
    CommandBarClosedThumb.ToggleType = 0;
    CommandBarClosedThumb.Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE;
    CommandBarClosedThumb.Set_Position(UILeftEndCapClosedRect->X, UILeftEndCapClosedRect->Y);
    CommandBarClosedThumb.Set_Shape(UILeftEndCap);
}

// game.exe 0x006A0B30
void TabClass::Free_Side_Art(void)
{
    SidebarClass::Free_Side_Art();
    for (int i = 0; i < COMMAND_BUTTON_COUNT; i++) {
        if (CommandButtonAllocated[i]) {
            operator delete(CommandButtonShapes[i]);
            CommandButtonAllocated[i] = false;
        }
        CommandButtonShapes[i] = 0;
    }
}

// game.exe 0x006A0B70
void TabClass::Init_For_House(void)
{
    SidebarClass::Init_For_House();
    for (int i = 0; i < COMMAND_BUTTON_COUNT; i++) {
        char name[0x100];
        sprintf(name, "Button%02d.SHP", i);
        CommandButtonShapes[i] =
            (SHPStruct *)Load_Whole_File_Ex(name, &CommandButtonAllocated[i]);
    }
    if (CommandButtonShapes[0] != 0) {
        CommandButtonWidth = SHP_Get_Width(CommandButtonShapes[0]);
        CommandButtonHeight = SHP_Get_Height(CommandButtonShapes[0]);
    }
    if (UIRightEndCapRect != 0 && UIButtonBackgroundRect != 0 && UICommandBarRect != 0) {
        CommandBarEndX = UIRightEndCapRect->X - CommandButtonCount * UIButtonBackgroundRect->Width;
        CommandButtonGap = UIButtonBackgroundRect->Width - CommandButtonWidth;
        CommandButtonY = UICommandBarRect->Y;
        CommandButtonStep = CommandButtonGap + CommandButtonWidth;
    }
    CreditDisplay.Current = 0;
}

// game.exe 0x006A0DA0 (the tool tips are not ported)
bool TabClass::Activate(int control)
{
    bool changed = SidebarClass::Activate(control);
    if (!changed)
        return false;
    if (IsActive) {
        if (!IsBarOpen)
            Add_A_Button(CommandBarClosedThumb);
        else
            Add_Command_Buttons();
    } else if (IsBarOpen) {
        for (int i = 0; i < COMMAND_BUTTON_COUNT; i++)
            Remove_A_Button(CommandButtons[i]);
        Remove_A_Button(CommandBarOpenThumb);
    } else {
        Remove_A_Button(CommandBarClosedThumb);
    }
    Flag_To_Redraw(true);
    return true;
}

// game.exe 0x006A12D0
void TabClass::Draw_It(bool complete)
{
    bool bar = complete || IsToRedrawBar;
    for (int type = 0; !bar && type < COMMAND_BUTTON_COUNT; type++) {
        ShapeButtonClass *button = Button_Of_Type(type);
        if (button != 0 && button->IsDrawn)
            bar = true;
    }
    if (bar) {
        BarSurfaceCount = 0;
    } else {
        // The exe also redraws the bar while the mouse moves over it
        // (0x00ABE348 the last position, 0x00ABE480 inside; the cursor is
        // drawn into the surface): not ported.
        bar = true;
        for (int i = 0; i < BarSurfaceCount; i++)
            if (BarSurfaces[i] == TempSurface)
                bar = false;
    }

    if (!ScenarioInit) {
        Point2D point = {0, 0};
        if (UICredits != 0)
            CC_Draw_Shape(SidebarSurface, SidebarDrawer, UICredits, 0, point,
                          SidebarSurface->Get_Rect(), 0);
        SidebarNeedsBlit = true;
        CreditDisplay.Draw(true);
        if (bar && UICommandBarRect != 0) {
            Rect full = TempSurface->Get_Rect();
            Rect window = Make_Rect(full.X, full.Y, UICommandBarRect->Width, full.Height);
            point.X = UICommandBarRect->X;
            point.Y = UICommandBarRect->Y;
            if (UILeftSpacer != 0)
                CC_Draw_Shape(TempSurface, SidebarDrawer, UILeftSpacer, 0, point, window, 0);
            Rect const *cap = IsBarOpen ? UILeftEndCapOpenRect : UILeftEndCapClosedRect;
            point.X = cap->X;
            point.Y = cap->Y;
            if (UILeftEndCap != 0)
                CC_Draw_Shape(TempSurface, SidebarDrawer, UILeftEndCap, 0, point, full, 0);
            if (IsBarOpen) {
                point.X = UIButtonBackgroundRect->X;
                point.Y = UICommandBarRect->Y;
                for (int i = 0; i < UIButtonSlotCount && UIButtonBackground != 0; i++) {
                    CC_Draw_Shape(TempSurface, SidebarDrawer, UIButtonBackground, 0, point, full, 0);
                    point.X += UIButtonBackgroundRect->Width;
                }
                for (int type = 0; type < COMMAND_BUTTON_COUNT; type++) {
                    ShapeButtonClass *button = Button_Of_Type(type);
                    if (button != 0 && button->Shape != 0) {
                        button->Draw_Me(true);
                        button->IsDrawn = false;
                    }
                }
            }
            point.X = UIRightEndCapRect->X;
            point.Y = UIRightEndCapRect->Y;
            if (UIRightEndCap != 0)
                CC_Draw_Shape(TempSurface, SidebarDrawer, UIRightEndCap, 0, point, full, 0);
            (IsBarOpen ? CommandBarOpenThumb : CommandBarClosedThumb).Draw_Me(true);
            IsBarDrawn = true;
            IsToRedrawBar = false;
            if (BarSurfaceCount < 4)
                BarSurfaceCount++;
            for (int i = BarSurfaceCount - 1; i > 0; i--)
                BarSurfaces[i] = BarSurfaces[i - 1];
            BarSurfaces[0] = TempSurface;
        } else {
            IsBarDrawn = false;
        }
    }
    SidebarClass::Draw_It(complete);
}

// game.exe 0x006A0F30 (partial, see Tab.h)
void TabClass::AI(unsigned &input, Point2D const &mouse)
{
    static bool logged = false;
    if (!logged) {
        RA2Log("unported: TabClass::AI's tab timer, mouse and sidebar keys (0x006A0F30)");
        logged = true;
    }
    CreditDisplay.AI(false);
    SidebarClass::AI(input, mouse);
}
