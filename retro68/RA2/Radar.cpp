// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RadarClass of game.exe 1.006 (Radar.h), Radar.CPP. The mini map is not
// ported yet; the draw covers the frame, the buttons and the radar shape
// (the side logo at game start).

#include "Radar.h"

#include <stdlib.h>
#include <windows.h>

#include "Dsurface.h"
#include "Externs.h"
#include "Options.h"
#include "Scenario.h"
#include "Shape.h"
#include "Theater.h"
#include "UICmnds.h"

ShapeButtonClass RadarDiplomacyButton;                      // 0x00AB63E8
ShapeButtonClass RadarOptionsButton;                        // 0x00AB6380
GadgetClass RadarGadget(0, 0, 0, 0, 0x9F, true);            // 0x00AB6478 (0x0062ECF0)
SHPStruct *RadarShape = 0;                                  // 0x00AB64A0

namespace {

SHPStruct *DiplomacyShape = 0;     // 0x00AB6350 DIPLOBTN.SHP
bool DiplomacyAllocated = false;   // 0x00AB6369
SHPStruct *OptionsShape = 0;       // 0x00AB6318 OPTBTN.SHP
bool OptionsAllocated = false;     // 0x00AB6368
Point2D DiplomacyPos = {0, 0};     // 0x00AB6468 (sidebar surface coordinates)
Point2D DiplomacySize = {0, 0};    // 0x00AB6470
Point2D OptionsPos = {0, 0};       // 0x00AB6338
Point2D OptionsSize = {0, 0};      // 0x00AB6340

// SystemTimer::GetTime (0x0069A430): timeGetTime in 16 ms units.
int System_Time(void)
{
    return (int)(timeGetTime() >> 4);
}

// The union of `rect` and a button's area (the tail of 0x0062F580).
void Add_Dirty(Rect &rect, Point2D const &pos, Point2D const &size)
{
    if (rect.Width < 1 || rect.Height < 1) {
        rect = Make_Rect(pos.X, pos.Y, size.X, size.Y);
        return;
    }
    if (size.X < 1 || size.Y < 1)
        return;
    if (pos.X < rect.X) {
        rect.Width += rect.X - pos.X;
        rect.X = pos.X;
    }
    if (pos.Y < rect.Y) {
        rect.Height += rect.Y - pos.Y;
        rect.Y = pos.Y;
    }
    if (rect.Width + rect.X < size.X + pos.X)
        rect.Width = size.X - rect.X + 1 + pos.X;
    if (rect.Height + rect.Y < size.Y + pos.Y)
        rect.Height = size.Y + 1 + (pos.Y - rect.Y);
}

} // namespace

// game.exe 0x0062EDE0 (the members of the reconstructed part)
RadarClass::RadarClass(void)
    : RadarX(0), TopY(0), RadarY(0), MapX(0), MapY(0), MapWidth(0), MapHeight(0), MaxWidth(0),
      MaxHeight(0), TextPixel(0), RadarState(RADAR_OFF), RadarMode(0), IsRadarActivated(false),
      IsRadarJammed(false), IsToRadarRedraw(false), IsToRedraw(false), IsToRedrawButtons(false),
      AnimFrame(0), AnimStart(-1), AnimRate(0), AnimLeft(0)
{
    DirtyRect = Make_Rect(0, 0, 0, 0);
}

bool RadarClass::Is_Allied(void)
{
    return Scen.IsAllied;
}

// game.exe 0x0062F170
void RadarClass::One_Time(void)
{
    MaxWidth = 0x8C;
    MapWidth = 0x8C;
    RadarX = 0;
    TopY = 0x10;
    RadarY = 0x30;
    MaxHeight = 0x6C;
    MapHeight = 0x6C;
    MapY = 0x31;
    DisplayClass::One_Time();
    // 0x00AB6488.. keep copies of MapY, MaxWidth and MaxHeight and 0xDF;
    // +0x14D0 the result of 0x00716640: read by the mini map, not ported.
}

// game.exe 0x0062F260
void RadarClass::Init_Clear(void)
{
    DisplayClass::Init_Clear();
    RadarState = RADAR_OFF;
    RadarMode = 0;
    IsRadarJammed = false;
    IsRadarActivated = false;
    AnimFrame = 0;
    IsToRadarRedraw = false;
    IsToRedraw = true;
    // +0x1220 and +0x1258: the mini map's cell and pixel lists cleared
    // (not ported).
}

// game.exe 0x0062F490
void RadarClass::Init_IO(void)
{
    DisplayClass::Init_IO();
    if (ScenarioInit)
        return;
    RadarDiplomacyButton.ID = 0xF2;
    RadarDiplomacyButton.IsOnSidebar = true;
    RadarDiplomacyButton.Drawer = SidebarDrawer;
    RadarDiplomacyButton.IsOn = false;
    RadarDiplomacyButton.ToggleType = 0;
    RadarDiplomacyButton.Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE;
    RadarDiplomacyButton.Set_Position(DiplomacyPos.X, DiplomacyPos.Y);
    RadarDiplomacyButton.Set_Shape(DiplomacyShape);
    RadarDiplomacyButton.Flag_To_Redraw();
    RadarOptionsButton.Drawer = SidebarDrawer;
    RadarOptionsButton.ID = 0xF3;
    RadarOptionsButton.IsOnSidebar = true;
    RadarOptionsButton.IsOn = false;
    RadarOptionsButton.ToggleType = 0;
    RadarOptionsButton.Flags = GadgetClass::LEFTPRESS | GadgetClass::LEFTRELEASE;
    RadarOptionsButton.Set_Position(OptionsPos.X, OptionsPos.Y);
    RadarOptionsButton.Set_Shape(OptionsShape);
    RadarOptionsButton.Flag_To_Redraw();
}

// game.exe 0x0062F2D0
void RadarClass::Activate_Buttons(bool on)
{
    if (on) {
        Add_A_Button(RadarDiplomacyButton);
        Add_A_Button(RadarOptionsButton);
    } else {
        Remove_A_Button(RadarDiplomacyButton);
        Remove_A_Button(RadarOptionsButton);
    }
}

// game.exe 0x0062F210
void RadarClass::Free_Side_Art(void)
{
    if (DiplomacyAllocated) {
        operator delete(DiplomacyShape);
        DiplomacyAllocated = false;
    }
    DiplomacyShape = 0;
    if (OptionsAllocated) {
        operator delete(OptionsShape);
        OptionsAllocated = false;
    }
    OptionsShape = 0;
}

// game.exe 0x0062F310
void RadarClass::Init_For_House(void)
{
    Free_Side_Art();
    if (!Is_Allied()) {
        MapX = (SidebarWidth - 0x91) / 2 + 5;
        DiplomacyPos.X = RadarX + 0xE;
        DiplomacyPos.Y = TopY + 5;
        OptionsPos.X = RadarX + 0x56;
    } else {
        MapX = (SidebarWidth - 0x90) / 2 + 4;
        DiplomacyPos.X = RadarX + 0xB;
        DiplomacyPos.Y = TopY + 4;
        OptionsPos.X = RadarX + 0x53;
    }
    // 0x00AB6484 keeps a copy of MapX.
    OptionsPos.Y = DiplomacyPos.Y;
    DiplomacyShape = (SHPStruct *)Load_Whole_File_Ex("DIPLOBTN.SHP", &DiplomacyAllocated);
    OptionsShape = (SHPStruct *)Load_Whole_File_Ex("OPTBTN.SHP", &OptionsAllocated);
    // The exe reads the sizes without a NULL check.
    if (DiplomacyShape != 0) {
        DiplomacySize.X = SHP_Get_Width(DiplomacyShape);
        DiplomacySize.Y = SHP_Get_Height(DiplomacyShape);
    }
    if (OptionsShape != 0) {
        OptionsSize.X = SHP_Get_Width(OptionsShape);
        OptionsSize.Y = SHP_Get_Height(OptionsShape);
    }
    RadarShape = UIRadar;
    TextPixel = UI_Text_Pixel();
}

// game.exe 0x0062F580 (partial)
void RadarClass::Draw_It(bool complete)
{
    if (ScenarioInit) {
        IsToRedrawButtons = false;
        IsToRedraw = false;
        return;
    }
    IsToRedrawButtons = IsToRedrawButtons || complete;
    IsToRedraw = IsToRedraw || IsToRedrawButtons;
    Rect window = SidebarSurface->Get_Rect();
    if (IsToRedraw) {
        Point2D point;
        point.X = RadarX;
        point.Y = TopY;
        if (UITop != 0)
            CC_Draw_Shape(SidebarSurface, SidebarDrawer, UITop, 0, point, window, 0);
        RadarDiplomacyButton.Draw_Me(true);
        RadarOptionsButton.Draw_Me(true);
    }

    // The switch animation, one frame every 4 ticks of 16 ms.
    bool stepped = false;
    if (RadarState != RADAR_ON) {
        if (RadarState != RADAR_OFF) {
            int left = AnimLeft;
            bool due = AnimStart == -1 ? left == 0 : System_Time() - AnimStart >= left;
            if (due) {
                AnimStart = System_Time();
                AnimLeft = 4;
                stepped = true;
                if (RadarState == RADAR_TURNING_OFF) {
                    if (--AnimFrame < 1) {
                        RadarState = RADAR_OFF;
                        AnimFrame = 0;
                        // AudioController::EndLooping: the switch sound.
                    }
                } else if (++AnimFrame > 0x1F) {
                    RadarState = RADAR_ON;
                    IsToRedrawButtons = true;
                    AnimFrame = 0x20;
                }
            }
        }
        if (RadarState != RADAR_ON && (IsToRedraw || stepped) && RadarShape != 0 && AnimFrame >= 0
            && AnimFrame < SHP_Get_Frame_Count(RadarShape)) {
            Point2D point;
            point.X = RadarX;
            point.Y = RadarY;
#if RA2_YURI
            // gamemd.exe 0x00653100: the radar's own convert (0x0072F510;
            // RADARYURI.PAL for the Yuri side).
            ConvertClass *drawer = UI_Radar_Drawer() != 0 ? UI_Radar_Drawer() : SidebarDrawer;
            CC_Draw_Shape(SidebarSurface, drawer, RadarShape, AnimFrame, point, window, 0);
#else
            CC_Draw_Shape(SidebarSurface, SidebarDrawer, RadarShape, AnimFrame, point, window, 0);
#endif
            DirtyRect = Make_Rect(RadarX, RadarY, SidebarWidth, 0x6E);
        }
    }
    // The mini map (0x0063B910, 0x00633210 and the on state's modes
    // 0x00630350 / 0x00633D30) is not ported.

    if (IsToRedrawButtons) {
        IsToRedrawButtons = false;
        RadarDiplomacyButton.Draw_Me(true);
        RadarOptionsButton.Draw_Me(true);
    }
    if (RadarDiplomacyButton.IsDrawn) {
        Add_Dirty(DirtyRect, DiplomacyPos, DiplomacySize);
        SidebarNeedsBlit = true;
    }
    if (RadarOptionsButton.IsDrawn) {
        Add_Dirty(DirtyRect, OptionsPos, OptionsSize);
        SidebarNeedsBlit = true;
    }
}

// game.exe 0x006306D0
void RadarClass::Reposition_Buttons(void)
{
    DisplayClass::Reposition_Buttons();
    int x = Options.SidebarOnRight ? TacticalRect.Width : 0;
    RadarDiplomacyButton.DrawX = -x;
    RadarDiplomacyButton.Set_Position(DiplomacyPos.X + x, DiplomacyPos.Y);
    RadarDiplomacyButton.Flag_To_Redraw();
    RadarOptionsButton.DrawX = -x;
    RadarOptionsButton.Set_Position(OptionsPos.X + x, OptionsPos.Y);
    RadarOptionsButton.Flag_To_Redraw();
    RadarGadget.Set_Position(MapX + x, MapY);
    RadarGadget.Flag_To_Redraw();
    // The tool tips 0xF2 (Tip:BriefingButton, Tip:DiplomacyButton in a
    // multiplayer session) and 0xF3 (Tip:OptionsButton): not ported.
    IsToRedrawButtons = true;
}
