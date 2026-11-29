// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP).

#include "Externs.h"

#include <windows.h>

#include "Audio.h"
#include "ra2_platform.h"

// game.exe 0x00481BF0. After Init_Game the exe runs the menu (Select_Game,
// 0x005135F0) and the game loop until the player quits. Ported so far:
// Select_Game's front end (Init.cpp); a started game is not there yet.
// The main menu's opening transition (OwnerDraw::DrawCampaignMenuTransition,
// 0x005E5150, its end 0x005E5EC2) shows the pointer the start-up hid.
void Main_Game(void)
{
    if (Init_Game() != 0) {
        RA2LogAlways("Init_Game failed");
        return;
    }
    // The shell background under the main menu (Init_Game ended with it
    // too; which of Select_Game's eight Draw_Shell_Background calls comes
    // first is not traced yet).
    Draw_Shell_Background(0, true);
    RA2Log("Main menu background shown");
    int play = Select_Game();
    RA2Log("Select_Game returned %d", play);
    if (play != 0)
        RA2Log("unported: the game loop (Main_Game 0x00481BF0)");
}

// game.exe 0x00481FB0 (Game::CallBack): what runs while the game waits
// (menus, message boxes, transitions). Partial: the audio service
// (0x00406EA0) only; the queued-object call (0x00AF8FDC), the network
// (session types 1..4, 0x00482110, 0x005D0660) and the rest are not
// ported, the front end has none of them.
void Call_Back(void)
{
    Audio_Service();
}
