// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP).

#include "Externs.h"
#include "Wwmous.h"

#include <windows.h>

#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

// Port only, until the menu is reconstructed (Phase 3): keep the window
// with what start-up drew (the title screen) for a while, or until the
// autotest script ends, as the original shows it while it loads.
void Hold_Screen(DWORD milliseconds)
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
        Sleep(10);
    }
}

// Port only: let the title stay up until its end time (the original goes on
// loading meanwhile and its menu waits for that time), with the messages
// pumped.
void Hold_Title(void)
{
    MSG message;
    while (Audio_Get_Time() < TitleScreenEndTime) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                return;
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (MainWindow == NULL || RA2AutotestShouldQuit())
            return;
        Sleep(10);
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
    Hold_Title();
    Draw_Shell_Background(0, true);
    RA2Log("Main menu background shown");
    // The main menu's transition (OwnerDraw::DrawCampaignMenuTransition,
    // 0x005E5150; loop 0x005E5EC2) shows the pointer the start-up hid:
    // the mouse is not captured in the shell, so Show_Mouse shows the
    // window's class cursor (docs/findings.md "Mouse cursor (m2.3)").
    if (WWMouse != 0)
        while (WWMouse->Get_Mouse_State() != 0)
            WWMouse->Show_Mouse();
    Hold_Screen(8000);
}
