/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: windows of the Win32 subset (win32.h): the main window, child
 * windows, the dialog manager and the BUTTON/STATIC classes, painting
 * (update rectangles, WM_PAINT), window timers and the dialog resources.
 *
 * The front end of game.exe is a stack of modeless dialogs, children of
 * the main window, built from the exe's DIALOGEX resources; the game
 * subclasses every control and paints it into its own DirectDraw surface
 * (docs/findings.md "Front-end dialogs"). What Windows provides
 * underneath is reproduced here: the window tree and its geometry, the
 * order of messages (WM_NCCREATE/WM_CREATE, WM_INITDIALOG, WM_PAINT only
 * when the queue is empty, WM_TIMER after it), hit-testing with
 * WM_NCHITTEST (a STATIC is transparent), mouse capture, the push-button
 * behaviour (pressed while the mouse is down inside, BN_CLICKED on
 * release, WM_DRAWITEM for owner-drawn buttons) and the dialog procedure
 * protocol (DefDlgProc, DWL_MSGRESULT).
 *
 * Windows have no frames: window and client rectangles are the same. The
 * main window is the only top-level window; it lies at (0, 0) of the
 * screen (the game's picture).
 *
 * Dialog templates come from RA2Resources.dat, which tools/
 * make_resources.py extracts from the user's game.exe (the file is game
 * data and never enters the repository). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ra2_platform.h"

/* ------------------------------------------------------------------ */
/* Window records                                                      */

#define RA2_WINDOW_MAGIC 0x52325749UL /* "R2WI" */
#define RA2_MAX_WINDOWS 1024
#define RA2_CLASSES 16

typedef struct RA2Class {
    char name[32];
    WNDPROC proc;
    UINT style;
} RA2Class;

typedef struct RA2Window RA2Window;
struct RA2Window {
    DWORD magic;
    const RA2Class *wndClass;
    WNDPROC proc;
    DWORD style;
    DWORD exStyle;
    LONG id;
    LONG userData;
    HINSTANCE instance;
    RA2Window *parent; /* NULL: the main window */
    RA2Window *child;  /* first child: top of the z-order, first in tab order */
    RA2Window *next;
    RECT rect;         /* in the parent's client coordinates */
    char *text;
    /* painting */
    RECT update;
    int hasUpdate;
    int erase;
    /* dialogs */
    int isDialog;
    DLGPROC dialogProc;
    LONG msgResult;
    LONG user;
    int ended;
    int endResult;
    /* buttons */
    UINT buttonState; /* BST_* */
    int tracking;     /* mouse went down on the button */
    /* main window */
    int active;       /* WM_ACTIVATEAPP (TRUE) sent */
    int destroying;
};

static RA2Class gClasses[RA2_CLASSES];
static int gClassCount;
static RA2Window *gWindows[RA2_MAX_WINDOWS];
static RA2Window *gMain;
static HWND gCapture;
static HWND gFocus;

static RA2Window *Win(HWND window)
{
    RA2Window *target = (RA2Window *)window;
    int index;

    if (target == NULL)
        return NULL;
    for (index = 0; index < RA2_MAX_WINDOWS; ++index) {
        if (gWindows[index] == target)
            return target->magic == RA2_WINDOW_MAGIC ? target : NULL;
    }
    return NULL;
}

static int Register(RA2Window *window)
{
    int index;

    for (index = 0; index < RA2_MAX_WINDOWS; ++index) {
        if (gWindows[index] == NULL) {
            gWindows[index] = window;
            return 1;
        }
    }
    return 0;
}

static void Unregister(RA2Window *window)
{
    int index;

    for (index = 0; index < RA2_MAX_WINDOWS; ++index) {
        if (gWindows[index] == window)
            gWindows[index] = NULL;
    }
}

static char *Duplicate(LPCSTR text)
{
    size_t length = text ? strlen(text) : 0;
    char *copy = (char *)malloc(length + 1);

    if (copy) {
        if (length)
            memcpy(copy, text, length);
        copy[length] = 0;
    }
    return copy;
}

/* ------------------------------------------------------------------ */
/* Rectangles                                                          */

BOOL SetRect(LPRECT rect, int left, int top, int right, int bottom)
{
    if (rect == NULL)
        return FALSE;
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
    return TRUE;
}

BOOL SetRectEmpty(LPRECT rect)
{
    return SetRect(rect, 0, 0, 0, 0);
}

BOOL CopyRect(LPRECT to, const RECT *from)
{
    if (to == NULL || from == NULL)
        return FALSE;
    *to = *from;
    return TRUE;
}

BOOL IsRectEmpty(const RECT *rect)
{
    return rect == NULL || rect->right <= rect->left || rect->bottom <= rect->top;
}

BOOL IntersectRect(LPRECT result, const RECT *a, const RECT *b)
{
    RECT out;

    out.left = a->left > b->left ? a->left : b->left;
    out.top = a->top > b->top ? a->top : b->top;
    out.right = a->right < b->right ? a->right : b->right;
    out.bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
    if (IsRectEmpty(&out)) {
        SetRectEmpty(result);
        return FALSE;
    }
    *result = out;
    return TRUE;
}

BOOL UnionRect(LPRECT result, const RECT *a, const RECT *b)
{
    RECT out;

    if (IsRectEmpty(a)) {
        if (IsRectEmpty(b)) {
            SetRectEmpty(result);
            return FALSE;
        }
        *result = *b;
        return TRUE;
    }
    if (IsRectEmpty(b)) {
        *result = *a;
        return TRUE;
    }
    out.left = a->left < b->left ? a->left : b->left;
    out.top = a->top < b->top ? a->top : b->top;
    out.right = a->right > b->right ? a->right : b->right;
    out.bottom = a->bottom > b->bottom ? a->bottom : b->bottom;
    *result = out;
    return TRUE;
}

BOOL PtInRect(const RECT *rect, POINT point)
{
    return point.x >= rect->left && point.x < rect->right && point.y >= rect->top && point.y < rect->bottom;
}

BOOL EqualRect(const RECT *a, const RECT *b)
{
    return a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom;
}

BOOL InsetRect(LPRECT rect, int dx, int dy)
{
    rect->left += dx;
    rect->top += dy;
    rect->right -= dx;
    rect->bottom -= dy;
    return TRUE;
}

/* ------------------------------------------------------------------ */
/* Classes                                                             */

static LRESULT CALLBACK ButtonProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
static LRESULT CALLBACK StaticProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
static LRESULT CALLBACK ControlProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

static const RA2Class *AddClass(LPCSTR name, WNDPROC proc, UINT style)
{
    RA2Class *entry;

    if (gClassCount == RA2_CLASSES || name == NULL || proc == NULL)
        return NULL;
    entry = &gClasses[gClassCount++];
    strncpy(entry->name, name, sizeof(entry->name) - 1);
    entry->proc = proc;
    entry->style = style;
    return entry;
}

/* The system classes, under the names GetClassName gives on Windows
   (game.exe compares them case-sensitively, 0x005ED180). The common
   controls the game's templates name (trackbar, list view, progress,
   hot key) and EDIT/LISTBOX/COMBOBOX/SCROLLBAR exist so that their
   dialogs open; their behaviour comes with the dialogs that need it
   (docs/todo.md Phase 3). */
static void AddSystemClasses(void)
{
    static int done;

    if (done)
        return;
    done = 1;
    AddClass("#32770", (WNDPROC)DefDlgProcA, 0);
    AddClass("Button", ButtonProc, 0);
    AddClass("Static", StaticProc, 0);
    AddClass("Edit", ControlProc, 0);
    AddClass("ListBox", ControlProc, 0);
    AddClass("ScrollBar", ControlProc, 0);
    AddClass("ComboBox", ControlProc, 0);
    AddClass("msctls_trackbar32", ControlProc, 0);
    AddClass("msctls_progress32", ControlProc, 0);
    AddClass("msctls_hotkey32", ControlProc, 0);
    AddClass("SysListView32", ControlProc, 0);
}

static const RA2Class *FindClass(LPCSTR name)
{
    int index;

    AddSystemClasses();
    if (name == NULL)
        return NULL;
    for (index = 0; index < gClassCount; ++index) {
        if (_stricmp(gClasses[index].name, name) == 0)
            return &gClasses[index];
    }
    return NULL;
}

ATOM RegisterClassA(const WNDCLASSA *windowClass)
{
    const RA2Class *entry;

    AddSystemClasses();
    entry = AddClass(windowClass->lpszClassName, windowClass->lpfnWndProc, windowClass->style);
    return entry ? (ATOM)(0xC000 + (entry - gClasses)) : 0;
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

int GetClassNameA(HWND window, LPSTR name, int size)
{
    RA2Window *target = Win(window);
    int length;

    if (target == NULL || name == NULL || size <= 0)
        return 0;
    length = (int)strlen(target->wndClass->name);
    if (length > size - 1)
        length = size - 1;
    memcpy(name, target->wndClass->name, (size_t)length);
    name[length] = 0;
    return length;
}

/* ------------------------------------------------------------------ */
/* Geometry                                                            */

/* The screen position of a window's client origin. */
static void Origin(const RA2Window *window, LONG *x, LONG *y)
{
    *x = 0;
    *y = 0;
    for (; window != NULL; window = window->parent) {
        *x += window->rect.left;
        *y += window->rect.top;
    }
}

static int Visible(const RA2Window *window)
{
    for (; window != NULL; window = window->parent) {
        if (window->parent != NULL && !(window->style & WS_VISIBLE))
            return 0;
    }
    return 1;
}

HWND RA2MainWindow(void)
{
    return gMain ? (HWND)gMain : NULL;
}

BOOL ClientToScreen(HWND window, LPPOINT point)
{
    RA2Window *target = Win(window);
    LONG x, y;

    if (target == NULL)
        return FALSE;
    Origin(target, &x, &y);
    point->x += x;
    point->y += y;
    return TRUE;
}

BOOL ScreenToClient(HWND window, LPPOINT point)
{
    RA2Window *target = Win(window);
    LONG x, y;

    if (target == NULL)
        return FALSE;
    Origin(target, &x, &y);
    point->x -= x;
    point->y -= y;
    return TRUE;
}

BOOL GetClientRect(HWND window, LPRECT rect)
{
    RA2Window *target = Win(window);

    if (target == NULL)
        return FALSE;
    rect->left = 0;
    rect->top = 0;
    rect->right = target->rect.right - target->rect.left;
    rect->bottom = target->rect.bottom - target->rect.top;
    return TRUE;
}

BOOL GetWindowRect(HWND window, LPRECT rect)
{
    RA2Window *target = Win(window);
    LONG x, y;

    if (target == NULL)
        return FALSE;
    Origin(target->parent, &x, &y);
    rect->left = target->rect.left + x;
    rect->top = target->rect.top + y;
    rect->right = target->rect.right + x;
    rect->bottom = target->rect.bottom + y;
    return TRUE;
}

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
    if (gMain && (gMain->style & WS_POPUP) && gMain->rect.left == 0 && gMain->rect.top == 0 &&
        gMain->rect.right == (LONG)gScreenWidth && gMain->rect.bottom == (LONG)gScreenHeight) {
        gMain->rect.right = (LONG)width;
        gMain->rect.bottom = (LONG)height;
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

/* ------------------------------------------------------------------ */
/* Painting                                                            */

static void AddUpdate(RA2Window *window, const RECT *rect, BOOL erase)
{
    RECT client, area;

    client.left = 0;
    client.top = 0;
    client.right = window->rect.right - window->rect.left;
    client.bottom = window->rect.bottom - window->rect.top;
    if (rect == NULL)
        area = client;
    else if (!IntersectRect(&area, rect, &client))
        return;
    if (IsRectEmpty(&area))
        return;
    if (window->hasUpdate)
        UnionRect(&window->update, &window->update, &area);
    else
        window->update = area;
    window->hasUpdate = 1;
    if (erase)
        window->erase = 1;
}

/* As Windows does for a window without WS_CLIPCHILDREN, the children
   under the invalidated area are invalidated too. */
static void Invalidate(RA2Window *window, const RECT *rect, BOOL erase)
{
    RA2Window *child;
    RECT area, part;

    AddUpdate(window, rect, erase);
    if (window->style & WS_CLIPCHILDREN)
        return;
    if (rect == NULL)
        GetClientRect((HWND)window, &area);
    else
        area = *rect;
    for (child = window->child; child != NULL; child = child->next) {
        if (!(child->style & WS_VISIBLE))
            continue;
        if (IntersectRect(&part, &area, &child->rect)) {
            OffsetRect(&part, -child->rect.left, -child->rect.top);
            Invalidate(child, &part, erase);
        }
    }
}

BOOL InvalidateRect(HWND window, const RECT *rect, BOOL erase)
{
    RA2Window *target = Win(window);

    if (target == NULL) {
        if (window == NULL && gMain)
            Invalidate(gMain, NULL, erase);
        return window == NULL;
    }
    Invalidate(target, rect, erase);
    return TRUE;
}

BOOL ValidateRect(HWND window, const RECT *rect)
{
    RA2Window *target = Win(window);

    if (target == NULL)
        return FALSE;
    /* A part of the update rectangle stays only when it is not covered
       (rectangles, not regions: a partial validation keeps it all). */
    if (rect == NULL || (rect->left <= target->update.left && rect->top <= target->update.top &&
                         rect->right >= target->update.right && rect->bottom >= target->update.bottom)) {
        target->hasUpdate = 0;
        target->erase = 0;
        SetRectEmpty(&target->update);
    }
    return TRUE;
}

BOOL GetUpdateRect(HWND window, LPRECT rect, BOOL erase)
{
    RA2Window *target = Win(window);

    if (target == NULL)
        return FALSE;
    if (erase && target->hasUpdate && target->erase) {
        target->erase = 0;
        SendMessageA(window, WM_ERASEBKGND, (WPARAM)1, 0);
    }
    if (rect) {
        if (target->hasUpdate)
            *rect = target->update;
        else
            SetRectEmpty(rect);
    }
    return target->hasUpdate;
}

HDC BeginPaint(HWND window, PAINTSTRUCT *paint)
{
    RA2Window *target = Win(window);

    memset(paint, 0, sizeof(*paint));
    paint->hdc = (HDC)1;
    if (target == NULL)
        return paint->hdc;
    if (target->hasUpdate && target->erase) {
        target->erase = 0;
        paint->fErase = !SendMessageA(window, WM_ERASEBKGND, (WPARAM)paint->hdc, 0);
    }
    paint->rcPaint = target->update;
    target->hasUpdate = 0;
    SetRectEmpty(&target->update);
    return paint->hdc;
}

BOOL EndPaint(HWND window, const PAINTSTRUCT *paint)
{
    (void)window;
    (void)paint;
    return TRUE;
}

BOOL UpdateWindow(HWND window)
{
    RA2Window *target = Win(window);

    if (target && target->hasUpdate && Visible(target))
        SendMessageA(window, WM_PAINT, 0, 0);
    return target != NULL;
}

/* The device context of the screen: 16 bits per pixel, one plane, as the
   game demands in windowed mode ("Must be in high colour mode"). */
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
        return 96; /* "small fonts", as the reference's fonts assume */
    }
    return 0;
}

HGDIOBJ GetStockObject(int object)
{
    (void)object;
    return (HGDIOBJ)1;
}

HICON LoadIconA(HINSTANCE instance, LPCSTR name)
{
    (void)instance;
    (void)name;
    return (HICON)1;
}

/* ------------------------------------------------------------------ */
/* Messages to windows                                                 */

LRESULT SendMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    RA2Window *target = Win(window);

    return target ? target->proc(window, message, wParam, lParam) : 0;
}

LRESULT CallWindowProcA(WNDPROC proc, HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    return proc ? proc(window, message, wParam, lParam) : 0;
}

/* Timers: WM_TIMER for a window (or the TIMERPROC), made by GetMessage/
   PeekMessage when the queue holds nothing else and no window needs
   painting. */
#define RA2_TIMERS 64

typedef struct {
    HWND window;
    UINT id;
    UINT elapse;
    DWORD due;
    TIMERPROC proc;
    int used;
} RA2WindowTimer;

static RA2WindowTimer gTimers[RA2_TIMERS];
static UINT gNextTimerId = 0x7F00;

UINT SetTimer(HWND window, UINT id, UINT elapse, TIMERPROC proc)
{
    int index, free = -1;

    if (elapse < 10)
        elapse = 10;
    for (index = 0; index < RA2_TIMERS; ++index) {
        if (gTimers[index].used && window != NULL && gTimers[index].window == window && gTimers[index].id == id)
            break;
        if (!gTimers[index].used && free < 0)
            free = index;
    }
    if (index == RA2_TIMERS) {
        if (free < 0) {
            RA2Log("win32: SetTimer: no free timer");
            return 0;
        }
        index = free;
        if (window == NULL)
            id = gNextTimerId++;
    }
    gTimers[index].window = window;
    gTimers[index].id = id;
    gTimers[index].elapse = elapse;
    gTimers[index].due = GetTickCount() + elapse;
    gTimers[index].proc = proc;
    gTimers[index].used = 1;
    return id ? id : 1;
}

BOOL KillTimer(HWND window, UINT id)
{
    int index;

    for (index = 0; index < RA2_TIMERS; ++index) {
        if (gTimers[index].used && gTimers[index].window == window && gTimers[index].id == id) {
            gTimers[index].used = 0;
            return TRUE;
        }
    }
    return FALSE;
}

static void KillWindowTimers(HWND window)
{
    int index;

    for (index = 0; index < RA2_TIMERS; ++index) {
        if (gTimers[index].used && gTimers[index].window == window)
            gTimers[index].used = 0;
    }
}

static int MessageMatches(UINT message, UINT first, UINT last)
{
    return (first == 0 && last == 0) || (message >= first && message <= last);
}

/* The first window, parent before its children, that needs painting. */
static RA2Window *FindPaint(RA2Window *window, HWND filter)
{
    RA2Window *child, *found;

    if (window->parent != NULL && !(window->style & WS_VISIBLE))
        return NULL;
    if (window->hasUpdate && (filter == NULL || filter == (HWND)window))
        return window;
    for (child = window->child; child != NULL; child = child->next) {
        if ((found = FindPaint(child, filter)) != NULL)
            return found;
    }
    return NULL;
}

BOOL RA2SynthesizeMessage(MSG *message, HWND window, UINT first, UINT last, BOOL remove)
{
    DWORD now = GetTickCount();
    int index;

    memset(message, 0, sizeof(*message));
    message->time = now;
    GetCursorPos(&message->pt);
    if (gMain && MessageMatches(WM_PAINT, first, last)) {
        RA2Window *paint = FindPaint(gMain, window);
        if (paint) {
            /* WM_PAINT stays until the window is validated. */
            message->hwnd = (HWND)paint;
            message->message = WM_PAINT;
            return TRUE;
        }
    }
    if (MessageMatches(WM_TIMER, first, last)) {
        /* The longest overdue timer first, so a fast timer that is always
           due (a movie slower than its 34 ms) cannot starve the others. */
        RA2WindowTimer *timer = NULL;
        for (index = 0; index < RA2_TIMERS; ++index) {
            RA2WindowTimer *candidate = &gTimers[index];
            if (!candidate->used || (LONG)(now - candidate->due) < 0)
                continue;
            if (window != NULL && candidate->window != window)
                continue;
            if (timer == NULL || (LONG)(candidate->due - timer->due) < 0)
                timer = candidate;
        }
        if (timer) {
            message->hwnd = timer->window;
            message->message = WM_TIMER;
            message->wParam = timer->id;
            message->lParam = (LPARAM)timer->proc;
            if (remove)
                timer->due = now + timer->elapse;
            return TRUE;
        }
    }
    return FALSE;
}

LRESULT DispatchMessageA(const MSG *message)
{
    RA2Window *target;

    if (message->message == WM_QUIT)
        return 0;
    if (message->message == WM_TIMER && message->lParam != 0) {
        ((TIMERPROC)message->lParam)(message->hwnd, WM_TIMER, (UINT)message->wParam, GetTickCount());
        return 0;
    }
    target = Win(message->hwnd);
    if (target == NULL)
        return 0;
    if (message->message == WM_PAINT && !target->hasUpdate)
        return 0;
    return target->proc(message->hwnd, message->message, message->wParam, message->lParam);
}

/* ------------------------------------------------------------------ */
/* Default procedures                                                  */

static void SetText(RA2Window *window, LPCSTR text)
{
    char *copy = Duplicate(text);

    if (copy) {
        free(window->text);
        window->text = copy;
    }
}

LRESULT DefWindowProcA(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    RA2Window *target = Win(window);
    PAINTSTRUCT paint;

    if (target == NULL)
        return 0;
    switch (message) {
    case WM_NCCREATE:
        return TRUE;
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_PAINT:
        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST:
        return HTCLIENT;
    case WM_SETTEXT:
        SetText(target, (LPCSTR)lParam);
        return TRUE;
    case WM_GETTEXT: {
        int length = target->text ? (int)strlen(target->text) : 0;
        if ((int)wParam <= 0 || lParam == 0)
            return 0;
        if (length > (int)wParam - 1)
            length = (int)wParam - 1;
        if (length)
            memcpy((char *)lParam, target->text, (size_t)length);
        ((char *)lParam)[length] = 0;
        return length;
    }
    case WM_GETTEXTLENGTH:
        return target->text ? (LRESULT)strlen(target->text) : 0;
    case WM_CTLCOLORMSGBOX:
    case WM_CTLCOLORMSGBOX + 1:
    case WM_CTLCOLORMSGBOX + 2:
    case WM_CTLCOLORMSGBOX + 3:
    case WM_CTLCOLORMSGBOX + 4:
    case WM_CTLCOLORMSGBOX + 5:
    case WM_CTLCOLORSTATIC:
        return (LRESULT)GetStockObject(0);
    }
    return 0;
}

/* STATIC: no input of its own (HTTRANSPARENT unless SS_NOTIFY); the game
   paints it. */
static LRESULT CALLBACK StaticProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    RA2Window *target = Win(window);

    if (message == WM_NCHITTEST && target && !(target->style & SS_NOTIFY))
        return HTTRANSPARENT;
    return DefWindowProcA(window, message, wParam, lParam);
}

/* The controls whose behaviour is not there yet (EDIT, LISTBOX, ...). */
static LRESULT CALLBACK ControlProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    return DefWindowProcA(window, message, wParam, lParam);
}

/* ------------------------------------------------------------------ */
/* BUTTON                                                              */

static void Notify(RA2Window *control, UINT code)
{
    if (control->parent)
        SendMessageA((HWND)control->parent, WM_COMMAND, MAKEWPARAM((WORD)control->id, code), (LPARAM)control);
}

/* An owner-drawn button is drawn by its parent: WM_DRAWITEM with the
   button's state. */
static void DrawItem(RA2Window *control, UINT action)
{
    DRAWITEMSTRUCT item;

    if (control->parent == NULL)
        return;
    memset(&item, 0, sizeof(item));
    item.CtlType = ODT_BUTTON;
    item.CtlID = (UINT)control->id;
    item.itemAction = action;
    if (control->buttonState & BST_PUSHED)
        item.itemState |= ODS_SELECTED;
    if (control->style & WS_DISABLED)
        item.itemState |= ODS_DISABLED;
    if ((HWND)control == gFocus)
        item.itemState |= ODS_FOCUS;
    item.hwndItem = (HWND)control;
    item.hDC = (HDC)1;
    GetClientRect((HWND)control, &item.rcItem);
    SendMessageA((HWND)control->parent, WM_DRAWITEM, (WPARAM)control->id, (LPARAM)&item);
}

static void SetPushed(RA2Window *control, int pushed)
{
    UINT state = pushed ? (control->buttonState | BST_PUSHED) : (control->buttonState & ~BST_PUSHED);

    if (state == control->buttonState)
        return;
    control->buttonState = state;
    if ((control->style & BS_TYPEMASK) == BS_OWNERDRAW)
        DrawItem(control, ODA_SELECT);
    else
        Invalidate(control, NULL, FALSE);
}

static void Clicked(RA2Window *control)
{
    switch (control->style & BS_TYPEMASK) {
    case BS_AUTOCHECKBOX:
        control->buttonState ^= BST_CHECKED;
        Invalidate(control, NULL, FALSE);
        break;
    case BS_AUTO3STATE:
        control->buttonState =
            (control->buttonState & ~3u) | (((control->buttonState & 3u) + 1) % 3);
        Invalidate(control, NULL, FALSE);
        break;
    case BS_AUTORADIOBUTTON:
        if (control->parent) {
            RA2Window *other;
            for (other = control->parent->child; other != NULL; other = other->next) {
                if (other != control && other->wndClass == control->wndClass &&
                    (other->style & BS_TYPEMASK) == BS_AUTORADIOBUTTON && (other->buttonState & BST_CHECKED)) {
                    other->buttonState &= ~BST_CHECKED;
                    Invalidate(other, NULL, FALSE);
                }
            }
        }
        control->buttonState |= BST_CHECKED;
        Invalidate(control, NULL, FALSE);
        break;
    }
    Notify(control, BN_CLICKED);
}

static LRESULT CALLBACK ButtonProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    RA2Window *control = Win(window);
    PAINTSTRUCT paint;
    POINT point;
    RECT client;

    if (control == NULL)
        return 0;
    switch (message) {
    case WM_NCHITTEST:
        return (control->style & BS_TYPEMASK) == BS_GROUPBOX ? HTTRANSPARENT : HTCLIENT;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetCapture(window);
        control->tracking = 1;
        SetPushed(control, 1);
        return 0;
    case WM_MOUSEMOVE:
        if (control->tracking && GetCapture() == window) {
            point.x = (short)LOWORD(lParam);
            point.y = (short)HIWORD(lParam);
            GetClientRect(window, &client);
            SetPushed(control, PtInRect(&client, point));
        }
        return 0;
    case WM_LBUTTONUP:
        if (control->tracking) {
            int inside = (control->buttonState & BST_PUSHED) != 0;
            control->tracking = 0;
            if (GetCapture() == window)
                ReleaseCapture();
            SetPushed(control, 0);
            if (inside)
                Clicked(control);
        }
        return 0;
    case BM_GETCHECK:
        return control->buttonState & 3u;
    case BM_SETCHECK:
        if ((control->buttonState & 3u) != (wParam & 3u)) {
            control->buttonState = (control->buttonState & ~3u) | (wParam & 3u);
            Invalidate(control, NULL, FALSE);
        }
        return 0;
    case BM_GETSTATE:
        return control->buttonState;
    case BM_SETSTATE:
        SetPushed(control, wParam != 0);
        return 0;
    case BM_SETSTYLE:
        control->style = (control->style & ~0xFFFFUL) | (wParam & 0xFFFFUL);
        if (lParam)
            Invalidate(control, NULL, FALSE);
        return 0;
    case BM_CLICK:
        Clicked(control);
        return 0;
    case WM_PAINT:
        BeginPaint(window, &paint);
        if ((control->style & BS_TYPEMASK) == BS_OWNERDRAW)
            DrawItem(control, ODA_DRAWENTIRE);
        EndPaint(window, &paint);
        return 0;
    case WM_ENABLE:
        Invalidate(control, NULL, FALSE);
        return 0;
    }
    return DefWindowProcA(window, message, wParam, lParam);
}

/* ------------------------------------------------------------------ */
/* Creation, destruction, visibility                                  */

static void Link(RA2Window *window, RA2Window *parent)
{
    RA2Window **slot = &parent->child;

    while (*slot)
        slot = &(*slot)->next;
    *slot = window;
    window->next = NULL;
}

static void Unlink(RA2Window *window)
{
    RA2Window **slot;

    if (window->parent == NULL)
        return;
    for (slot = &window->parent->child; *slot; slot = &(*slot)->next) {
        if (*slot == window) {
            *slot = window->next;
            break;
        }
    }
    window->next = NULL;
}

/* The parent's area under a window that disappears or moves. */
static void ExposeParent(RA2Window *window)
{
    if (window->parent && (window->style & WS_VISIBLE))
        AddUpdate(window->parent, &window->rect, TRUE);
}

static HWND Create(DWORD exStyle, LPCSTR className, LPCSTR windowName, DWORD style, int x, int y, int width,
                   int height, HWND parentHandle, HMENU menu, HINSTANCE instance, LPVOID param)
{
    const RA2Class *windowClass = FindClass(className);
    RA2Window *parent = NULL;
    RA2Window *window;
    CREATESTRUCTA create;

    if (windowClass == NULL) {
        RA2Log("win32: CreateWindowEx: unknown class %s", className ? className : "(null)");
        return NULL;
    }
    if (style & WS_CHILD) {
        parent = Win(parentHandle);
        if (parent == NULL) {
            RA2Log("win32: CreateWindowEx(%s): child without parent", className);
            return NULL;
        }
    } else if (gMain) {
        /* One top-level window; any other becomes the main window's
           child at the same screen position. */
        parent = gMain;
    }
    window = (RA2Window *)calloc(1, sizeof(RA2Window));
    if (window == NULL || !Register(window)) {
        free(window);
        return NULL;
    }
    window->magic = RA2_WINDOW_MAGIC;
    window->wndClass = windowClass;
    window->proc = windowClass->proc;
    window->style = style & ~WS_VISIBLE;
    window->exStyle = exStyle;
    window->id = (style & WS_CHILD) ? (LONG)menu : 0;
    window->instance = instance;
    window->parent = parent;
    window->text = Duplicate(windowName);
    if (x == CW_USEDEFAULT)
        x = 0;
    if (y == CW_USEDEFAULT)
        y = 0;
    window->rect.left = x;
    window->rect.top = y;
    window->rect.right = x + width;
    window->rect.bottom = y + height;
    if (parent)
        Link(window, parent);
    else
        gMain = window;

    memset(&create, 0, sizeof(create));
    create.lpCreateParams = param;
    create.hInstance = instance;
    create.hMenu = menu;
    create.hwndParent = parentHandle;
    create.x = x;
    create.y = y;
    create.cx = width;
    create.cy = height;
    create.style = (LONG)style;
    create.lpszName = windowName;
    create.lpszClass = className;
    create.dwExStyle = exStyle;
    if (!window->proc((HWND)window, WM_NCCREATE, 0, (LPARAM)&create) ||
        window->proc((HWND)window, WM_CREATE, 0, (LPARAM)&create) == -1) {
        DestroyWindow((HWND)window);
        return NULL;
    }
    if (parent == NULL)
        RA2Log("win32: window \"%s\" %dx%d style 0x%08x", windowName ? windowName : "", width, height,
               (unsigned)style);
    if (parent == NULL)
        window->style |= style & WS_VISIBLE; /* activation comes with ShowWindow */
    else if (style & WS_VISIBLE)
        ShowWindow((HWND)window, SW_SHOW);
    return (HWND)window;
}

HWND CreateWindowExA(DWORD exStyle, LPCSTR className, LPCSTR windowName, DWORD style, int x, int y, int width,
                     int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID param)
{
    return Create(exStyle, className, windowName, style, x, y, width, height, parent, menu, instance, param);
}

static void Destroy(RA2Window *window)
{
    HWND handle = (HWND)window;

    window->destroying = 1;
    window->proc(handle, WM_DESTROY, 0, 0);
    while (window->child)
        Destroy(window->child);
    window->proc(handle, WM_NCDESTROY, 0, 0);
    KillWindowTimers(handle);
    if (gCapture == handle)
        gCapture = NULL;
    if (gFocus == handle)
        gFocus = NULL;
    Unlink(window);
    if (window == gMain)
        gMain = NULL;
    Unregister(window);
    window->magic = 0;
    free(window->text);
    free(window);
}

BOOL DestroyWindow(HWND window)
{
    RA2Window *target = Win(window);

    if (target == NULL || target->destroying)
        return FALSE;
    ExposeParent(target);
    Destroy(target);
    return TRUE;
}

BOOL ShowWindow(HWND window, int command)
{
    RA2Window *target = Win(window);
    int was;

    if (target == NULL)
        return FALSE;
    was = (target->style & WS_VISIBLE) != 0;
    if (target == gMain) {
        /* WM_ACTIVATEAPP (TRUE) on the first ShowWindow, as when Windows
           shows a new foreground window: game.exe's procedure ignores
           activation of a window other than MainWindow, which is only set
           once CreateWindowEx returns. */
        if (command != SW_HIDE)
            target->style |= WS_VISIBLE;
        if (!target->active && command != SW_HIDE) {
            target->active = 1;
            target->proc(window, WM_ACTIVATEAPP, TRUE, 0);
        }
        return was;
    }
    if (command == SW_HIDE) {
        if (was) {
            target->proc(window, WM_SHOWWINDOW, FALSE, 0);
            ExposeParent(target);
            target->style &= ~WS_VISIBLE;
        }
    } else if (!was) {
        target->proc(window, WM_SHOWWINDOW, TRUE, 0);
        target->style |= WS_VISIBLE;
        Invalidate(target, NULL, TRUE);
    }
    return was;
}

BOOL MoveWindow(HWND window, int x, int y, int width, int height, BOOL repaint)
{
    RA2Window *target = Win(window);

    if (target == NULL)
        return FALSE;
    if (repaint)
        ExposeParent(target);
    target->rect.left = x;
    target->rect.top = y;
    target->rect.right = x + width;
    target->rect.bottom = y + height;
    if (repaint && (target->style & WS_VISIBLE))
        Invalidate(target, NULL, TRUE);
    return TRUE;
}

BOOL SetWindowPos(HWND window, HWND after, int x, int y, int width, int height, UINT flags)
{
    RA2Window *target = Win(window);
    int w, h;

    if (target == NULL)
        return FALSE;
    if (!(flags & SWP_NOZORDER) && target->parent) {
        RA2Window *parent = target->parent;
        Unlink(target);
        if (after == HWND_TOP || Win(after) == NULL) {
            target->next = parent->child;
            parent->child = target;
        } else if (after == HWND_BOTTOM) {
            Link(target, parent);
        } else {
            RA2Window *previous = Win(after);
            target->next = previous->next;
            previous->next = target;
        }
    }
    if (flags & SWP_NOMOVE) {
        x = target->rect.left;
        y = target->rect.top;
    }
    w = (flags & SWP_NOSIZE) ? target->rect.right - target->rect.left : width;
    h = (flags & SWP_NOSIZE) ? target->rect.bottom - target->rect.top : height;
    MoveWindow(window, x, y, w, h, !(flags & SWP_NOREDRAW));
    if (flags & SWP_SHOWWINDOW)
        ShowWindow(window, SW_SHOW);
    else if (flags & SWP_HIDEWINDOW)
        ShowWindow(window, SW_HIDE);
    return TRUE;
}

BOOL EnableWindow(HWND window, BOOL enable)
{
    RA2Window *target = Win(window);
    int wasDisabled;

    if (target == NULL)
        return FALSE;
    wasDisabled = (target->style & WS_DISABLED) != 0;
    if (enable && wasDisabled) {
        target->style &= ~WS_DISABLED;
        target->proc(window, WM_ENABLE, TRUE, 0);
    } else if (!enable && !wasDisabled) {
        target->style |= WS_DISABLED;
        if (gCapture == window)
            gCapture = NULL;
        target->proc(window, WM_ENABLE, FALSE, 0);
    }
    return wasDisabled;
}

BOOL IsWindow(HWND window)
{
    return Win(window) != NULL;
}

BOOL IsWindowVisible(HWND window)
{
    RA2Window *target = Win(window);

    return target != NULL && (target->style & WS_VISIBLE) && Visible(target);
}

BOOL IsWindowEnabled(HWND window)
{
    RA2Window *target = Win(window);

    return target != NULL && !(target->style & WS_DISABLED);
}

BOOL IsChild(HWND parent, HWND window)
{
    RA2Window *target = Win(window);

    for (target = target ? target->parent : NULL; target != NULL; target = target->parent) {
        if ((HWND)target == parent)
            return TRUE;
    }
    return FALSE;
}

HWND GetParent(HWND window)
{
    RA2Window *target = Win(window);

    if (target == NULL || target->parent == NULL)
        return NULL;
    return (HWND)target->parent;
}

HWND GetWindow(HWND window, UINT command)
{
    RA2Window *target = Win(window);
    RA2Window *walk;

    if (target == NULL)
        return NULL;
    switch (command) {
    case GW_CHILD:
        return (HWND)target->child;
    case GW_HWNDNEXT:
        return (HWND)target->next;
    case GW_HWNDFIRST:
        return target->parent ? (HWND)target->parent->child : window;
    case GW_HWNDLAST:
        for (walk = target; walk->next; walk = walk->next) {
        }
        return (HWND)walk;
    case GW_HWNDPREV:
        if (target->parent == NULL || target->parent->child == target)
            return NULL;
        for (walk = target->parent->child; walk->next != target; walk = walk->next) {
        }
        return (HWND)walk;
    case GW_OWNER:
        return NULL;
    }
    return NULL;
}

/* All descendants, parent before children, as EnumChildWindows walks
   them; the list is taken first, so the callback may create or destroy
   windows. */
static int Collect(RA2Window *window, HWND *list, int count, int max)
{
    RA2Window *child;

    for (child = window->child; child != NULL && count < max; child = child->next) {
        list[count++] = (HWND)child;
        count = Collect(child, list, count, max);
    }
    return count;
}

BOOL EnumChildWindows(HWND parent, WNDENUMPROC proc, LPARAM lParam)
{
    RA2Window *target = parent ? Win(parent) : gMain;
    HWND list[RA2_MAX_WINDOWS];
    int count, index;

    if (target == NULL || proc == NULL)
        return FALSE;
    count = Collect(target, list, 0, RA2_MAX_WINDOWS);
    for (index = 0; index < count; ++index) {
        if (Win(list[index]) && !proc(list[index], lParam))
            return FALSE;
    }
    return TRUE;
}

LONG GetWindowLongA(HWND window, int index)
{
    RA2Window *target = Win(window);

    if (target == NULL)
        return 0;
    switch (index) {
    case GWL_WNDPROC:
        return (LONG)target->proc;
    case GWL_HINSTANCE:
        return (LONG)target->instance;
    case GWL_HWNDPARENT:
        return (LONG)target->parent;
    case GWL_ID:
        return target->id;
    case GWL_STYLE:
        return (LONG)target->style;
    case GWL_EXSTYLE:
        return (LONG)target->exStyle;
    case GWL_USERDATA:
        return target->userData;
    }
    if (target->isDialog) {
        switch (index) {
        case DWL_MSGRESULT:
            return target->msgResult;
        case DWL_DLGPROC:
            return (LONG)target->dialogProc;
        case DWL_USER:
            return target->user;
        }
    } else if (index == DWL_MSGRESULT || index == DWL_DLGPROC || index == DWL_USER) {
        /* The extra bytes of a window without them read as 0; the game
           tests every control for a dialog procedure this way
           (0x005EE460, on each paint). */
        return 0;
    }
    RA2Log("win32: GetWindowLong index %d", index);
    return 0;
}

LONG SetWindowLongA(HWND window, int index, LONG value)
{
    RA2Window *target = Win(window);
    LONG old = GetWindowLongA(window, index);

    if (target == NULL)
        return 0;
    switch (index) {
    case GWL_WNDPROC:
        target->proc = (WNDPROC)value;
        return old;
    case GWL_ID:
        target->id = value;
        return old;
    case GWL_STYLE:
        target->style = (DWORD)value;
        return old;
    case GWL_EXSTYLE:
        target->exStyle = (DWORD)value;
        return old;
    case GWL_USERDATA:
        target->userData = value;
        return old;
    }
    if (target->isDialog) {
        switch (index) {
        case DWL_MSGRESULT:
            target->msgResult = value;
            return old;
        case DWL_DLGPROC:
            target->dialogProc = (DLGPROC)value;
            return old;
        case DWL_USER:
            target->user = value;
            return old;
        }
    }
    RA2Log("win32: SetWindowLong index %d ignored", index);
    return 0;
}

int GetWindowTextA(HWND window, LPSTR text, int size)
{
    return (int)SendMessageA(window, WM_GETTEXT, (WPARAM)size, (LPARAM)text);
}

int GetWindowTextLengthA(HWND window)
{
    return (int)SendMessageA(window, WM_GETTEXTLENGTH, 0, 0);
}

BOOL SetWindowTextA(HWND window, LPCSTR text)
{
    return (BOOL)SendMessageA(window, WM_SETTEXT, 0, (LPARAM)text);
}

/* ------------------------------------------------------------------ */
/* Focus, capture, activation                                          */

HWND SetFocus(HWND window)
{
    HWND previous = gFocus;

    if (window != NULL && Win(window) == NULL)
        return NULL;
    if (window == previous)
        return previous;
    gFocus = window;
    if (previous && Win(previous))
        SendMessageA(previous, WM_KILLFOCUS, (WPARAM)window, 0);
    if (window)
        SendMessageA(window, WM_SETFOCUS, (WPARAM)previous, 0);
    return previous;
}

HWND GetFocus(void)
{
    return gFocus ? gFocus : RA2MainWindow();
}

HWND GetActiveWindow(void)
{
    return RA2MainWindow();
}

BOOL SetForegroundWindow(HWND window)
{
    (void)window;
    return TRUE;
}

HWND FindWindowA(LPCSTR className, LPCSTR windowName)
{
    (void)windowName;
    if (className && gMain && FindClass(className) == gMain->wndClass)
        return (HWND)gMain;
    return NULL;
}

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

HWND GetCapture(void)
{
    return gCapture;
}

/* ------------------------------------------------------------------ */
/* Hit-testing                                                         */

/* The deepest visible, enabled window at a screen point, asking each
   candidate with WM_NCHITTEST; HTTRANSPARENT passes the point on to the
   windows below (later siblings, then the parent). */
static RA2Window *HitTest(RA2Window *window, POINT screen, LONG originX, LONG originY)
{
    RA2Window *child, *found;
    POINT local;
    LRESULT hit;

    local.x = screen.x - originX;
    local.y = screen.y - originY;
    for (child = window->child; child != NULL; child = child->next) {
        if (!(child->style & WS_VISIBLE) || !PtInRect(&child->rect, local))
            continue;
        if (child->style & WS_DISABLED)
            continue;
        found = HitTest(child, screen, originX + child->rect.left, originY + child->rect.top);
        if (found)
            return found;
    }
    hit = SendMessageA((HWND)window, WM_NCHITTEST, 0, MAKELPARAM((short)screen.x, (short)screen.y));
    return hit == HTTRANSPARENT ? NULL : window;
}

HWND WindowFromPoint(POINT point)
{
    RA2Window *found;

    if (gMain == NULL)
        return NULL;
    found = HitTest(gMain, point, gMain->rect.left, gMain->rect.top);
    return (HWND)(found ? found : gMain);
}

HWND ChildWindowFromPointEx(HWND parent, POINT point, UINT flags)
{
    RA2Window *target = Win(parent);
    RA2Window *child;
    RECT client;

    if (target == NULL)
        return NULL;
    GetClientRect(parent, &client);
    if (!PtInRect(&client, point))
        return NULL;
    for (child = target->child; child != NULL; child = child->next) {
        if (!PtInRect(&child->rect, point))
            continue;
        if ((flags & CWP_SKIPINVISIBLE) && !(child->style & WS_VISIBLE))
            continue;
        if ((flags & CWP_SKIPDISABLED) && (child->style & WS_DISABLED))
            continue;
        if ((flags & CWP_SKIPTRANSPARENT) && (child->exStyle & WS_EX_TRANSPARENT))
            continue;
        return (HWND)child;
    }
    return parent;
}

HWND RA2MouseTarget(POINT point)
{
    if (gCapture && Win(gCapture))
        return gCapture;
    return WindowFromPoint(point);
}

/* ------------------------------------------------------------------ */
/* Resources: RA2Resources.dat (tools/make_resources.py)               */

typedef struct {
    WORD type;
    WORD id;
    DWORD size;
    BYTE *data;
} RA2Resource;

static RA2Resource *gResources;
static int gResourceCount;
static int gResourcesLoaded;

static DWORD ReadLE32(const BYTE *p)
{
    return (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24);
}

static WORD ReadLE16(const BYTE *p)
{
    return (WORD)(p[0] | (p[1] << 8));
}

/* "R2RS", u32 version 1, u32 count, then per resource u16 type, u16 id,
   u32 offset, u32 size (little-endian), then the data. */
static void LoadResources(void)
{
    HANDLE file;
    DWORD size, got;
    BYTE *all;
    int index;

    if (gResourcesLoaded)
        return;
    gResourcesLoaded = 1;
    file = CreateFileA("RA2Resources.dat", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        RA2LogAlways("win32: RA2Resources.dat missing (tools/make_resources.py)");
        return;
    }
    size = GetFileSize(file, NULL);
    all = (BYTE *)malloc(size);
    if (all == NULL || !ReadFile(file, all, size, &got, NULL) || got != size || size < 12 ||
        memcmp(all, "R2RS", 4) != 0 || ReadLE32(all + 4) != 1) {
        RA2LogAlways("win32: RA2Resources.dat unreadable");
        free(all);
        CloseHandle(file);
        return;
    }
    CloseHandle(file);
    gResourceCount = (int)ReadLE32(all + 8);
    gResources = (RA2Resource *)calloc((size_t)gResourceCount, sizeof(RA2Resource));
    if (gResources == NULL || 12 + (DWORD)gResourceCount * 12 > size) {
        gResourceCount = 0;
        return;
    }
    for (index = 0; index < gResourceCount; ++index) {
        const BYTE *entry = all + 12 + index * 12;
        DWORD offset = ReadLE32(entry + 4);
        gResources[index].type = ReadLE16(entry);
        gResources[index].id = ReadLE16(entry + 2);
        gResources[index].size = ReadLE32(entry + 8);
        gResources[index].data = (offset + gResources[index].size <= size) ? all + offset : NULL;
    }
    RA2Log("win32: %d resources from RA2Resources.dat", gResourceCount);
}

HRSRC FindResourceA(HMODULE module, LPCSTR name, LPCSTR type)
{
    DWORD id = (DWORD)name, kind = (DWORD)type;
    int index;

    (void)module;
    if (id > 0xFFFF || kind > 0xFFFF) {
        RA2Log("win32: FindResource by name not supported");
        return NULL;
    }
    LoadResources();
    for (index = 0; index < gResourceCount; ++index) {
        if (gResources[index].type == kind && gResources[index].id == id && gResources[index].data)
            return (HRSRC)&gResources[index];
    }
    RA2Log("win32: resource %u of type %u not found", (unsigned)id, (unsigned)kind);
    return NULL;
}

HGLOBAL LoadResource(HMODULE module, HRSRC resource)
{
    (void)module;
    return resource ? (HGLOBAL)((RA2Resource *)resource)->data : NULL;
}

LPVOID LockResource(HGLOBAL data)
{
    return data;
}

DWORD SizeofResource(HMODULE module, HRSRC resource)
{
    (void)module;
    return resource ? ((RA2Resource *)resource)->size : 0;
}

BOOL FreeResource(HGLOBAL data)
{
    (void)data;
    return FALSE;
}

/* ------------------------------------------------------------------ */
/* Dialogs                                                             */

/* Dialog base units of "MS Sans Serif" 8 at 96 dpi on Windows: 6x13
   pixels per 4x8 dialog units. game.exe's ScaleControls (0x00735BC0)
   measures its reference dialog 0xC6 (200x100 units) and scales to
   300x163 pixels, so these units make it the identity. */
#define RA2_DLU_X 6
#define RA2_DLU_Y 13

static int MulDivRound(int value, int multiply, int divide)
{
    int product = value * multiply;
    return product >= 0 ? (product + divide / 2) / divide : -((-product + divide / 2) / divide);
}

/* A string or ordinal field of a template (sz_Or_Ord), WORD aligned. */
static const BYTE *ReadField(const BYTE *p, char *text, size_t size, WORD *ordinal)
{
    size_t length = 0;
    WORD c;

    if (ordinal)
        *ordinal = 0;
    if (text && size)
        text[0] = 0;
    c = ReadLE16(p);
    if (c == 0xFFFF) {
        if (ordinal)
            *ordinal = ReadLE16(p + 2);
        return p + 4;
    }
    while ((c = ReadLE16(p)) != 0) {
        p += 2;
        if (text && length + 1 < size)
            text[length++] = (char)(c < 0x100 ? c : '?');
    }
    if (text && size)
        text[length] = 0;
    return p + 2;
}

static const BYTE *AlignDword(const BYTE *base, const BYTE *p)
{
    size_t offset = (size_t)(p - base);
    return base + ((offset + 3) & ~(size_t)3);
}

static LPCSTR ControlClass(WORD ordinal, LPCSTR name)
{
    switch (ordinal) {
    case 0x80: return "Button";
    case 0x81: return "Edit";
    case 0x82: return "Static";
    case 0x83: return "ListBox";
    case 0x84: return "ScrollBar";
    case 0x85: return "ComboBox";
    }
    return name;
}

static HWND CreateDialogFromTemplate(HINSTANCE instance, const void *dialogTemplate, HWND parent, DLGPROC proc,
                                     LPARAM initParam)
{
    const BYTE *base = (const BYTE *)dialogTemplate;
    const BYTE *p;
    int extended, count, index;
    DWORD style, exStyle;
    int x, y, cx, cy;
    char className[64], caption[256], font[64];
    WORD classOrdinal, menuOrdinal;
    RA2Window *dialog;
    HWND handle, focus = NULL;

    if (base == NULL)
        return NULL;
    extended = ReadLE16(base) == 1 && ReadLE16(base + 2) == 0xFFFF;
    if (extended) {
        exStyle = ReadLE32(base + 8);
        style = ReadLE32(base + 12);
        count = ReadLE16(base + 16);
        x = (short)ReadLE16(base + 18);
        y = (short)ReadLE16(base + 20);
        cx = (short)ReadLE16(base + 22);
        cy = (short)ReadLE16(base + 24);
        p = base + 26;
    } else {
        style = ReadLE32(base);
        exStyle = ReadLE32(base + 4);
        count = ReadLE16(base + 8);
        x = (short)ReadLE16(base + 10);
        y = (short)ReadLE16(base + 12);
        cx = (short)ReadLE16(base + 14);
        cy = (short)ReadLE16(base + 16);
        p = base + 18;
    }
    p = ReadField(p, NULL, 0, &menuOrdinal);
    p = ReadField(p, className, sizeof(className), &classOrdinal);
    p = ReadField(p, caption, sizeof(caption), NULL);
    if (style & DS_SETFONT) {
        p += extended ? 6 : 2; /* point size (+ weight, italic, charset) */
        p = ReadField(p, font, sizeof(font), NULL);
        if (strcmp(font, "MS Sans Serif") != 0)
            RA2Log("win32: dialog font \"%s\" measured as MS Sans Serif 8", font);
    }

    handle = Create(exStyle, "#32770", caption, style & ~WS_VISIBLE, MulDivRound(x, RA2_DLU_X, 4),
                    MulDivRound(y, RA2_DLU_Y, 8), MulDivRound(cx, RA2_DLU_X, 4), MulDivRound(cy, RA2_DLU_Y, 8),
                    parent, NULL, instance, NULL);
    dialog = Win(handle);
    if (dialog == NULL)
        return NULL;
    dialog->isDialog = 1;
    dialog->dialogProc = proc;

    for (index = 0; index < count; ++index) {
        DWORD cstyle, cexStyle, cid;
        int px, py, pcx, pcy;
        WORD ordinal, extra;
        char text[256];
        LPCSTR controlClass;
        HWND control;

        p = AlignDword(base, p);
        if (extended) {
            cexStyle = ReadLE32(p + 4);
            cstyle = ReadLE32(p + 8);
            px = (short)ReadLE16(p + 12);
            py = (short)ReadLE16(p + 14);
            pcx = (short)ReadLE16(p + 16);
            pcy = (short)ReadLE16(p + 18);
            cid = ReadLE32(p + 20);
            p += 24;
        } else {
            cstyle = ReadLE32(p);
            cexStyle = ReadLE32(p + 4);
            px = (short)ReadLE16(p + 8);
            py = (short)ReadLE16(p + 10);
            pcx = (short)ReadLE16(p + 12);
            pcy = (short)ReadLE16(p + 14);
            cid = ReadLE16(p + 16);
            p += 18;
        }
        p = ReadField(p, className, sizeof(className), &ordinal);
        controlClass = ControlClass(ordinal, className);
        p = ReadField(p, text, sizeof(text), NULL);
        extra = ReadLE16(p);
        p += 2 + extra;
        control = Create(cexStyle, controlClass, text, cstyle | WS_CHILD, MulDivRound(px, RA2_DLU_X, 4),
                         MulDivRound(py, RA2_DLU_Y, 8), MulDivRound(pcx, RA2_DLU_X, 4),
                         MulDivRound(pcy, RA2_DLU_Y, 8), handle, (HMENU)cid, instance, NULL);
        if (control == NULL)
            RA2Log("win32: dialog control %u (%s) not created", (unsigned)cid, controlClass ? controlClass : "?");
        else if (focus == NULL && (cstyle & WS_TABSTOP) && !(cstyle & WS_DISABLED))
            focus = control;
    }

    if (SendMessageA(handle, WM_INITDIALOG, (WPARAM)focus, initParam) && focus && Win(focus))
        SetFocus(focus);
    if (Win(handle) && (style & WS_VISIBLE))
        ShowWindow(handle, SW_SHOW);
    return Win(handle) ? handle : NULL;
}

HWND CreateDialogIndirectParamA(HINSTANCE instance, const void *dialogTemplate, HWND parent, DLGPROC proc,
                                LPARAM initParam)
{
    return CreateDialogFromTemplate(instance, dialogTemplate, parent, proc, initParam);
}

HWND CreateDialogParamA(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM initParam)
{
    HRSRC resource = FindResourceA((HMODULE)instance, name, RT_DIALOG);

    if (resource == NULL)
        return NULL;
    return CreateDialogFromTemplate(instance, LockResource(LoadResource((HMODULE)instance, resource)), parent,
                                    proc, initParam);
}

/* Modal: the owner is disabled and a message loop runs until EndDialog. */
int DialogBoxIndirectParamA(HINSTANCE instance, const void *dialogTemplate, HWND parent, DLGPROC proc,
                            LPARAM initParam)
{
    HWND dialog = CreateDialogFromTemplate(instance, dialogTemplate, parent, proc, initParam);
    RA2Window *target;
    MSG message;
    int result;

    if (dialog == NULL)
        return -1;
    target = Win(dialog);
    ShowWindow(dialog, SW_SHOW);
    while (Win(dialog) && !target->ended) {
        if (!GetMessageA(&message, NULL, 0, 0)) {
            PostQuitMessage((int)message.wParam);
            break;
        }
        if (!IsDialogMessageA(dialog, &message)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
    }
    result = Win(dialog) ? target->endResult : 0;
    if (Win(dialog))
        DestroyWindow(dialog);
    return result;
}

int DialogBoxParamA(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM initParam)
{
    HRSRC resource = FindResourceA((HMODULE)instance, name, RT_DIALOG);

    if (resource == NULL)
        return -1;
    return DialogBoxIndirectParamA(instance, LockResource(LoadResource((HMODULE)instance, resource)), parent, proc,
                                   initParam);
}

BOOL EndDialog(HWND dialog, int result)
{
    RA2Window *target = Win(dialog);

    if (target == NULL || !target->isDialog)
        return FALSE;
    target->ended = 1;
    target->endResult = result;
    return TRUE;
}

/* The dialog class procedure: the dialog procedure first; a TRUE answer
   returns DWL_MSGRESULT, or the procedure's own value for the messages
   that return one directly. */
LRESULT DefDlgProcA(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam)
{
    RA2Window *target = Win(dialog);
    BOOL handled = FALSE;

    if (target == NULL)
        return 0;
    if (target->dialogProc) {
        target->msgResult = 0;
        handled = target->dialogProc(dialog, message, wParam, lParam);
    }
    if (handled) {
        switch (message) {
        case WM_INITDIALOG:
        case WM_CTLCOLORMSGBOX:
        case WM_CTLCOLORMSGBOX + 1:
        case WM_CTLCOLORMSGBOX + 2:
        case WM_CTLCOLORMSGBOX + 3:
        case WM_CTLCOLORMSGBOX + 4:
        case WM_CTLCOLORMSGBOX + 5:
        case WM_CTLCOLORSTATIC:
            return handled;
        }
        return Win(dialog) ? target->msgResult : 0;
    }
    switch (message) {
    case WM_INITDIALOG:
        return TRUE;
    case WM_CLOSE:
        PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
        return 0;
    case WM_CTLCOLORMSGBOX:
    case WM_CTLCOLORMSGBOX + 1:
    case WM_CTLCOLORMSGBOX + 2:
    case WM_CTLCOLORMSGBOX + 3:
    case WM_CTLCOLORMSGBOX + 4:
    case WM_CTLCOLORMSGBOX + 5:
    case WM_CTLCOLORSTATIC:
        return 0;
    }
    return DefWindowProcA(dialog, message, wParam, lParam);
}

/* Keyboard navigation inside dialogs is not there yet: the message is
   left to the caller's TranslateMessage/DispatchMessage, which delivers
   it the same way. */
BOOL IsDialogMessageA(HWND dialog, LPMSG message)
{
    (void)dialog;
    (void)message;
    return FALSE;
}

HWND GetDlgItem(HWND dialog, int id)
{
    RA2Window *target = Win(dialog);
    RA2Window *child;

    if (target == NULL)
        return NULL;
    for (child = target->child; child != NULL; child = child->next) {
        if (child->id == id)
            return (HWND)child;
    }
    return NULL;
}

int GetDlgCtrlID(HWND window)
{
    RA2Window *target = Win(window);

    return target ? (int)target->id : 0;
}

LRESULT SendDlgItemMessageA(HWND dialog, int id, UINT message, WPARAM wParam, LPARAM lParam)
{
    HWND control = GetDlgItem(dialog, id);

    return control ? SendMessageA(control, message, wParam, lParam) : 0;
}

BOOL SetDlgItemTextA(HWND dialog, int id, LPCSTR text)
{
    HWND control = GetDlgItem(dialog, id);

    return control ? SetWindowTextA(control, text) : FALSE;
}

UINT GetDlgItemTextA(HWND dialog, int id, LPSTR text, int size)
{
    HWND control = GetDlgItem(dialog, id);

    if (control == NULL) {
        if (text && size > 0)
            text[0] = 0;
        return 0;
    }
    return (UINT)GetWindowTextA(control, text, size);
}

BOOL CheckDlgButton(HWND dialog, int id, UINT check)
{
    return SendDlgItemMessageA(dialog, id, BM_SETCHECK, check, 0) == 0;
}

UINT IsDlgButtonChecked(HWND dialog, int id)
{
    return (UINT)SendDlgItemMessageA(dialog, id, BM_GETCHECK, 0, 0);
}

/* The next or previous control with WS_TABSTOP, wrapping around. */
HWND GetNextDlgTabItem(HWND dialog, HWND control, BOOL previous)
{
    RA2Window *target = Win(dialog);
    HWND list[RA2_MAX_WINDOWS];
    int count = 0, start = -1, step, tries;
    RA2Window *child;

    if (target == NULL)
        return NULL;
    for (child = target->child; child != NULL && count < RA2_MAX_WINDOWS; child = child->next) {
        if ((HWND)child == control)
            start = count;
        list[count++] = (HWND)child;
    }
    if (count == 0)
        return NULL;
    step = previous ? count - 1 : 1;
    if (start < 0)
        start = previous ? 0 : count - 1;
    for (tries = 0; tries < count; ++tries) {
        RA2Window *candidate;
        start = (start + step) % count;
        candidate = Win(list[start]);
        if (candidate && (candidate->style & WS_TABSTOP) && (candidate->style & WS_VISIBLE) &&
            !(candidate->style & WS_DISABLED))
            return list[start];
    }
    return control;
}
