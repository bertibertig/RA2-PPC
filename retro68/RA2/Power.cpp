// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// PowerClass of game.exe 1.006 (Power.h), Power.CPP.

#include "Power.h"

#include <windows.h>

#include "Convert.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Mouse.h"
#include "Shape.h"

SHPStruct *PowerShape = 0;  // 0x00A7691C

namespace {

bool PowerAllocated = false;  // 0x00A76920

// SystemTimer::GetTime (0x0069A430)
int System_Time(void)
{
    return (int)(timeGetTime() >> 4);
}

} // namespace

// game.exe 0x0061C450
PowerClass::PowerClass(void)
    : IsToRedrawPower(false), BlinkStart(System_Time()), BlinkRate(0), BlinkCount(0),
      DrainStart(System_Time()), DrainRate(0), UsedSegments(0), SpareSegments(0), OverSegments(0),
      IsPowerFlashing(false), PowerOutput(-1), PowerDrain(-1)
{
}

// game.exe 0x0061C4D0
void PowerClass::Init_Clear(void)
{
    RadarClass::Init_Clear();
    PowerOutput = -1;
    PowerDrain = -1;
    BlinkStart = System_Time();
    BlinkCount = 0;
    BlinkRate = 0;
    UsedSegments = 0;
    SpareSegments = 0;
    DrainStart = System_Time();
    OverSegments = 0;
    IsPowerFlashing = false;
    DrainRate = 0;
}

// game.exe 0x0061C8C0
void PowerClass::Draw_It(bool complete)
{
    if ((complete || IsToRedrawPower) && Map.IsActive && PowerShape != 0) {
        IsToRedrawPower = false;
        SidebarNeedsBlit = true;
        Rect window = SidebarSurface->Get_Rect();
        Point2D point;
        point.X = Is_Allied() ? 5 : 0;
        point.Y = SidebarRect.Y + 0x45;
        // Every segment is 3 lines; the empty ones fill the strip height
        // above the coloured ones.
        int empty = (StripHeight + 3) / 3 - OverSegments - SpareSegments - UsedSegments;
        for (; empty > 0; empty--) {
            CC_Draw_Shape(SidebarSurface, SidebarDrawer, PowerShape, 0, point, window, SHAPE_0x400);
            point.Y += 3;
        }
        int drawn = 0;
        if (BlinkCount > 0 && BlinkCount % 2 == 0) {
            CC_Draw_Shape(SidebarSurface, SidebarDrawer, PowerShape, 4, point, window, SHAPE_0x400);
            point.Y += 3;
            drawn = 1;
        }
        // The blink segment counts against the first group that has any.
        if (UsedSegments > 0) {
            for (; drawn < UsedSegments; drawn++) {
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, PowerShape, 1, point, window,
                              SHAPE_0x400);
                point.Y += 3;
            }
            drawn = 0;
        }
        if (SpareSegments > 0) {
            for (; drawn < SpareSegments; drawn++) {
                CC_Draw_Shape(SidebarSurface, SidebarDrawer, PowerShape, 2, point, window,
                              SHAPE_0x400);
                point.Y += 3;
            }
            drawn = 0;
        }
        for (; drawn < OverSegments; drawn++) {
            CC_Draw_Shape(SidebarSurface, SidebarDrawer, PowerShape, 3, point, window, SHAPE_0x400);
            point.Y += 3;
        }
    }
    RadarClass::Draw_It(complete);
}

// game.exe 0x0061D130
void PowerClass::Reposition_Buttons(void)
{
    RadarClass::Reposition_Buttons();
    // The tool tip 999 over the bar (x SidebarRect.X, +5 Allied; y
    // SidebarRect.Y + 0x45; 8 x StripHeight): ToolTipManager is not ported.
}

// game.exe 0x0061C580
void PowerClass::Free_Side_Art(void)
{
    RadarClass::Free_Side_Art();
    if (PowerAllocated) {
        operator delete(PowerShape);
        PowerAllocated = false;
    }
    // The exe keeps the stale pointer until Init_For_House loads again.
}

// game.exe 0x0061C560
void PowerClass::Init_For_House(void)
{
    RadarClass::Init_For_House();
    PowerShape = (SHPStruct *)Load_Whole_File_Ex("POWERP.SHP", &PowerAllocated);
}
