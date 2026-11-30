// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SidebarClass of game.exe 1.006 (Sidebar.h), Sidebar.CPP.

#include "Sidebar.h"

#include "Convert.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Mixfile.h"
#include "Mouse.h"
#include "Options.h"
#include "Shape.h"
#include "Theater.h"
#include "UICmnds.h"

#include <stdio.h>

// The screen globals of the sidebar (Radar.h).
Rect SidebarRect = {0, 0, 0, 0};      // 0x00839620
ConvertClass *SidebarDrawer = 0;      // 0x008323CC
bool SidebarNeedsBlit = false;        // 0x00ABCD84
int StripHeight = 0;                  // 0x00ABCD70

ShapeButtonClass SidebarSellButton;                                 // 0x00AB96B8
ShapeButtonClass SidebarRepairButton;                               // 0x00ABCC58
ShapeButtonClass SidebarTabButtons[SidebarClass::TAB_COUNT];        // 0x00AB9508
ShapeButtonClass SidebarScrollDownButton;                           // 0x00ABCBE8
ShapeButtonClass SidebarScrollUpButton;                             // 0x00ABCCC0
GadgetClass SidebarGadget(0, 0, 1, 1, GadgetClass::LEFTUP, false);  // 0x00AB9718 (0x0067B4B0)
SidebarClass::SelectClass SidebarSelect[SidebarClass::STRIP_COUNT * SidebarClass::SELECT_PER_STRIP];
SHPStruct *DarkenShape = 0;  // 0x00AB9480
SHPStruct *ClockShape = 0;   // 0x00ABCD3C

namespace {

// The layout (0x0067B910, Init_IO, Reposition_Buttons); screen
// coordinates unless noted.
int RepairX = 0;       // 0x00ABCD48
int RepairY = 0;       // 0x00ABCD4C 0xA6 Allied, 0xA5 Soviet (sidebar surface y)
int SellOffset = 0;    // 0x00ABCD50 sell X - repair X
int TabX = 0;          // 0x00ABCD54
int TabY = 0;          // 0x00ABCD58 0xC5
int TabStep = 0;       // 0x00ABCD5C
int StripX = 0;        // 0x00ABCD60
int StripY = 0;        // 0x00ABCD64 0xE3
int CameoStepX = 0;    // 0x00ABCD68
int CameoStepY = 0;    // 0x00ABCD6C 0x32
int ScrollX = 0;       // 0x00ABCD74
int ScrollY = 0;       // 0x00ABCD78
int ScrollStep = 0;    // 0x00ABCD7C
int ScrollHeight = 0;  // 0x00ABCD80 0x32

// The side's frame art and its "allocated" flags (0x00ABCD40..47).
SHPStruct *Side1Shape = 0;    // 0x00ABCD20 SIDE1.SHP
SHPStruct *Side2Shape = 0;    // 0x00ABCD24 SIDE2.SHP (one cameo row)
SHPStruct *Side3Shape = 0;    // 0x00ABCD28 SIDE3.SHP
SHPStruct *AddonShape = 0;    // 0x00ABCD2C ADDON.SHP
SHPStruct *AnimShape1 = 0;    // 0x00ABCD30 (an animation over the strip; loaded elsewhere)
SHPStruct *AnimShape2 = 0;    // 0x00ABCD34
SHPStruct *AnimShape3 = 0;    // 0x00ABCD38
bool ArtAllocated[8];

ShapeButtonClass &Tab_Button(int i)
{
    return SidebarTabButtons[i];
}

// The sidebar buttons' common set-up of Init_IO.
void Init_Sidebar_Button(ShapeButtonClass &button, unsigned id)
{
    button.Drawer = SidebarDrawer;
    button.IsSticky = true;
    button.ID = id;
    button.DrawX = -0x1E0;  // the exe's value; Reposition_Buttons sets -SidebarRect.X
    button.DrawY = 0;
    button.IsOnSidebar = true;
    button.IsOn = false;
    button.ToggleType = 1;
    button.IsReflectingState = true;
}

// A shape of the side's art, freed when the loader allocated it.
void Free_Art(SHPStruct *&shape, bool &allocated)
{
    if (allocated) {
        operator delete(shape);
        allocated = false;
    }
}

void Load_Button_Shape(ShapeButtonClass &button, char const *name)
{
    bool allocated = false;
    SHPStruct const *shape = (SHPStruct const *)Load_Whole_File_Ex(name, &allocated);
    button.Set_Shape(shape);
    button.Set_Loaded(allocated);
}

} // namespace

// game.exe 0x0067B660 (one element of the static array)
SidebarClass::SelectClass::SelectClass(void)
    : ControlClass(0, 0, 0, 0x3C, 0x30, LEFTPRESS | LEFTUP | RIGHTPRESS, false), Strip(0), Index(0)
{
}

// game.exe 0x0067E660 (the progress and flash timers start at Frame; the
// port keeps them at 0 until the factory code exists)
SidebarClass::StripClass::StripClass(void)
    : IsActive(false), X(0), Y(0), ID(0), IsToRedraw(true), IsBuilding(false),
      IsScrollingDown(false), IsScrolling(false), Flasher(-1), TopIndex(0), Scroller(0), Slid(0),
      BuildableCount(0)
{
    Area = Make_Rect(0, 0, 0, 0);
    for (int i = 0; i < MAX_BUILDABLES; i++) {
        Buildables[i].BuildableID = 0;
        Buildables[i].BuildableType = 0;
        Buildables[i].BuildCat = 0;
        Buildables[i].Factory = 0;
        Buildables[i].Progress = 0;
        Buildables[i].State = 0;
        Buildables[i].FlashUntil = 0;
    }
}

// game.exe 0x0067E770
void SidebarClass::StripClass::Init_Clear(void)
{
    IsScrollingDown = false;
    IsScrolling = false;
    IsBuilding = false;
    Flasher = -1;
    TopIndex = 0;
    Slid = 0;
    BuildableCount = 0;
    for (int i = 0; i < MAX_BUILDABLES; i++) {
        Buildables[i].BuildableID = 0;
        Buildables[i].BuildableType = 0;
        Buildables[i].BuildCat = 0;
        Buildables[i].Factory = 0;
        Buildables[i].Progress = 0;
        Buildables[i].State = 0;
        Buildables[i].FlashUntil = 0;
    }
}

// game.exe 0x0067E7E0
void SidebarClass::StripClass::Init_IO(int id)
{
    ID = id;
    int rows = Max_Visible_Rows();
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < 2; col++) {
            int index = row * 2 + col;
            SelectClass &select = SidebarSelect[ID * SELECT_PER_STRIP + index];
            select.ID = 0xCA;
            select.X = Map.Column[ID].X + CameoStepX * col;
            select.Y = Map.Column[ID].Y + 1 + CameoStepY * row;
            select.Width = 0x3C;
            select.Height = 0x30;
            select.Strip = this;
            select.Index = index;
        }
    }
}

// game.exe 0x0067F800 (partial): for every visible slot the cameo, its
// clock, darkening and texts. The slots past BuildableCount draw nothing
// except the hover frame of 0x00AB9774, so an empty strip draws nothing;
// the cameos themselves need the techno types and houses (not ported).
void SidebarClass::StripClass::Draw_It(bool complete)
{
    if (!IsActive || (!IsToRedraw && !complete))
        return;
    IsToRedraw = false;
    SidebarNeedsBlit = true;
    if (BuildableCount > 0)
        Draw_Cameos(this, complete);  // m5.4
}

// game.exe 0x0067B700
SidebarClass::SidebarClass(void)
    : ShapeFrame(0), ShapeDirection(0), ActiveStrip(0), field_4EDC(0), field_4EE0(false),
      IsActive(false), IsToRedraw(true), IsToFullRedraw(false), IsToBlitTop(false),
      IsPowerLow(false), field_4EE6(false)
{
}

int SidebarClass::Max_Visible_Rows(void)
{
    return (SidebarRect.Height - (Is_Allied() ? 0x1A : 0x12) - StripY - 7 + SidebarRect.Y) / 0x32;
}

// game.exe 0x0067B910
void SidebarClass::Set_Layout(void)
{
    SidebarRect.Width = SidebarWidth;
    SidebarRect.Y = 0x9E;
    SidebarRect.Height = 32 + TacticalRect.Height - 0x9E + TacticalRect.Y;
    if (!Is_Allied()) {
        RepairY = 0xA5;
        SellOffset = 0x34;
        TabStep = 0x20;
        CameoStepX = 0x40;
    } else {
        RepairY = 0xA6;
        SellOffset = 0x40;
        TabStep = 0x1D;
        CameoStepX = 0x3F;
    }
    StripY = 0xE3;
    TabY = 0xC5;
    CameoStepY = 0x32;
    StripHeight = ((SidebarRect.Height - (Is_Allied() ? 0x1A : 0x12) - 0x4C) / 0x32) * 0x32;
    ScrollStep = Is_Allied() ? 0x2E : 0x2D;
    ScrollY = StripHeight + 0xEA;
    ScrollHeight = 0x32;
}

// game.exe 0x0067B890
void SidebarClass::One_Time(void)
{
    PowerClass::One_Time();
    // The exe retrieves the shape four times.
    for (int i = 0; i < 4; i++)
        DarkenShape = (SHPStruct *)MixFileClass::Retrieve("DARKEN.SHP");
}

// game.exe 0x0067B8B0
void SidebarClass::Init_Clear(void)
{
    PowerClass::Init_Clear();
    IsToRedraw = true;
    field_4EE6 = false;
    IsPowerLow = false;
    for (int i = 0; i < STRIP_COUNT; i++)
        Column[i].Init_Clear();
    ShapeFrame = 0;
    ShapeDirection = 0;
    Activate(0);
}

// game.exe 0x0067BAD0
void SidebarClass::Init_IO(void)
{
    PowerClass::Init_IO();
    Set_Layout();
    SidebarRect.X = Options.SidebarOnRight ? TacticalRect.X + TacticalRect.Width : 0;
    StripX = SidebarRect.X + 0x16;
    if (!Is_Allied()) {
        RepairX = SidebarRect.X + 0x21;
        TabX = SidebarRect.X + 0x14;
    } else {
        RepairX = SidebarRect.X + 0x14;
        TabX = SidebarRect.X + 0x1A;
    }
    ScrollX = SidebarRect.X + 0x27;
    if (ScenarioInit)
        return;

    Init_Sidebar_Button(SidebarRepairButton, 0x65);
    SidebarRepairButton.Y = RepairY;
    SidebarRepairButton.X = RepairX;
    SidebarRepairButton.Stop_Flashing();
    Init_Sidebar_Button(SidebarSellButton, 0x66);
    SidebarSellButton.X = SellOffset + SidebarRepairButton.X;
    SidebarSellButton.Y = SidebarRepairButton.Y;
    SidebarSellButton.Stop_Flashing();
    for (int i = 0; i < TAB_COUNT; i++) {
        ShapeButtonClass &tab = Tab_Button(i);
        tab.IsSticky = true;
        tab.ID = 0xCB + i;
        tab.X = TabX + TabStep * i;
        tab.Y = TabY;
        tab.DrawX = -0x1E0;
        tab.DrawY = 0;
        tab.IsOnSidebar = true;
        tab.Drawer = SidebarDrawer;
        tab.IsOn = false;
        tab.ToggleType = 2;
        tab.IsReflectingState = true;
        tab.Disable();
        tab.Stop_Flashing();
    }
    SidebarScrollDownButton.Drawer = SidebarDrawer;
    SidebarScrollDownButton.IsSticky = true;
    SidebarScrollDownButton.ID = 0xC9;
    SidebarScrollDownButton.IsOnSidebar = true;
    SidebarScrollDownButton.Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE
                                    | GadgetClass::RIGHTPRESS | GadgetClass::RIGHTRELEASE;
    SidebarScrollDownButton.Stop_Flashing();
    SidebarScrollUpButton.IsSticky = true;
    SidebarScrollUpButton.ID = 200;
    SidebarScrollUpButton.IsOnSidebar = true;
    SidebarScrollUpButton.Drawer = SidebarDrawer;
    SidebarScrollUpButton.Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE
                                    | GadgetClass::RIGHTPRESS | GadgetClass::RIGHTRELEASE;
    SidebarScrollUpButton.Stop_Flashing();
    for (int i = 0; i < STRIP_COUNT; i++) {
        Column[i].X = StripX;
        Column[i].Y = StripY;
        Column[i].Area = Make_Rect(0, 0, 0x3C, StripHeight);
        Column[i].Init_IO(i);
    }
    Reposition_Buttons();
    if (IsActive) {
        Activate(0);
        Activate(1);
    }
}

// game.exe 0x006819A0
void SidebarClass::Reposition_Buttons(void)
{
    PowerClass::Reposition_Buttons();
    SidebarRect.X = Options.SidebarOnRight ? TacticalRect.Width + TacticalRect.X : 0;
    StripX = SidebarRect.X + 0x16;
    if (!Is_Allied()) {
        RepairX = SidebarRect.X + 0x21;
        TabX = SidebarRect.X + 0x14;
    } else {
        RepairX = SidebarRect.X + 0x14;
        TabX = SidebarRect.X + 0x1A;
    }
    ScrollX = SidebarRect.X + 0x27;
    if (Side1Shape == 0) {
        // The fallback art of the editor build.
        Side1Shape = (SHPStruct *)MixFileClass::Retrieve("SIDEGDI1.SHP");
        Side2Shape = (SHPStruct *)MixFileClass::Retrieve("SIDEGDI2.SHP");
        Side3Shape = (SHPStruct *)MixFileClass::Retrieve("SIDEGDI3.SHP");
    }
    // The exe places the gadget twice; the second position counts.
    SidebarGadget.Set_Position(SidebarRect.X + 0x10, TacticalRect.Y);
    SidebarGadget.Flag_To_Redraw();
    int top = MapY + MaxHeight;
    SidebarGadget.Set_Position(Options.SidebarOnRight ? TacticalRect.Width + TacticalRect.X : 0, top);
    int height = SidebarSurface->Get_Height() - top;
    SidebarGadget.Set_Size(SidebarSurface->Get_Width(), height);

    SidebarRepairButton.Set_Position(RepairX, RepairY);
    SidebarRepairButton.Flag_To_Redraw();
    SidebarRepairButton.DrawX = -SidebarRect.X;
    SidebarSellButton.Set_Position(SellOffset + SidebarRepairButton.X, SidebarRepairButton.Y);
    SidebarSellButton.Flag_To_Redraw();
    SidebarSellButton.DrawX = -SidebarRect.X;
    for (int i = 0; i < TAB_COUNT; i++) {
        ShapeButtonClass &tab = Tab_Button(i);
        tab.Set_Position(TabStep * i + TabX, TabY);
        tab.Flag_To_Redraw();
        tab.DrawX = -SidebarRect.X;
    }
    SidebarScrollDownButton.Set_Position(ScrollX, ScrollY);
    SidebarScrollDownButton.Flag_To_Redraw();
    SidebarScrollDownButton.DrawX = -SidebarRect.X;
    SidebarScrollUpButton.Set_Position(ScrollStep + ScrollX, ScrollY);
    SidebarScrollUpButton.Flag_To_Redraw();
    SidebarScrollUpButton.DrawX = -SidebarRect.X;

    int rows = Max_Visible_Rows();
    for (int strip = 0; strip < STRIP_COUNT; strip++) {
        SelectClass *select = &SidebarSelect[strip * SELECT_PER_STRIP];
        for (int row = 0; row < rows; row++) {
            for (int col = 0; col < 2; col++) {
                select->Set_Position(CameoStepX * col + StripX, CameoStepY * row + 1 + StripY);
                select->Flag_To_Redraw();
                select++;
            }
        }
    }
    // The tool tips of the tabs (0xCB..), the cameos (1000..), sell
    // (TXT_SELL_MODE), repair (TXT_REPAIR_MODE) and the scroll buttons:
    // ToolTipManager is not ported.
}

// game.exe 0x0067BFC0
void SidebarClass::Free_Side_Art(void)
{
    PowerClass::Free_Side_Art();
    Free_Art(Side1Shape, ArtAllocated[0]);
    Free_Art(Side2Shape, ArtAllocated[1]);
    Free_Art(Side3Shape, ArtAllocated[2]);
    Free_Art(AddonShape, ArtAllocated[3]);
    Free_Art(AnimShape1, ArtAllocated[4]);
    Free_Art(AnimShape2, ArtAllocated[5]);
    Free_Art(AnimShape3, ArtAllocated[6]);
    Free_Art(ClockShape, ArtAllocated[7]);
    SidebarSellButton.Clear_Shape();
    SidebarRepairButton.Clear_Shape();
    for (int i = 0; i < TAB_COUNT; i++)
        Tab_Button(i).Clear_Shape();
    SidebarScrollDownButton.Clear_Shape();
    SidebarScrollUpButton.Clear_Shape();
}

// game.exe 0x0067BD90
void SidebarClass::Init_For_House(void)
{
    PowerClass::Init_For_House();
    // The sidebar convert: SIDEBAR.PAL on the primary surface.
    unsigned char palette[0x300];
    unsigned char const *source = UI_Sidebar_Palette();
    for (int i = 0; i < 0x300; i++)
        palette[i] = source != 0 ? source[i] : 0;
    delete SidebarDrawer;
    SidebarDrawer = new ConvertClass(palette, palette, PrimarySurface, 1, false);

    ClockShape = (SHPStruct *)Load_Whole_File_Ex("GCLOCK2.SHP", &ArtAllocated[7]);
    Load_Button_Shape(SidebarSellButton, "SELL.SHP");
    SidebarSellButton.Drawer = SidebarDrawer;
    Load_Button_Shape(SidebarRepairButton, "REPAIR.SHP");
    SidebarRepairButton.Drawer = SidebarDrawer;
    for (int i = 0; i < TAB_COUNT; i++) {
        char name[0x100];
        sprintf(name, "TAB%02d.SHP", i);
        Load_Button_Shape(Tab_Button(i), name);
        Tab_Button(i).Drawer = SidebarDrawer;
    }
    Load_Button_Shape(SidebarScrollDownButton, "R-DN.SHP");
    SidebarScrollDownButton.Drawer = SidebarDrawer;
    Load_Button_Shape(SidebarScrollUpButton, "R-UP.SHP");
    SidebarScrollUpButton.Drawer = SidebarDrawer;
    Side1Shape = (SHPStruct *)Load_Whole_File_Ex("SIDE1.SHP", &ArtAllocated[0]);
    Side2Shape = (SHPStruct *)Load_Whole_File_Ex("SIDE2.SHP", &ArtAllocated[1]);
    Side3Shape = (SHPStruct *)Load_Whole_File_Ex("SIDE3.SHP", &ArtAllocated[2]);
    AddonShape = (SHPStruct *)Load_Whole_File_Ex("ADDON.SHP", &ArtAllocated[3]);
}

// game.exe 0x0067E210
bool SidebarClass::Activate(int control)
{
    bool old = IsActive;
    // A multiplayer game in progress with the sidebar locked (0x00A3F600
    // bit 2, a session other than 0 and 5) keeps the state: not ported.
    if (control == -1)
        IsActive = !old;
    else
        IsActive = control == 1;
    if (IsActive == old)
        return false;

    Activate_Buttons(IsActive);
    int rows = Max_Visible_Rows();
    StripClass &strip = Column[ActiveStrip];
    if (!IsActive) {
        // 0x005A09E0: the mouse's sell/repair mode reset (not ported).
        Remove_A_Button(SidebarSellButton);
        Remove_A_Button(SidebarRepairButton);
        Remove_A_Button(SidebarGadget);
        for (int i = 0; i < TAB_COUNT; i++)
            Remove_A_Button(Tab_Button(i));
        Remove_A_Button(SidebarScrollDownButton);
        Remove_A_Button(SidebarScrollUpButton);
        for (int i = 0; i < rows * 2; i++)
            Remove_A_Button(SidebarSelect[strip.ID * SELECT_PER_STRIP + i]);
        Remove_A_Button(RadarGadget);
    } else {
        Reposition_Buttons();
        IsToRedraw = true;
        SidebarSellButton.Zap();
        Add_A_Button(SidebarSellButton);
        SidebarRepairButton.Zap();
        Add_A_Button(SidebarRepairButton);
        for (int i = 0; i < TAB_COUNT; i++) {
            Tab_Button(i).Zap();
            Tab_Button(i).IsPressed = false;
            Add_A_Button(Tab_Button(i));
        }
        SidebarScrollDownButton.Zap();
        GScreenClass::Add_A_Button(SidebarScrollDownButton);
        SidebarScrollUpButton.Zap();
        GScreenClass::Add_A_Button(SidebarScrollUpButton);
        SidebarGadget.Zap();
        Add_A_Button(SidebarGadget);
        RadarGadget.Zap();
        Add_A_Button(RadarGadget);
        for (int i = 0; i < STRIP_COUNT; i++) {
            Column[i].TopIndex = 0;
            if (Column[i].BuildableCount > 0)
                Tab_Button(i).Enable();
        }
        Tab_Button(ActiveStrip).Turn_On();
        strip.IsActive = true;
        for (int i = 0; i < rows * 2; i++) {
            SidebarSelect[strip.ID * SELECT_PER_STRIP + i].Zap();
            GScreenClass::Add_A_Button(SidebarSelect[strip.ID * SELECT_PER_STRIP + i]);
        }
        IsToFullRedraw = true;
        if (rows * 2 < strip.BuildableCount) {
            if (!SidebarScrollDownButton.Is_Enabled())
                SidebarScrollDownButton.Enable();
            if (!SidebarScrollUpButton.Is_Enabled())
                SidebarScrollUpButton.Enable();
        } else {
            if (SidebarScrollDownButton.Is_Enabled())
                SidebarScrollDownButton.Disable();
            if (SidebarScrollUpButton.Is_Enabled())
                SidebarScrollUpButton.Disable();
        }
    }
    Flag_To_Redraw(true);
    return true;
}

// game.exe 0x0067CF80
void SidebarClass::Draw_It(bool complete)
{
    DSurface *oldtemp = TempSurface;
    TempSurface = SidebarSurface;
    Rect window = Make_Rect(0, 0, SidebarSurface->Get_Width(), SidebarSurface->Get_Height());
    bool full = false;
    bool redraw = complete || IsToRedraw || IsToFullRedraw;
    if (IsActive && redraw && !ScenarioInit) {
        if (IsToFullRedraw) {
            full = true;
            Point2D point;
            point.X = 0;
            point.Y = SidebarRect.Y;
            if (Side1Shape != 0)
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, Side1Shape, 0, point, window,
                              SHAPE_0x400);
            point.Y = StripY;
            int rows = Max_Visible_Rows();
            for (int i = 0; i < rows && Side2Shape != 0; i++) {
                point.X = 0;
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, Side2Shape, 0, point, window,
                              SHAPE_0x400);
                point.Y += SHP_Get_Height(Side2Shape);
            }
            point.X = 0;
            if (Side3Shape != 0) {
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, Side3Shape, 0, point, window,
                              SHAPE_0x400);
                point.Y += SHP_Get_Height(Side3Shape);
            }
            point.X = 0;
            if (AddonShape != 0)
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, AddonShape, 0, point, window,
                              SHAPE_0x400);
        }
        SidebarRepairButton.Draw_Me(full);
        SidebarSellButton.Draw_Me(full);
        for (int i = 0; i < TAB_COUNT; i++)
            Tab_Button(i).Draw_Me(true);
        SidebarScrollUpButton.Draw_Me(full);
        SidebarScrollDownButton.Draw_Me(full);
        if (ShapeDirection != 0) {
            Point2D point;
            point.X = 0;
            point.Y = StripY;
            SHPStruct const *shapes[3] = {AnimShape1, AnimShape2, AnimShape3};
            for (int i = 0; i < 3; i++)
                if (shapes[i] != 0)
                    CC_Draw_Shape(SidebarSurface, SidebarDrawer, shapes[i], ShapeFrame, point,
                                  window, SHAPE_0x400);
        }
        SidebarNeedsBlit = true;
    }
    Column[ActiveStrip].Draw_It(IsToFullRedraw);
    PowerClass::Draw_It(redraw || full);

    // A button that drew itself (through the button list) needs a blit.
    if (SidebarSellButton.IsDrawn) {
        SidebarNeedsBlit = true;
        SidebarSellButton.IsDrawn = false;
    }
    if (SidebarRepairButton.IsDrawn) {
        SidebarNeedsBlit = true;
        SidebarRepairButton.IsDrawn = false;
    }
    for (int i = 0; i < TAB_COUNT; i++) {
        if (Tab_Button(i).IsDrawn) {
            SidebarNeedsBlit = true;
            Tab_Button(i).IsDrawn = false;
        }
    }
    if (SidebarScrollDownButton.IsDrawn) {
        SidebarScrollDownButton.IsDrawn = false;
        SidebarNeedsBlit = true;
    }
    if (SidebarScrollUpButton.IsDrawn) {
        SidebarScrollUpButton.IsDrawn = false;
        SidebarNeedsBlit = true;
    }
    // 0x008399B0: the tool tip manager's draw (not ported).
    Blit_Sidebar(SidebarNeedsBlit || IsToFullRedraw);
    IsToRedraw = false;
    IsToFullRedraw = false;
    TempSurface = oldtemp;
}

// game.exe 0x0067D420 (partial): the exe copies the sidebar surface to
// the primary right of the tactical view (the window's client origin
// added; only the top 16 lines when just the credits changed, +0x4EE4)
// with the mouse hidden over the area. The port copies the whole surface.
void SidebarClass::Blit_Sidebar(bool forced)
{
    if (!IsActive || !GameInFocus || PrimarySurface == 0 || SidebarSurface == 0) {
        SidebarNeedsBlit = false;
        return;
    }
    if (!SidebarNeedsBlit && !forced) {
        SidebarNeedsBlit = false;
        return;
    }
    int x = Options.SidebarOnRight ? TacticalRect.Width : 0;
    Rect from = SidebarSurface->Get_Rect();
    Rect to = Make_Rect(x, 0, from.Width, from.Height);
    PrimarySurface->Copy_From(to, *SidebarSurface, from, false, true);
    IsToBlitTop = false;
    SidebarNeedsBlit = false;
}
