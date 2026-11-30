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
    : BlinkLength(0), DrainLength(0), IsToRedrawPower(false), BlinkStart(System_Time()), BlinkRate(0), BlinkCount(0),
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

// ---------------------------------------------------------------------
// m5.4 (Power.h "m5.4"): the bar's AI. The timers run on the system time
// (SystemTimer, 1/60 s), not the game frame: the bar is no game state.

#include "Building.h"
#include "Combat.h"
#include "House.h"
#include "Type.h"

// game.exe 0x0061C5F0
int PowerClass::Max_Segments(void) const
{
    int n = (StripHeight + 3) / 3;
    int sum = 0;
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass const *b = Buildings[i];
        if (b->House == PlayerPtr && !b->IsInLimbo && b->Type != 0)
            sum += b->Type->Power + b->Type->Drain;
    }
    int k = Ftol_Int(400.0 / (double)(sum + 400) * (double)n);
    if (k < 0)
        k = 0;
    if (k > n - 1)
        k = n - 1;
    return n - k;
}

// game.exe 0x0061C700
void PowerClass::Power_Targets(int &used, int &spare, int &over) const
{
    int m = Max_Segments();
    int output = PlayerPtr != 0 ? PlayerPtr->Production.PowerOutput : 0;
    int drain = PlayerPtr != 0 ? PlayerPtr->Production.PowerDrain : 0;
    // m5.4: IHouse +0x24 is the drain, +0x20 the output (0x004E2BB0,
    // 0x004E2BA0): the surplus output over the drain is split into the
    // first 100 (frame 2) and the rest (frame 1); the drain's share is frame 3.
    double diff = (double)(output - drain);
    double a = 0.0;
    double b = 0.0;
    if (diff >= 0.0) {
        a = diff < 100.0 ? diff : 100.0;
        b = diff - a;
    }
    double total = (double)drain + a + b;
    double f1 = 1.0;
    double f2 = 0.0;
    double f3 = 0.0;
    if (total > 0.0) {
        f1 = (double)drain / total;
        f2 = b / total;
        f3 = a / total;
    }
    used = Ftol_Int((double)m * f2);
    spare = Ftol_Int((double)m * f3);
    over = Ftol_Int((double)m * f1 + ((double)m * f2 - used) + ((double)m * f3 - spare) + 0.01);
}

// game.exe 0x0061CC30
void PowerClass::AI(unsigned &input, Point2D const &mouse)
{
    if (Map.IsActive && PlayerPtr != 0) {
        int now = System_Time();
        if (!IsPowerFlashing && BlinkCount > 0 && now - BlinkStart >= BlinkLength) {
            IsToRedrawPower = true;
            BlinkCount--;
            Map.IsToRedraw = true;
            BlinkStart = now;
            BlinkLength = 3;
        }
        int output = PlayerPtr->Production.PowerOutput;
        int drain = PlayerPtr->Production.PowerDrain;
        if (output != PowerOutput || drain != PowerDrain || IsPowerFlashing) {
            IsToRedrawPower = true;
            Map.IsToRedraw = true;
        }
        if (output != PowerOutput || drain != PowerDrain) {
            IsPowerFlashing = true;
            BlinkCount = 10;
            BlinkStart = now;
            BlinkLength = 3;
        }
        PowerOutput = output;
        PowerDrain = drain;
        int used;
        int spare;
        int over;
        Power_Targets(used, spare, over);
        if (now - DrainStart >= DrainLength) {
            IsPowerFlashing = false;
            // One segment a step toward the targets, the bottom group first.
            if (OverSegments != over) {
                IsPowerFlashing = true;
                OverSegments += OverSegments < over ? 1 : -1;
            } else if (UsedSegments != used) {
                IsPowerFlashing = true;
                UsedSegments += UsedSegments < used ? 1 : -1;
            } else if (SpareSegments != spare) {
                IsPowerFlashing = true;
                SpareSegments += SpareSegments < spare ? 1 : -1;
            }
            if (IsPowerFlashing) {
                int m = Max_Segments();
                int sum = UsedSegments + SpareSegments + OverSegments;
                if (sum > m)
                    sum = m;
                DrainStart = now;
                DrainLength = m > 0 ? Ftol_Int((double)sum / (double)m * 5.0) : 0;
            }
        }
    }
    RadarClass::AI(input, mouse);
}
// --- end m5.4 ---
