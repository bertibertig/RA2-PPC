// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP).

#include "Externs.h"

#include "ra2_platform.h"

// game.exe 0x00481BF0. After Init_Game the exe runs the menu (Select_Game,
// 0x005135F0) and the game loop until the player quits. Phase 1 shows the
// test frame with what Init_Game loaded instead.
void Main_Game(void)
{
    if (Init_Game() != 0) {
        RA2LogAlways("Init_Game failed");
        return;
    }
    RA2Log("unported: Select_Game (0x005135F0) and the main loop");
    Phase1_Show_Test_Frame();
}
