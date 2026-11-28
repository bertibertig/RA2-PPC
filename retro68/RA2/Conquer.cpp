// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP).

#include "Externs.h"
#include "Wwmous.h"

#include <windows.h>

#include "ra2_platform.h"

// game.exe 0x00481BF0. After Init_Game the exe runs the menu (Select_Game,
// 0x005135F0) and the game loop until the player quits. Ported so far:
// Select_Game up to the main menu (Main_Menu, Init.cpp); what it returns
// is only logged.
void Main_Game(void)
{
    if (Init_Game() != 0) {
        RA2LogAlways("Init_Game failed");
        return;
    }
    RA2Log("unported: Select_Game (0x005135F0) after the main menu, and the main loop");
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
    int choice = Main_Menu();
    RA2Log("Main menu result %d", choice);
}
