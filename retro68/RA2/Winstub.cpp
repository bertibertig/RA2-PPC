// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The main window of game.exe 1.006: Create_Main_Window, the window
// procedure and the message pump. File name after RA1's WINSTUB.CPP
// (inferred; functions.csv guesses wonline.cpp/Multiplayer.cpp by
// neighbourhood only).

#include "Externs.h"

#include <string.h>

#include <windows.h>

#include "Dsurface.h"
#include "Gscreen.h"
#include "ra2_platform.h"

HWND MainWindow = NULL;        // 0x00B263D8
bool GameInFocus = false;      // 0x00A40D28
bool Windowed = false;         // 0x00851CB0
static HICON ProgramIcon;      // 0x00B263D4
static HCURSOR ArrowCursor;    // 0x00B263D0
static int ShowCommand;        // 0x00B263CC
static bool FocusChanged;      // 0x008523DC

// game.exe 0x007375A0
static LRESULT CALLBACK Main_Window_Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    // Unported: the WOL chat window messages, the IME composition window
    // (OwnerDraw::ServiceIMEMessage), the tool tips (WM_CREATE creates the
    // ToolTipManager), the mouse wheel, WM_MOVING and the keyboard queue
    // (0x00532A60).
    switch (message) {
    case WM_SHOWWINDOW:
        return 0;
    case WM_DESTROY:
        MainWindow = NULL;
        return 0;
    case WM_PAINT:
        if ((GameInFocus || Windowed) && PrimarySurface != 0 && HiddenSurface != 0 && CompositeSurface != 0)
            GScreenClass::DoBlit(false, HiddenSurface, 0);
        ValidateRect(window, NULL);
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_ACTIVATEAPP:
        if (window == MainWindow && GameInFocus != (wparam != 0)) {
            GameInFocus = wparam != 0;
            RA2Log(GameInFocus ? "Focus gained" : "Focus lost");
            FocusChanged = true;
        }
        return 0;
    case WM_SYSCOMMAND:
        if (wparam == SC_CLOSE || wparam == SC_SCREENSAVE)
            return 0;
        break;
    default:
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

// game.exe 0x00737BD0
void Create_Main_Window(HINSTANCE instance, int command_show, int width, int height)
{
    ProgramIcon = LoadIconA(instance, MAKEINTRESOURCEA(93));
    ArrowCursor = LoadCursorA(NULL, IDC_ARROW);

    WNDCLASSA wndclass;
    memset(&wndclass, 0, sizeof(wndclass));
    wndclass.style = CS_HREDRAW | CS_VREDRAW;
    wndclass.lpfnWndProc = Main_Window_Procedure;
    wndclass.hInstance = instance;
    wndclass.hIcon = ProgramIcon;
    wndclass.hCursor = ArrowCursor;
    wndclass.lpszClassName = "Red Alert 2";
    RegisterClassA(&wndclass);

    if (!Windowed) {
        MainWindow = CreateWindowExA(WS_EX_TOPMOST, "Red Alert 2", "Red Alert 2", WS_POPUP | WS_VISIBLE, 0, 0,
                                     GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL,
                                     instance, NULL);
    } else {
        RA2Log("unported: windowed main window (0x00737BD0)");
        MainWindow = CreateWindowExA(0, "Red Alert 2", "Red Alert 2", WS_POPUP | WS_VISIBLE, 0, 0, width, height,
                                     NULL, NULL, instance, NULL);
    }
    ShowWindow(MainWindow, SW_SHOWNORMAL);
    ShowCommand = command_show;
    UpdateWindow(MainWindow);
    SetFocus(MainWindow);
    SetCursor(ArrowCursor);
}

// game.exe 0x005B5EE0: dispatch the pending window messages. Unported:
// launcher messages, tool tips, modeless dialogs and accelerators.
void Process_Windows_Messages(void)
{
    if (MainWindow == NULL)
        return;
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE)) {
        if (!GetMessageA(&message, NULL, 0, 0))
            break;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}
