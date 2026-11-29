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
#include "Keyboard.h"
#include "Wwmous.h"
#include "ra2_platform.h"

HWND MainWindow = NULL;        // 0x00B263D8
bool GameInFocus = false;      // 0x00A40D28
bool Windowed = false;         // 0x00851CB0
static HICON ProgramIcon;      // 0x00B263D4
static HCURSOR ArrowCursor;    // 0x00B263D0
static int ShowCommand;        // 0x00B263CC
bool FocusChanged = false;     // 0x008523DC (set when the focus changes)
static bool MouseWasCaptured;  // 0x00B263E8 (inferred name)

// game.exe 0x00737400 (inferred name, its log "Focus_Restore()"): the
// mouse part. Unported: the surface restores, the sidebar redraw and the
// modeless dialog's focus.
static void Focus_Restore(void)
{
    RA2Log("Focus_Restore()");
    RA2Log("Focus_Restore(): _MouseCaptured = %s", MouseWasCaptured ? "true" : "false");
    // 0x00A40D13 (not ported, off in the front end) also prevents it.
    if (WWMouse != 0 && MouseWasCaptured)
        WWMouse->Capture_Mouse();
}

// game.exe 0x007375A0
static LRESULT CALLBACK Main_Window_Procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    // Unported: the WOL chat window messages, the IME composition window
    // (OwnerDraw::ServiceIMEMessage), the tool tips (WM_CREATE creates the
    // ToolTipManager), the mouse wheel and WM_MOVING. The messages the
    // switch leaves go to the keyboard queue (0x00737967, 0x00532A60).
    switch (message) {
    case WM_SHOWWINDOW:
        return 0;
    case WM_DESTROY:
        MainWindow = NULL;
        return 0;
    case WM_MOVE:
        if (Windowed && WWMouse != 0)
            WWMouse->Calc_Confining_Rect();
        break;
    case WM_PAINT:
        // Unported: the in-game sidebar blit (0x00A40D04) and the movie
        // frame while a movie plays; 0x00A40D48 (a pending in-game menu)
        // is never set in the front end.
        if ((GameInFocus || Windowed) && WWMouse != 0 && PrimarySurface != 0 && HiddenSurface != 0 &&
            CompositeSurface != 0)
            GScreenClass::DoBlit(WWMouse->Is_Captured(), HiddenSurface, 0);
        ValidateRect(window, NULL);
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_ACTIVATEAPP:
        if (window == MainWindow && GameInFocus != (wparam != 0)) {
            GameInFocus = wparam != 0;
            if (GameInFocus) {
                Focus_Restore();
            } else {
                RA2Log("Focus_Loss()");
                if (WWMouse != 0) {
                    MouseWasCaptured = WWMouse->Is_Captured();
                    RA2Log("Focus_Loss(): _MouseCaptured = %s", MouseWasCaptured ? "true" : "false");
                    WWMouse->Release_Mouse();
                }
            }
            RA2Log(GameInFocus ? "Focus gained" : "Focus lost");
            FocusChanged = true;
        }
        return 0;
    case WM_SYSCOMMAND:
        if (wparam == SC_CLOSE || wparam == SC_SCREENSAVE)
            return 0;
        break;
    default:
        if (WWKeyboard->Message_Handler(window, message, wparam, lparam))
            return 0;
        break;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

// game.exe 0x00737BD0
void Create_Main_Window(HINSTANCE instance, int command_show, int width, int height)
{
    ProgramIcon = LoadIconA(instance, MAKEINTRESOURCEA(93));
    // The class cursor is the exe's own (RT_GROUP_CURSOR 104, an arrow):
    // the pointer of the shell's menus (Platform/cursor.c).
    ArrowCursor = LoadCursorA(instance, MAKEINTRESOURCEA(104));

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

// The modeless dialogs Process_Windows_Messages offers each message to
// (a DynamicVectorClass<HWND> at 0x00A71900 in the exe: vector 0x00A71904,
// count 0x00A71910, growth step 0x00A71914).
static HWND *ModelessDialogs = 0;  // 0x00A71904
static int ModelessCount = 0;      // 0x00A71910
static int ModelessSize = 0;       // 0x00A71908

// game.exe 0x005B6000 (inferred name): add `dialog` to the list
// (UI::BeginDialog does for every dialog it opens).
void Add_Modeless_Dialog(HWND dialog)
{
    if (ModelessCount == ModelessSize) {
        int size = ModelessSize + 10;
        HWND *grown = new HWND[size];
        for (int i = 0; i < ModelessCount; i++)
            grown[i] = ModelessDialogs[i];
        delete[] ModelessDialogs;
        ModelessDialogs = grown;
        ModelessSize = size;
    }
    ModelessDialogs[ModelessCount++] = dialog;
}

// game.exe 0x005B6060 (YRpp UI::RemoveModelessDialog): remove `dialog`
// (UI::StandardWndProc on WM_DESTROY).
void Remove_Modeless_Dialog(HWND dialog)
{
    for (int i = 0; i < ModelessCount; i++) {
        if (ModelessDialogs[i] == dialog) {
            for (int j = i + 1; j < ModelessCount; j++)
                ModelessDialogs[j - 1] = ModelessDialogs[j];
            ModelessCount--;
            return;
        }
    }
}

// game.exe 0x005B5EE0: dispatch the pending window messages; a message a
// modeless dialog takes (IsDialogMessageA) is not dispatched again.
// Unported: launcher messages, tool tips, the accelerator tables and the
// message hook 0x00A719A4.
// Port only: the call ends after 100 ms even if messages remain. The exe
// loops until the queue is empty, but on a G3 the typed-text statics
// (three 30 ms timers that invalidate on each tick) refill it faster than
// one round of WM_TIMER and WM_PAINT is handled, so the queue never
// empties and the caller's own time limit (the 5 s of Close_Transition)
// is never reached. Every caller calls this in a loop.
void Process_Windows_Messages(void)
{
    if (MainWindow == NULL)
        return;
    DWORD begin = GetTickCount();
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE)) {
        if ((DWORD)(GetTickCount() - begin) > 100)
            break;
        if (!GetMessageA(&message, NULL, 0, 0))
            break;
        bool taken = false;
        for (int i = 0; i < ModelessCount; i++) {
            if (IsDialogMessageA(ModelessDialogs[i], &message)) {
                taken = true;
                break;
            }
        }
        if (taken)
            continue;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
}
