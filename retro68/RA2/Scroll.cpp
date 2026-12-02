// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ScrollClass of game.exe 1.006 (Scroll.cpp; Scroll.h).

#include "Mouse.h"

#include <windows.h>

#include "Ccini.h"
#include "Dsurface.h"
#include "Display.h"
#include "Externs.h"
#include "Options.h"
#include "Theater.h"
#include "ra2_platform.h"

namespace {

// 0x007F2BE8: the scroll distance per frame by speed index (8 slowest).
int const ScrollDistances[9] = {448, 384, 320, 256, 192, 128, 64, 32, 16};

// 0x007F2BD8 / 0x007F2BE0: the part of the screen's width / height at each
// side that counts as that side for the direction.
double const EdgeFractionX = 0.16;
double const EdgeFractionY = 0.21;

// 0x00AB7048..0x00AB7050: the acceleration timer (SystemTimer ticks,
// 0x0069A430; one tick between steps). The port counts 60 Hz ticks of
// GetTickCount.
DWORD StepTime = 0;
bool StepTimeSet = false;

bool Step_Due(void)
{
    DWORD now = GetTickCount();
    return !StepTimeSet || (now - StepTime) * 60 / 1000 >= 1;
}

void Step_Start(void)
{
    StepTime = GetTickCount();
    StepTimeSet = true;
}

// 0x00AB706C: the last edge direction (a 256-step facing).
int LastFacing = 0;

// Rules [AudioVisual] ScrollMultiplier (RulesClass +0x4D8, read by
// 0x00643E10; default 1.0). Read here until RulesClass has the field.
double Scroll_Multiplier(void)
{
    static double value = -1.0;
    if (value < 0.0)
        value = RuleINI != 0 ? RuleINI->Get_Double("AudioVisual", "ScrollMultiplier", 1.0) : 1.0;
    return value;
}

} // namespace

// game.exe 0x00669630 / 0x0066A290 (partial)
void ScrollClass::AI(unsigned &input, Point2D const &mouse)
{
    // 0x0066A290: the pointer shape over the map first (not while a
    // button is held: Display.cpp keeps the band and the drag), then the
    // edge scroll, whose arrows override it.
    if (!ScenarioInit)
        Display_Mouse_Over(mouse);
    if (AutoScroll && !ScenarioInit)
        Edge_Scroll(mouse);
    TabClass::AI(input, mouse);
}

// game.exe 0x00669EC0. The exe computes the direction with atan2
// (0x004BA600) toward one of the nine points the pointer snaps to; the
// eight around the centre give exactly the eight directions, which the
// port takes directly. The pointer shows the scroll arrow (vtable +0x4C:
// dir + 1, or dir + 9 "cannot scroll" at the map's edge).
void ScrollClass::Edge_Scroll(Point2D const &mouse)
{
    if (Scrolling)
        return;
    int x = mouse.X;
    int y = mouse.Y;
    int right = CompositeSurface->Get_Width() - 1
                + (SidebarSurface != 0 ? SidebarSurface->Get_Width() : 0);
    int bottom = CompositeSurface->Get_Height() - 1;
    bool edge = x < 1 || y < 1 || x >= right || y >= bottom;
    // The exe goes on with the last direction while the counter is not 0
    // and lowers it on its timer when called without the pointer (the
    // caller always passes it); the port stops at once when the pointer
    // leaves the edge.
    if (!edge) {
        SpeedCounter = 0;
        return;
    }
    {
        int w = ScreenRect.Width;
        int h = ScreenRect.Height;
        int sx = (double)x < w * EdgeFractionX ? -1 : (double)x > (1.0 - EdgeFractionX) * w ? 1 : 0;
        int sy = (double)y < h * EdgeFractionY ? -1 : (double)y > (1.0 - EdgeFractionY) * h ? 1 : 0;
        static int const Facings[3][3] = {{224, 0, 32}, {192, 0, 64}, {160, 128, 96}};
        LastFacing = Facings[sy + 1][sx + 1];
        if (sx == 0 && sy == 0)
            return;
    }
    int dir = ((LastFacing >> 4) + 1) >> 1 & 7;
    int speed = 8 - SpeedCounter;
    if (speed < Options.ScrollRate + 1) {
        speed = Options.ScrollRate + 1;
        SpeedCounter = 8 - speed;
    }
    // The right button held scrolls faster.
    if (GetKeyState(VK_RBUTTON) & 0x8000) {
        speed++;
        if (speed < 4)
            speed = 4;
        else if (speed > 8)
            speed = 8;
    }
    int one = 1;
    if (!Scroll_Map(dir, one, false)) {
        Override_Mouse_Shape(dir + 9, false);  // 0x0066A15D
    } else {
        Override_Mouse_Shape(dir + 1, false);  // 0x0066A172
        int distance = (int)((double)ScrollDistances[speed] * Scroll_Multiplier());
        Scroll_Map(dir, distance, true);
        if (Step_Due()) {
            Step_Start();
            SpeedCounter++;
        }
    }
}
