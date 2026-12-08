// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Conquer.cpp of game.exe 1.006 (assert path D:\Ra2\Conquer.CPP) and the
// game loop of MainLoop.CPP (Game::MainLoop 0x0053FBD0,
// Game::KeyboardProcess 0x005406E0).

#include "Externs.h"
#include "Sounddlg.h"

#include <stdlib.h>
#include <windows.h>

#include "Audio.h"
#include "Combat.h"  // m5.3 (Combat_Test_Setup)
#include "SpawnTest.h"  // m5.7 (temporary test harness, RA2_SPAWN_TEST)
void Persist_Techno_Test_Frame(void);  // m7.2 (PersistTechnoTest.cpp, RA2_PERSIST_TECHNO)
#include "PersistTest.h"  // Phase 7 (RA2_PERSIST_TEST, RA2_PERSIST_STATE)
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

bool GameActive = false;  // 0x00A40380 (inferred name; m6.4)
#include "CampaignPlay.h"  // campaign pass
#include "Production.h"  // perf (Phase 5)
#include "Type.h"        // perf (Phase 5)
#include "Unit.h"        // perf (Phase 5)
#include "Vocclass.h"    // perf (Phase 5)
#include "Vox.h"         // m6.2
#include "Saveload.h"    // m7.2 (Saveload_Autotest_Frame)
#include "GOptions.h"    // Phase 5 finishing pass (ui): the in-game menu
#include "Ownrdraw.h"    // Phase 5 finishing pass (ui): SessionInGame
#include "PersistVector.h"  // Phase 7 m7.2 (Persist_Logic_Test)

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
int LogicMaxFrame = 0;                // finishing pass (skirmish-ai): its frame number
int LogicFrames = 0;
DWORD RenderMilliseconds = 0;  // port: the time in Render, for the frame log
DWORD RenderMax = 0;           // port: the slowest Render (a complete redraw)
bool QuitRequested = false;

// game.exe 0x005406E0 (Game::KeyboardProcess, partial): the arrow keys.
// Escape (OptionsCommandClass) queues the OPTIONS event (0x00623550,
// GOptions.cpp); the menu opens after the frame (Special_Dialog). The
// hot keys (Tab 0x006818B0 and the command keys 0x00540C20) are not
// ported.
void Keyboard_Process(unsigned input)
{
    unsigned key = input & 0xFF;
    bool release = (input & WWKEY_RLS_BIT) != 0;
    switch (key) {
    case VK_ESCAPE:
        if (!release)
            Queue_Options();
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
    // m6.4 (0x0053FC69): the in-game music. With Options' in-game music
    // off the theme stops and stays off (-3); with it on and nothing
    // asked for, the theme AI picks a random one (-2).
    if (GameActive && Audio_Is_Available()) {
        int score = Theme.Score != -1 ? Theme.Score : Theme.Pending;
        if (!Options.InGameMusic) {
            if (score != -3) {
                Theme.Stop(true);
                Theme.Queue(-3);
            }
        } else if (score == -1) {
            Theme.Queue(-2);
        }
    }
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
    if (logic > LogicMax) {
        LogicMax = logic;
        LogicMaxFrame = Frame;  // finishing pass (skirmish-ai)
    }
    LogicFrames++;
    Super_Test_Logic_Time(logic);  // m5.9 test harness (the burst timing)
    RA2_PROF_BEGIN(RA2_PROF_AUDIO);  // perf (Phase 5): the audio service
    Call_Back();
    RA2_PROF_END(RA2_PROF_AUDIO);
    if (!ExitEventProcessed) {
        // 0x00540676: the reference tool reads the state here.
        Sync_Hash_Log();
        Frame++;
        // Port only (tests): RA2_MAX_FRAME=N logs "Frame limit N reached"
        // once at game frame N (tools/ai_seeds.sh: a game the AI should
        // have won by then fails through the script's fail_log).
        static int max_frame = -1;
        if (max_frame < 0) {
            char const *value = RA2GetEnv("RA2_MAX_FRAME");
            max_frame = value != 0 ? atoi(value) : 0;
        }
        if (max_frame > 0 && Frame == max_frame)
            RA2LogAlways("Frame limit %d reached", max_frame);
        // Port only (Phase 7 m7.2 test aid): RA2_PERSIST_LOGIC=N.
        Persist_Logic_Test(Frame);
        // Campaign pass (port only): the autotests' "tick N" waits for
        // this, so input sent then reaches frame N's input as when
        // ra2crc.exe sends it at frame N - 1's breakpoint (RA2CRC_INPUT).
        g_nRA2LogicTick = (unsigned int)Frame;
        // m7.2 (port only, tests): RA2_SAVE_AT_FRAME / RA2_LOAD_AT_FRAME.
        if (!Saveload_Autotest_Frame(Frame))
            QuitRequested = true;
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
    if (fast == 1) {
        used = wait;
        // Without the wait the Mac never hands the CPU to other processes
        // (macdbg's agent stopped answering in phase9-yr-ai on the
        // PowerBook): the load's yield, at most every 12 ticks.
        RA2LoadYield();
    }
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

// --- Phase 5 finishing pass (ui): the special dialogs ---
// 0x007D88E0: set at the game's start; cleared when the player gave up
// (the DESTRUCT event of a surrender), after which only a defeated player
// gets the menu again.
bool SurrenderAllowed = true;

// game.exe 0x00481850 (inferred name Special_Dialog): the dialog the
// OPTIONS event (or a menu) asked for, with the game paused. The menus
// chain through SpecialDialog: 1 the menu, 5 the game controls (then the
// menu again), 3 the leave question (2 leave: the EXIT event; 3
// surrender: DESTRUCT and EXIT; 4 observe: DESTRUCT; 5 restart), 4 and 6
// keyboard and sound (not ported: back to the game controls). The
// network cases 2, 7, 8 and 9 are not reached in a campaign or skirmish.
// ScenarioClass::PauseGame (0x0065C040) / ResumeGame (0x0065C140): the
// port's game stands still because nothing runs the logic meanwhile;
// their audio pause (0x00406E40/0x00406E70), the elapsed timer (Scen
// +0x614/+0x61C) and the tool tips are not ported.
void Special_Dialog(void)
{
    if (SpecialDialog == SDLG_NONE)
        return;
    if (SessionType != 0) {
        if (PlayerPtr == 0 || PlayerPtr->Victory.IsToLose || PlayerPtr->Victory.IsToWin ||
            PlayerPtr->Victory.IsToDie) {
            SpecialDialog = SDLG_NONE;
            return;
        }
        if (!SurrenderAllowed) {
            if (!PlayerPtr->IsDefeated) {
                SpecialDialog = SDLG_NONE;
                return;
            }
            SurrenderAllowed = true;
        }
    }
    // 0x004818BD: the Windows pointer for the dialogs (Release_Mouse),
    // then it comes back (it may be hidden over the tactical view).
    if (WWMouse != 0)
        WWMouse->Release_Mouse();
    if (WWMouse != 0)
        while (WWMouse->Get_Mouse_State() != 0)
            WWMouse->Show_Mouse();
    bool done = false;
    while (SpecialDialog != SDLG_NONE && !done) {
        switch (SpecialDialog) {
        case SDLG_OPTIONS:
            Game_Options_Process();
            if (SpecialDialog == SDLG_OPTIONS)
                done = true;
            break;
        case SDLG_ABORT:
            switch (Leave_Dialog()) {
            case 2:  // Verlassen
                Queue_Exit();
                break;
            case 3: {  // surrender (network)
                EventClass event(PlayerPtr->ArrayIndex, EVENT_DESTRUCT);
                Queue_Out_Event(event);
                SurrenderAllowed = false;
                Queue_Exit();
                break;
            }
            case 4: {  // observe (network)
                EventClass event(PlayerPtr->ArrayIndex, EVENT_DESTRUCT);
                Queue_Out_Event(event);
                SurrenderAllowed = false;
                break;
            }
            case 5:  // Neustart (campaign)
                PlayerRestarts = true;
                break;
            default:
                break;
            }
            done = true;
            break;
        case SDLG_KEYBOARD:
            RA2Log("unported: keyboard dialog (0x005DA360)");
            SpecialDialog = SDLG_GAME_CONTROLS;
            break;
        case SDLG_SOUND:
            Sound_Controls_Dialog();  // m6.4
            SpecialDialog = SDLG_GAME_CONTROLS;
            break;
        case SDLG_GAME_CONTROLS:
            Game_Controls_Dialog();
            if (SpecialDialog == SDLG_GAME_CONTROLS)
                SpecialDialog = SDLG_OPTIONS;
            break;
        default:
            RA2Log("unported: special dialog %d (0x00481850)", SpecialDialog);
            done = true;
            break;
        }
        if (MainWindow == NULL)
            done = true;
    }
    SpecialDialog = SDLG_NONE;
    // After the dialogs: the window, the whole screen again (0x00672DE0
    // and the map's complete redraw), ResumeGame.
    if (MainWindow != NULL)
        UpdateWindow(MainWindow);
    Map.Flag_To_Redraw(true);
    // 0x00481B92: the game's own pointer again (Capture_Mouse); the hide
    // before it for Session +0x2306 (a network game) is not ported.
    if (WWMouse != 0)
        WWMouse->Capture_Mouse();
    if (WWKeyboard != 0)
        WWKeyboard->Clear();
    KeyScrollFlags = 0;
    RA2LogAlways("Special dialogs closed, back to the game at frame %d", Frame);
}
// --- end Phase 5 finishing pass (ui) ---

// perf (Phase 5, port only): the samples of a type's weapon reports and
// of its warheads' explosion anims, read before the battle instead of at
// their first play (VocClass::Preload).
static void Preload_List(TypeList<int> const &list)
{
    for (int i = 0; i < list.Count(); i++)
        VocClass::Preload(list[i]);
}

static void Preload_Weapon_Sounds(TechnoTypeClass const *type)
{
    if (type == 0)
        return;
    // m6.3: the type's voices, move and death sounds too (the battle's
    // most frequent sounds besides the reports).
    Preload_List(type->VoiceSelect);
    Preload_List(type->VoiceMove);
    Preload_List(type->VoiceAttack);
    Preload_List(type->VoiceDie);
    Preload_List(type->VoiceFeedback);
    Preload_List(type->MoveSound);
    Preload_List(type->DieSound);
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
        LogicMaxFrame = 0;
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
        Persist_Test_Setup();     // Phase 7: RA2_PERSIST_TEST / RA2_PERSIST_STATE (PersistTest.cpp)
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
        // 0x00481BF0: do { r = MainLoop(); if (r && 0x0053F840()) break;
        // 0x00481850(); } while (!0x0053F840()); the special dialogs (the
        // in-game menu) open between two frames.
        SpecialDialog = SDLG_NONE;
        SurrenderAllowed = true;
        SessionInGame = true;  // 0x00672DE0 (Session +0x3080)
        // 0x00672E45: the game draws its pointer itself from now on
        // (MOUSE.SHP through MouseClass), the Windows pointer goes.
        if (WWMouse != 0 && !WWMouse->Is_Captured())
            WWMouse->Capture_Mouse();
        while (!Main_Loop()) {
            frames++;
            Spawn_Test_Frame();   // m5.7: RA2_SPAWN_ORDER (SpawnTest.cpp, temporary)
            Persist_Techno_Test_Frame();  // m7.2: RA2_PERSIST_TECHNO (PersistTechnoTest.cpp, test aid)
            Campaign_Play_Frame();  // campaign pass: RA2_PLAY (CampaignPlay.cpp, test harness)
            Special_Dialog();
            if (Game_End_Pending())
                break;
        }
        SessionInGame = false;  // 0x00672E70 (in 0x0053F840 before Do_Win / Do_Lose)
        VoxClass::Reset();      // m6.2: 0x00672E70 stops EVA and empties its queues
        VocClass::Clear_Positional();  // m6.3: 0x00672EAD, the kept sounds end
        // 0x00672EDD: the Windows pointer again (Release_Mouse); the exe
        // then hides it (+0x0C) for the score screen, which the port does
        // not, since its screens after the game show no pointer of their own.
        Map.Set_Default_Mouse(MOUSE_NORMAL, false);
        if (WWMouse != 0 && WWMouse->Is_Captured())
            WWMouse->Release_Mouse();
        DWORD elapsed = GetTickCount() - start;
        RA2Log("Game loop ended after %d frames (%lu ms, %lu ms in Render, slowest %lu ms)", frames,
               (unsigned long)elapsed, (unsigned long)RenderMilliseconds, (unsigned long)RenderMax);
        // m5.1: the logic's time per frame (Logic.AI + Queue_AI, with the
        // triggers, teams and combat inside LogicClass::AI).
        RA2Log("Logic: %d frames, %lu us in all, %lu us per frame, slowest %lu us, game frame %d",
               LogicFrames, LogicMicroseconds,
               LogicFrames > 0 ? LogicMicroseconds / (unsigned long)LogicFrames : 0UL, LogicMax, Frame);
        RA2Log("Logic: the slowest frame was %d", LogicMaxFrame);  // finishing pass (skirmish-ai)
        RA2Log("Triggers and teams: %d actions fired over %d frames", TriggerScen.TriggerFires, frames);  // m5.6
        // m5.9: Do_Win / Do_Lose and the score screen (HouseWin.cpp).
        if (Game_End_Run((unsigned long)(elapsed / 1000)) && MainWindow != NULL)
            continue;  // campaign pass 2: the next mission or the replay
        break;
    }
    GameActive = false;  // m6.4: 0x00481BF0 after the game loop
    Theme.Stop(true);
    // Phase 5 finishing pass (ui): the session type stays (0x00481BF0
    // clears it only for recordings and the modem/network kinds), so
    // Select_Game returns to the skirmish set-up after a skirmish.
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
