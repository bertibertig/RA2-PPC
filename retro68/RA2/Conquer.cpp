// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP).

#include "Externs.h"
#include "Dsurface.h"
#include "Movie.h"
#include "Wwmous.h"

#include <windows.h>

#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

// Port only, until the main menu dialog is reconstructed (Phase 3): the
// TV screen of the main menu. The exe's menu (0x00516F00) gives its
// owner-drawn Static control 1818 the looping movie Ra2ts_s (640x480) or
// Ra2ts_l; the control's procedure (0x005F2B50) creates the handle on the
// Alternate surface at the control's position, advances it on a 34 ms
// timer and starts it again at the end ("Looping movie"), and the common
// owner-draw paint (0x005EE460) copies the control's area from Alternate
// to Primary. The control sits at the shell origin (measured against
// ra2ref: the movie covers MNSCRN*.SHP at 0,0 at 800x600).
class Menu_TV
{
public:
    Menu_TV(void) : Handle(0), LastTick(0) {}
    ~Menu_TV(void) { delete Handle; }

    void Start(void)
    {
        Handle = Create_Movie_Handle(ScreenRect.Width == 640 ? "Ra2ts_s" : "Ra2ts_l", AlternateSurface, 0);
        if (Handle == 0) {
            RA2Log("port: no TV movie");
            return;
        }
        int x = ScreenRect.Width > 800 ? (ScreenRect.Width - 800) / 2 : 0;
        int y = ScreenRect.Height > 600 ? (ScreenRect.Height - 600) / 2 : 0;
        Area = Make_Rect(x, y, Handle->Width, Handle->Height);
        Handle->Set_Position(x, y);
        LastTick = GetTickCount();
    }

    void Service(void)
    {
        if (Handle == 0 || GetTickCount() - LastTick < 34)
            return;
        LastTick = GetTickCount();
        Handle->Advance();
        // WM_PAINT of the control: Alternate to Primary
        PrimarySurface->Copy_From(Area, *AlternateSurface, Area, false, true);
        if (Handle->Is_Finished()) {
            RA2Log("Looping movie");
            Handle->Goto(1);
        }
    }

private:
    MovieHandle *Handle;
    Rect Area;
    DWORD LastTick;
};

// Port only, until the menu is reconstructed (Phase 3): keep the window
// with what start-up drew (the title screen) for a while, or until the
// autotest script ends, as the original shows it while it loads.
void Hold_Screen(DWORD milliseconds, Menu_TV *tv)
{
    DWORD start = GetTickCount();
    MSG message;
    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                return;
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (MainWindow == NULL || RA2AutotestShouldQuit())
            return;
        if (!RA2AutotestActive() && GetTickCount() - start >= milliseconds) {
            RA2Log("port: screen held %lu ms, closing", (unsigned long)milliseconds);
            return;
        }
        if (tv != 0)
            tv->Service();
        Sleep(5);
    }
}

} // namespace

// game.exe 0x00481BF0. After Init_Game the exe runs the menu (Select_Game,
// 0x005135F0) and the game loop until the player quits. Until those are
// ported, the screen start-up left (the title) stays up.
void Main_Game(void)
{
    if (Init_Game() != 0) {
        RA2LogAlways("Init_Game failed");
        return;
    }
    RA2Log("unported: Select_Game (0x005135F0) and the main loop");
    // Select_Game draws the main-menu background first (0x00513A4F:
    // Draw_Shell_Background(NULL, true)); its dialogs are Phase 3.
    Draw_Shell_Background(0, true);
    RA2Log("Main menu background shown");
    // The main menu's transition (OwnerDraw::DrawCampaignMenuTransition,
    // 0x005E5150; loop 0x005E5EC2) shows the pointer the start-up hid:
    // the mouse is not captured in the shell, so Show_Mouse shows the
    // window's class cursor (docs/findings.md "Mouse cursor (m2.3)").
    if (WWMouse != 0)
        while (WWMouse->Get_Mouse_State() != 0)
            WWMouse->Show_Mouse();
    Menu_TV tv;
    tv.Start();
    Hold_Screen(12000, &tv);
}
