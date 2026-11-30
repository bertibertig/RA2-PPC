// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP) and the
// game loop of MainLoop.CPP (Game::MainLoop 0x0053FBD0,
// Game::KeyboardProcess 0x005406E0).

#include "Externs.h"

#include <stdlib.h>
#include <windows.h>

#include "Audio.h"
#include "Combat.h"  // m5.3 TEMPORARY
#include "Scenario.h"
#include "Keyboard.h"
#include "Mouse.h"
#include "Options.h"
#include "Session.h"
#include "Tactical.h"
#include "Team.h"  // m5.6
#include "Theme.h"
#include "Trigger.h"  // m5.6
#include "House.h"  // m5.6
#include "Wwmous.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

// m5.6: the frame count (0x00A40D2C, Frame); Read_Scenario sets it to 0.
int Frame = 0;

namespace {

// m5.6 (temporary until m5.1's LogicClass::AI lands): the time the
// trigger and team work took, for the frame log.
DWORD TriggerMilliseconds = 0;
DWORD TriggerMax = 0;

// 0x00A6EBDC: the arrow keys held (bit 0x100 left, 0x1000 right, 0x01 up,
// 0x10 down), set and cleared by KeyboardProcess.
unsigned KeyScrollFlags = 0;

// 0x007DFB70: the keyboard scroll distance per frame in pixels.
int const KeyScrollDistance = 21;

// game.exe 0x0053FBD0: the frame timer (0x00839990 start, 0x00839998
// rate) runs in 60 Hz ticks; MainLoop sets its rate to Options.GameSpeed
// (0x00A40B18; 0 = no wait), the campaign forces 2 (30 frames a second).
// Port: the loop waits for it at the end of the frame (the exe's wait
// sits with the logic, Phase 5).
int Frame_Rate_Ticks(void)
{
    if (SessionType == 0)
        return 2;
    return Options.GameSpeed < 0 ? 0 : Options.GameSpeed;
}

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
    // --- m5.3 TEMPORARY (until m5.1's LogicClass::AI runs the objects'
    // AI): the combat objects' AI (bullets, anims, the technos' firing)
    // while RA2_COMBAT_TEST is set (Combat.cpp). ---
    if (Combat_Test_Active())
        Combat_Logic_AI();
    // --- end m5.3 TEMPORARY ---
    // ---- m5.6 temporary block (until m5.1's LogicClass::AI): the trigger
    // and team part of the logic (0x0053D890), the houses' triggers
    // (HouseClass::AI 0x004E4B72), the deferred deletes; then the frame.
    {
        DWORD logic = GetTickCount();
        Triggers_AI();
        for (int i = 0; i < Houses.Count(); i++)
            House_Triggers_AI(Houses[i]);
        Teams_AI();
        Delete_Expired_Triggers();
        Frame++;
        DWORD used = GetTickCount() - logic;
        TriggerMilliseconds += used;
        if (used > TriggerMax)
            TriggerMax = used;
    }
    // ---- m5.6 end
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

    // The frame lasts `rate` ticks of 1/60 s from its start.
    DWORD wait = ((DWORD)Frame_Rate_Ticks() * 1000 + 59) / 60;
    DWORD used = GetTickCount() - start;
    if (used < wait) {
        RA2_PROF_BEGIN(RA2_PROF_IDLE);
        Sleep(wait - used);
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
    // The view: Multiplayer_Start centred it on the player's start units
    // (DisplayClass::Center_Map 0x0049C670) during the load.
    // The display chain's screen set-up as Set_Display_Mode (0x005434E0)
    // ends it (the surfaces and Set_View_Dimensions ran in One_Time):
    // the gadgets, the sidebar on, the buttons placed (m4.3).
    Map.Init_IO();
    Map.Activate(1);
    Map.Reposition_Buttons();
    RenderMilliseconds = 0;
    RenderMax = 0;
    TriggerMilliseconds = 0;  // m5.6
    TriggerMax = 0;           // m5.6
    Map.Flag_To_Redraw(true);
    DWORD start = GetTickCount();
    int frames = 0;
    // Port only: the autotests' wait_log waits for this line.
    RA2LogAlways("Game loop started");
    Combat_Test_Setup();  // m5.3 TEMPORARY: RA2_COMBAT_TEST (Combat.cpp)
    while (!Main_Loop()) {
        frames++;
    }
    DWORD elapsed = GetTickCount() - start;
    RA2Log("Game loop ended after %d frames (%lu ms, %lu ms in Render, slowest %lu ms)", frames,
           (unsigned long)elapsed, (unsigned long)RenderMilliseconds, (unsigned long)RenderMax);
    // m5.6
    RA2Log("Triggers and teams: %lu ms over %d frames (slowest %lu ms), %d actions fired", (unsigned long)TriggerMilliseconds,
           frames, (unsigned long)TriggerMax, TriggerScen.TriggerFires);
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
