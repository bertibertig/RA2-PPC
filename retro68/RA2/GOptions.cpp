// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GOptions.CPP of game.exe 1.006 (assert path D:\Ra2\GOptions.CPP): the
// in-game options menu Escape opens (GameOptionsClass, 0x004DD7D0..
// 0x004DE180) and the "really leave?" question; Conquer.cpp's special
// dialog runner (0x00481850) calls them. The game controls dialog
// (0x004CF920) is in GameDlg.cpp. Names are inferred
// (re/symbols/functions.csv); docs/findings.md "In-game options menu
// (Phase 5 finishing pass)".

#include "Externs.h"

#include <windows.h>

#include "Event.h"
#include "GOptions.h"
#include "House.h"
#include "Loaddlg.h"
#include "Mouse.h"
#include "Ownrdraw.h"
#include "Queue.h"
#include "Session.h"
#include "Stringtable.h"
#include "Super.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

int SpecialDialog = 0;  // 0x00A40D48 (SDLG_*; GOptions.h)

namespace {

char const kFile[] = "D:\\Ra2\\GOptions.CPP";

// The two answers of the leave question (0x00A40E1C / 0x00A40E20): what
// its buttons 0x6C9 and 0x712 return.
int LeaveAnswer = 0;
int SecondAnswer = 0;

void Set_Button_Text(HWND dialog, int id, char const *label, int line)
{
    HWND window = GetDlgItem(dialog, id);
    if (window != NULL)
        SendMessageA(window, 0x4B2, 0, (LPARAM)StringTable::LoadString(label, 0, kFile, line));
}

// game.exe 0x004DDE00 (inferred name Set_Load_Buttons, __fastcall
// dialog): campaign and skirmish enable "Laden" and "Löschen" only when
// there is a save game; the network sliders (session 4) are not ported.
void Set_Load_Buttons(HWND dialog)
{
    if (SessionType != 0 && SessionType != 5)
        return;
    LoadOptionsClass options;
    BOOL saves = options.Has_Saved_Games() ? TRUE : FALSE;
    HWND button = GetDlgItem(dialog, 0x51E);
    if (button != NULL)
        EnableWindow(button, saves);
    button = GetDlgItem(dialog, 0x520);
    if (button != NULL)
        EnableWindow(button, saves);
}

// game.exe 0x004DD8A0 (inferred name Game_Options_Procedure): the menu
// 0xB5 (campaign and skirmish) / 0xBBA. "Spiel fortsetzen" (0x686) is
// the frame's close button (StandardWndProc answers 1); "Spieloptionen"
// (0x521) opens the game controls (special dialog 5); "Mission
// abbrechen" (0x522) asks (special dialog 3, 2 in an online game); load,
// save and delete run LoadOptionsClass over the hidden menu.
INT_PTR CALLBACK Game_Options_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    if (message == 0x497) {
        Set_Load_Buttons(dialog);
        return 0;
    }
    if (message != WM_COMMAND)
        return 0;  // WM_HSCROLL: the network sliders (dialog 0xFF), not ported
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    if (HIWORD(wparam) != 0 || result == 0)
        return 0;
    switch (LOWORD(wparam)) {
    case 0x3EC:
        *result = 0x3EC;
        return 0;
    case 0x51E: {  // Laden
        ShowWindow(dialog, SW_HIDE);
        LoadOptionsClass options;
        if (options.LoadDialog()) {
            *result = 0x51E;
            return 0;
        }
        ShowWindow(dialog, SW_SHOW);
        UpdateWindow(dialog);
        return 0;
    }
    case 0x51F:  // Speichern
        if (SessionType != 0 && SessionType != 5) {
            RA2Log("unported: the network save event (0x1D)");
            *result = 0x51F;
            return 0;
        }
        // The menu hidden, LoadOptionsClass in save mode (0x0053B1B0)
        // with the scenario's description, the menu back.
        {
            ShowWindow(dialog, SW_HIDE);
            LoadOptionsClass options;
            options.SaveDialog();
            ShowWindow(dialog, SW_SHOW);
            UpdateWindow(dialog);
            Set_Load_Buttons(dialog);
        }
        return 0;
    case 0x520: {  // Löschen (0x0053B1E0)
        ShowWindow(dialog, SW_HIDE);
        LoadOptionsClass options;
        options.DeleteDialog();
        ShowWindow(dialog, SW_SHOW);
        UpdateWindow(dialog);
        Set_Load_Buttons(dialog);
        return 0;
    }
    case 0x521:  // Spieloptionen
        SpecialDialog = SDLG_GAME_CONTROLS;
        *result = 1;
        return 0;
    case 0x522:  // Mission abbrechen
        SpecialDialog = SDLG_ABORT;
        *result = 2;
        return 0;
    case 0x675:
    case 0x686:  // Spiel fortsetzen (network: the sliders' changes first)
        *result = 1;
        return 0;
    default:
        return 0;
    }
}

// game.exe 0x004DDF90 (inferred name Leave_Procedure): the question 0xB6
// ("Mission wirklich abbrechen?"). 0x6C9 "Verlassen" answers 2 (leave);
// the second button is "Neustart" (5) in a campaign, "Beobachten" (4) in
// a network game with two players left, hidden in a skirmish; 0x686
// "Spiel fortsetzen" and IDOK answer 1.
INT_PTR CALLBACK Leave_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    if (message == 0x497) {
        Set_Button_Text(dialog, 0x6C9, "GUI:Leave", 0x21F);
        LeaveAnswer = 2;
        SecondAnswer = 0;
        HWND second = GetDlgItem(dialog, 0x712);
        if (SessionType == 0) {
            Set_Button_Text(dialog, 0x712, "GUI:Restart", 0x22A);
            SecondAnswer = 5;
        } else if (SessionType == 3 || SessionType == 4) {
            int alive = 0;
            for (int i = 0; i < Houses.Count(); i++)
                if (Houses[i]->IsHuman && !Houses[i]->IsDefeated)
                    alive++;
            if (alive >= 2 && PlayerPtr != 0 && !PlayerPtr->IsDefeated) {
                LeaveAnswer = 3;
                Set_Button_Text(dialog, 0x712, "GUI:Observe", 0x246);
                SecondAnswer = 4;
            } else if (second != NULL) {
                ShowWindow(second, SW_HIDE);
            }
        } else if (second != NULL) {
            ShowWindow(second, SW_HIDE);
        }
        // The exe also stores both answers in the buttons' owner-draw data
        // (+0xC0, 0x005E2040); nothing the port reads.
        return 0;
    }
    if (message != WM_COMMAND || HIWORD(wparam) != 0)
        return 0;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    if (result == 0)
        return 0;
    switch (LOWORD(wparam)) {
    case IDOK:
    case 0x686:
        *result = 1;
        break;
    case 0x6C9:
        *result = LeaveAnswer;
        break;
    case 0x712:
        *result = SecondAnswer;
        break;
    default:
        break;
    }
    return 0;
}

// The modal loop of 0x004DD7D0 and 0x004DDF20: BeginDialog, DWL_USER =
// &result (0 until the procedure answers), FocusOnWindow, UI::Updated
// until there is a result (Updated's 1 answers 1), EndDialog. Port: the
// audio keeps running (Call_Back) and the loop ends with the window or
// the autotest.
int Run_Game_Dialog(int id, DLGPROC proc)
{
    int result = 0;
    HWND dialog = UI::BeginDialog(id, proc, 0);
    if (dialog == NULL)
        return 0;
    SetWindowLongA(dialog, DWL_USER, (LONG)&result);
    UI::FocusOnWindow(dialog);
    while (result == 0) {
        if (UI::Updated() == 1) {
            result = 1;
            break;
        }
        Call_Back();
        if (MainWindow == NULL || RA2AutotestShouldQuit())
            break;
        Sleep(1);
    }
    if (MainWindow != NULL)
        UI::EndDialog(dialog);
    return result;
}

}  // namespace

// game.exe 0x004DD7D0 (inferred name GameOptionsClass::Process): the
// menu 0xB5 in a campaign or skirmish, 0xBBA otherwise (0xFF in an online
// game without observers); its 0x3EC answer runs 0x0063B090 (the network
// game's end, not reached here). The sidebar is redrawn afterwards.
void Game_Options_Process(void)
{
    int id = 0xBBA;
    if (SessionType == 0 || SessionType == 5)
        id = 0xB5;
    else if (SessionType == 4 && PlayerObserving == 0)
        id = 0xFF;
    RA2LogAlways("In-game menu 0x%X shown", id);
    int result = Run_Game_Dialog(id, Game_Options_Procedure);
    RA2LogAlways("In-game menu closed: 0x%X, special dialog %d", result, SpecialDialog);
    if (result == 0x3EC)
        RA2Log("unported: 0x0063B090 after the in-game menu");
    Map.Redraw_Sidebar(2);
}

// game.exe 0x004DDF20 (inferred name Leave_Dialog): the question 0xB6;
// returns its answer (1 back to the game, 2 leave, 3 surrender, 4
// observe, 5 restart).
int Leave_Dialog(void)
{
    RA2LogAlways("Leave question 0xB6 shown");
    int result = Run_Game_Dialog(0xB6, Leave_Procedure);
    RA2LogAlways("Leave question answered %d", result);
    return result;
}

// game.exe 0x006236B0 (inferred name Queue_Exit): the EXIT event (in an
// online game with more than two players the host's 0x27 instead, not
// ported).
bool Queue_Exit(void)
{
    if (PlayerPtr == 0)
        return false;
    EventClass event(PlayerPtr->ArrayIndex, EVENT_EXIT);
    return Queue_Out_Event(event);
}

// game.exe 0x00623550 (inferred name Queue_Options): Escape in the game
// (OptionsCommandClass) queues OPTIONS for the player's house unless it
// is about to win, lose or die.
bool Queue_Options(void)
{
    if (PlayerPtr == 0 || PlayerPtr->Victory.IsToWin || PlayerPtr->Victory.IsToLose ||
        PlayerPtr->Victory.IsToDie)
        return false;
    EventClass event(PlayerPtr->ArrayIndex, EVENT_OPTIONS);
    return Queue_Out_Event(event);
}
