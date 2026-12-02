// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The sound controls dialog of game.exe 1.006 (see Sounddlg.h).

#include "Sounddlg.h"

#include <stdio.h>

#include <windows.h>

#include "Audio.h"
#include "Externs.h"
#include "Options.h"
#include "Ownrdraw.h"
#include "Stringtable.h"
#include "Theme.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

bool SoundDialogReady = false;  // 0x00ABCFB0 (the controls are set up)

// A slider position as a volume (fild; fmul 0.1 at 0x0079C570).
float Slider_Volume(LRESULT position)
{
    return (float)((double)(int)position * 0.1);
}

// ftol(volume * 10 + 0.5)
int Volume_Slider(float volume)
{
    return (int)((double)volume * 10.0 + 0.5);
}

int Theme_Selected(void)
{
    return Theme.Score != -1 ? Theme.Score : Theme.Pending;
}

void Set_Volume(HWND dialog, int id, bool feedback)
{
    HWND control = GetDlgItem(dialog, id);
    if (control == NULL)
        return;
    float volume = Slider_Volume(SendMessageA(control, TBM_GETPOS, 0, 0));
    if (id == 0x52F)
        Options.Set_Score_Volume(volume, feedback);
    else if (id == 0x532)
        Options.Set_Sound_Volume(volume, feedback);
    else
        Options.Set_Voice_Volume(volume, feedback);
}

// game.exe 0x00688DA0
INT_PTR CALLBACK Sound_Controls_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    HWND control = (HWND)lparam;

    switch (message) {
    case WM_COMMAND: {
        int id = LOWORD(wparam);
        if (id == 0x534) {
            // Repeat; it switches shuffle off.
            bool on = SendMessageA(control, BM_GETCHECK, 0, 0) == 1;
            Options.Set_Score_Repeat(on);
            if (on) {
                SendDlgItemMessageA(dialog, 0x533, BM_SETCHECK, 0, 0);
                Options.Set_Score_Shuffle(false);
            }
        } else if (id == 0x533) {
            // Shuffle; it switches repeat off.
            bool on = SendMessageA(control, BM_GETCHECK, 0, 0) == 1;
            Options.Set_Score_Shuffle(on);
            if (on) {
                SendDlgItemMessageA(dialog, 0x534, BM_SETCHECK, 0, 0);
                Options.Set_Score_Repeat(false);
            }
        } else if (id == 0x531 && HIWORD(wparam) == 0) {
            // Play: the theme selected in the list.
            HWND list = GetDlgItem(dialog, 0x530);
            if (list == NULL)
                return 0;
            LRESULT row = SendMessageA(list, LB_GETCURSEL, 0, 0);
            if (row == LB_ERR)
                return 0;
            int theme = (int)SendMessageA(list, LB_GETITEMDATA, (WPARAM)row, 0);
            Options.InGameMusic = true;
            if (Theme_Selected() != theme) {
                Theme.Stop(true);
                Theme.Queue(theme);
            }
        } else if (id == 0x535 && HIWORD(wparam) == 0) {
            // Stop: the music off until Play.
            Theme.Stop(true);
            Theme.Queue(-3);
            Options.InGameMusic = false;
        } else if (id == 0x686 && HIWORD(wparam) == 0) {
            // Back: the volumes taken; a muted score stops the theme
            // (queued again for later).
            Set_Volume(dialog, 0x52F, false);
            if (Options.ScoreVolume == 0.0f) {
                Theme.Queue(Theme_Selected());
                Theme.Stop(false);
            }
            Set_Volume(dialog, 0x532, false);
            Set_Volume(dialog, 0x536, false);
            *(int *)GetWindowLongA(dialog, DWL_USER) = 1;
        }
        return 0;
    }

    case WM_HSCROLL:
        if (!SoundDialogReady)
            return 0;
        if (control == GetDlgItem(dialog, 0x52F))
            Set_Volume(dialog, 0x52F, true);
        else if (control == GetDlgItem(dialog, 0x532))
            Set_Volume(dialog, 0x532, true);
        else if (control == GetDlgItem(dialog, 0x536))
            Set_Volume(dialog, 0x536, true);
        return 0;

    case 0x497: {
        SoundDialogReady = false;
        BOOL audio = Audio_Is_Available();
        static int const sliders[3] = {0x52F, 0x532, 0x536};
        float const values[3] = {Options.ScoreVolume, Options.SoundVolume, Options.VoiceVolume};
        for (int i = 0; i < 3; i++) {
            HWND bar = GetDlgItem(dialog, sliders[i]);
            if (bar == NULL)
                continue;
            SendMessageA(bar, 0x4AE, 0, 0);
            SendMessageA(bar, TBM_SETRANGE, 1, MAKELPARAM(0, 10));
            SendMessageA(bar, TBM_SETPOS, 1, Volume_Slider(values[i]));
            EnableWindow(bar, audio);
        }
        if (FrontEndMenus) {
            HWND box = GetDlgItem(dialog, 0x533);
            if (box != NULL) {
                SendMessageA(box, BM_SETCHECK, Options.IsScoreShuffle, 0);
                EnableWindow(box, audio);
            }
            box = GetDlgItem(dialog, 0x534);
            if (box != NULL) {
                SendMessageA(box, BM_SETCHECK, Options.IsScoreRepeat, 0);
                EnableWindow(box, audio);
            }
            HWND list = GetDlgItem(dialog, 0x530);
            if (list != NULL) {
                // "%02d - %s [%d:%02d]" (0x007F42C8) for each available theme.
                SendMessageA(list, LB_RESETCONTENT, 0, 0);
                int number = 1;
                LRESULT selected = 0;
                LRESULT row = 0;
                for (int i = 0; i < Theme.Count; i++) {
                    if (!Theme.Is_Available(i))
                        continue;
                    int length = Theme.Get_Length(i);
                    char const *label = Theme.Get_UI_Name(i);
                    wchar_t const *name = (label != 0 && label[0] != 0)
                                              ? StringTable::LoadString(label, 0, "Sounddlg.cpp", 0)
                                              : 0;
                    wchar_t text[200];
                    char narrow[32];
                    int n = 0;
                    sprintf(narrow, "%02d - ", number++);
                    for (char const *c = narrow; *c != 0 && n < 199; c++)
                        text[n++] = (wchar_t)(unsigned char)*c;
                    for (wchar_t const *c = name; c != 0 && *c != 0 && n < 180; c++)
                        text[n++] = *c;
                    sprintf(narrow, " [%d:%02d]", length / 60, length % 60);
                    for (char const *c = narrow; *c != 0 && n < 199; c++)
                        text[n++] = (wchar_t)(unsigned char)*c;
                    text[n] = 0;
                    row = SendMessageA(list, 0x4CD, 0, (LPARAM)text);
                    if (row != LB_ERR) {
                        SendMessageA(list, LB_SETITEMDATA, (WPARAM)row, i);
                        if (Theme_Selected() == i)
                            selected = row;
                    }
                }
                if (Theme.Count > 0)
                    row = selected;
                SendMessageA(list, LB_SETCURSEL, (WPARAM)row, 0);
                SendMessageA(list, LB_SETTOPINDEX, (WPARAM)row, 0);
                EnableWindow(list, audio);
            }
        }
        SoundDialogReady = true;
        return 0;
    }

    default:
        return 0;
    }
}

} // namespace

// game.exe 0x00688CD0: the dialog until "Zurück" or the frame's close;
// the front end's background redraw (0x00517370) runs only outside a game.
void Sound_Controls_Dialog(void)
{
    RA2Log("SoundControls: GameSpeed = %d, ScrollRate = %d, Detail = %d", Options.GameSpeed,
           Options.ScrollRate, Options.DetailLevel);
    int result = -1;
    SoundDialogReady = false;
    int id = FrontEndMenus ? 0xB8 : 0xD6;
    HWND dialog = UI::BeginDialog(id, Sound_Controls_Procedure, 0);
    if (dialog != NULL) {
        RA2LogAlways("Sound controls 0x%X shown", id);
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
        if (MainWindow != NULL)
            UI::EndDialog(dialog);
        RA2LogAlways("Sound controls closed: %d", result);
    }
    RA2Log("SoundControls: GameSpeed = %d, ScrollRate = %d, Detail = %d", Options.GameSpeed,
           Options.ScrollRate, Options.DetailLevel);
}
