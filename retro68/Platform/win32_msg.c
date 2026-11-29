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

typedef struct {
    RA2BackgroundProc proc;
    DWORD interval;
    DWORD last;
    int running;
} RA2BackgroundTask;

static RA2BackgroundTask gBackgroundTasks[RA2_BACKGROUND_TASKS];

BOOL RA2AddBackgroundTask(RA2BackgroundProc proc, DWORD interval)
{
    int index, free = -1;

    if (proc == NULL)
        return FALSE;
    for (index = 0; index < RA2_BACKGROUND_TASKS; ++index) {
        if (gBackgroundTasks[index].proc == proc) {
            gBackgroundTasks[index].interval = interval;
            return TRUE;
        }
        if (gBackgroundTasks[index].proc == NULL && free < 0)
            free = index;
    }
    if (free < 0) {
        RA2Log("win32: no free background task slot");
        return FALSE;
    }
    gBackgroundTasks[free].interval = interval;
    gBackgroundTasks[free].last = GetTickCount();
    gBackgroundTasks[free].running = 0;
    gBackgroundTasks[free].proc = proc;
    return TRUE;
}

void RA2RemoveBackgroundTask(RA2BackgroundProc proc)
{
    int index;

    for (index = 0; index < RA2_BACKGROUND_TASKS; ++index)
        if (gBackgroundTasks[index].proc == proc)
            gBackgroundTasks[index].proc = NULL;
}

/* Each task is not re-entered (the mouse task may draw and so present,
   which pumps again); other tasks may run inside it. */
void RA2RunBackgroundTasks(void)
{
    int index;

#if defined(RA2_DEBUG_BUILD)
    RA2DSoundHeartbeat();
#endif
    for (index = 0; index < RA2_BACKGROUND_TASKS; ++index) {
        RA2BackgroundTask *task = &gBackgroundTasks[index];
        DWORD now = GetTickCount();
        RA2BackgroundProc proc = task->proc;
        if (proc == NULL || task->running || now - task->last < task->interval)
            continue;
        task->last = now;
        task->running = 1;
        proc();
        task->running = 0;
    }
}


static void Pump(BOOL wait)
{
#ifndef macintosh
    ServiceHostTimers();
#endif
    RA2DDrawPresent();
    if (gpRA2PumpEvents)
        gpRA2PumpEvents(wait);
    RA2RunBackgroundTasks();
}

void RA2PumpWithoutDispatch(void)
{
    Pump(FALSE);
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
    if (RA2MainWindow() == NULL)
        return;
    if (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) {
        /* To the capture or the window under the pointer, in its client
           coordinates (the shell gives main-window coordinates). */
        POINT point, local;
        HWND target;
        point.x = (short)LOWORD(lParam);
        point.y = (short)HIWORD(lParam);
        target = RA2MouseTarget(point);
        local = point;
        ScreenToClient(target, &local);
        PostMessageA(target, message, wParam, MAKELPARAM((short)local.x, (short)local.y));
        return;
    }
    if ((message >= WM_KEYFIRST && message <= WM_KEYLAST) && GetFocus() != NULL) {
        PostMessageA(GetFocus(), message, wParam, lParam);
        return;
    }
    PostMessageA(RA2MainWindow(), message, wParam, lParam);
}

BOOL PeekMessageA(MSG *message, HWND window, UINT first, UINT last, UINT remove)
{
    int index;
    MSG synthetic;

    Pump(FALSE);
    index = FindMessage(window, first, last);
    if (index < 0)
        return RA2SynthesizeMessage(message ? message : &synthetic, window, first, last, (remove & PM_REMOVE) != 0);
    if (remove & PM_REMOVE)
        RemoveMessage(index, message);
    else if (message)
        *message = gQueue[(gQueueHead + index) % RA2_MESSAGE_QUEUE];
    return TRUE;
}

BOOL GetMessageA(MSG *message, HWND window, UINT first, UINT last)
{
    int index;

    for (;;) {
        if ((index = FindMessage(window, first, last)) >= 0)
            break;
        if (RA2SynthesizeMessage(message, window, first, last, TRUE))
            return TRUE;
        Pump(TRUE);
    }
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
