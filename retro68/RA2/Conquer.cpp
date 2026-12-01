// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP) and the
// game loop of MainLoop.CPP (Game::MainLoop 0x0053FBD0,
// Game::KeyboardProcess 0x005406E0).

#include "Externs.h"

#include <stdlib.h>
#include <windows.h>

#include "Audio.h"
#include "Combat.h"  // m5.3 (Combat_Test_Setup)
#include "SpawnTest.h"  // m5.7 (temporary test harness, RA2_SPAWN_TEST)
#include "SpawnManager.h"  // m5.7-rocket (Rocket_Test_Setup)
#include "Scenario.h"
#include "Keyboard.h"
#include "Mouse.h"
#include "Display.h"  // m5.1
#include "Event.h"    // m5.1
#include "Logic.h"    // m5.1
#include "Queue.h"    // m5.1
#include "House.h"    // m5.1
#include "Techno.h"   // m5.1
#include "Typelist.h" // m5.1
#include "Options.h"
#include "Session.h"
#include "Tactical.h"
#include "Team.h"  // m5.6
#include "Theme.h"
#include "Trigger.h"  // m5.6
#include "Super.h"    // m5.9
#include "House.h"  // m5.6
#include "Wwmous.h"
#include "ra2_platform.h"
#include "ra2_prof.h"
#include "ra2_trace.h"  // campaign pass (g_nRA2LogicTick)
#include "CampaignPlay.h"  // campaign pass
#include "Production.h"  // perf (Phase 5)
#include "Type.h"        // perf (Phase 5)
#include "Unit.h"        // perf (Phase 5)
#include "Vocclass.h"    // perf (Phase 5)

// 0x00A40D2C, the game's frame counter (m5.1: MainLoop adds one per logic
// frame; m5.6: Read_Scenario sets it to 0). Every milestone's timers and
// the facings count it (Ftimer.h, Facing.h).
int Frame = 0;

namespace {

// m5.1: the command keys of the selection (0x00540C20 with the default
// KEYBOARD.INI keys: S StopCommandClass, X ScatterCommandClass, D
// DeployCommandClass): the event for every selected techno of the
// player's.
void Selection_Event(EventType type)
{
    int queued = 0;
    for (int i = 0; i < CurrentObjects.Count(); i++) {
        ObjectClass *object = CurrentObjects[i];
        if (object == 0 || !object->Is_Techno() || PlayerPtr == 0 || object->Owner() != PlayerPtr)
            continue;
        if (static_cast<TechnoClass *>(object)->Queue_Event(type))
            queued++;
    }
    RA2Log("Command key: %s for %d selected", Event_Name(type), queued);
}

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

unsigned long LogicMicroseconds = 0;  // port (m5.1): the time in Logic.AI and Queue_AI
unsigned long LogicMax = 0;           // port: the slowest logic frame
int LogicFrames = 0;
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
    // m5.1: the selection's command keys on the press, without modifiers.
    case 'S':
    case 'X':
    case 'D':
        if (!release && (input & (WWKEY_SHIFT_BIT | WWKEY_CTRL_BIT | WWKEY_ALT_BIT)) == 0)
            Selection_Event(key == 'S' ? EVENT_IDLE : key == 'X' ? EVENT_SCATTER : EVENT_DEPLOY);
        break;
    default:
        break;
    }
}

// game.exe 0x0053FBD0 (Game::MainLoop, partial): one frame. Ported: the
// input (GScreenClass::Input 0x004E09D0: the key and the pointer into
// Map.AI; m5.1: the mouse keys into the tactical view), the keyboard and
// the arrow-key scrolling, the tactical view's move and
// GScreenClass::Render; then (m5.1, in the exe's order) LogicClass::AI
// (0x0053D890), the event queue (Queue_AI 0x00623770), Call_Back, the
// frame counter (0x00540676: not while an EXIT event ran) and the wait
// for the frame timer (0x00540960). The frame CRC (0x00629FA0) runs for
// recordings and network games only, not here; the port's sync hash is
// logged at the counter (RA2_CRC_LOG, Queue.cpp). The distance modifiers
// (keys 0x00A40BAC..0x00A40BB8: a whole map width, or the rules' speed),
// the message list, the save/record paths and the network are not
// ported.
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
    // m5.1: the mouse keys (DisplayClass, 0x0066A400) with the point they
    // were queued with.
    if ((input & 0xFF) == VK_LBUTTON || (input & 0xFF) == VK_RBUTTON)
        Display_Mouse_Key(input, WWKeyboard->MouseQX, WWKeyboard->MouseQY);
    else if (input != 0)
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
    DWORD render = GetTickCount();
    RA2_PROF_BEGIN(RA2_PROF_TACTICAL);
    Map.Render();
    RA2_PROF_END(RA2_PROF_TACTICAL);
    DWORD took = GetTickCount() - render;
    RenderMilliseconds += took;
    if (took > RenderMax)
        RenderMax = took;

    // m5.1: the logic (0x00540504), the events (0x00540643), Call_Back,
    // the frame counter.
    unsigned long logic = RA2Microseconds();
    RA2_PROF_BEGIN(RA2_PROF_LOGIC);
    Logic_FPU_Enter();  // the exe's chop mode (Logic.h)
    Logic.AI();
    Queue_AI();
    Logic_FPU_Leave();
    RA2_PROF_END(RA2_PROF_LOGIC);
    logic = RA2Microseconds() - logic;
    LogicMicroseconds += logic;
    if (logic > LogicMax)
        LogicMax = logic;
    LogicFrames++;
    Super_Test_Logic_Time(logic);  // m5.9 test harness (the burst timing)
    RA2_PROF_BEGIN(RA2_PROF_AUDIO);  // perf (Phase 5): the audio service
    Call_Back();
    RA2_PROF_END(RA2_PROF_AUDIO);
    if (!ExitEventProcessed) {
        // 0x00540676: the reference tool reads the state here.
        Sync_Hash_Log();
        Frame++;
        // Campaign pass (port only): the autotests' "tick N" waits for
        // this, so input sent then reaches frame N's input as when
        // ra2crc.exe sends it at frame N - 1's breakpoint (RA2CRC_INPUT).
        g_nRA2LogicTick = (unsigned int)Frame;
    } else {
        QuitRequested = true;
    }
    // m5.9: 0x0053F840 after MainLoop: a won or lost game leaves the loop
    // (Do_Win / Do_Lose run after it, Run_Game).
    if (Game_End_Pending())
        QuitRequested = true;

    // The frame lasts `rate` ticks of 1/60 s from its start.
    DWORD wait = ((DWORD)Frame_Rate_Ticks() * 1000 + 59) / 60;
    DWORD used = GetTickCount() - start;
    // Campaign pass (port only, tests): RA2_FAST=1 runs the frames without
    // the timer wait (long scripted playthroughs on the host).
    static int fast = -1;
    if (fast < 0) {
        char const *value = RA2GetEnv("RA2_FAST");
        fast = value != 0 && *value == '1' ? 1 : 0;
    }
    if (fast == 1)
        used = wait;
    if (used < wait) {
        RA2_PROF_BEGIN(RA2_PROF_IDLE);
        Sleep(wait - used);
        RA2_PROF_END(RA2_PROF_IDLE);
    }
    // m5.6: 0x006ECF10 after the wait, the tags and triggers that expired
    // during the frame.
    Delete_Expired_Triggers();
    return QuitRequested;
}

// perf (Phase 5, port only): the samples of a type's weapon reports and
// of its warheads' explosion anims, read before the battle instead of at
// their first play (VocClass::Preload).
static void Preload_Weapon_Sounds(TechnoTypeClass const *type)
{
    if (type == 0)
        return;
    TechnoTypeClass *t = const_cast<TechnoTypeClass *>(type);
    for (int w = 0; w < TechnoTypeClass::MAX_WEAPONS; w++) {
        WeaponTypeClass *weapon = t->Weapons[w].WeaponType;
        if (weapon == 0)
            continue;
        for (int r = 0; r < weapon->Report.Count(); r++)
            VocClass::Preload(weapon->Report[r]);
        if (weapon->Warhead != 0) {
            for (int a = 0; a < weapon->Warhead->AnimList.Count(); a++) {
                AnimTypeClass *anim = weapon->Warhead->AnimList[a];
                if (anim != 0)
                    VocClass::Preload(anim->StartSound);
            }
        }
    }
}

// The skirmish started by Select_Game: the game screen, then MainLoop
// until the player leaves (game.exe 0x00481BF0's inner loop:
// do { r = MainLoop(); } while (!r && !0x0053F840()); then the game's
// clean-up).
void Run_Game(void)
{
    // Campaign pass 2: Do_Win / Do_Lose may start the next mission or the
    // replay (Start_Scenario inside them); the exe's loop then goes on
    // with MainLoop. Port: the screen set-up below runs again for it.
    for (;;) {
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
        LogicMicroseconds = 0;
        LogicMax = 0;
        LogicFrames = 0;
        Map.Flag_To_Redraw(true);
        DWORD start = GetTickCount();
        int frames = 0;
        // Port only: the autotests' wait_log waits for this line.
        RA2LogAlways("Game loop started");
        Log_Selectable_Points();  // m5.1 test aid
        Combat_Test_Setup();      // m5.3: RA2_COMBAT_TEST (Combat.cpp)
        Spawn_Test_Setup();       // m5.7-jumpjet: RA2_SPAWN_TEST (SpawnTest.cpp, temporary)
        Rocket_Test_Setup();      // m5.7-rocket: RA2_ROCKET_TEST (RocketTest.cpp)
        // perf (Phase 5, port only): the buildup shapes of the buildings the
        // MCVs deploy into, read ahead (Building_Type_Prefetch_Buildup), and
        // the samples of the start objects' weapon reports and their
        // warheads' explosion anims (VocClass::Preload).
        for (int i = 0; i < Logic.Count(); i++) {
            if (Logic[i] != 0 && Logic[i]->What_Am_I() == RTTI_UNIT) {
                UnitTypeClass const *type = ((UnitClass *)Logic[i])->Type;
                if (type != 0 && type->DeploysInto != 0)
                    Building_Type_Prefetch_Buildup(type->DeploysInto);
            }
            if (Logic[i] != 0 && Logic[i]->Is_Techno())
                Preload_Weapon_Sounds(Logic[i]->Techno_Type_Class());
        }
        while (!Main_Loop()) {
            frames++;
            Spawn_Test_Frame();   // m5.7: RA2_SPAWN_ORDER (SpawnTest.cpp, temporary)
            Campaign_Play_Frame();  // campaign pass: RA2_PLAY (CampaignPlay.cpp, test harness)
        }
        DWORD elapsed = GetTickCount() - start;
        RA2Log("Game loop ended after %d frames (%lu ms, %lu ms in Render, slowest %lu ms)", frames,
               (unsigned long)elapsed, (unsigned long)RenderMilliseconds, (unsigned long)RenderMax);
        // m5.1: the logic's time per frame (Logic.AI + Queue_AI, with the
        // triggers, teams and combat inside LogicClass::AI).
        RA2Log("Logic: %d frames, %lu us in all, %lu us per frame, slowest %lu us, game frame %d",
               LogicFrames, LogicMicroseconds,
               LogicFrames > 0 ? LogicMicroseconds / (unsigned long)LogicFrames : 0UL, LogicMax, Frame);
        RA2Log("Triggers and teams: %d actions fired over %d frames", TriggerScen.TriggerFires, frames);  // m5.6
        // m5.9: Do_Win / Do_Lose and the score screen (HouseWin.cpp).
        if (Game_End_Run((unsigned long)(elapsed / 1000)) && MainWindow != NULL)
            continue;  // campaign pass 2: the next mission or the replay
        break;
    }
    RA2Log("unported: the game's clean-up after the loop (0x00481850)");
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
