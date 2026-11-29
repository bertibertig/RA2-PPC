// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MSChoice.cpp of game.exe 1.006 (file name from the module map): the
// message box WWMessageBox. The box is one of the popup dialogs 0xCE (one
// button), 0x120 (two) or 0x121 (three): the style-2 art PUDLGBGN.SHP
// over the shell (OwnerDraw::Paint), the text in the static 0x5B0 and
// MNBTTN buttons (Set_Button_Art, 0x005E79A0). docs/findings.md
// "Message box and Videos & Team (m3.6)".

#include "Mschoice.h"

#include <windows.h>

#include "Externs.h"
#include "Ownrdraw.h"
#include "Wwmous.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

bool FrontEndMenus = false;  // 0x00A40958 (inferred name; Select_Game sets it on every pass)

static bool Present(wchar_t const *text)
{
    return text != 0 && text[0] != 0;
}

// game.exe 0x005B48C0 (inferred name Message_Box_Procedure): OK 0x5AE
// answers 0, the controls 1 and 2 (IDOK, IDCANCEL: "Abbrechen") 1, the
// third button 0x5AF 2; only BN_CLICKED counts. WM_MOVING goes to
// Game::OnWindowMoving 0x00737900, which the port's fixed windows never
// get.
static INT_PTR CALLBACK Message_Box_Procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT handled = UI::StandardWndProc(dialog, message, wparam, lparam);
    if (handled != 0)
        return (INT_PTR)handled;
    if (message == WM_COMMAND && HIWORD(wparam) == BN_CLICKED) {
        int *result = (int *)GetWindowLongA(dialog, DWL_USER);
        int id = LOWORD(wparam);
        if (id == 0x5AE)
            *result = 0;
        else if (id == 1 || id == 2)
            *result = 1;
        else if (id == 0x5AF)
            *result = 2;
    }
    return 0;
}

// game.exe 0x005B46B0: show `text` with up to three buttons and wait for
// one; returns its index (0 first; 0 at once without buttons). The mouse
// is shown while the box is up and hidden back to its old count after.
// The shell background is drawn first (Draw_Shell_Background(NULL,
// true)); while the front end's menus are not active (0x00A40958 clear)
// the loop also redraws it after a focus change (0x00517370).
// Port only: the loop also ends (with -1) when the main window is gone
// or the autotest ends.
int WWMessageBox::Process(wchar_t const *text, wchar_t const *button1, wchar_t const *button2,
                          wchar_t const *button3, int unused)
{
    (void)unused;
    int result = -1;
    int hidden = WWMouse != 0 ? WWMouse->Get_Mouse_State() : 0;
    bool has_text = Present(text);
    bool has_first = Present(button1);
    bool has_second = Present(button2);
    bool has_third = Present(button3);

    Draw_Shell_Background(0, true);
    int id = has_third ? 0x121 : has_second ? 0x120 : 0xCE;
    HWND dialog = UI::BeginDialog(id, Message_Box_Procedure, 0);
    if (dialog != NULL) {
        SetWindowLongA(dialog, DWL_USER, (LONG)&result);
        int buttons = 0;
        if (has_text)
            SendMessageA(GetDlgItem(dialog, 0x5B0), 0x4B2, 0, (LPARAM)text);
        if (has_first) {
            SendMessageA(GetDlgItem(dialog, 0x5AE), 0x4B2, 0, (LPARAM)button1);
            buttons = 1;
        }
        if (has_second) {
            SendMessageA(GetDlgItem(dialog, 2), 0x4B2, 0, (LPARAM)button2);
            buttons = 2;
        }
        if (has_third) {
            SendMessageA(GetDlgItem(dialog, 0x5AF), 0x4B2, 0, (LPARAM)button3);
            buttons = 3;
        }
        UI::FocusOnWindow(dialog);
        RA2Log("WWMessageBox: dialog 0x%X with %d buttons", id, buttons);
        if (buttons == 0) {
            result = 0;
        } else {
            while (WWMouse != 0 && WWMouse->Get_Mouse_State() != 0)
                WWMouse->Show_Mouse();
            while (result < 0 && UI::Updated() == 0) {
                if (!FrontEndMenus)
                    Shell_Focus_Redraw(false);
                // Port only (see above).
                if (MainWindow == NULL || RA2AutotestShouldQuit())
                    break;
                Sleep(1);
            }
        }
        if (MainWindow != NULL)
            UI::EndDialog(dialog);
        RA2Log("WWMessageBox: answer %d", result);
    }
    while (WWMouse != 0 && hidden > WWMouse->Get_Mouse_State())
        WWMouse->Hide_Mouse();
    return result;
}
