// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GameDlg.CPP of game.exe 1.006 (assert path D:\Ra2\GameDlg.CPP): the
// game controls dialog of the in-game menu ("Spieloptionen", 0xBBB in a
// game, 0xF5 otherwise): game speed, scroll rate, visual details, the
// action lines, tool tips and hidden objects; "Tastatur" and "Sound" go
// on to their own dialogs. 0x004CF920 sits among Link.cpp's functions in
// the exe's order; its helpers are this file's. Names are inferred
// (re/symbols/functions.csv).

#include "Externs.h"

#include <windows.h>

#include "Audio.h"
#include "GOptions.h"
#include "Options.h"
#include "Ownrdraw.h"
#include "Session.h"
#include "Stringtable.h"
#include "Super.h"  // PlayerObserving
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\GameDlg.CPP";

// The slider labels: game speed (0x007D83C0) and scroll rate (0x007D83DC)
// slowest .. fastest, details (0x007D83F8), difficulty (0x007D8404).
char const *const SpeedLabels[7] = {"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM",
                                    "TXT_FAST", "TXT_FASTER", "TXT_FASTEST"};
char const *const DetailLabels[3] = {"TXT_LOW", "TXT_MEDIUM", "TXT_HIGH"};
char const *const DifficultyLabels[3] = {"TXT_EASY", "TXT_NORMAL", "TXT_HARD"};

// 0x00A40D84: a campaign that allows the game speed (not set by anything
// the port reaches).
bool CampaignSpeed = false;

void Set_Slider(HWND dialog, int id, int max, int position)
{
    HWND slider = GetDlgItem(dialog, id);
    if (slider == NULL)
        return;
    SendMessageA(slider, 0x4AC, 0, 0);
    SendMessageA(slider, TBM_SETRANGE, 1, MAKELPARAM(0, max));
    SendMessageA(slider, TBM_SETPOS, 1, position);
}

void Hide(HWND dialog, int id)
{
    HWND window = GetDlgItem(dialog, id);
    if (window != NULL)
        ShowWindow(window, SW_HIDE);
}

void Set_Check(HWND dialog, int id, bool on)
{
    HWND box = GetDlgItem(dialog, id);
    if (box != NULL)
        SendMessageA(box, BM_SETCHECK, on ? 1 : 0, 0);
}

// game.exe 0x004CFC00 (inferred name Game_Controls_Procedure).
INT_PTR CALLBACK Game_Controls_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    switch (message) {
    case WM_COMMAND: {
        int *result = (int *)GetWindowLongA(dialog, DWL_USER);
        if (result == 0)
            return 0;
        int id = LOWORD(wparam);
        if (id == 0x52C) {  // Tastatur
            if (HIWORD(wparam) == 0 && FrontEndMenus) {
                SpecialDialog = SDLG_KEYBOARD;
                *result = 1;
            }
        } else if (id == 0x52D) {  // Sound
            if (HIWORD(wparam) == 0 && FrontEndMenus) {
                SpecialDialog = SDLG_SOUND;
                *result = 1;
            }
        } else if (id == 0x686) {  // Zurück
            *result = 1;
        }
        return 0;
    }
    case WM_HSCROLL: {
        if ((short)LOWORD(wparam) != TB_THUMBTRACK)
            return 0;
        unsigned position = (unsigned)wparam >> 16;
        HWND control = (HWND)lparam;
        char const *label;
        int labelid;
        if (control == GetDlgItem(dialog, 0x529)) {
            label = SpeedLabels[position];
            labelid = 0x671;
        } else if (control == GetDlgItem(dialog, 0x52A)) {
            label = SpeedLabels[position];
            labelid = 0x672;
        } else if (control == GetDlgItem(dialog, 0x52B)) {
            label = DetailLabels[position];
            labelid = 0x673;
        } else if (!FrontEndMenus && control == GetDlgItem(dialog, 0x50F)) {
            label = DifficultyLabels[position];
            labelid = 0x670;
        } else {
            return 0;
        }
        HWND text = GetDlgItem(dialog, labelid);
        if (text != NULL)
            SendMessageA(text, 0x4B2, 0, (LPARAM)StringTable::LoadString(label, 0, kFile, 0x1A4));
        return 0;
    }
    case 0x497: {
        // The game speed: hidden in a campaign (and while observing).
        if ((SessionType == 0 && !CampaignSpeed) || PlayerObserving != 0) {
            Hide(dialog, 0x529);
            Hide(dialog, 0x714);
            Hide(dialog, 0x671);
        } else {
            Set_Slider(dialog, 0x529, 6, 6 - Options.GameSpeed);
        }
        Set_Slider(dialog, 0x52A, 6, 6 - Options.ScrollRate);
        Set_Slider(dialog, 0x52B, 2, Options.DetailLevel);
        Set_Check(dialog, 0x601, Options.UnitActionLines);
        Set_Check(dialog, 0x604, Options.ShowHidden);
        Set_Check(dialog, 0x602, Options.ToolTips);
        if (FrontEndMenus) {
            HWND sound = GetDlgItem(dialog, 0x52D);
            if (sound != NULL)
                EnableWindow(sound, Audio_Is_Available() ? TRUE : FALSE);
        } else {
            Set_Slider(dialog, 0x50F, 2, Options.Difficulty);
        }
        return 0;
    }
    default:
        return 0;
    }
}

// game.exe 0x004CFA00 (inferred name Game_Controls_Apply, __fastcall
// &dialog): the controls into Options. A new game speed goes through a
// GAMESPEED event in a network game, directly otherwise.
void Game_Controls_Apply(HWND dialog)
{
    HWND control = GetDlgItem(dialog, 0x529);
    if (control != NULL) {
        int speed = 6 - (int)SendMessageA(control, TBM_GETPOS, 0, 0);
        if (Options.GameSpeed != speed) {
            if (FrontEndMenus && SessionType != 0 && SessionType != 5)
                RA2Log("unported: the network GAMESPEED event (0x0D)");
            else
                Options.GameSpeed = speed;
        }
    }
    control = GetDlgItem(dialog, 0x52A);
    if (control != NULL)
        Options.ScrollRate = 6 - (int)SendMessageA(control, TBM_GETPOS, 0, 0);
    control = GetDlgItem(dialog, 0x52B);
    if (control != NULL) {
        int detail = (int)SendMessageA(control, TBM_GETPOS, 0, 0);
        if (Options.DetailLevel != detail) {
            Options.DetailLevel = detail;
            RA2Log("unported: detail level change (0x0049E570 on 0x008324E0)");
        }
    }
    control = GetDlgItem(dialog, 0x601);
    if (control != NULL) {
        Options.UnitActionLines = SendMessageA(control, BM_GETCHECK, 0, 0) == 1;
        RA2Log("unported: action lines change (0x006D79C0)");
    }
    control = GetDlgItem(dialog, 0x604);
    if (control != NULL)
        Options.ShowHidden = SendMessageA(control, BM_GETCHECK, 0, 0) == 1;
    control = GetDlgItem(dialog, 0x602);
    if (control != NULL)
        Options.ToolTips = SendMessageA(control, BM_GETCHECK, 0, 0) == 1;
    if (!FrontEndMenus) {
        control = GetDlgItem(dialog, 0x50F);
        if (control != NULL)
            Options.Difficulty = (int)SendMessageA(control, TBM_GETPOS, 0, 0);
    }
}

}  // namespace

// game.exe 0x004CF920 (inferred name Game_Controls_Dialog): the dialog
// until "Zurück" (1, the settings applied and saved to RA2.INI) or the
// frame's close (2); the front end's background redraw (0x00517370) runs
// only outside a game.
void Game_Controls_Dialog(void)
{
    RA2Log("GameControls: GameSpeed = %d, ScrollRate = %d, Detail = %d", Options.GameSpeed,
           Options.ScrollRate, Options.DetailLevel);
    int result = -1;
    HWND dialog = UI::BeginDialog(FrontEndMenus ? 0xBBB : 0xF5, Game_Controls_Procedure, 0);
    if (dialog != NULL) {
        RA2LogAlways("Game controls 0x%X shown", FrontEndMenus ? 0xBBB : 0xF5);
        SetWindowLongA(dialog, DWL_USER, (LONG)&result);
        UI::FocusOnWindow(dialog);
        while (result == -1) {
            if (UI::Updated() == 1)
                result = 2;
            if (!FrontEndMenus)
                Shell_Focus_Redraw(false);
            Call_Back();  // port: the audio keeps running
            if (MainWindow == NULL || RA2AutotestShouldQuit())
                break;
            Sleep(1);
        }
        if (result == 1) {
            Game_Controls_Apply(dialog);
            Options.Save_Settings();
        }
        if (MainWindow != NULL)
            UI::EndDialog(dialog);
        RA2LogAlways("Game controls closed: %d", result);
    }
    RA2Log("GameControls: GameSpeed = %d, ScrollRate = %d, Detail = %d", Options.GameSpeed,
           Options.ScrollRate, Options.DetailLevel);
}
