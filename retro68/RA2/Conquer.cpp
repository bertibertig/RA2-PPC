// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP) and the
// game loop of MainLoop.CPP (Game::MainLoop 0x0053FBD0,
// Game::KeyboardProcess 0x005406E0).

#include "Externs.h"

#include <stdlib.h>
#include <windows.h>

#include "Audio.h"
#include "Scenario.h"
#include "Keyboard.h"
#include "Mouse.h"
#include "Session.h"
#include "Tactical.h"
#include "Theme.h"
#include "Wwmous.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

namespace {

// 0x00A6EBDC: the arrow keys held (bit 0x100 left, 0x1000 right, 0x01 up,
// 0x10 down), set and cleared by KeyboardProcess.
unsigned KeyScrollFlags = 0;

// 0x007DFB70: the keyboard scroll distance per frame in pixels.
int const KeyScrollDistance = 21;

// Port: the frame pacing of the view-only loop (the exe's game speed
// timer and the logic follow with Phase 5).
DWORD const FrameMilliseconds = 1000 / 30;

bool LogicLogged = false;
DWORD RenderMilliseconds = 0;  // port: the time in Render, for the frame log
DWORD RenderMax = 0;           // port: the slowest Render (a complete redraw)
bool QuitRequested = false;

// game.exe 0x005406E0 (Game::KeyboardProcess, partial): the arrow keys.
// Escape opens the options menu in the exe (0x00623550); the port, which
// has no in-game options menu yet, ends the game there and returns to the
// main menu (port-only, documented in docs/findings.md). The hot keys
// (Tab 0x006818B0 and the command keys 0x00540C20) are not ported.
void Keyboard_Process(unsigned input)
{
    unsigned key = input & 0xFF;
    bool release = (input & WWKEY_RLS_BIT) != 0;
    switch (key) {
    case VK_ESCAPE:
        if (!release) {
            RA2Log("Escape: back to the menu (port: stands in for the options menu 0x00623550)");
            QuitRequested = true;
        }
        break;
    case VK_LEFT:
        KeyScrollFlags = release ? KeyScrollFlags & ~0x100u : KeyScrollFlags | 0x100u;
        break;
    case VK_RIGHT:
        KeyScrollFlags = release ? KeyScrollFlags & ~0x1000u : KeyScrollFlags | 0x1000u;
        break;
    case VK_UP:
        KeyScrollFlags = release ? KeyScrollFlags & ~0x1u : KeyScrollFlags | 0x1u;
        break;
    case VK_DOWN:
        KeyScrollFlags = release ? KeyScrollFlags & ~0x10u : KeyScrollFlags | 0x10u;
        break;
    default:
        break;
    }
}

// game.exe 0x0053FBD0 (Game::MainLoop, partial): one frame. Ported: the
// input (GScreenClass::Input 0x004E09D0: the key and the pointer into
// Map.AI), the keyboard and the arrow-key scrolling, the tactical view's
// move and GScreenClass::Render. The logic (LogicClass::AI, the houses,
// the event queue and the frame CRC, 0x00540960 ..) is Phase 5: skipped
// and logged once. The distance modifiers (keys 0x00A40BAC..0x00A40BB8:
// a whole map width, or the rules' speed) are not ported.
bool Main_Loop(void)
{
    DWORD start = GetTickCount();
    Process_Windows_Messages();
    if (MainWindow == NULL)
        return true;
    unsigned input = 0;
    if (WWKeyboard != 0 && WWKeyboard->Check() != 0)
        input = WWKeyboard->Get();
    Point2D mouse = {0, 0};
    if (WWMouse != 0)
        mouse = WWMouse->Get_Mouse_XY();
    Map.AI(input, mouse);
    if (input != 0)
        Keyboard_Process(input);

    int distance = KeyScrollDistance;
    if (KeyScrollFlags & 0x100)
        Map.Scroll_Map(6, distance, true);
    if (KeyScrollFlags & 0x1000)
        Map.Scroll_Map(2, distance, true);
    if (KeyScrollFlags & 0x1)
        Map.Scroll_Map(0, distance, true);
    if (KeyScrollFlags & 0x10)
        Map.Scroll_Map(4, distance, true);

    // vtable +0x44 (0x006A2DD0): the view moves to its target.
    if (TacticalMap != 0)
        TacticalMap->AI();
    if (!LogicLogged) {
        LogicLogged = true;
        RA2Log("unported: the game logic of MainLoop (LogicClass::AI, houses, events, frame CRC; "
               "Phase 5)");
    }
    DWORD render = GetTickCount();
    RA2_PROF_BEGIN(RA2_PROF_TACTICAL);
    Map.Render();
    RA2_PROF_END(RA2_PROF_TACTICAL);
    DWORD took = GetTickCount() - render;
    RenderMilliseconds += took;
    if (took > RenderMax)
        RenderMax = took;
    Call_Back();

    DWORD used = GetTickCount() - start;
    if (used < FrameMilliseconds) {
        RA2_PROF_BEGIN(RA2_PROF_IDLE);
        Sleep(FrameMilliseconds - used);
        RA2_PROF_END(RA2_PROF_IDLE);
    }
    return QuitRequested;
}

// The skirmish started by Select_Game: the game screen, then MainLoop
// until the player leaves (game.exe 0x00481BF0's inner loop:
// do { r = MainLoop(); } while (!r && !0x0053F840()); then the game's
// clean-up).
void Run_Game(void)
{
    QuitRequested = false;
    KeyScrollFlags = 0;
    // Port stand-in for the skirmish house set-up (0x0065FBB0, unported),
    // which centres the view on the player's start waypoint through
    // SetTacticalPosition once LocalSize is known. The exe picks the
    // player's (or a random) start; the port takes waypoint 0, or the one
    // in RA2_START_WP (host debugging).
    if (SessionType == 5 && TacticalMap != 0) {
        char const *env = getenv("RA2_START_WP");
        int start = env != 0 ? atoi(env) : 0;
        if (Scen.Is_Waypoint_Valid(start)) {
            CellStruct cell = Scen.Get_Waypoint(start);
            CoordStruct coord = {cell.X * 256 + 128, cell.Y * 256 + 128, 0};
            // 0x0065CDD0 takes Z from MapClass::GetCellFloorHeight
            // (0x0055A280); the port uses the flat-cell value (the ramp
            // planes of CellClass::GetFloorHeight 0x004706C0 follow with
            // the objects).
            CellClass *ptr = Map.Cell_Ptr(cell.X, cell.Y);
            if (ptr != 0)
                coord.Z = ptr->Level * 104;
            TacticalMap->Set_Tactical_Position(coord);
            RA2Log("port: view on start waypoint %d (%d,%d) (stands in for 0x0065FBB0)", start,
                   cell.X, cell.Y);
        }
    }
    // The display chain's screen set-up as Set_Display_Mode (0x005434E0)
    // ends it (the surfaces and Set_View_Dimensions ran in One_Time):
    // the gadgets, the sidebar on, the buttons placed (m4.3).
    Map.Init_IO();
    Map.Activate(1);
    Map.Reposition_Buttons();
    RenderMilliseconds = 0;
    RenderMax = 0;
    Map.Flag_To_Redraw(true);
    DWORD start = GetTickCount();
    int frames = 0;
    // Port only: the autotests' wait_log waits for this line.
    RA2LogAlways("Game loop started");
    while (!Main_Loop()) {
        frames++;
    }
    DWORD elapsed = GetTickCount() - start;
    RA2Log("Game loop ended after %d frames (%lu ms, %lu ms in Render, slowest %lu ms)", frames,
           (unsigned long)elapsed, (unsigned long)RenderMilliseconds, (unsigned long)RenderMax);
    RA2Log("unported: the game's clean-up after the loop (0x00481850, scores)");
    Theme.Stop(true);
    SessionType = 0;
}

} // namespace

// game.exe 0x00481BF0. After Init_Game the exe runs the menu (Select_Game,
// 0x005135F0) and, when it starts a game, the game loop; then the menu
// again until the player quits. The main menu's opening transition
// (OwnerDraw::DrawCampaignMenuTransition, 0x005E5150, its end 0x005E5EC2)
// shows the pointer the start-up hid.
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
    for (;;) {
        int play = Select_Game();
        RA2Log("Select_Game returned %d", play);
        if (play == 0 || MainWindow == NULL)
            break;
        Run_Game();
        if (MainWindow == NULL)
            break;
        Draw_Shell_Background(0, true);
    }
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
