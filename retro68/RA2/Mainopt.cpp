// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MainOpt.cpp of game.exe 1.006 (assert path D:\Ra2\MainOpt.cpp): the
// front end's options dialog 0xD5 with the resolution question 0xD9 and
// the network (IPX) options 0xD7. The controls are the owner-drawn ones
// of Ownrctrl.cpp; the values live in OptionsClass (Options.h).
// Names are inferred (re/symbols/functions.csv).

#include "FileNames.h"
#include "Externs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Audio.h"
#include "Ccfile.h"
#include "Ccini.h"
#include "Dsurface.h"
#include "Gscreen.h"
#include "Mschoice.h"
#include "Options.h"
#include "Ownrdraw.h"
#include "Rawfile.h"
#include "Session.h"
#include "Stringtable.h"
#include "Theme.h"
#include "Video.h"
#include "Wwmous.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

namespace {

char const kFile[] = "D:\\Ra2\\MainOpt.cpp";

// The copy of Options the runner takes each time it opens the dialog;
// its resolution (+0x20/+0x24) doubles as the mode being tried.
OptionsClass OptionsCopy;       // 0x00A6EC38
bool OptionsReady = false;      // 0x00A6ED0C (the controls are set up)
int *ModeList = 0;              // 0x00A6ED10 (Get_Video_Modes)
int ModeIndex = -1;             // 0x007DFDB4 (the combo item of the current mode)
int NetCardIndex = -1;          // 0x007DFDB8

// The slider labels (0x007DFD80): detail (low, medium, high), difficulty
// (0x007DFD8C), scroll rate (0x007DFD98, slowest .. fastest).
char const *const DetailLabels[3] = {"TXT_LOW", "TXT_MEDIUM", "TXT_HIGH"};
char const *const DifficultyLabels[3] = {"TXT_EASY", "TXT_NORMAL", "TXT_HARD"};
char const *const ScrollLabels[7] = {"TXT_SLOWEST", "TXT_SLOWER", "TXT_SLOW", "TXT_MEDIUM",
                                     "TXT_FAST", "TXT_FASTER", "TXT_FASTEST"};

// Port only: the exe's dialog loops end through UI::Updated (Game end);
// here also when the window is gone or the autotest ends, with 1 ms
// sleeps so the host does not spin.
bool Port_Should_Leave(void)
{
    if (MainWindow == NULL || RA2AutotestShouldQuit())
        return true;
    Sleep(1);
    return false;
}

// The modal loop the exe inlines for every dialog of this file:
// BeginDialog, DWL_USER = &result (-1 until the procedure answers),
// FocusOnWindow, UI::Updated and the shell redraw until there is a
// result, EndDialog. Returns the result (-1 when the dialog failed).
int Run_Dialog(int id, DLGPROC proc)
{
    int result = -1;
    HWND dialog = UI::BeginDialog(id, proc, 0);
    if (dialog != NULL) {
        SetWindowLongA(dialog, DWL_USER, (LONG)&result);
        UI::FocusOnWindow(dialog);
        while (result < 0 && UI::Updated() == 0) {
            Shell_Focus_Redraw(false);
            if (Port_Should_Leave())
                break;
        }
        if (MainWindow != NULL)
            UI::EndDialog(dialog);
    }
    return result;
}

void Set_Label(HWND dialog, int id, char const *label)
{
    HWND window = GetDlgItem(dialog, id);
    if (window != NULL)
        SendMessageA(window, 0x4B2, 0, (LPARAM)StringTable::LoadString(label, 0, kFile, 0x226));
}

// game.exe 0x00543C40 (inferred name Keep_Mode_Procedure): the question
// after a mode change (dialog 0xD9 with GUI:ConfirmModeChange); 0x5C1
// keeps the mode (1), 0x6CA goes back (2).
INT_PTR CALLBACK Keep_Mode_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    if (message == WM_COMMAND) {
        if (LOWORD(wparam) == 0x5C1) {
            *result = 1;
        } else if (LOWORD(wparam) == 0x6CA) {
            *result = 2;
            return 0;
        }
    } else if (message == 0x497) {
        HWND text = GetDlgItem(dialog, 0x5DB);
        SendMessageA(text, 0x4B2, 0, (LPARAM)StringTable::LoadString("GUI:ConfirmModeChange", 0, kFile, 0x5D5));
        return 0;
    }
    return 0;
}

// game.exe 0x00542160 (inferred name Try_Mode_Procedure): the question
// before a mode change (dialog 0xD9 with TXT_ABOUT_TO_TRY_MODE); 0x5C1
// tries the mode (1), 0x6CA cancels (2).
INT_PTR CALLBACK Try_Mode_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    if (message == WM_COMMAND) {
        if (LOWORD(wparam) == 0x5C1) {
            *result = 1;
        } else if (LOWORD(wparam) == 0x6CA) {
            *result = 2;
            return 0;
        }
    } else if (message == 0x497) {
        wchar_t const *text = StringTable::LoadString("TXT_ABOUT_TO_TRY_MODE", 0, kFile, 0xA2);
        SendMessageA(GetDlgItem(dialog, 0x5DB), 0x4B2, 0, (LPARAM)text);
        return 0;
    }
    return 0;
}

// game.exe 0x005434E0 (inferred name Set_Display_Mode, __fastcall width,
// height): the display switched at run time: the mouse handler and the
// primary surface released, Set_Video_Mode, the primary, the surfaces
// (Allocate_Surfaces), the mouse, the tactical map, sidebar and tabs
// rebuilt, the dialog controls moved (UpdateControlPosition), the shell
// art reloaded. Stub: the port sets the mode once at start-up (the Mac
// switches the display only then), so the change fails and the dialog
// keeps the old mode, as the exe does when Set_Video_Mode fails. Like
// the exe's failure path ("Restoring primary surface", "Restoring mouse
// handler") the stub gives the screen back: the mouse Change_Mode hid,
// the shell background and (port only) a repaint of every window.
bool Set_Display_Mode(int width, int height)
{
    RA2Log("unported: run-time mode change to %dx%d (0x005434E0); the mode stays %dx%d", width, height,
           Options.ScreenWidth, Options.ScreenHeight);
    WWMouse->Show_Mouse();
    Draw_Shell_Background(0, true);
    InvalidateRect(NULL, NULL, FALSE);
    return false;
}

// game.exe 0x00543A70 (inferred name Change_Mode, __fastcall width,
// height): try the mode; keep it when the player confirms within 600
// ticks (timeGetTime >> 4, about ten seconds), else go back.
bool Change_Mode(int width, int height)
{
    RA2Log("Testing display mode @ %dx%d", width, height);
    WWMouse->Hide_Mouse();
    HiddenSurface->Fill(0);
    GScreenClass::DoBlit(true, HiddenSurface, 0);
    if (!Set_Display_Mode(width, height))
        return false;
    HiddenSurface->Fill(0);
    GScreenClass::DoBlit(true, HiddenSurface, 0);
    WWMouse->Show_Mouse();
    Draw_Shell_Background(0, true);

    int result = -1;
    HWND dialog = UI::BeginDialog(0xD9, Keep_Mode_Procedure, 0);
    if (dialog == NULL) {
        RA2Log("Keeping display mode @ %dx%d", width, height);
        TempSurface = HiddenSurface;
        return true;
    }
    SetWindowLongA(dialog, DWL_USER, (LONG)&result);
    UI::FocusOnWindow(dialog);
    DWORD start = timeGetTime() >> 4;
    int remaining = 600;
    while (result < 0 && UI::Updated() != 1) {
        Shell_Focus_Redraw(false);
        int left = remaining;
        if ((int)start != -1) {
            int elapsed = (int)((timeGetTime() >> 4) - start);
            left = elapsed < remaining ? remaining - elapsed : 0;
        }
        if (left <= 0) {
            PostMessageA(dialog, WM_COMMAND, 0x6CA, 0);
            start = timeGetTime() >> 4;
            remaining = 300;
        }
        if (Port_Should_Leave())
            break;
    }
    if (MainWindow != NULL)
        UI::EndDialog(dialog);
    if (result == 1) {
        RA2Log("Keeping display mode @ %dx%d", width, height);
        TempSurface = HiddenSurface;
        return true;
    }
    RA2Log("Resetting display mode @ %dx%d", Options.ScreenWidth, Options.ScreenHeight);
    Set_Display_Mode(Options.ScreenWidth, Options.ScreenHeight);
    TempSurface = HiddenSurface;
    return false;
}

// The volume a slider position stands for (fild; fmul 0.1; fstp float).
float Slider_Volume(LRESULT position)
{
    return (float)((double)(int)position * 0.1);
}

// The slider position of a volume: ftol(volume * 10 + 0.5).
int Volume_Slider(float volume)
{
    return (int)((double)volume * 10.0 + 0.5);
}

// game.exe 0x00542590 (inferred name Options_Procedure): the options
// dialog 0xD5. 0x497 sets the controls from Options; the sliders'
// TB_THUMBTRACK notifications update the labels and (once set up) the
// volumes at once, with their test sounds; "Hauptmenü" (0x686) leaves
// with 0x5CB, "Netzwerk" (0x5CD) and "Tastatur" (0x5CE) with their own
// ids; a new resolution is asked about (0xD9) and tried.
INT_PTR CALLBACK Options_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);
    HWND control = (HWND)lparam;

    switch (message) {
    case WM_DESTROY:
        if (ModeList != 0) {
            delete[] ModeList;
            ModeList = 0;
        }
        return 0;

    case WM_HSCROLL: {
        if ((short)LOWORD(wparam) != TB_THUMBTRACK)
            return 0;
        unsigned position = (unsigned)wparam >> 16;
        char const *label = 0;
        int labelid = 0;
        if (control == GetDlgItem(dialog, 0x52B)) {
            label = DetailLabels[position != 0 ? 2 : 0];
            labelid = 0x673;
        } else if (control == GetDlgItem(dialog, 0x50F)) {
            label = DifficultyLabels[position];
            labelid = 0x670;
        } else if (control == GetDlgItem(dialog, 0x52A)) {
            label = ScrollLabels[position];
            labelid = 0x672;
        } else if (control == GetDlgItem(dialog, 0x52F)) {
            if (OptionsReady)
                Options.Set_Score_Volume(Slider_Volume(SendMessageA(control, TBM_GETPOS, 0, 0)), true);
            return 0;
        } else if (control == GetDlgItem(dialog, 0x532)) {
            if (OptionsReady)
                Options.Set_Sound_Volume(Slider_Volume(SendMessageA(control, TBM_GETPOS, 0, 0)), true);
            return 0;
        } else if (control == GetDlgItem(dialog, 0x536)) {
            if (OptionsReady)
                Options.Set_Voice_Volume(Slider_Volume(SendMessageA(control, TBM_GETPOS, 0, 0)), true);
            return 0;
        } else {
            return 0;
        }
        Set_Label(dialog, labelid, label);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wparam);
        if (id == 0x686) {
            if (HIWORD(wparam) == 0) {
                delete[] ModeList;
                ModeList = 0;
                *(int *)GetWindowLongA(dialog, DWL_USER) = 0x5CB;
            }
            return 0;
        }
        if (id == 0x5CD || id == 0x5CE) {
            delete[] ModeList;
            ModeList = 0;
            *result = id;
            return 0;
        }
        if (id != 0x6ED || HIWORD(wparam) != CBN_SELCHANGE)
            return 0;
        Center_Window_In(dialog, MainWindow);
        HWND combo = GetDlgItem(dialog, 0x6ED);
        if (combo == NULL || ModeList == 0)
            return 0;
        LRESULT item = SendMessageA(combo, CB_GETITEMDATA, (WPARAM)SendMessageA(combo, CB_GETCURSEL, 0, 0), 0);
        OptionsCopy.ScreenWidth = ModeList[item * 2];
        OptionsCopy.ScreenHeight = ModeList[item * 2 + 1];
        if (OptionsCopy.ScreenWidth == Options.ScreenWidth && OptionsCopy.ScreenHeight == Options.ScreenHeight)
            return 0;
        if (Run_Dialog(0xD9, Try_Mode_Procedure) != 1) {
            SendMessageA(combo, CB_SETCURSEL, (WPARAM)ModeIndex, 0);
            return 0;
        }
        if (AllowModeToggle) {
            // The new mode takes effect at the next start.
            Options.ScreenWidth = OptionsCopy.ScreenWidth;
            Options.ScreenHeight = OptionsCopy.ScreenHeight;
            return 0;
        }
        if (!Change_Mode(OptionsCopy.ScreenWidth, OptionsCopy.ScreenHeight)) {
            SendMessageA(combo, CB_SETCURSEL, (WPARAM)ModeIndex, 0);
            return 0;
        }
        Options.ScreenWidth = OptionsCopy.ScreenWidth;
        Options.ScreenHeight = OptionsCopy.ScreenHeight;
        RA2Log("unported: shell art reload after a mode change (0x006F33B0)");
        Draw_Shell_Background(0, true);
        return 0;
    }

    case 0x497: {
        OptionsReady = false;
        HWND detail = GetDlgItem(dialog, 0x52B);
        if (detail != NULL) {
            SendMessageA(detail, 0x4AC, 0, 0);
            SendMessageA(detail, TBM_SETRANGE, 1, MAKELPARAM(0, 1));
            SendMessageA(detail, TBM_SETPOS, 1, Options.DetailLevel != 0);
        }

        // The resolutions: 640x480 up to 1024x768 (any size with
        // AllowHiResModes), 16 bits; without AllowHiResModes only the
        // widths 640, 800 and 1024. Item data = index in the mode list.
        HWND combo = GetDlgItem(dialog, 0x6ED);
        int max = Options.AllowHiResModes ? 0x1000 : 0x400;
        ModeList = Get_Video_Modes(640, 480, max, Options.AllowHiResModes ? 0x1000 : 0x300, 16);
        int selection = -1;
        int items = 0;
        if (ModeList != 0) {
            for (int index = 0; ModeList[index * 2] != 0; index++) {
                int width = ModeList[index * 2];
                int height = ModeList[index * 2 + 1];
                if (!Options.AllowHiResModes && width != 640 && width != 800 && width != 1024)
                    continue;
                if (width == OptionsCopy.ScreenWidth && height == OptionsCopy.ScreenHeight)
                    selection = items;
                char text[64];
                sprintf(text, "%d x %d x 16", width, height);
                LRESULT added = SendMessageA(combo, 0x4BC, 0, (LPARAM)text);
                SendMessageA(combo, CB_SETITEMDATA, (WPARAM)added, index);
                items++;
            }
        }
        SendMessageA(combo, CB_SETCURSEL, (WPARAM)selection, 0);
        ModeIndex = selection;

        HWND difficulty = GetDlgItem(dialog, 0x50F);
        if (difficulty != NULL) {
            SendMessageA(difficulty, 0x4AC, 0, 0);
            SendMessageA(difficulty, TBM_SETRANGE, 1, MAKELPARAM(0, 2));
            SendMessageA(difficulty, TBM_SETPOS, 1, Options.Difficulty);
        }
        HWND box = GetDlgItem(dialog, 0x601);
        if (box != NULL)
            SendMessageA(box, BM_SETCHECK, Options.UnitActionLines, 0);
        box = GetDlgItem(dialog, 0x604);
        if (box != NULL)
            SendMessageA(box, BM_SETCHECK, Options.ShowHidden, 0);
        box = GetDlgItem(dialog, 0x602);
        if (box != NULL)
            SendMessageA(box, BM_SETCHECK, Options.ToolTips, 0);
        HWND scroll = GetDlgItem(dialog, 0x52A);
        if (scroll != NULL) {
            SendMessageA(scroll, 0x4AC, 0, 0);
            SendMessageA(scroll, TBM_SETRANGE, 1, MAKELPARAM(0, 6));
            SendMessageA(scroll, TBM_SETPOS, 1, 6 - Options.ScrollRate);
        }

        // The volumes 0..10, without the trackbars' own click sound;
        // disabled without audio.
        BOOL audio = Audio_Is_Available();
        static int const volumes[3] = {0x52F, 0x532, 0x536};
        float const values[3] = {Options.ScoreVolume, Options.SoundVolume, Options.VoiceVolume};
        for (int i = 0; i < 3; i++) {
            HWND bar = GetDlgItem(dialog, volumes[i]);
            if (bar == NULL)
                continue;
            SendMessageA(bar, 0x4AE, 0, 0);
            SendMessageA(bar, TBM_SETRANGE, 1, MAKELPARAM(0, 10));
            SendMessageA(bar, TBM_SETPOS, 1, Volume_Slider(values[i]));
            EnableWindow(bar, audio);
        }
        OptionsReady = true;
        return 0;
    }

    default:
        return 0;
    }
}

// game.exe 0x00542280 (inferred name Options_Apply, __fastcall dialog):
// the controls into Options when the dialog closes. A change of detail
// tells the display (0x0049E570, unported); a muted score queues the
// theme again and stops it.
void Options_Apply(HWND dialog)
{
    HWND control = GetDlgItem(dialog, 0x52B);
    if (control != NULL) {
        int detail = SendMessageA(control, TBM_GETPOS, 0, 0) != 0 ? 2 : 0;
        if (Options.DetailLevel != detail) {
            Options.DetailLevel = detail;
            RA2Log("unported: detail level change (0x0049E570 on 0x008324E0)");
        }
    }
    control = GetDlgItem(dialog, 0x50F);
    if (control != NULL)
        Options.Difficulty = (int)SendMessageA(control, TBM_GETPOS, 0, 0);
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
    control = GetDlgItem(dialog, 0x52A);
    if (control != NULL)
        Options.ScrollRate = 6 - (int)SendMessageA(control, TBM_GETPOS, 0, 0);
    control = GetDlgItem(dialog, 0x52F);
    if (control != NULL) {
        Options.Set_Score_Volume(Slider_Volume(SendMessageA(control, TBM_GETPOS, 0, 0)), false);
        if (Options.ScoreVolume == 0.0f) {
            Theme.Queue(Theme.Score != -1 ? Theme.Score : Theme.Pending);
            Theme.Stop(false);
        }
    }
    control = GetDlgItem(dialog, 0x532);
    if (control != NULL)
        Options.Set_Sound_Volume(Slider_Volume(SendMessageA(control, TBM_GETPOS, 0, 0)), false);
    control = GetDlgItem(dialog, 0x536);
    if (control != NULL)
        Options.Set_Voice_Volume(Slider_Volume(SendMessageA(control, TBM_GETPOS, 0, 0)), false);
}

// The message box the network dialog shows for a bad entry: the text and
// an OK button, both looked up at the same source line.
void Network_Warning(char const *label, int line)
{
    WWMessageBox box(" ");
    wchar_t const *ok = StringTable::LoadString("TXT_OK", 0, kFile, line);
    box.Process(StringTable::LoadString(label, 0, kFile, line), ok, 0, 0, 0);
}

// game.exe 0x00542D60 (inferred name Network_Options_Procedure): the
// network options 0xD7 (IPX card, socket, destination network; the
// firewall port and "send delayed"). OK checks the entries (socket up to
// 0x3FFF and 5 digits, destination net four hex bytes "a.b.c.d", port up
// to 0xFFFF), keeps them in Options and Session and writes SendDelay and
// PortNumberOverride to RA2.INI at once. Both OK and Cancel end with 2.
// Partial: the port has no IPX (the card list says so, as the exe with
// no bound card); 0x005B9E70 after OK is not ported.
INT_PTR CALLBACK Network_Options_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    int *result = (int *)GetWindowLongA(dialog, DWL_USER);

    switch (message) {
    case 0x4DB: {
        // Tab in an edit (lparam): to the next or (shift) previous
        // control. game.exe 0x005DEF80 (inferred name Tab_To_Next).
        HWND edit = (HWND)lparam;
        HWND next = GetNextDlgTabItem(GetParent(edit), edit, wparam != 0);
        if (next != edit)
            SetFocus(next);
        return 0;
    }

    case 0x497: {
        HWND cards = GetDlgItem(dialog, 0x5D4);
        // 0x00542DF2: a temporary IPX interface (Wspipx.cpp 0x0076A070)
        // lists the addresses of up to 20 cards (0x0076A230).
        RA2Log("unported: IPX interface (Wspipx.cpp 0x0076A070); no network cards");
        if (SendMessageA(cards, CB_GETCOUNT, 0, 0) == 0)
            SendMessageA(cards, 0x4C2, 0,
                         (LPARAM)StringTable::LoadString("TXT_NO_BOUND_NET_CARD", 0, kFile, 0x376));
        int card = Options.NetCard;
        if (card < 0 || SendMessageA(cards, CB_GETCOUNT, 0, 0) <= card)
            card = 0;
        SendMessageA(cards, CB_SETCURSEL, (WPARAM)card, 0);
        SendMessageA(dialog, 0x464, 0, 0);
        NetCardIndex = -1;

        char text[32];
        HWND socket = GetDlgItem(dialog, 0x5D1);
        if (Options.Socket != 0xFFFF) {
            sprintf(text, "%d", (int)Options.Socket);
            SendMessageA(socket, 0x4B4, 0, (LPARAM)text);
        }
        SendMessageA(socket, EM_LIMITTEXT, 5, 0);
        HWND destnet = GetDlgItem(dialog, 0x5D3);
        if (Options.DestNet[0] != '\0')
            SendMessageA(destnet, 0x4B4, 0, (LPARAM)Options.DestNet);
        SendMessageA(destnet, EM_LIMITTEXT, 0xB, 0);
        SendDlgItemMessageA(dialog, 0x762, BM_SETCHECK, SendDelay, 0);
        HWND port = GetDlgItem(dialog, 0x5D7);
        if (port == (HWND)-1 || PortNumberOverride == 0)
            return 0;
        sprintf(text, "%d", PortNumberOverride);
        SendMessageA(port, 0x4B4, 0, (LPARAM)text);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wparam);
        if (id == 0x5D4) {
            NetCardIndex = (int)SendMessageA(GetDlgItem(dialog, 0x5D4), CB_GETCURSEL, 0, 0);
            return 0;
        }
        if (id != 1 && id != 2)
            return 0;
        if (id == 1) {
            // The socket: empty is none (0xFFFF).
            char text[16] = "";  // port: stays empty when the edit never had text
            SendMessageA(GetDlgItem(dialog, 0x5D1), 0x4B5, sizeof(text), (LPARAM)text);
            unsigned short socket = 0xFFFF;
            if (text[0] != '\0') {
                socket = (unsigned short)atoi(text);
                if (strlen(text) > 5 || socket > 0x3FFF) {
                    Network_Warning("TXT_INVALID_SOCKET", 0x3CF);
                    return 0;
                }
            }
            // The destination network: four "%x" numbers of 0..0xFF
            // separated by '.'.
            char destnet[32] = "";  // (as text above)
            char saved[32];
            SendMessageA(GetDlgItem(dialog, 0x5D3), 0x4B5, sizeof(destnet), (LPARAM)destnet);
            strncpy(saved, destnet, sizeof(saved));
            if (destnet[0] != '\0') {
                unsigned bytes[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
                int count = 0;
                for (char *token = strtok(destnet, "."); token != 0; token = strtok(0, ".")) {
                    // Port: at most four (the exe writes on past its array).
                    if (count < 4)
                        sscanf(token, "%x", &bytes[count]);
                    count++;
                }
                if ((bytes[0] & 0xFF) != bytes[0] || (bytes[1] & 0xFF) != bytes[1] || (bytes[2] & 0xFF) != bytes[2] ||
                    (bytes[3] & 0xFF) != bytes[3]) {
                    Network_Warning("TXT_DESTNET_ADDR_ERROR", 0x3F1);
                    return 0;
                }
            }
            Options.NetCard = (int)SendMessageA(GetDlgItem(dialog, 0x5D4), CB_GETCURSEL, 0, 0);
            Options.Socket = socket;
            saved[sizeof(saved) - 1] = '\0';
            strcpy(Options.DestNet, saved);

            // The firewall port.
            char port[32];
            memset(port, 0, sizeof(port));
            SendMessageA(GetDlgItem(dialog, 0x5D7), 0x4B5, 8, (LPARAM)port);
            char copy[64];
            strncpy(copy, port, 0x20);
            copy[0x20] = '\0';
            int number = atoi(copy);
            if (number > 0xFFFF) {
                Network_Warning("TXT_PORT_NUMBER_ERROR", 0x41A);
                return 0;
            }
            if (SendDlgItemMessageA(dialog, 0x762, BM_GETCHECK, 0, 0) == 1) {
                if (!SendDelay)
                    Network_Warning("TXT_FIREWALL_SETTINGS_WARNING1", 0x423);
                SendDelay = true;
            } else {
                SendDelay = false;
            }
            if (number > 0 && PortNumberOverride == 0)
                Network_Warning("TXT_FIREWALL_SETTINGS_WARNING2", 0x42E);
            PortNumberOverride = number;
            RA2Log("unported: 0x005B9E70 on the IPX manager 0x00A71B18 after the network options");
            RawFileClass file(RA2_INI_NAME);
            RA2INI.Put_Bool("MultiPlayer", "SendDelay", SendDelay);
            RA2INI.Put_Int("MultiPlayer", "PortNumberOverride", PortNumberOverride);
            RA2INI.Save(file, false);
        }
        *result = 2;
        return 0;
    }

    default:
        return 0;
    }
}

} // namespace

// game.exe 0x00517370 is in Init.cpp (Shell_Focus_Redraw).

// game.exe 0x00542460 (inferred name Options_Dialog): the options dialog
// 0xD5 until "Hauptmenü"; "Netzwerk" opens 0xD7 (after the multiplayer
// settings are read), "Tastatur" the keyboard dialog, each followed by
// 0xD5 again. The settings are applied whenever 0xD5 closes and saved to
// RA2.INI at the end. Partial: the keyboard dialog (0x005DA360) is not
// ported; the exe also clears the game-state flag 0x00A40958 meanwhile
// (not ported: the front end never sets it).
void Options_Dialog(void)
{
    for (;;) {
        OptionsCopy = Options;
        int result = -1;
        HWND dialog = UI::BeginDialog(0xD5, Options_Procedure, 0);
        if (dialog == NULL)
            break;
        SetWindowLongA(dialog, DWL_USER, (LONG)&result);
        UI::FocusOnWindow(dialog);
        bool leave = false;
        while (result < 0 && UI::Updated() != 1) {
            Shell_Focus_Redraw(false);
            if (Port_Should_Leave()) {
                leave = true;
                break;
            }
        }
        if (MainWindow == NULL)
            return;
        Options_Apply(dialog);
        UI::EndDialog(dialog);
        if (leave)
            break;
        if (result == 0x5CD) {
            Session_Read_MultiPlayer_Settings();
            Run_Dialog(0xD7, Network_Options_Procedure);
        } else if (result == 0x5CE) {
            RA2Log("unported: keyboard dialog 0xA3 (0x005DA360)");
        } else {
            break;
        }
    }
    Options.Save_Settings();
}
