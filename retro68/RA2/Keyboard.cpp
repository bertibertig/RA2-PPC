// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WWKeyboardClass of game.exe 1.006: the queue of keys (and, in the exe,
// mouse buttons) the main window procedure fills (0x00532A60) and the
// game reads (Check, Get). Same design as RA1's WIN32LIB KEYBOARD.CPP: a
// ring of 256 16-bit elements, a key is its virtual key code plus
// WWKEY_SHIFT/CTRL/ALT_BIT and WWKEY_RLS_BIT on release.
// Partial: the mouse buttons (each with its x and y in the queue) and
// WM_CHAR (0x00532B2C, chat input with 0x00A3DC89 set) are not queued,
// and 0x00A40D44 (only Escape passes while it is set) is never set in
// the port. docs/findings.md "Message box and Videos & Team (m3.6)".

#include "Keyboard.h"

#include "Externs.h"

// Win32 key codes the platform header lacks.
const unsigned short KEY_MBUTTON = 0x04;  // VK_MBUTTON
const WPARAM KEY_SCROLL = 0x91;          // VK_SCROLL

static WWKeyboardClass KeyboardObject;
WWKeyboardClass *WWKeyboard = &KeyboardObject;  // 0x00832468

WWKeyboardClass::WWKeyboardClass() : MouseQX(0), MouseQY(0), Head(0), Tail(0)
{
    for (int i = 0; i < 256; i++)
        Buffer[i] = 0;
}

bool WWKeyboardClass::Is_Buffer_Full(void) const
{
    return ((Tail + 1) & 0xFF) == Head;
}

bool WWKeyboardClass::Is_Buffer_Empty(void) const
{
    return Head == Tail;
}

unsigned short WWKeyboardClass::Fetch_Element(void)
{
    unsigned short value = 0;
    if (Head != Tail) {
        value = Buffer[Head];
        Head = (Head + 1) & 0xFF;
    }
    return value;
}

// game.exe 0x005322D0: the next key without removing it, 0 when none; the
// window messages are pumped first unless the queue is full.
unsigned short WWKeyboardClass::Check(void)
{
    if (!Is_Buffer_Full())
        Process_Windows_Messages();
    if (Is_Buffer_Empty())
        return 0;
    return Buffer[Head];
}

// game.exe 0x00532320: wait for a key and remove it (a mouse key takes
// its x and y along, 0x00532920/0x00532980).
// Port only: returns 0 when the main window is gone.
unsigned short WWKeyboardClass::Get(void)
{
    while (Check() == 0) {
        if (MainWindow == NULL)
            return 0;
    }
    unsigned short key = Fetch_Element();
    unsigned short low = key & 0xFF;
    if (low == VK_LBUTTON || low == KEY_MBUTTON || low == VK_RBUTTON) {
        MouseQX = (short)Fetch_Element();  // m5.1: kept
        MouseQY = (short)Fetch_Element();
    }
    return key;
}

// game.exe 0x00532490
bool WWKeyboardClass::Put_Element(unsigned short value)
{
    int next = (Tail + 1) & 0xFF;
    if (next == Head)
        return false;
    Buffer[Tail] = value;
    Tail = next;
    return true;
}

// game.exe 0x005324D0: queue a key with the shift states of the moment
// (GetKeyState, 0x005233D0; its recorded-input path and the key table
// 0x005233A0 of the recording are left out). The mouse keys carry no
// shift bits; Alt+Tab is dropped.
bool WWKeyboardClass::Put_Key_Message(unsigned short key, bool release)
{
    unsigned short low = key & 0xFF;
    if (low != VK_LBUTTON && low != KEY_MBUTTON && low != VK_RBUTTON && low != 0x0A) {
        if (GetKeyState(VK_SHIFT) & 0x8000)
            key |= WWKEY_SHIFT_BIT;
        if (GetKeyState(VK_CONTROL) & 0x8000)
            key |= WWKEY_CTRL_BIT;
        if (GetKeyState(VK_MENU) & 0x8000) {
            if (key == VK_TAB)
                return true;
            key |= WWKEY_ALT_BIT;
        }
    }
    if (release)
        key |= WWKEY_RLS_BIT;
    return Put_Element(key);
}

// game.exe 0x005329F0: empty the queue (after pumping the messages).
void WWKeyboardClass::Clear(void)
{
    if (!Is_Buffer_Full())
        Process_Windows_Messages();
    Head = Tail;
}

// game.exe 0x00532A60 (partial, see above): key presses (not the
// auto-repeats, not Scroll Lock) and releases go into the queue; a
// handled message also goes to DefWindowProc and the main window
// procedure returns 0 for it.
bool WWKeyboardClass::Message_Handler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        if (wparam != KEY_SCROLL && (lparam & 0x40000000) == 0)
            Put_Key_Message((unsigned short)wparam, false);
        break;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        Put_Key_Message((unsigned short)wparam, true);
        break;
    // ---- Phase 5 m5.1: the mouse buttons (0x201..0x205), each with its
    // x and y when three elements fit (the exe's point goes through
    // ClientToScreen and the DirectDraw window's +0x44; the port's window
    // is the game picture). The double click (0x203) is a press and a
    // release; the middle button is not queued.
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP: {
        int x = (short)(lparam & 0xFFFF);
        int y = (short)((lparam >> 16) & 0xFFFF);
        bool left = message == WM_LBUTTONDOWN || message == WM_LBUTTONUP || message == WM_LBUTTONDBLCLK;
        int presses = message == WM_LBUTTONDBLCLK ? 2 : 1;
        for (int i = 0; i < presses; i++) {
            int room = 0x100 - ((Tail - Head) & 0xFF);
            if (room < 3)
                break;
            bool release = message == WM_LBUTTONUP || message == WM_RBUTTONUP || i == 1;
            Put_Key_Message(left ? VK_LBUTTON : VK_RBUTTON, release);
            Put_Element((unsigned short)x);
            Put_Element((unsigned short)y);
        }
        return false;  // the window procedure goes on with it (the exe's falls through too)
    }
    // ---- end m5.1 ----
    default:
        return false;
    }
    DefWindowProcA(window, message, wparam, lparam);
    return true;
}
