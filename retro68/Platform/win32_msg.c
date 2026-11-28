/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: windows, the message queue, keyboard state, the mouse
 * pointer calls, message boxes, COM, and multimedia timers of the Win32
 * subset (win32.h). Taken over from Siedler 4 PPC (itself from JA2 PPC's
 * sgp_win32_msg.c). The game owns one main window; its WinMain registers
 * the class and creates it as on Windows, and the window procedure
 * receives the messages Windows would have sent. The shell (sdl.c /
 * host.c) feeds input through RA2PostInput and pumps its events from
 * PeekMessageA/GetMessageA. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Mac headers first: win32.h's names (ShowWindow, ...) would clash with
   Toolbox prototypes of the same names. */
#ifdef macintosh
#include <Timer.h>
#endif

#include "win32.h"
#include "ddraw.h"
#include "ra2_platform.h"

/* ------------------------------------------------------------------ */
/* Window classes and the main window                                  */

#define RA2_CLASSES 4

typedef struct {
    char name[32];
    WNDPROC proc;
} RA2Class;

typedef struct {
    WNDPROC proc;
    DWORD style;
    RECT rect;
    int alive;
    int active; /* WM_ACTIVATEAPP (TRUE) sent */
} RA2Window;

static RA2Class gClasses[RA2_CLASSES];
static RA2Window gWindow;

ATOM RegisterClassA(const WNDCLASSA *windowClass)
{
    int index;

    for (index = 0; index < RA2_CLASSES; ++index) {
        if (gClasses[index].proc == NULL) {
            strncpy(gClasses[index].name, windowClass->lpszClassName, sizeof(gClasses[index].name) - 1);
            gClasses[index].proc = windowClass->lpfnWndProc;
            return (ATOM)(index + 1);
        }
    }
    return 0;
}

ATOM RegisterClassExA(const WNDCLASSEXA *windowClass)
{
    WNDCLASSA plain;

    memset(&plain, 0, sizeof(plain));
    plain.style = windowClass->style;
    plain.lpfnWndProc = windowClass->lpfnWndProc;
    plain.hInstance = windowClass->hInstance;
    plain.lpszClassName = windowClass->lpszClassName;
    return RegisterClassA(&plain);
}

/* One window, always enabled: input is never routed elsewhere. */
BOOL EnableWindow(HWND window, BOOL enable)
{
    (void)window;
    (void)enable;
    return FALSE;
}

static WNDPROC FindClass(LPCSTR className)
{
    int index;

    for (index = 0; index < RA2_CLASSES; ++index) {
        if (gClasses[index].proc && _stricmp(gClasses[index].name, className) == 0)
            return gClasses[index].proc;
    }
    return NULL;
}

HWND RA2MainWindow(void)
{
    return gWindow.alive ? (HWND)&gWindow : NULL;
}

static RA2Window *WindowFromHandle(HWND window)
{
    return (window == (HWND)&gWindow && gWindow.alive) ? &gWindow : NULL;
}

/* One top-level window: the game's. The procedure sees WM_CREATE here and
   WM_ACTIVATEAPP (TRUE) on the first ShowWindow, as when Windows shows a
   new foreground window: game.exe's procedure ignores activation of a
   window other than MainWindow, which is only set once CreateWindowEx
   returns. */
HWND CreateWindowExA(DWORD exStyle, LPCSTR className, LPCSTR windowName, DWORD style,
                     int x, int y, int width, int height, HWND parent, HMENU menu,
                     HINSTANCE instance, LPVOID param)
{
    WNDPROC proc = FindClass(className);

    (void)exStyle;
    (void)parent;
    (void)menu;
    (void)instance;
    (void)param;
    if (proc == NULL || gWindow.alive) {
        RA2Log("win32: CreateWindowEx(%s) refused", className ? className : "");
        return NULL;
    }
    gWindow.proc = proc;
    gWindow.style = style;
    gWindow.rect.left = x;
    gWindow.rect.top = y;
    gWindow.rect.right = x + width;
    gWindow.rect.bottom = y + height;
    gWindow.alive = 1;
    gWindow.active = 0;
    RA2Log("win32: window \"%s\" %dx%d style 0x%08x", windowName ? windowName : "", width, height,
            (unsigned)style);
    if (proc((HWND)&gWindow, WM_CREATE, 0, 0) == -1) {
        gWindow.alive = 0;
        return NULL;
    }
    return (HWND)&gWindow;
}

BOOL DestroyWindow(HWND window)
{
    RA2Window *target = WindowFromHandle(window);

    if (target == NULL)
        return FALSE;
    target->proc(window, WM_DESTROY, 0, 0);
    target->alive = 0;
    return TRUE;
}

BOOL UpdateWindow(HWND window)
{
    (void)window;
    return TRUE;
}

BOOL ShowWindow(HWND window, int command)
{
    RA2Window *target = WindowFromHandle(window);

    if (target != NULL && !target->active && command != SW_HIDE) {
        target->active = 1;
        target->proc(window, WM_ACTIVATEAPP, TRUE, 0);
    }
    return TRUE;
}

/* The Mac shell has no window frame: client and window rectangles match. */
BOOL AdjustWindowRect(LPRECT rect, DWORD style, BOOL menu)
{
    (void)rect;
    (void)style;
    (void)menu;
    return TRUE;
}

/* The screen as the game sees it: its display mode (ddraw.cpp sets it on
   SetDisplayMode), 640x480 before. */
static unsigned int gScreenWidth = 640, gScreenHeight = 480;

/* A display mode change. As DirectDraw's exclusive mode does on Windows, a
   pop-up window that covered the old screen is made to cover the new one
   (game.exe creates its window before it sets the mode). */
void RA2SetScreenSize(unsigned int width, unsigned int height)
{
    if (gWindow.alive && (gWindow.style & WS_POPUP) && gWindow.rect.left == 0 && gWindow.rect.top == 0 &&
        gWindow.rect.right == (LONG)gScreenWidth && gWindow.rect.bottom == (LONG)gScreenHeight) {
        gWindow.rect.right = (LONG)width;
        gWindow.rect.bottom = (LONG)height;
    }
    gScreenWidth = width;
    gScreenHeight = height;
}

int GetSystemMetrics(int index)
{
    if (index == SM_CXSCREEN)
        return (int)gScreenWidth;
    if (index == SM_CYSCREEN)
        return (int)gScreenHeight;
    return 0;
}

HICON LoadIconA(HINSTANCE instance, LPCSTR name)
{
    (void)instance;
    (void)name;
    return (HICON)1;
}

HGDIOBJ GetStockObject(int object)
{
    (void)object;
    return (HGDIOBJ)1;
}

/* The screen device context: 16 bits per pixel, one plane, as the game
   demands in windowed mode ("Must be in high colour mode"). */
HDC GetDC(HWND window)
{
    (void)window;
    return (HDC)1;
}

int ReleaseDC(HWND window, HDC dc)
{
    (void)window;
    (void)dc;
    return 1;
}

int GetDeviceCaps(HDC dc, int index)
{
    (void)dc;
    switch (index) {
    case BITSPIXEL:
        return 16;
    case PLANES:
        return 1;
    case HORZRES:
        return GetSystemMetrics(SM_CXSCREEN);
    case VERTRES:
        return GetSystemMetrics(SM_CYSCREEN);
    case LOGPIXELSY:
        return 96;  /* "small fonts", as the reference's fonts assume */
    }
    return 0;
}

HDC BeginPaint(HWND window, PAINTSTRUCT *paint)
{
    (void)window;
    memset(paint, 0, sizeof(*paint));
    paint->hdc = (HDC)1;
    return paint->hdc;
}

BOOL EndPaint(HWND window, const PAINTSTRUCT *paint)
{
    (void)window;
    (void)paint;
    return TRUE;
}

/* The game's window has the whole screen and all of the input: the
   capture only has to be remembered. */
static HWND gCapture;

HWND SetCapture(HWND window)
{
    HWND previous = gCapture;

    gCapture = window;
    return previous;
}

BOOL ReleaseCapture(void)
{
    gCapture = NULL;
    return TRUE;
}

BOOL ClientToScreen(HWND window, LPPOINT point)
{
    RA2Window *target = WindowFromHandle(window);

    if (target == NULL)
        return FALSE;
    point->x += target->rect.left;
    point->y += target->rect.top;
    return TRUE;
}

BOOL ScreenToClient(HWND window, LPPOINT point)
{
    RA2Window *target = WindowFromHandle(window);

    if (target == NULL)
        return FALSE;
    point->x -= target->rect.left;
    point->y -= target->rect.top;
    return TRUE;
}

BOOL GetClientRect(HWND window, LPRECT rect)
{
    RA2Window *target = WindowFromHandle(window);

    if (target == NULL)
        return FALSE;
    rect->left = 0;
    rect->top = 0;
    rect->right = target->rect.right - target->rect.left;
    rect->bottom = target->rect.bottom - target->rect.top;
    return TRUE;
}

/* The Windows pointer. Red Alert 2 draws its own pointer into its
   surfaces (WWMouseClass) and hides the Windows one; the shell hides the
   Mac arrow (sdl.c). So these only keep the state the game asks back. */
static HCURSOR gCursor;
static int gCursorCount; /* ShowCursor's display counter, 0 = shown */

HCURSOR LoadCursorA(HINSTANCE instance, LPCSTR name)
{
    (void)instance;
    (void)name;
    return (HCURSOR)1;
}

HCURSOR SetCursor(HCURSOR cursor)
{
    HCURSOR previous = gCursor;

    gCursor = cursor;
    return previous;
}

HCURSOR GetCursor(void)
{
    return gCursor;
}

int ShowCursor(BOOL show)
{
    gCursorCount += show ? 1 : -1;
    return gCursorCount;
}

DWORD SetClassLongA(HWND window, int index, LONG value)
{
    (void)window;
    (void)index;
    (void)value;
    return 0;
}

/* Only the game's own window can be found (other programs' windows
   never exist on the Mac). */
HWND FindWindowA(LPCSTR className, LPCSTR windowName)
{
    (void)windowName;
    if (className && gWindow.alive && FindClass(className) == gWindow.proc)
        return (HWND)&gWindow;
    return NULL;
}

HWND SetFocus(HWND window)
{
    return window;
}

HWND GetFocus(void)
{
    return RA2MainWindow();
}

HWND GetActiveWindow(void)
{
    return RA2MainWindow();
}

/* There is no update region: WM_PAINT is never sent by the platform, so
   there is nothing to validate. */
BOOL ValidateRect(HWND window, const RECT *rect)
{
    (void)window;
    (void)rect;
    return TRUE;
}

BOOL SetForegroundWindow(HWND window)
{
    (void)window;
    return TRUE;
}

/* ------------------------------------------------------------------ */
/* Keyboard                                                            */

static unsigned char gKeyDown[256];
static unsigned char gKeyPressed[256]; /* since the last GetAsyncKeyState */

void RA2SetKeyState(int virtualKey, int down)
{
    virtualKey &= 0xff;
    if (down && !gKeyDown[virtualKey])
        gKeyPressed[virtualKey] = 1;
    gKeyDown[virtualKey] = (unsigned char)(down != 0);
}

static void Pump(BOOL wait);

/* The state of the keyboard itself, not of the message queue: events are
   taken in first (the movie player polls Escape without a message loop).
   The key messages stay queued, as on Windows. */
SHORT GetAsyncKeyState(int virtualKey)
{
    SHORT state;

    Pump(FALSE);
    virtualKey &= 0xff;
    state = (SHORT)((gKeyDown[virtualKey] ? 0x8000 : 0) | (gKeyPressed[virtualKey] ? 1 : 0));
    gKeyPressed[virtualKey] = 0;
    return state;
}

SHORT GetKeyState(int virtualKey)
{
    return (SHORT)(gKeyDown[virtualKey & 0xff] ? 0x8000 : 0);
}

/* Scan codes of the US/German PC keyboard (set 1) for the virtual keys the
   shell produces, as MapVirtualKey(code, 0) returns them. */
UINT MapVirtualKeyA(UINT code, UINT mapType)
{
    static const unsigned char letters[26] = {
        0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
        0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C
    };
    static const unsigned char digits[10] = {0x0B, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A};

    if (mapType != 0)
        return 0;
    if (code >= 'A' && code <= 'Z')
        return letters[code - 'A'];
    if (code >= '0' && code <= '9')
        return digits[code - '0'];
    if (code >= VK_F1 && code <= VK_F1 + 9)
        return 0x3B + (code - VK_F1);
    switch (code) {
    case VK_ESCAPE: return 0x01;
    case VK_BACK: return 0x0E;
    case VK_TAB: return 0x0F;
    case VK_RETURN: return 0x1C;
    case VK_CONTROL: return 0x1D;
    case VK_SHIFT: return 0x2A;
    case VK_MENU: return 0x38;
    case VK_SPACE: return 0x39;
    case VK_CAPITAL: return 0x3A;
    case VK_HOME: return 0x47;
    case VK_UP: return 0x48;
    case VK_PRIOR: return 0x49;
    case VK_LEFT: return 0x4B;
    case VK_RIGHT: return 0x4D;
    case VK_END: return 0x4F;
    case VK_DOWN: return 0x50;
    case VK_NEXT: return 0x51;
    case VK_INSERT: return 0x52;
    case VK_DELETE: return 0x53;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Messages                                                            */

#define RA2_MESSAGE_QUEUE 64

static MSG gQueue[RA2_MESSAGE_QUEUE];
static int gQueueHead;
static int gQueueCount;
static UINT gNextRegisteredMessage = 0xC000;

RA2PumpProc gpRA2PumpEvents;

#ifndef macintosh
static void ServiceHostTimers(void);
#endif

static void Pump(BOOL wait)
{
#ifndef macintosh
    ServiceHostTimers();
#endif
    RA2DDrawPresent();
    if (gpRA2PumpEvents)
        gpRA2PumpEvents(wait);
}

static int Matches(const MSG *message, HWND window, UINT first, UINT last)
{
    if (window && message->hwnd != window)
        return 0;
    if (first == 0 && last == 0)
        return 1;
    return message->message >= first && message->message <= last;
}

static int FindMessage(HWND window, UINT first, UINT last)
{
    int index;

    for (index = 0; index < gQueueCount; ++index) {
        int slot = (gQueueHead + index) % RA2_MESSAGE_QUEUE;
        if (Matches(&gQueue[slot], window, first, last))
            return index;
    }
    return -1;
}

static void RemoveMessage(int index, MSG *message)
{
    int slot = (gQueueHead + index) % RA2_MESSAGE_QUEUE;

    if (message)
        *message = gQueue[slot];
    if (index == 0) {
        gQueueHead = (gQueueHead + 1) % RA2_MESSAGE_QUEUE;
    } else {
        /* Close the gap; the queue is short. */
        for (; index + 1 < gQueueCount; ++index) {
            int to = (gQueueHead + index) % RA2_MESSAGE_QUEUE;
            int from = (gQueueHead + index + 1) % RA2_MESSAGE_QUEUE;
            gQueue[to] = gQueue[from];
        }
    }
    --gQueueCount;
}

BOOL PostMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    MSG *entry;

    if (gQueueCount == RA2_MESSAGE_QUEUE) {
        RA2Log("win32: message queue full, dropped message 0x%x", message);
        return FALSE;
    }
    entry = &gQueue[(gQueueHead + gQueueCount) % RA2_MESSAGE_QUEUE];
    entry->hwnd = window;
    entry->message = message;
    entry->wParam = wParam;
    entry->lParam = lParam;
    entry->time = GetTickCount();
    GetCursorPos(&entry->pt);
    ++gQueueCount;
    return TRUE;
}

void PostQuitMessage(int exitCode)
{
    PostMessageA(NULL, WM_QUIT, (WPARAM)exitCode, 0);
}

void RA2PostInput(UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN)
        RA2SetKeyState((int)wParam, 1);
    else if (message == WM_KEYUP || message == WM_SYSKEYUP)
        RA2SetKeyState((int)wParam, 0);
    else if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP)
        RA2SetKeyState(VK_LBUTTON, message == WM_LBUTTONDOWN);
    else if (message == WM_RBUTTONDOWN || message == WM_RBUTTONUP)
        RA2SetKeyState(VK_RBUTTON, message == WM_RBUTTONDOWN);
    if (gWindow.alive)
        PostMessageA((HWND)&gWindow, message, wParam, lParam);
}

BOOL PeekMessageA(MSG *message, HWND window, UINT first, UINT last, UINT remove)
{
    int index;

    Pump(FALSE);
    index = FindMessage(window, first, last);
    if (index < 0)
        return FALSE;
    if (remove & PM_REMOVE)
        RemoveMessage(index, message);
    else if (message)
        *message = gQueue[(gQueueHead + index) % RA2_MESSAGE_QUEUE];
    return TRUE;
}

BOOL GetMessageA(MSG *message, HWND window, UINT first, UINT last)
{
    int index;

    while ((index = FindMessage(window, first, last)) < 0)
        Pump(TRUE);
    RemoveMessage(index, message);
    return message->message != WM_QUIT;
}

/* WM_CHAR for the keys that produce a character on a German keyboard
   layout without dead keys (letters, digits, space, Return, Escape,
   Backspace, Tab). */
BOOL TranslateMessage(const MSG *message)
{
    UINT key;
    int shift;
    WPARAM character = 0;

    if (message->message != WM_KEYDOWN)
        return FALSE;
    key = message->wParam;
    shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
    if (key >= 'A' && key <= 'Z')
        character = shift ? key : key + ('a' - 'A');
    else if (key >= '0' && key <= '9' && !shift)
        character = key;
    else if (key == VK_SPACE || key == VK_RETURN || key == VK_ESCAPE || key == VK_BACK || key == VK_TAB)
        character = key;
    if (character == 0)
        return FALSE;
    PostMessageA(message->hwnd, WM_CHAR, character, message->lParam);
    return TRUE;
}

LRESULT DispatchMessageA(const MSG *message)
{
    RA2Window *target = WindowFromHandle(message->hwnd);

    if (target && message->message != WM_QUIT)
        return target->proc(message->hwnd, message->message, message->wParam, message->lParam);
    return 0;
}

LRESULT SendMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    RA2Window *target = WindowFromHandle(window);

    return target ? target->proc(window, message, wParam, lParam) : 0;
}

/* WM_CLOSE destroys the window, as DefWindowProc does on Windows. */
LRESULT DefWindowProcA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    (void)wParam;
    (void)lParam;
    if (message == WM_CLOSE)
        DestroyWindow(window);
    return 0;
}

UINT RegisterWindowMessageA(LPCSTR name)
{
    /* Windows hands out ids from 0xC000 up; the only registered message
       ("QueryCancelAutoPlay") never arrives on the Mac. */
    (void)name;
    return gNextRegisteredMessage++;
}

/* ------------------------------------------------------------------ */
/* Message boxes                                                       */

static int DefaultMessageBox(LPCSTR text, LPCSTR caption, UINT type)
{
    static const int defaults[6][2] = {
        {IDOK, IDOK}, {IDOK, IDCANCEL}, {IDABORT, IDRETRY},
        {IDYES, IDNO}, {IDYES, IDNO}, {IDRETRY, IDCANCEL}
    };
    UINT kind = type & MB_TYPEMASK;
    int answer = kind < 6 ? defaults[kind][(type & MB_DEFBUTTON2) ? 1 : 0] : IDOK;

    RA2LogAlways("MessageBox \"%s\": %s -> %d", caption ? caption : "", text ? text : "", answer);
    return answer;
}

RA2MessageBoxProc gpRA2MessageBox = DefaultMessageBox;

int MessageBoxA(HWND window, LPCSTR text, LPCSTR caption, UINT type)
{
    (void)window;
    return gpRA2MessageBox(text, caption, type);
}

/* ------------------------------------------------------------------ */
/* COM                                                                 */

HRESULT CoInitialize(LPVOID reserved)
{
    (void)reserved;
    return S_OK;
}

void CoUninitialize(void)
{
}

HRESULT CoCreateInstance(REFCLSID clsid, void *outer, DWORD context, REFIID iid, LPVOID *object)
{
    (void)outer;
    (void)context;
    RA2Log("win32: CoCreateInstance {%08X-...} not registered", clsid ? clsid->Data1 : 0);
    if (object)
        *object = NULL;
    return REGDB_E_CLASSNOTREG;
}

/* ------------------------------------------------------------------ */
/* Multimedia timers                                                   */

#define RA2_TIMERS 4

typedef struct {
#ifdef macintosh
    TMTask task; /* first: the Time Manager hands back a TMTaskPtr */
#endif
    LPTIMECALLBACK proc;
    DWORD user;
    UINT delay;
    UINT flags;
    volatile int active;
#ifndef macintosh
    long remaining;
#endif
} RA2Timer;

static RA2Timer gTimers[RA2_TIMERS];

MMRESULT timeGetDevCaps(TIMECAPS *caps, UINT size)
{
    (void)size;
    caps->wPeriodMin = 1;
    caps->wPeriodMax = 1000000;
    return TIMERR_NOERROR;
}

#ifdef macintosh

static TimerUPP gTimerUPP;

static void TimerTask(TMTaskPtr task)
{
    RA2Timer *timer = (RA2Timer *)task;
    UINT id = (UINT)(timer - gTimers) + 1;
    if (!timer->active)
        return;
    timer->proc(id, 0, timer->user, 0, 0);
    /* Re-priming from inside the task keeps the extended Time Manager's
       schedule drift-free. */
    if ((timer->flags & TIME_PERIODIC) && timer->active)
        PrimeTime((QElemPtr)&timer->task, (long)timer->delay);
    else
        timer->active = 0;
}

MMRESULT timeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK proc, DWORD user, UINT flags)
{
    int index;
    (void)resolution;
    if (!gTimerUPP)
        gTimerUPP = NewTimerUPP(TimerTask);
    for (index = 0; index < RA2_TIMERS; ++index) {
        RA2Timer *timer = &gTimers[index];
        if (timer->active || timer->task.tmAddr)
            continue;
        memset(timer, 0, sizeof(*timer));
        timer->proc = proc;
        timer->user = user;
        timer->delay = delay ? delay : 1;
        timer->flags = flags;
        timer->task.tmAddr = gTimerUPP;
        timer->active = 1;
        InsXTime((QElemPtr)&timer->task);
        PrimeTime((QElemPtr)&timer->task, (long)timer->delay);
        RA2Log("win32: timer %d every %u ms (Time Manager)", index + 1, timer->delay);
        return (MMRESULT)(index + 1);
    }
    RA2Log("win32: no free multimedia timer");
    return 0;
}

MMRESULT timeKillEvent(UINT id)
{
    RA2Timer *timer;
    if (id < 1 || id > RA2_TIMERS)
        return 1;
    timer = &gTimers[id - 1];
    if (!timer->task.tmAddr)
        return 1;
    timer->active = 0;
    RmvTime((QElemPtr)&timer->task);
    timer->task.tmAddr = NULL;
    return TIMERR_NOERROR;
}

#else

/* POSIX hosts (debugging builds): the timers fire from the message pump,
   once per elapsed millisecond, so the game clock follows real time even
   when the host program sleeps between frames. */
static DWORD gHostTimerLast;

static void ServiceHostTimers(void)
{
    DWORD now = GetTickCount();
    if (!gHostTimerLast)
        gHostTimerLast = now;
    while (gHostTimerLast != now) {
        int index;
        ++gHostTimerLast;
        for (index = 0; index < RA2_TIMERS; ++index) {
            RA2Timer *timer = &gTimers[index];
            if (!timer->active || --timer->remaining > 0)
                continue;
            timer->proc((UINT)index + 1, 0, timer->user, 0, 0);
            if (timer->flags & TIME_PERIODIC)
                timer->remaining = (long)timer->delay;
            else
                timer->active = 0;
        }
    }
}

MMRESULT timeSetEvent(UINT delay, UINT resolution, LPTIMECALLBACK proc, DWORD user, UINT flags)
{
    int index;
    (void)resolution;
    for (index = 0; index < RA2_TIMERS; ++index) {
        RA2Timer *timer = &gTimers[index];
        if (timer->active)
            continue;
        timer->proc = proc;
        timer->user = user;
        timer->delay = delay ? delay : 1;
        timer->flags = flags;
        timer->remaining = (long)timer->delay;
        timer->active = 1;
        return (MMRESULT)(index + 1);
    }
    return 0;
}

MMRESULT timeKillEvent(UINT id)
{
    if (id < 1 || id > RA2_TIMERS)
        return 1;
    gTimers[id - 1].active = 0;
    return TIMERR_NOERROR;
}

#endif

DWORD timeGetTime(void)
{
    return GetTickCount();
}

MMRESULT timeBeginPeriod(UINT period)
{
    (void)period;
    return TIMERR_NOERROR;
}

MMRESULT timeEndPeriod(UINT period)
{
    (void)period;
    return TIMERR_NOERROR;
}
