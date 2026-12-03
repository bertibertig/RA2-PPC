// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SidebarClass of game.exe 1.006 (Sidebar.h), Sidebar.CPP.

#include "Sidebar.h"

#include <new>
#include "Wwmous.h"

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
#include "Super.h"  // m5.9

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

// m5.4: the cameos of a strip (Sidebar.cpp "m5.4").
void Draw_Cameos(SidebarClass::StripClass *strip, bool complete);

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
    // Port: a second call (a load re-reads the scenario, Saveload.cpp)
    // rebuilds the convert in place, so the buttons that hold it (radar,
    // command bar, sidebar; their Init_IO does not run again after a
    // load) keep a valid drawer. The exe deletes and allocates anew.
    if (SidebarDrawer != 0) {
        SidebarDrawer->~ConvertClass();
        new (SidebarDrawer) ConvertClass(palette, palette, PrimarySurface, 1, false);
    } else {
        SidebarDrawer = new ConvertClass(palette, palette, PrimarySurface, 1, false);
    }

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
    // 0x0067D581: the pointer goes into the sidebar surface for the copy
    // (Draw_Mouse with the sidebar's offset), so the copy does not wipe it
    // off the screen. Port: it is taken out again right after the copy,
    // as DoBlit does for the tactical view; the exe leaves it in.
    if (WWMouse != 0)
        WWMouse->Draw_Mouse(SidebarSurface, true);
    PrimarySurface->Copy_From(to, *SidebarSurface, from, false, true);
    if (WWMouse != 0)
        WWMouse->Erase_Mouse(SidebarSurface, true);
    IsToBlitTop = false;
    SidebarNeedsBlit = false;
}

// ---------------------------------------------------------------------
// m5.4 production (Sidebar.h "m5.4"; docs/findings.md "Production,
// buildings and economy (m5.4)").

#include <wchar.h>

#include "Building.h"
#include "Economy.h"  // m5.8: EVA_Speak
#include "Scenario.h"  // m6.2: ScenarioLoading
#include "Dialog.h"
#include "Factory.h"
#include "House.h"
#include "Hdata.h"
#include "Ownrdraw.h"
#include "ra2_platform.h"
#include "Production.h"
#include "Stringtable.h"
#include "Type.h"
#include "Vocclass.h"  // m6.3
#include "Persist.h"   // Phase 7
#include "Widestr.h"

namespace {

// 0x008323B0 (CameoDrawer, inferred name): CAMEO.PAL over the theater
// palette, 53 shades (Init_Game 0x005116A0 at 0x00511CB7; the port makes
// it on first use).
ConvertClass *Cameo_Convert(void)
{
    static ConvertClass *convert = 0;
    if (convert == 0) {
        unsigned char palette[768];
        unsigned char const *data = (unsigned char const *)MixFileClass::Retrieve("CAMEO.PAL");
        for (int i = 0; i < 768; i++)
            palette[i] = data != 0 ? (unsigned char)(data[i] << 2) : 0;
        convert = new ConvertClass(palette, TheaterPalette, PrimarySurface, 0x35, false);
    }
    return convert;
}

// The heap index and RTTI of a cameo's type (type RTTIs).
TechnoTypeClass *Cameo_Type(SidebarClass::StripClass::BuildType const &b)
{
    return Techno_Type_Of(b.BuildableType, b.BuildableID);
}

// game.exe 0x0067EA20: true when `a` goes before (or with) `b`.
bool Cameo_Before(SidebarClass::StripClass::BuildType const &a,
                  SidebarClass::StripClass::BuildType const &b)
{
    bool sa = a.BuildableType == RTTI_SPECIAL;
    bool sb = b.BuildableType == RTTI_SPECIAL;
    if (sa != sb)
        return sa;
    if (sa)
        return a.BuildableID <= b.BuildableID;
    TechnoTypeClass const *ta = Cameo_Type(a);
    TechnoTypeClass const *tb = Cameo_Type(b);
    if (ta == 0 || tb == 0)
        return true;
    int side = PlayerPtr != 0 && PlayerPtr->Type != 0 ? PlayerPtr->Type->Side : -1;
    bool own_a = ta->AIBasePlanningSide == side;
    bool own_b = tb->AIBasePlanningSide == side;
    if (own_a != own_b)
        return own_a;
    // Ground before air before naval.
    int ka = ta->Naval ? 2 : (ta->ConsideredAircraft || a.BuildableType == RTTI_AIRCRAFTTYPE ? 1 : 0);
    int kb = tb->Naval ? 2 : (tb->ConsideredAircraft || b.BuildableType == RTTI_AIRCRAFTTYPE ? 1 : 0);
    if (ka != kb)
        return ka < kb;
    if (ta->TechLevel != tb->TechLevel)
        return ta->TechLevel < tb->TechLevel;
    int ca = Type_Cost_Of(ta, PlayerPtr);
    int cb = Type_Cost_Of(tb, PlayerPtr);
    if (ca != cb)
        return ca < cb;
    return wcscmp(ta->UINameText, tb->UINameText) <= 0;
}

// The text box behind the cameo texts (0x00497360 margins 2, 1; then
// 0x005FEB60 black at 0xAF) and the text.
void Cameo_Text(wchar_t const *text, int x, int y, TextPrintType flags)
{
    Point2D point = {x, y};
    Rect box = Text_Rect(text, point, flags, 2, 1);
    OwnerDraw::Shade_Rect(box, SidebarSurface, 0, 0xAF);
    Fancy_Text_Print_Wide(text, SidebarSurface, SidebarSurface->Get_Rect(), point, UI_Text_Pixel(),
                          0, flags);
}

// m5.9: game.exe 0x0067F800's special branch (rtti 0x1F): the super's
// SidebarImage, the clock (Anim_Stage + 1) while it charges, the label
// (0x0069D770).
void Draw_Special_Cameo(int index, int x, int y, Rect const &window)
{
    if (PlayerPtr == 0 || index < 0 || index >= PlayerPtr->SuperList.Count())
        return;
    SuperClass const *super = PlayerPtr->SuperList[index];
    Point2D point = {x, y};
    if (super->Type->SidebarImage != 0)
        CC_Draw_Shape(SidebarSurface, Cameo_Convert(), super->Type->SidebarImage, 0, point, window,
                      SHAPE_0x400);
    if (super->Is_Charging() && ClockShape != 0)
        CC_Draw_Shape(SidebarSurface, SidebarDrawer, ClockShape, super->Anim_Stage() + 1, point, window,
                      (ShapeFlagsType)(SHAPE_0x400 | SHAPE_TRANSLUCENT50));
    wchar_t const *text = super->Cameo_Text();
    if (text != 0)
        Cameo_Text(text, x + 0x1E, y + 1, (TextPrintType)0x142);
}

}  // namespace

// game.exe 0x0067F800 (the cameo part)
void Draw_Cameos(SidebarClass::StripClass *strip, bool complete)
{
    bool pending = false;
    for (int i = 0; i < strip->BuildableCount; i++)
        if (strip->Buildables[i].State == 1 || strip->Buildables[i].State == 2)
            pending = true;
    Rect window = SidebarSurface->Get_Rect();
    int rows = SidebarClass::Max_Visible_Rows() + (strip->IsScrolling ? 1 : 0);
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < 2; col++) {
            int index = col + (strip->TopIndex + row) * 2;
            if (index >= strip->BuildableCount)
                continue;
            int x = CameoStepX * col - SidebarRect.X + strip->X;
            int y = CameoStepY * row + 1 + strip->Y;
            SidebarClass::StripClass::BuildType &b = strip->Buildables[index];
            if (b.BuildableType == RTTI_SPECIAL) {  // m5.9
                Draw_Special_Cameo(b.BuildableID, x, y, window);
                continue;
            }
            TechnoTypeClass *type = Cameo_Type(b);
            if (type == 0)
                continue;
            // Darkened: the building tab while a building is pending, or
            // no factory / not buildable / at the limit.
            bool darken = (type->What_Am_I() == RTTI_BUILDINGTYPE && pending) || PlayerPtr == 0 ||
                          PlayerPtr->Who_Can_Build(type, true, true) == 0 ||
                          PlayerPtr->Can_Build(type, false, false) == -1 ||
                          PlayerPtr->Limit_Reached(type);
            bool done = false;
            bool show = complete;
            bool hold = false;
            int progress = 0;
            if (b.Factory != 0) {
                done = b.Factory->Is_Done();
                show = true;
                progress = b.Factory->Completion();
                hold = b.Factory->Rate == 0 || b.Factory->IsSuspended;
            } else if (b.State == 1 || b.State == 2) {
                show = true;
                progress = b.Progress;
                hold = b.State == 2;
            }
            (void)show;
            Point2D point = {x, y};
            if (type->Cameo != 0)
                CC_Draw_Shape(SidebarSurface, Cameo_Convert(), type->Cameo, 0, point, window,
                              SHAPE_0x400);
            if (darken && DarkenShape != 0)
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, DarkenShape, 0, point, window,
                              (ShapeFlagsType)(SHAPE_0x400 | SHAPE_DARKEN));
            if (Production_Frame() < b.FlashUntil && Production_Frame() % 16 > 8 && DarkenShape != 0)
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, DarkenShape, 0, point, window,
                              (ShapeFlagsType)(SHAPE_0x400 | SHAPE_TRANSLUCENT50));
            // The queue count, right-aligned.
            bool counted = false;
            FactoryClass const *factory = PlayerPtr != 0 ? PlayerPtr->Factory_Of(type) : 0;
            if (factory != 0) {
                int count = factory->Count_Total(type);
                bool other = factory->Object == 0 || factory->Object->Techno_Type_Class() != type;
                if (count > 1 || (count > 0 && other)) {
                    // The exe's swprintf(L"%d"); the C library's
                    // swprintf expects a 32-bit wchar_t (Widestr.h).
                    wchar_t text[16];
                    Wide_Format(text, 16, L"%d", &count, 1);
                    Cameo_Text(text, x + 0x3C, y + 1, (TextPrintType)0x242);
                    counted = true;
                }
            }
            if (b.Factory == 0 && b.State == 0)
                continue;
            if (done) {
                Cameo_Text(StringTable::LoadString("TXT_READY"), x + 0x1E, y + 1,
                           (TextPrintType)0x142);
                continue;
            }
            if (ClockShape != 0)
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, ClockShape, progress + 1, point, window,
                              (ShapeFlagsType)(SHAPE_0x400 | SHAPE_TRANSLUCENT50));
            if (hold) {
                if (counted)
                    Cameo_Text(StringTable::LoadString("TXT_HOLD"), x + 2, y + 1,
                               (TextPrintType)0x42);
                else
                    Cameo_Text(StringTable::LoadString("TXT_HOLD"), x + 0x1E, y + 1,
                               (TextPrintType)0x142);
            }
        }
    }
    strip->Slid = strip->Slid;  // +0x4C = +0x48
}

// game.exe 0x0067EDF0
bool SidebarClass::StripClass::Add(int rtti, int id, int buildcat)
{
    if (BuildableCount >= MAX_BUILDABLES)
        return false;
    for (int i = 0; i < BuildableCount; i++)
        if (Buildables[i].BuildableType == rtti && Buildables[i].BuildableID == id)
            return false;
    // m6.2: the new cameo's voice (0x0067EE37), not while a scenario
    // loads and not for a superweapon's cameo (0x1F).
    if (ScenarioLoading == 0 && rtti != RTTI_SPECIAL)
        EVA_Speak("EVA_NewConstructionOptions");
    BuildType b;
    b.BuildableID = id;
    b.BuildableType = rtti;
    b.BuildCat = buildcat;
    b.Factory = 0;
    b.State = 0;
    b.Progress = 0;
    b.FlashUntil = 0;
    // 0x0067ED10: insertion in order.
    int at = BuildableCount;
    while (at > 0 && !Cameo_Before(Buildables[at - 1], b)) {
        Buildables[at] = Buildables[at - 1];
        at--;
    }
    Buildables[at] = b;
    BuildableCount++;
    IsToRedraw = true;
    return true;
}

int SidebarClass::StripClass::Index_Of(int rtti, int id) const
{
    for (int i = 0; i < BuildableCount; i++)
        if (Buildables[i].BuildableType == rtti && Buildables[i].BuildableID == id)
            return i;
    return -1;
}

// game.exe 0x006802D0
bool SidebarClass::StripClass::Recalc(void)
{
    bool changed = false;
    for (int i = 0; i < BuildableCount; i++) {
        BuildType &b = Buildables[i];
        if (b.BuildableType == RTTI_SPECIAL) {
            // m5.9: a super that is gone leaves the strip.
            bool present = PlayerPtr != 0 && b.BuildableID >= 0 &&
                           b.BuildableID < PlayerPtr->SuperList.Count() &&
                           PlayerPtr->SuperList[b.BuildableID]->IsPresent;
            if (present)
                continue;
            for (int j = i; j < BuildableCount - 1; j++)
                Buildables[j] = Buildables[j + 1];
            BuildableCount--;
            i--;
            changed = true;
            continue;
        }
        TechnoTypeClass *type = Cameo_Type(b);
        bool keep = type != 0 && PlayerPtr != 0 && PlayerPtr->Can_Build(type, false, true) != 0 &&
                    PlayerPtr->Who_Can_Build(type, false, false) != 0;
        if (keep)
            continue;
        if (type != 0 && PlayerPtr != 0 && b.Factory != 0)
            PlayerPtr->Abandon_Production(b.BuildableType, b.BuildableID, type->Naval);
        for (int j = i; j < BuildableCount - 1; j++)
            Buildables[j] = Buildables[j + 1];
        BuildableCount--;
        i--;
        changed = true;
    }
    if (changed) {
        IsToRedraw = true;
        int rows = Max_Visible_Rows();
        if (TopIndex > 0 && TopIndex * 2 + rows * 2 > BuildableCount + 1)
            TopIndex = 0;
    }
    return changed;
}

// game.exe 0x0067F050 (partial)
void SidebarClass::StripClass::AI(void)
{
    for (int i = 0; i < BuildableCount; i++) {
        BuildType &b = Buildables[i];
        if (b.FlashUntil != 0 && Production_Frame() < b.FlashUntil + 16)
            IsToRedraw = true;
        if (b.Factory == 0 || !b.Factory->Has_Changed())
            continue;
        IsToRedraw = true;
        if (!b.Factory->Is_Done() || b.Factory->Object == 0)
            continue;
        switch (b.Factory->Object->What_Am_I()) {
        case RTTI_UNIT:
        case RTTI_AIRCRAFT:
        case RTTI_INFANTRY: {
            // A finished unit leaves its factory: PLACE at cell -1.
            TechnoTypeClass const *type = b.Factory->Object->Techno_Type_Class();
            Event_Place(PlayerPtr, b.Factory->Object->What_Am_I(), Make_Cell(-1, -1), type->Naval);
            // m6.2: "unit ready" is spoken by HouseClass::Place_Object
            // (0x004E6E94) when the PLACE event exits the unit.
            b.Factory = 0;
            break;
        }
        case RTTI_BUILDING:
            // m5.8: game.exe 0x0067F2FC; the cameo flashes until it is placed.
            EVA_Speak("EVA_ConstructionComplete");
            RA2Log("m5.4: %s ready to place at frame %d", b.Factory->Object->Name(),
                   Production_Frame());
            break;
        default:
            break;
        }
    }
}

namespace {

// m6.3: GUIBuildSound= (Rules +0x184), centre pan, full volume: the
// click of every accepted cameo order in 0x006809F0 (0x00680B13 cancel,
// 0x00680CC2 / 0x00680DC2 hold, 0x00680E9E / 0x00680F9A place,
// 0x00681107 / 0x00681393 produce). The EVA lines after them
// (EVA_Canceled, EVA_OnHold, EVA_Training / EVA_Building, and
// EVA_UnableToComply on the refused orders) are m6.2's.
void Cameo_Click_Sound(void)
{
    Play_Rules_Sound(0x184, 0x2000, 1.0f);
}

} // namespace

// game.exe 0x006809F0
void SidebarClass::StripClass::Click(int index, bool right)
{
    if (index < 0 || index >= BuildableCount || PlayerPtr == 0)
        return;
    BuildType &b = Buildables[index];
    if (b.BuildableType == RTTI_SPECIAL) {  // m5.9: the superweapon
        if (!right)
            Special_Cameo_Click(b.BuildableID);
        return;
    }
    TechnoTypeClass *type = Cameo_Type(b);
    if (type == 0)
        return;
    int rtti = b.BuildableType;
    bool naval = type->Naval;
    FactoryClass *factory = b.Factory;
    if (!right) {
        if (factory != 0 && factory->IsSuspended) {
            Cameo_Click_Sound();  // m6.3
            if (factory->Is_Done()) {
                if (rtti == RTTI_BUILDINGTYPE) {
                    // 0x004E7070 (Manual_Place): the placement mode.
                    PlayerPtr->Production.PendingType = b.BuildableID;
                    RA2Log("m5.4: placing %s", type->ID);
                } else {
                    Event_Place(PlayerPtr, rtti, Make_Cell(-1, -1), naval);
                }
            } else {
                // m6.2: 0x00681110..0x00681125, the held production goes on.
                EVA_Speak(rtti == RTTI_INFANTRYTYPE ? "EVA_Training" : "EVA_Building");
                Event_Produce(PlayerPtr, rtti, b.BuildableID, naval);
            }
            return;
        }
        FactoryClass const *busy = PlayerPtr->Factory_Of(type);
        if (rtti == RTTI_BUILDINGTYPE && busy != 0 && busy->Object != 0) {
            EVA_Speak("EVA_UnableToComply");  // m6.2: 0x00681314
            return;
        }
        if (PlayerPtr->Who_Can_Build(type, true, true) == 0 || PlayerPtr->Limit_Reached(type))
            return;
        Cameo_Click_Sound();  // m6.3
        // m6.2: 0x0068132C..0x0068134A: "training" (infantry) or
        // "building" when the factory is free (a queued order is silent).
        if (busy == 0 || busy->Object == 0)
            EVA_Speak(rtti == RTTI_INFANTRYTYPE ? "EVA_Training" : "EVA_Building");
        Event_Produce(PlayerPtr, rtti, b.BuildableID, naval);
        return;
    }
    // Right: hold, then cancel.
    FactoryClass const *own = PlayerPtr->Factory_Of(type);
    if (factory == 0 && own != 0 && own->Is_Queued(type)) {
        Cameo_Click_Sound();  // m6.3
        Event_Abandon(PlayerPtr, rtti, b.BuildableID, naval);
        return;
    }
    if (factory == 0)
        return;
    Cameo_Click_Sound();  // m6.3
    // m6.2: "canceled" (0x00680B22) and "on hold" (0x00680CD1).
    if (factory->IsSuspended || factory->Is_Done() || factory->Is_Queued(type)) {
        EVA_Speak("EVA_Canceled");
        Event_Abandon(PlayerPtr, rtti, b.BuildableID, naval);
    } else {
        EVA_Speak("EVA_OnHold");
        Event_Suspend(PlayerPtr, rtti, b.BuildableID, naval);
    }
}

// game.exe 0x0067D9C0 (inferred)
int SidebarClass::Which_Column(TechnoTypeClass const *type)
{
    if (type == 0)
        return 1;
    switch (type->What_Am_I()) {
    case RTTI_BUILDINGTYPE:
        return ((BuildingTypeClass const *)type)->BuildCat == 5 ? 1 : 0;
    case RTTI_INFANTRYTYPE:
        return 2;
    default:
        return 3;
    }
}

// game.exe 0x0067C530
bool SidebarClass::Add(TechnoTypeClass const *type)
{
    if (type == 0)
        return false;
    int column = Which_Column(type);
    int buildcat = type->What_Am_I() == RTTI_BUILDINGTYPE ? ((BuildingTypeClass const *)type)->BuildCat : 0;
    if (!Column[column].Add(type->What_Am_I(), Techno_Type_Index(type), buildcat))
        return false;
    // The first non-empty tab when the shown one is empty.
    if (Column[ActiveStrip].BuildableCount == 0) {
        for (int i = 0; i < STRIP_COUNT; i++) {
            if (Column[i].BuildableCount > 0) {
                Column[ActiveStrip].IsActive = false;
                ActiveStrip = i;
                Column[i].IsActive = true;
                break;
            }
        }
    }
    if (!Tab_Button(column).Is_Enabled())
        Tab_Button(column).Enable();
    Column[column].IsToRedraw = true;
    IsToRedraw = true;
    IsToFullRedraw = true;
    // perf (Phase 5): the exe calls vtable +0x38 with 0, which is
    // MapClass::RedrawSidebar (0x004E09A0; GScreenClass vtable slot 14):
    // no map redraw. Flag_To_Redraw (+0x1C) forced a complete tactical
    // redraw (100 ms on the G3) after every production change.
    Redraw_Sidebar(0);
    return true;
}

// m5.9: game.exe 0x0067C530 with rtti 0x1F: the super's cameo into the
// strip of the defenses (1), without the new cameo's voice.
bool SidebarClass::Add_Special(int index)
{
    if (!Column[1].Add(RTTI_SPECIAL, index, 0))
        return false;
    if (Column[ActiveStrip].BuildableCount == 0) {
        Column[ActiveStrip].IsActive = false;
        ActiveStrip = 1;
        Column[1].IsActive = true;
    }
    if (!Tab_Button(1).Is_Enabled())
        Tab_Button(1).Enable();
    Column[1].IsToRedraw = true;
    IsToRedraw = true;
    IsToFullRedraw = true;
    Redraw_Sidebar(0);  // as Add (perf, Phase 5): no tactical redraw
    return true;
}

// game.exe 0x00441EB0
void SidebarClass::Add_Buildables(BuildingClass const *building)
{
    if (building == 0 || building->Type == 0 || PlayerPtr == 0)
        return;
    int rtti = building->Type->FactoryType;
    int count = 0;
    switch (rtti) {
    case RTTI_BUILDINGTYPE:
        count = BuildingTypeClass::Array.Count();
        break;
    case RTTI_UNITTYPE:
        count = UnitTypeClass::Array.Count();
        break;
    case RTTI_INFANTRYTYPE:
        count = InfantryTypeClass::Array.Count();
        break;
    case RTTI_AIRCRAFTTYPE:
        count = AircraftTypeClass::Array.Count();
        break;
    default:
        return;
    }
    for (int id = 0; id < count; id++) {
        TechnoTypeClass *type = Techno_Type_Of(rtti, id);
        if (type == 0)
            continue;
        if (PlayerPtr->Can_Build(type, false, true) == 0)
            continue;
        if (PlayerPtr->Who_Can_Build(type, false, false) == 0)
            continue;
        Add(type);
    }
}

// game.exe 0x0067E1C0
void SidebarClass::Recalc(void)
{
    bool changed = false;
    for (int i = 0; i < STRIP_COUNT; i++)
        changed |= Column[i].Recalc();
    for (int i = 0; i < STRIP_COUNT; i++) {
        if (Column[i].BuildableCount > 0) {
            if (!Tab_Button(i).Is_Enabled())
                Tab_Button(i).Enable();
        } else if (Tab_Button(i).Is_Enabled() && i != ActiveStrip) {
            Tab_Button(i).Disable();
        }
    }
    if (changed) {
        IsToRedraw = true;
        IsToFullRedraw = true;
        Redraw_Sidebar(0);  // perf (Phase 5): vtable +0x38(0), as in Add
    }
}

// game.exe 0x0067C370
void SidebarClass::Factory_Link(FactoryClass *factory, TechnoTypeClass const *type)
{
    int column = Which_Column(type);
    int index = Column[column].Index_Of(type->What_Am_I(), Techno_Type_Index(type));
    if (index < 0)
        return;
    Column[column].Buildables[index].Factory = factory;
    Column[column].Buildables[index].State = 0;
    Column[column].IsBuilding = true;
    Column[column].IsToRedraw = true;
    IsToRedraw = true;
}

// game.exe 0x00681740
void SidebarClass::Abandon_Link(TechnoTypeClass const *type)
{
    int column = Which_Column(type);
    int index = Column[column].Index_Of(type->What_Am_I(), Techno_Type_Index(type));
    if (index < 0)
        return;
    Column[column].Buildables[index].Factory = 0;
    Column[column].Buildables[index].State = 0;
    Column[column].IsToRedraw = true;
    IsToRedraw = true;
}

// game.exe 0x006818D0
void SidebarClass::Repaint_Strip(TechnoTypeClass const *type)
{
    Column[Which_Column(type)].IsToRedraw = true;
    IsToRedraw = true;
}

// vfa 0x0067DC90 (the strip part)
void SidebarClass::AI(unsigned &input, Point2D const &mouse)
{
    for (int i = 0; i < STRIP_COUNT; i++) {
        Column[i].AI();
        // A changed strip that is not shown waits for its tab.
        if (i != ActiveStrip)
            Column[i].IsToRedraw = false;
    }
    if (Column[ActiveStrip].IsToRedraw)
        IsToRedraw = true;
    PowerClass::AI(input, mouse);
}

// Port: a click on the shown strip's cameos or on a tab.
bool SidebarClass::Production_Click(int x, int y, bool right)
{
    if (!IsActive)
        return false;
    // The tabs (TabX + TabStep * i, TabY; the buttons' own areas).
    for (int i = 0; i < TAB_COUNT; i++) {
        ShapeButtonClass &tab = Tab_Button(i);
        if (x >= tab.X && x < tab.X + tab.Width && y >= tab.Y && y < tab.Y + tab.Height) {
            if (!right && Column[i].BuildableCount > 0 && i != ActiveStrip) {
                Activate(0);
                Column[ActiveStrip].IsActive = false;
                ActiveStrip = i;
                Activate(1);
            }
            return true;
        }
    }
    StripClass &strip = Column[ActiveStrip];
    int rows = Max_Visible_Rows();
    for (int row = 0; row < rows; row++) {
        for (int col = 0; col < 2; col++) {
            int sx = CameoStepX * col + strip.X;
            int sy = CameoStepY * row + 1 + strip.Y;
            if (x >= sx && x < sx + 0x3C && y >= sy && y < sy + 0x30) {
                strip.Click(col + (strip.TopIndex + row) * 2, right);
                return true;
            }
        }
    }
    return false;
}
// --- end m5.4 ---

// ---- campaign pass 2: trigger actions 114 / 115 ----
// game.exe 0x0067D990 (partial): the shown strip off, `tab` on, the whole
// sidebar redrawn. The exe also turns the tab toggles off and on, moves
// the strip's select gadgets (0x00AB9740) and enables the scroll buttons
// when the strip holds more cameos than fit; the port's tab click does
// the same as below (Production_Click).
void SidebarClass::Set_Tab(int tab)
{
    if (tab < 0 || tab >= STRIP_COUNT || tab == ActiveStrip)
        return;
    Activate(0);
    Column[ActiveStrip].IsActive = false;
    ActiveStrip = tab;
    Column[tab].IsActive = true;
    Activate(1);
    IsToFullRedraw = true;
}

// game.exe 0x006822B0: the strip by the type's kind (infantry 2; units
// and aircraft 3; buildings 0, defenses 1; Which_Column 0x0067D9C0 is the
// same split), the cameo whose ID is the type's index flashes until
// Frame + `frames`; +0x4EDC holds the end (Frame + 1 + frames).
void SidebarClass::Flash_Cameo(TechnoTypeClass const *type, int frames)
{
    if (type == 0)
        return;
    StripClass &strip = Column[Which_Column(type)];
    int index = strip.Index_Of(type->What_Am_I(), Techno_Type_Index(type));
    if (index >= 0)
        strip.Buildables[index].FlashUntil = Production_Frame() + frames;
    field_4EDC = Production_Frame() + 1 + frames;
}
// ---- end ----

// Phase 7 (save games): the strips of the Map image (MouseClass::Load/Save
// 0x0059FC80 write the whole object; the exe keeps its cameos there). On
// load the strips take the save's cameos and get redrawn; the gadgets and
// shapes stay the port's.
void SidebarClass::Persist_Strips(PersistImage &image)
{
    for (int i = 0; i < STRIP_COUNT; i++) {
        StripClass &strip = Column[i];
        int base = 0x1540 + i * 0xE64;
        image.Bool(base + 0x39, strip.IsBuilding);
        image.I32(base + 0x40, strip.TopIndex);
        image.I32(base + 0x50, strip.BuildableCount);
        if (strip.BuildableCount < 0 || strip.BuildableCount > StripClass::MAX_BUILDABLES)
            strip.BuildableCount = 0;
        for (int j = 0; j < StripClass::MAX_BUILDABLES; j++) {
            StripClass::BuildType &b = strip.Buildables[j];
            int at = base + 0x54 + j * 0x30;
            if (image.Loading && j >= strip.BuildableCount) {
                b.BuildableID = -1;
                b.BuildableType = 0;
                b.BuildCat = 0;
                b.Factory = 0;
                b.State = 0;
                b.Progress = 0;
                b.FlashUntil = 0;
                continue;
            }
            image.I32(at + 0x00, b.BuildableID);
            image.I32(at + 0x04, b.BuildableType);
            image.I32(at + 0x08, b.BuildCat);
            image.Ptr(at + 0x0C, b.Factory);
            image.I32(at + 0x10, b.State);
            image.I32(at + 0x14, b.Progress);
            image.I32(at + 0x2C, b.FlashUntil);
        }
        if (strip.TopIndex < 0 || strip.TopIndex >= StripClass::MAX_BUILDABLES)
            strip.TopIndex = 0;
        if (image.Loading) {
            strip.Slid = 0;
            strip.IsScrolling = false;
            strip.IsToRedraw = true;
        }
    }
    image.I32(0x4ED8, ActiveStrip);
    if (ActiveStrip < 0 || ActiveStrip >= STRIP_COUNT)
        ActiveStrip = 0;
    if (image.Loading) {
        // The tabs as Recalc (0x0067E1C0) leaves them: a strip with cameos
        // has its tab enabled (its icon drawn), the active one is on.
        for (int i = 0; i < STRIP_COUNT; i++) {
            if (Column[i].BuildableCount > 0) {
                if (!Tab_Button(i).Is_Enabled())
                    Tab_Button(i).Enable();
            } else if (Tab_Button(i).Is_Enabled() && i != ActiveStrip) {
                Tab_Button(i).Disable();
            }
            if (i != ActiveStrip)
                Tab_Button(i).Turn_Off();
        }
        Tab_Button(ActiveStrip).Turn_On();
        IsToRedraw = true;
        IsToFullRedraw = true;
    }
}
