/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the shell on SDL2 (sdl2macos9), the only file that uses SDL.
 * It opens the window, turns SDL events into the window messages Windows
 * would have queued for the game's window (WM_KEYDOWN/UP with the Windows
 * virtual-key codes and lParam layout, mouse messages in game
 * coordinates), presents the DirectDraw primary surface, and calls the
 * game's WinMain. Taken over from Siedler 4 PPC (itself from JA2 PPC's
 * sgp_sdl.c).
 *
 * Display (docs/plan.md "Display modes"): the game keeps its own mode
 * (640x480, 800x600 or more, ra2.ini ScreenWidth/ScreenHeight; 800x600
 * until the game sets one); the present step converts RGB565 to the
 * screen's RGB555 where needed and scales or centers the picture.
 * options.cfg display_scale=fill (full screen, scaled with the aspect
 * kept, nearest neighbour), center (full screen, 1:1 with a black border)
 * or window (a window of the game's size). display_mode=switch switches
 * the Mac display to the game's mode (thousands of colors) with the
 * Display Manager instead, at start and whenever the game sets another
 * mode, so nothing is scaled in software (an LCD stretches the picture
 * itself) and the picture goes to the screen with one CopyBits; the old
 * mode is restored on exit. Without a matching mode display_scale applies.
 *
 * The game draws its own mouse pointer into its surfaces (WWMouseClass),
 * so the shell hides the system arrow and draws none (Siedler 4's
 * software Windows cursor is not needed).
 *
 * Test hooks: options.cfg autotest=<script> runs a script
 * (ra2_autotest.c) from the event pump; profile builds (RA2_PROFILE)
 * end a profiler frame at every picture shown, profile_frames=N quits
 * after N frames and profile_label=<tag> names the run in RA2PROF.csv.
 * command_line=<switches> is what the game's command line parser sees. */

#include <SDL.h>
#include <stdarg.h>
/* Toolbox headers before win32.h (ShowWindow etc. clash). */
#ifdef macintosh
#include <CodeFragments.h>
#include <Devices.h> /* PBWriteAsync (perf, Phase 5) */
#include <Displays.h>
#include <Events.h>
#include <Files.h>
#include <LowMem.h>
#include <MachineExceptions.h> /* CrashHandler: restore the display */
#include <Menus.h>
#include <Processes.h>
#include <Quickdraw.h>
#include <Windows.h> /* RedrawScreen: the desktop after the mode restore */
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "fps.h"
#include "ra2_autotest.h"
#include "colorcheck.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

static SDL_Window *gSdlWindow;

/* The game's screen and where it lands in the window. */
static int gGameWidth = 800, gGameHeight = 600; /* until the game sets its mode */
static int gOutX, gOutY, gOutWidth, gOutHeight;
enum { SCALE_FILL, SCALE_CENTER, SCALE_WINDOW };
static int gScaleMode = SCALE_FILL;
/* Nearest-neighbour maps: window column/row -> game column/row. */
static unsigned short *gColumnMap, *gRowMap;

/* options.cfg display_mode=switch (see the top). */
static int gSwitchDisplay;
/* options.cfg color_check=0: no start-up question about millions of colors;
   no_thousands: the question for a driver without thousands (colorcheck.h). */
static int gColorCheck = 1;
/* options.cfg restore_display=1 (or WxH): only put back the desktop mode a crashed
   run left switched (RA2Display.saved), then quit (tools/machw.py). */
static int gRestoreDisplayOnly;
/* restore_display=WxH: without the file, switch to that size (the
   PowerBook's 1024x768) when the screen is still at a game size. */
static unsigned long gRestoreWidth, gRestoreHeight;
static int gGfxBench;               /* options.cfg gfx_bench=1: Phase 8 graphics benchmarks */
void RA2GfxBench(int width, int height); /* ra2_gfxbench.c */
extern int RA2RenderDirtyOption;         /* WWLib/Dirtyrec.cpp: options.cfg render_dirty */

/* Direct presentation (Mac): when the display shows the game's mode
   unscaled in the game's pixel format, the changed rectangles of the front
   buffer go straight to the screen, skipping SDL's window buffer (one
   transfer per picture instead of two; Siedler 4 PPC findings "Present cost").
   options.cfg direct_present=copybits (default: one CopyBits from a
   PixMap over the front buffer; the ATI driver accelerates it), fpu
   (64-bit FPU moves into screen memory), 0 (off: through SDL). */
enum { DIRECT_OFF, DIRECT_COPYBITS, DIRECT_FPU };
static int gDirectAllowed = DIRECT_COPYBITS;
static unsigned char *gDirectBase;  /* screen memory, NULL when off */
static long gDirectRowBytes;
#ifdef macintosh
static CGrafPtr gScreenPort;        /* DIRECT_COPYBITS destination */
#endif

/* options.cfg test settings. */
static char gAutotestScript[32];
static int gRecordInput; /* options.cfg record_input=1 */
static unsigned long gProfileFrames;
static char gProfileLabel[32] = "run";
/* Set once the autotest or profiler wants to quit; the game gets WM_CLOSE,
   and the shell exits by itself if it is still running (the movie loop
   reads no messages) after QUIT_GRACE_MS. */
#define QUIT_GRACE_MS 5000
static Uint32 gQuitRequested;

/* ------------------------------------------------------------------ */
/* Log                                                                 */

/* perf (Phase 5): the log used to open, append and close the file for
   every line so that it survived a crash. On Mac OS 9 that is a catalog
   lookup plus a close that writes the catalog back, ~4 ms per line on the
   PowerBook, and the simulation logs every shot, bale and order in debug
   builds (5 of the 6 ms "logic" per frame in phase5-economy). Now the
   lines collect in memory and are written in one piece: in the game's
   idle wait (Sleep calls RA2LogIdle) at most every LOG_IDLE_FLUSH_MS,
   when the buffer is full, at the latest LOG_MAX_AGE_MS after the oldest
   pending line, and at shutdown (also atexit). On the Mac the file stays
   open and each piece goes out with PBWriteAsync from a second buffer: a
   write that reaches a disk that has spun down took 400 ms in the frame.
   options.cfg log_flush=line brings back the old per-line open/close
   (hunting a crash or freeze: the last lines are then on disk). The
   autotest sees every line at once (RA2AutotestLogLine), as before. */
#define LOG_BUFFER_SIZE 16384
#define LOG_IDLE_FLUSH_MS 1000
#define LOG_MAX_AGE_MS 5000
#define LOG_NAME "RA2PPC-Debug.log"
static char gLogBuffer[LOG_BUFFER_SIZE];
static size_t gLogUsed;
static Uint32 gLogFlushedAt;
static Uint32 gLogPendingSince;
static int gLogPerLine; /* options.cfg log_flush=line */
#ifdef macintosh
static char gLogWriting[LOG_BUFFER_SIZE]; /* the piece being written */
static ParamBlockRec gLogBlock;
static short gLogRefNum;
static int gLogOpen; /* 1 open, -1 failed (stdio instead) */

static int Log_Writing(void)
{
    return gLogOpen > 0 && gLogBlock.ioParam.ioResult > 0;
}

static void Log_Wait(void)
{
    while (Log_Writing()) {
        /* the last piece is still being written */
    }
}

static void Log_Open(void)
{
    Str255 name;
    FSSpec spec;
    FILE *file;

    name[0] = (unsigned char)strlen(LOG_NAME);
    memcpy(name + 1, LOG_NAME, name[0]);

    /* fopen creates the file as the per-line log did (type and creator). */
    file = fopen(LOG_NAME, "a");
    if (file != NULL)
        fclose(file);
    gLogOpen = -1;
    if (FSMakeFSSpec(0, 0, name, &spec) == noErr && FSpOpenDF(&spec, fsWrPerm, &gLogRefNum) == noErr)
        gLogOpen = 1;
}
#else
static FILE *gLogFile;
#endif

/* `wait`: also when the last piece is still being written (buffer full,
   shutdown); else the lines stay until the next flush. */
static void FlushLog(int wait)
{
    if (gLogUsed == 0)
        return;
    RA2_PROF_BEGIN(RA2_PROF_LOG);
#ifdef macintosh
    if (gLogOpen == 0)
        Log_Open();
    if (gLogOpen > 0) {
        if (Log_Writing() && !wait) {
            RA2_PROF_END(RA2_PROF_LOG);
            return;
        }
        Log_Wait();
        memcpy(gLogWriting, gLogBuffer, gLogUsed);
        memset(&gLogBlock, 0, sizeof(gLogBlock));
        gLogBlock.ioParam.ioRefNum = gLogRefNum;
        gLogBlock.ioParam.ioBuffer = gLogWriting;
        gLogBlock.ioParam.ioReqCount = (long)gLogUsed;
        gLogBlock.ioParam.ioPosMode = fsFromLEOF;
        gLogBlock.ioParam.ioPosOffset = 0;
        PBWriteAsync(&gLogBlock);
    } else {
        FILE *file = fopen(LOG_NAME, "a");
        if (file != NULL) {
            fwrite(gLogBuffer, 1, gLogUsed, file);
            fclose(file);
        }
    }
#else
    (void)wait;
    if (gLogFile == NULL)
        gLogFile = fopen(LOG_NAME, "a");
    if (gLogFile != NULL) {
        fwrite(gLogBuffer, 1, gLogUsed, gLogFile);
        fflush(gLogFile);
    }
#endif
    gLogUsed = 0;
    gLogFlushedAt = SDL_GetTicks();
    RA2_PROF_END(RA2_PROF_LOG);
}

static void CloseLog(void)
{
    FlushLog(1);
#ifdef macintosh
    if (gLogOpen > 0) {
        Log_Wait();
        FSClose(gLogRefNum);
    }
    gLogOpen = 0;
#else
    if (gLogFile != NULL)
        fclose(gLogFile);
    gLogFile = NULL;
#endif
}

void RA2LogIdle(void)
{
    if (gLogUsed != 0 && SDL_GetTicks() - gLogFlushedAt >= LOG_IDLE_FLUSH_MS)
        FlushLog(0);
}

static void WriteLog(const char *format, va_list arguments)
{
    char line[512];
    char stamp[16];
    size_t stampLength, lineLength;
    Uint32 now = SDL_GetTicks();

    vsnprintf(line, sizeof(line), format, arguments);
    RA2AutotestLogLine(line);
    if (gLogPerLine) {
        /* Opened per line so the log survives a crash. */
        FILE *file;

        CloseLog();
        file = fopen(LOG_NAME, "a");
        if (file != NULL) {
            fprintf(file, "%7lu ", (unsigned long)now);
            fputs(line, file);
            fputc('\n', file);
            fclose(file);
        }
        return;
    }
    stampLength = (size_t)snprintf(stamp, sizeof(stamp), "%7lu ", (unsigned long)now);
    lineLength = strlen(line);
    if (gLogUsed + stampLength + lineLength + 1 > LOG_BUFFER_SIZE)
        FlushLog(1);
    if (gLogUsed == 0)
        gLogPendingSince = now;
    memcpy(gLogBuffer + gLogUsed, stamp, stampLength);
    gLogUsed += stampLength;
    memcpy(gLogBuffer + gLogUsed, line, lineLength);
    gLogUsed += lineLength;
    gLogBuffer[gLogUsed++] = '\n';
    if (now - gLogPendingSince >= LOG_MAX_AGE_MS)
        FlushLog(0);
}

void RA2Log(const char *format, ...)
{
#if defined(RA2_DEBUG_BUILD)
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
#else
    if (RA2AutotestActive()) {
        char line[512];
        va_list arguments;

        va_start(arguments, format);
        vsnprintf(line, sizeof(line), format, arguments);
        va_end(arguments);
        RA2AutotestLogLine(line);
    }
#endif
}

void RA2LogAlways(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
}

/* ------------------------------------------------------------------ */
/* Mouse                                                               */

static LONG gMouseX, gMouseY;
static int gRightFromControlClick;

static int DisplayIsGameSize(void);

/* Keeps a game position on the game screen. */
static void Bound(LONG *x, LONG *y)
{
    if (*x < 0)
        *x = 0;
    if (*y < 0)
        *y = 0;
    if (*x >= gGameWidth)
        *x = gGameWidth - 1;
    if (*y >= gGameHeight)
        *y = gGameHeight - 1;
}

/* Window coordinates -> game coordinates, clamped to the game screen. */
static void Clamp(LONG *x, LONG *y)
{
    if (gOutWidth > 0 && gOutHeight > 0) {
        *x = (*x - gOutX) * gGameWidth / gOutWidth;
        *y = (*y - gOutY) * gGameHeight / gOutHeight;
    }
    Bound(x, y);
}

/* A mouse event's position in game coordinates. With the display switched
   to the game's mode the picture goes straight to the top left corner of
   the screen (UpdateDirectScreen), while SDL reports the position in the
   full screen window, which keeps the desktop's size and which the
   Display Manager moves when the mode changes: the screen's left and top
   edges then lie inside the window, and the pointer could not reach the
   picture's. Real events (with a window id) take the global position
   there; the autotest's events (window id 0) are already in picture
   coordinates through RA2ShellGameToWindow. */
static void EventToGame(Uint32 windowID, Sint32 eventX, Sint32 eventY)
{
    gMouseX = eventX;
    gMouseY = eventY;
#ifdef macintosh
    if (windowID != 0 && DisplayIsGameSize()) {
        Point where = LMGetMouseLocation();
        GDHandle device = GetMainDevice();

        gMouseX = where.h - (**device).gdRect.left;
        gMouseY = where.v - (**device).gdRect.top;
        Bound(&gMouseX, &gMouseY);
        return;
    }
#else
    (void)windowID;
#endif
    Clamp(&gMouseX, &gMouseY);
}

/* The inverse of Clamp, rounded up so that Clamp gives the same game
   pixel back. */
void RA2ShellGameToWindow(int *x, int *y)
{
    if (gOutWidth > 0 && gOutHeight > 0 && gGameWidth > 0 && gGameHeight > 0) {
        *x = (*x * gOutWidth + gGameWidth - 1) / gGameWidth + gOutX;
        *y = (*y * gOutHeight + gGameHeight - 1) / gGameHeight + gOutY;
    }
}

static void CursorPos(LONG *x, LONG *y)
{
    *x = gMouseX;
    *y = gMouseY;
}

/* SetCursorPos: the system pointer follows (its motion event brings the
   same position back). */
static void SetPointerPos(int x, int y)
{
    int wx = x, wy = y;

    gMouseX = x;
    gMouseY = y;
    Bound(&gMouseX, &gMouseY);
#ifdef macintosh
    if (DisplayIsGameSize()) {
        GDHandle device = GetMainDevice();

        SDL_WarpMouseGlobal((int)gMouseX + (**device).gdRect.left, (int)gMouseY + (**device).gdRect.top);
        return;
    }
#endif
    RA2ShellGameToWindow(&wx, &wy);
    if (gSdlWindow != NULL)
        SDL_WarpMouseInWindow(gSdlWindow, wx, wy);
}

static LPARAM MouseLParam(void)
{
    return (LPARAM)((gMouseY << 16) | (gMouseX & 0xffff));
}

static WPARAM MouseKeys(void)
{
    return (WPARAM)(((GetKeyState(VK_LBUTTON) & 0x8000) ? 0x0001 : 0) |
                    ((GetKeyState(VK_RBUTTON) & 0x8000) ? 0x0002 : 0) |
                    ((GetKeyState(VK_SHIFT) & 0x8000) ? 0x0004 : 0) |
                    ((GetKeyState(VK_CONTROL) & 0x8000) ? 0x0008 : 0));
}

static void MouseButton(const SDL_MouseButtonEvent *button, int down)
{
    int right = button->button == SDL_BUTTON_RIGHT;

    EventToGame(button->windowID, button->x, button->y);
    /* One-button Mac mice and the PowerBook trackpad: Control-click is the
       right button, as for contextual menus in Mac OS. */
    if (button->button == SDL_BUTTON_LEFT) {
        if (down && (SDL_GetModState() & KMOD_CTRL)) {
            gRightFromControlClick = 1;
            right = 1;
        } else if (!down && gRightFromControlClick) {
            gRightFromControlClick = 0;
            right = 1;
        }
    } else if (!right) {
        return;
    }
    RA2RecordButton(down, (int)gMouseX, (int)gMouseY, right);
    if (right)
        RA2PostInput(down ? WM_RBUTTONDOWN : WM_RBUTTONUP, MouseKeys(), MouseLParam());
    else
        RA2PostInput(down ? WM_LBUTTONDOWN : WM_LBUTTONUP, MouseKeys(), MouseLParam());
}

/* ------------------------------------------------------------------ */
typedef struct {
    SDL_Keycode key;
    unsigned char virtualKey;
    unsigned char scanCode; /* PC set 1, as Windows reports it */
    unsigned char extended;
} RA2KeyMap;

/* Windows virtual-key codes and scan codes of a German keyboard (the
   letters and digits are mapped below by character). The scan codes matter
   for the numeric keypad: the game may tell keypad keys from the separate
   navigation keys by them (Westwood's keyboard code reads both). */
static const RA2KeyMap gKeyMap[] = {
    {SDLK_BACKSPACE, 8, 14, 0},
    {SDLK_TAB, 9, 15, 0},
    {SDLK_RETURN, 13, 28, 0},
    {SDLK_KP_ENTER, 13, 28, 1},
    {SDLK_LSHIFT, 16, 42, 0},
    {SDLK_RSHIFT, 16, 54, 0},
    {SDLK_LCTRL, 17, 29, 0},
    {SDLK_RCTRL, 17, 29, 1},
    {SDLK_LALT, 18, 56, 0},
    {SDLK_RALT, 18, 56, 1},
    {SDLK_PAUSE, 19, 69, 0},
    {SDLK_CAPSLOCK, 20, 58, 0},
    {SDLK_ESCAPE, 27, 1, 0},
    {SDLK_SPACE, 32, 57, 0},
    {SDLK_PAGEUP, 33, 73, 1},
    {SDLK_PAGEDOWN, 34, 81, 1},
    {SDLK_END, 35, 79, 1},
    {SDLK_HOME, 36, 71, 1},
    {SDLK_LEFT, 37, 75, 1},
    {SDLK_UP, 38, 72, 1},
    {SDLK_RIGHT, 39, 77, 1},
    {SDLK_DOWN, 40, 80, 1},
    {SDLK_PRINTSCREEN, 44, 55, 1},
    {SDLK_INSERT, 45, 82, 1},
    {SDLK_DELETE, 46, 83, 1},
    {SDLK_KP_0, 96, 82, 0},
    {SDLK_KP_1, 97, 79, 0},
    {SDLK_KP_2, 98, 80, 0},
    {SDLK_KP_3, 99, 81, 0},
    {SDLK_KP_4, 100, 75, 0},
    {SDLK_KP_5, 101, 76, 0},
    {SDLK_KP_6, 102, 77, 0},
    {SDLK_KP_7, 103, 71, 0},
    {SDLK_KP_8, 104, 72, 0},
    {SDLK_KP_9, 105, 73, 0},
    {SDLK_KP_MULTIPLY, 106, 55, 0},
    {SDLK_KP_PLUS, 107, 78, 0},
    {SDLK_KP_MINUS, 109, 74, 0},
    {SDLK_KP_PERIOD, 110, 83, 0},
    {SDLK_KP_DIVIDE, 111, 53, 1},
    {SDLK_F1, 112, 59, 0},
    {SDLK_F2, 113, 60, 0},
    {SDLK_F3, 114, 61, 0},
    {SDLK_F4, 115, 62, 0},
    {SDLK_F5, 116, 63, 0},
    {SDLK_F6, 117, 64, 0},
    {SDLK_F7, 118, 65, 0},
    {SDLK_F8, 119, 66, 0},
    {SDLK_F9, 120, 67, 0},
    {SDLK_F10, 121, 68, 0},
    {SDLK_F11, 122, 87, 0},
    {SDLK_F12, 123, 88, 0},
    {SDLK_NUMLOCKCLEAR, 144, 69, 0},
    {SDLK_SCROLLLOCK, 145, 70, 0},
    /* German layout: VK_OEM_* by key position. */
    {0xFC /* ü */, 186, 26, 0},
    {SDLK_PLUS, 187, 27, 0},
    {SDLK_COMMA, 188, 51, 0},
    {SDLK_MINUS, 189, 53, 0},
    {SDLK_PERIOD, 190, 52, 0},
    {SDLK_HASH, 191, 43, 0},
    {0xF6 /* ö */, 192, 39, 0},
    {0xDF /* ß */, 219, 12, 0},
    {SDLK_CARET, 220, 41, 0},
    {0xB4 /* ´ */, 221, 13, 0},
    {0xE4 /* ä */, 222, 40, 0},
    {SDLK_LESS, 226, 86, 0},
};

static const unsigned char gLetterScanCodes[26] = {
    30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50,
    49, 24, 25, 16, 19, 31, 20, 22, 47, 17, 45, 44, 21,
};
static const unsigned char gDigitScanCodes[10] = {11, 2, 3, 4, 5, 6, 7, 8, 9, 10};

static int VirtualKey(SDL_Keycode key, DWORD *virtualKey, DWORD *scanCode, DWORD *extended)
{
    size_t index;
    *extended = 0;
    if (key >= SDLK_a && key <= SDLK_z) {
        *virtualKey = (DWORD)('A' + (key - SDLK_a));
        *scanCode = gLetterScanCodes[key - SDLK_a];
        return 1;
    }
    if (key >= SDLK_0 && key <= SDLK_9) {
        *virtualKey = (DWORD)key;
        *scanCode = gDigitScanCodes[key - SDLK_0];
        return 1;
    }
    for (index = 0; index < sizeof(gKeyMap) / sizeof(gKeyMap[0]); ++index) {
        if (gKeyMap[index].key == key) {
            *virtualKey = gKeyMap[index].virtualKey;
            *scanCode = gKeyMap[index].scanCode;
            *extended = gKeyMap[index].extended;
            return 1;
        }
    }
    return 0;
}

static void Key(const SDL_KeyboardEvent *event, int down)
{
    DWORD virtualKey, scanCode, extended, keyData;
    UINT message;

    /* Command-F: the frame counter (fps.c, port only). */
    if (down && !event->repeat && event->keysym.sym == SDLK_f && (event->keysym.mod & KMOD_GUI)) {
        RA2FpsToggle();
        return;
    }
    if (!down && event->keysym.sym == SDLK_f && (event->keysym.mod & KMOD_GUI))
        return;
    if (down && event->keysym.sym == SDLK_q && (event->keysym.mod & KMOD_GUI)) {
        RA2Log("shell: Command-Q, closing the window");
        if (RA2MainWindow())
            PostMessageA(RA2MainWindow(), WM_CLOSE, 0, 0);
        return;
    }
    /* Recording is off while a script plays, so these are the player's. */
    if (down && !event->repeat)
        RA2RecordKey((int)event->keysym.sym);
    if (!VirtualKey(event->keysym.sym, &virtualKey, &scanCode, &extended)) {
        RA2Log("shell: no Windows key for SDL key %d", (int)event->keysym.sym);
        return;
    }
    /* WM_KEYDOWN/WM_KEYUP lParam layout; Alt makes them WM_SYSKEY*. */
    keyData = 1 | (scanCode << 16) | (extended << 24);
    if (!down)
        keyData |= 0xC0000000UL;
    else if (event->repeat)
        keyData |= 0x40000000UL;
    if (virtualKey == VK_MENU || (event->keysym.mod & KMOD_ALT))
        message = down ? WM_SYSKEYDOWN : WM_SYSKEYUP;
    else
        message = down ? WM_KEYDOWN : WM_KEYUP;
    RA2PostInput(message, (WPARAM)virtualKey, (LPARAM)keyData);
}

/* ------------------------------------------------------------------ */
/* Events                                                              */

static void HandleEvent(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_QUIT:
        RA2Log("shell: quit requested");
        if (RA2MainWindow())
            PostMessageA(RA2MainWindow(), WM_CLOSE, 0, 0);
        else
            PostQuitMessage(0);
        break;
    case SDL_KEYDOWN:
        Key(&event->key, 1);
        break;
    case SDL_KEYUP:
        Key(&event->key, 0);
        break;
    case SDL_MOUSEMOTION:
        EventToGame(event->motion.windowID, event->motion.x, event->motion.y);
        RA2PostInput(WM_MOUSEMOVE, MouseKeys(), MouseLParam());
        break;
    case SDL_MOUSEBUTTONDOWN:
        MouseButton(&event->button, 1);
        break;
    case SDL_MOUSEBUTTONUP:
        MouseButton(&event->button, 0);
        break;
    case SDL_WINDOWEVENT:
        /* Whatever covered the screen is gone: show the whole picture
           again (direct presentation keeps no copy in SDL's buffer). */
        if (event->window.event == SDL_WINDOWEVENT_EXPOSED || event->window.event == SDL_WINDOWEVENT_SHOWN ||
            event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
            RA2DDrawInvalidate();
        if (RA2MainWindow() && (event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED ||
                                 event->window.event == SDL_WINDOWEVENT_FOCUS_LOST))
            SendMessageA(RA2MainWindow(), WM_ACTIVATEAPP,
                         event->window.event == SDL_WINDOWEVENT_FOCUS_GAINED, 0);
        break;
    default:
        break;
    }
}

static void RequestQuit(void)
{
    if (gQuitRequested != 0) {
        if ((Sint32)(SDL_GetTicks() - gQuitRequested) > QUIT_GRACE_MS) { /* signed: ticks|1 can be 1 ms ahead */
            RA2Log("shell: the game did not quit; exiting");
            RA2PlatformShutdown();
            exit(0);
        }
        return;
    }
    gQuitRequested = SDL_GetTicks() | 1;
    RA2Log("shell: test finished; closing the game");
    if (RA2MainWindow())
        PostMessageA(RA2MainWindow(), WM_CLOSE, 0, 0);
    else
        PostQuitMessage(0);
}

#ifdef macintosh
/* SDL patch 0003: how often the event pump hands the CPU to other
   processes, and a hook around each yield. */
extern unsigned long Mac_YieldTicks;
extern void (*Mac_YieldHook)(int after);
#endif

#ifdef RA2_PROFILE
/* The other processes and the CPU time each one had (at the start and
   the end of a profile run: who gets the time the port yields). */
static void LogProcesses(void)
{
    ProcessSerialNumber psn = { 0, kNoProcess };

    while (GetNextProcess(&psn) == noErr) {
        ProcessInfoRec info;
        Str255 name;

        memset(&info, 0, sizeof(info));
        info.processInfoLength = sizeof(info);
        info.processName = name;
        if (GetProcessInformation(&psn, &info) == noErr)
            RA2LogAlways("process: %.*s (mode 0x%08lx, active %lu ticks)", name[0],
                        (const char *)name + 1, (unsigned long)info.processMode,
                        (unsigned long)info.processActiveTime);
    }
}

static void YieldHook(int after)
{
    if (after)
        RA2_PROF_END(RA2_PROF_YIELD);
    else
        RA2_PROF_BEGIN(RA2_PROF_YIELD);
}
#endif

static void RefreshPointer(void);

#ifdef macintosh
/* RA2LoadYield: the ticks between two yields outside the pump (options.cfg
   load_yield_ticks) and the tick of the last pump or yield. */
static unsigned long gLoadYieldTicks = 12;
static unsigned long gLastPumpTicks;
#endif

/* Port only (ra2_platform.h). The start-up and the scenario load run for
   tens of seconds on a G3 without calling the message pump; Mac OS 9's
   cooperative multitasking then starves every other process (macdbg's
   agent stops answering). WaitNextEvent with an empty event mask takes no
   event (mouse and keys stay queued for SDL and the game) but hands the
   CPU to the other processes. */
void RA2LoadYield(void)
{
#ifdef macintosh
    unsigned long now = TickCount();
    EventRecord event;

    if (now - gLastPumpTicks < gLoadYieldTicks)
        return;
    RA2_PROF_BEGIN(RA2_PROF_YIELD);
    WaitNextEvent(0, &event, 0, NULL);
    RA2_PROF_END(RA2_PROF_YIELD);
    gLastPumpTicks = TickCount();
#endif
}

static void PumpEvents(BOOL wait)
{
    SDL_Event event;

#ifdef macintosh
    gLastPumpTicks = TickCount();
#endif
    RA2_PROF_BEGIN(RA2_PROF_EVENTS);
    RA2AutotestStep();
    if (wait && SDL_WaitEventTimeout(&event, 10))
        HandleEvent(&event);
    while (SDL_PollEvent(&event))
        HandleEvent(&event);
    RA2_PROF_END(RA2_PROF_EVENTS);
    RefreshPointer();
    if (RA2AutotestShouldQuit() || RA2ProfShouldQuit())
        RequestQuit();
}

/* ------------------------------------------------------------------ */
/* Options                                                             */

static void LoadOptions(void)
{
    char line[128];
    FILE *file = fopen("options.cfg", "r");

    if (file == NULL)
        return;
    while (fgets(line, sizeof(line), file)) {
        char *value = strchr(line, '=');
        char *end;

        if (line[0] == ';' || value == NULL)
            continue;
        *value++ = 0;
        for (end = value + strlen(value); end > value && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' ');)
            *--end = 0;
        if (strcmp(line, "autotest") == 0)
            snprintf(gAutotestScript, sizeof(gAutotestScript), "%s", value);
        else if (strcmp(line, "record_input") == 0)
            gRecordInput = strcmp(value, "1") == 0;
        else if (strcmp(line, "profile_frames") == 0)
            gProfileFrames = strtoul(value, NULL, 10);
        else if (strcmp(line, "profile_label") == 0)
            snprintf(gProfileLabel, sizeof(gProfileLabel), "%s", value);
        else if (strcmp(line, "command_line") == 0)
            RA2SetCommandLine(value);
        else if (strcmp(line, "show_fps") == 0)
            RA2FpsSetShown(strcmp(value, "1") == 0); /* fps.c, Command-F toggles */
        else if (strcmp(line, "log_flush") == 0)
            gLogPerLine = strcmp(value, "line") == 0; /* perf (Phase 5) */
        else if (strcmp(line, "render_dirty") == 0) /* Phase 8 spike (WWLib/Dirtyrec.h) */
            RA2RenderDirtyOption = strcmp(value, "check") == 0 ? 2 : strcmp(value, "1") == 0 ? 1 : 0;
        else if (strcmp(line, "gfx_bench") == 0)
            gGfxBench = strcmp(value, "1") == 0; /* Phase 8 spike (ra2_gfxbench.c) */
        else if (strcmp(line, "display_mode") == 0)
            gSwitchDisplay = strcmp(value, "switch") == 0;
        else if (strcmp(line, "color_check") == 0)
            gColorCheck = strcmp(value, "0") == 0 ? 0 : strcmp(value, "no_thousands") == 0 ? 2 : 1;
        else if (strcmp(line, "restore_display") == 0) {
            gRestoreDisplayOnly = strcmp(value, "0") != 0;
            if (sscanf(value, "%lux%lu", &gRestoreWidth, &gRestoreHeight) != 2)
                gRestoreWidth = gRestoreHeight = 0;
        }
#ifdef macintosh
        else if (strcmp(line, "yield_ticks") == 0)
            Mac_YieldTicks = strtoul(value, NULL, 10);
        else if (strcmp(line, "load_yield_ticks") == 0)
            gLoadYieldTicks = strtoul(value, NULL, 10);
#endif
        else if (strcmp(line, "direct_present") == 0)
            gDirectAllowed = strcmp(value, "0") == 0 ? DIRECT_OFF
                             : strcmp(value, "fpu") == 0 ? DIRECT_FPU : DIRECT_COPYBITS;
        else if (strcmp(line, "display_scale") == 0) {
            if (strcmp(value, "center") == 0)
                gScaleMode = SCALE_CENTER;
            else if (strcmp(value, "window") == 0)
                gScaleMode = SCALE_WINDOW;
            else
                gScaleMode = SCALE_FILL;
        }
    }
    fclose(file);
}

/* ------------------------------------------------------------------ */
/* Display mode (Display Manager)                                      */

#ifdef macintosh
typedef struct {
    unsigned long width, height;
    unsigned long mode, depthMode;
    int found, preferred;
} ModeSearch;

static VDSwitchInfoRec gSavedMode;
static int gModeSwitched;

/* A mode of the wanted size with a 16-bit depth; a preferred entry (the
   list is built preferring stretched and safe modes) wins. */
static pascal void ModeIterator(void *userData, DMListIndexType index, DMDisplayModeListEntryPtr info)
{
    ModeSearch *search = (ModeSearch *)userData;
    VDResolutionInfoPtr resolution = info->displayModeResolutionInfo;
    DMDepthInfoBlockPtr depths = info->displayModeDepthBlockInfo;
    int preferred = (info->displayModeFlags & kDisplayModeListNotPreferredMask) == 0;
    unsigned long i;

    (void)index;
    if (resolution == NULL || depths == NULL || info->displayModeSwitchInfo == NULL)
        return;
    if (resolution->csHorizontalPixels != search->width || resolution->csVerticalLines != search->height)
        return;
    if (search->found && (search->preferred || !preferred))
        return;
    for (i = 0; i < depths->depthBlockCount; ++i) {
        DMDepthInfoPtr depth = &depths->depthVPBlock[i];
        if (depth->depthVPBlock != NULL && depth->depthSwitchInfo != NULL &&
            depth->depthVPBlock->vpPixelSize == 16) {
            search->mode = info->displayModeSwitchInfo->csData;
            search->depthMode = depth->depthSwitchInfo->csMode;
            search->found = 1;
            search->preferred = preferred;
            return;
        }
    }
}

/* The desktop's mode is also kept in RA2Display.saved beside the app while
   the game's mode is on, and removed when it is put back. A run that ends
   without the restore (a crash the exception handler cannot catch, a
   forced quit) leaves the file: the next start restores that mode instead
   of taking the game's mode for the desktop's, and restore_display=1
   (tools/machw.py after such a run) restores it straight away. */
#define SAVED_MODE_FILE "RA2Display.saved"

static int ReadSavedMode(VDSwitchInfoRec *mode)
{
    unsigned long data = 0, depth = 0;
    FILE *file = fopen(SAVED_MODE_FILE, "r");
    int ok;

    if (file == NULL)
        return 0;
    ok = fscanf(file, "%lu %lu", &data, &depth) == 2;
    fclose(file);
    if (!ok)
        return 0;
    memset(mode, 0, sizeof(*mode));
    mode->csData = data;
    mode->csMode = (unsigned short)depth;
    return 1;
}

/* remove() does nothing in Retro68's library: the File Manager's delete
   (default volume and folder = the app's, as for fopen). */
static void DeleteSavedMode(void)
{
    static const unsigned char name[] = "\pRA2Display.saved";

    HDelete(0, 0, name);
}

static void WriteSavedMode(const VDSwitchInfoRec *mode)
{
    FILE *file = fopen(SAVED_MODE_FILE, "w");

    if (file == NULL)
        return;
    fprintf(file, "%lu %lu\n", (unsigned long)mode->csData, (unsigned long)mode->csMode);
    fclose(file);
}

static void RestoreDisplay(void);

static void SwitchDisplay(unsigned long width, unsigned long height)
{
    GDHandle device = GetMainDevice();
    DisplayIDType display;
    DMListIndexType count = 0, index;
    DMListType list = NULL;
    DMDisplayModeListIteratorUPP iterator;
    ModeSearch search;
    Handle state = NULL;
    unsigned long depthMode;
    OSErr error;

    memset(&search, 0, sizeof(search));
    search.width = width;
    search.height = height;
    if (DMGetDisplayIDByGDevice(device, &display, false) != noErr ||
        DMNewDisplayModeList(display, kDMModeListPreferStretchedModesMask | kDMModeListPreferSafeModesMask, 0,
                             &count, &list) != noErr) {
        RA2Log("shell: display mode list not available");
        return;
    }
    iterator = NewDMDisplayModeListIteratorUPP(ModeIterator);
    for (index = 0; index < count; ++index)
        DMGetIndexedDisplayModeFromList(list, index, 0, iterator, &search);
    DisposeDMDisplayModeListIteratorUPP(iterator);
    DMDisposeList(list);
    if (!search.found) {
        RA2Log("shell: no %lux%lu mode in thousands of colors; scaling instead", width, height);
        return;
    }
    /* The desktop's mode, restored on exit (not the game's earlier one). */
    if (!gModeSwitched) {
        long desktopWidth = (**device).gdRect.right - (**device).gdRect.left;

        memset(&gSavedMode, 0, sizeof(gSavedMode));
        /* Still in a game mode left by a run that did not restore: the
           desktop's is the one in the file. */
        if (desktopWidth <= 800 && ReadSavedMode(&gSavedMode))
            RA2Log("shell: the last run left %ldx? switched; desktop mode %lu from " SAVED_MODE_FILE,
                   desktopWidth, (unsigned long)gSavedMode.csData);
        else if (DMGetDisplayMode(device, &gSavedMode) != noErr) {
            RA2Log("shell: current display mode unknown; not switching");
            return;
        }
        WriteSavedMode(&gSavedMode);
    }
    depthMode = search.depthMode;
    DMBeginConfigureDisplays(&state);
    error = DMSetDisplayMode(device, search.mode, &depthMode, 0, state);
    DMEndConfigureDisplays(state);
    if (error != noErr) {
        RA2Log("shell: switching to %lux%lu failed (%d)", width, height, (int)error);
        return;
    }
    if (!gModeSwitched)
        atexit(RestoreDisplay); /* exit() paths that skip the shutdown */
    gModeSwitched = 1;
    RA2Log("shell: display switched to %lux%lu, mode %lu depth 0x%lx%s", width, height, search.mode,
            search.depthMode, search.preferred ? "" : " (not preferred)");
}

/* The main screen shows the game's picture unscaled (switched to its mode). */
static int DisplayIsGameSize(void)
{
    GDHandle device = GetMainDevice();

    return gModeSwitched && device != NULL &&
           (**device).gdRect.right - (**device).gdRect.left == gGameWidth &&
           (**device).gdRect.bottom - (**device).gdRect.top == gGameHeight;
}

/* Phase 8: after the switch back, the Display Manager does not redraw the
   whole desktop; parts of the last game picture or a white window stayed
   until something covered them (seen on the iBook G3 after every run). A
   visible window over the whole gray region, shown and disposed again,
   makes the Window Manager post update events to every window behind it
   (all applications) and repaint the desktop; then the menu bar. */
static void RedrawScreen(void)
{
    RgnHandle gray = GetGrayRgn();
    Rect bounds;
    WindowPtr cover;

    if (gray == NULL)
        return;
    bounds = (**gray).rgnBBox;
    cover = NewCWindow(NULL, &bounds, "\p", true, plainDBox, (WindowPtr)-1L, false, 0);
    if (cover != NULL)
        DisposeWindow(cover);
    DrawMenuBar();
}

static void RestoreDisplay(void)
{
    Handle state = NULL;
    unsigned long depthMode = gSavedMode.csMode;

    if (!gModeSwitched)
        return;
    gModeSwitched = 0;
    DMBeginConfigureDisplays(&state);
    DMSetDisplayMode(GetMainDevice(), gSavedMode.csData, &depthMode, 0, state);
    DMEndConfigureDisplays(state);
    DeleteSavedMode();
    RedrawScreen();
}

/* restore_display=1 (or WxH): a crashed run's mode back to the desktop's. */
static void RestoreSavedDisplay(void)
{
    GDHandle device = GetMainDevice();
    long width = device ? (**device).gdRect.right - (**device).gdRect.left : 0;

    if (ReadSavedMode(&gSavedMode) && width <= 800) {
        gModeSwitched = 1;
        RestoreDisplay();
        RA2Log("shell: desktop mode %lu restored from " SAVED_MODE_FILE, (unsigned long)gSavedMode.csData);
    } else if (width <= 800 && gRestoreWidth != 0) {
        /* No file (an older build crashed): the given desktop size. */
        DeleteSavedMode();
        SwitchDisplay(gRestoreWidth, gRestoreHeight);
        gModeSwitched = 0; /* this is the desktop's mode now */
        DeleteSavedMode();
        RA2Log("shell: restore_display: switched to %lux%lu", gRestoreWidth, gRestoreHeight);
    } else {
        DeleteSavedMode();
        RA2Log("shell: restore_display: nothing to restore (screen %ld wide)", width);
    }
}

/* A crash (access fault, illegal instruction, ...) would leave the game's
   display mode: the handler sends the program to CrashExit, which logs the
   fault, restores the mode and quits. Other exceptions go on to the system
   (MacsBug, the error dialog). */
static volatile int gCrashing;
static unsigned long gCrashKind, gCrashPC, gCrashAddress;

static void CrashExit(void)
{
    RA2Log("shell: crash (exception %lu at PC 0x%08lX, address 0x%08lX); display restored, quitting", gCrashKind,
           gCrashPC, gCrashAddress);
    RestoreDisplay();
    CloseLog();
    ExitToShell();
}

static OSStatus CrashHandler(ExceptionInformation *exception)
{
    void **tvector = (void **)(void *)CrashExit; /* CFM: {code, TOC} */

    switch (exception->theKind) {
    case kIllegalInstructionException:
    case kAccessException:
    case kUnmappedMemoryException:
    case kExcludedMemoryException:
    case kReadOnlyMemoryException:
    case kUnresolvablePageFaultException:
    case kPrivilegeViolationException:
    case kStackOverflowException:
        break;
    default:
        return -1;
    }
    if (gCrashing || !gModeSwitched)
        return -1; /* nothing to put back, or a crash in CrashExit: the system's */
    gCrashing = 1;
    gCrashKind = exception->theKind;
    gCrashPC = exception->machineState->PC.lo;
    gCrashAddress = exception->machineState->DAR.lo;
    exception->machineState->PC.lo = (unsigned long)tvector[0];
    exception->registerImage->R2.lo = (unsigned long)tvector[1];
    return noErr;
}
#else
static void SwitchDisplay(unsigned long width, unsigned long height)
{
    (void)width;
    (void)height;
}

static void RestoreDisplay(void)
{
}

static void RestoreSavedDisplay(void)
{
}

static int DisplayIsGameSize(void)
{
    return 0;
}
#endif

/* ------------------------------------------------------------------ */
/* Control Strip                                                       */

#ifdef macintosh
/* The PowerBook's Control Strip floats above every window, also above the
   full-screen one; it is hidden while the game runs. ControlStripLib is
   missing on Macs without the Control Strip, so it is looked up at run
   time instead of being imported. */
typedef pascal Boolean (*ControlStripVisibleProc)(void);
typedef pascal void (*ControlStripShowProc)(Boolean show);
static ControlStripShowProc gShowControlStrip;
static int gControlStripHidden;

static void HideControlStrip(void)
{
    CFragConnectionID connection;
    Ptr main = NULL, visible = NULL, show = NULL;
    Str255 error;

    if (GetSharedLibrary((ConstStr63Param)"\pControlStripLib", kPowerPCCFragArch, kReferenceCFrag, &connection, &main, error) != noErr)
        return;
    if (FindSymbol(connection, (ConstStr255Param)"\pSBIsControlStripVisible", &visible, NULL) != noErr ||
        FindSymbol(connection, (ConstStr255Param)"\pSBShowHideControlStrip", &show, NULL) != noErr)
        return;
    gShowControlStrip = (ControlStripShowProc)show;
    if (((ControlStripVisibleProc)visible)()) {
        gShowControlStrip(false);
        gControlStripHidden = 1;
        RA2Log("shell: Control Strip hidden");
    }
}

static void RestoreControlStrip(void)
{
    if (gControlStripHidden && gShowControlStrip)
        gShowControlStrip(true);
    gControlStripHidden = 0;
}
#else
static void HideControlStrip(void)
{
}

static void RestoreControlStrip(void)
{
}
#endif

/* ------------------------------------------------------------------ */
/* Presentation                                                        */

static void UpdateDirectScreen(void);

/* Fits the game screen into the window and rebuilds the scaling maps. */
static void Layout(void)
{
    SDL_Surface *window = SDL_GetWindowSurface(gSdlWindow);
    int x;

    if (window == NULL)
        return;
    if (DisplayIsGameSize()) {
        /* The screen is the game's mode: 1:1 in the top left corner of the
           full screen window (which keeps the desktop's size). */
        gOutWidth = gGameWidth;
        gOutHeight = gGameHeight;
    } else if (gScaleMode == SCALE_FILL) {
        /* All modes are 4:3; keep the aspect on other screens. */
        if (window->w * gGameHeight <= window->h * gGameWidth) {
            gOutWidth = window->w;
            gOutHeight = window->w * gGameHeight / gGameWidth;
        } else {
            gOutHeight = window->h;
            gOutWidth = window->h * gGameWidth / gGameHeight;
        }
    } else {
        gOutWidth = gGameWidth < window->w ? gGameWidth : window->w;
        gOutHeight = gGameHeight < window->h ? gGameHeight : window->h;
    }
    gOutX = DisplayIsGameSize() ? 0 : (window->w - gOutWidth) / 2;
    gOutY = DisplayIsGameSize() ? 0 : (window->h - gOutHeight) / 2;
    free(gColumnMap);
    free(gRowMap);
    gColumnMap = (unsigned short *)malloc(sizeof(unsigned short) * (size_t)gOutWidth);
    gRowMap = (unsigned short *)malloc(sizeof(unsigned short) * (size_t)gOutHeight);
    for (x = 0; x < gOutWidth; ++x)
        gColumnMap[x] = (unsigned short)(x * gGameWidth / gOutWidth);
    for (x = 0; x < gOutHeight; ++x)
        gRowMap[x] = (unsigned short)(x * gGameHeight / gOutHeight);
    SDL_FillRect(window, NULL, 0);
    SDL_UpdateWindowSurface(gSdlWindow);
    RA2Log("shell: game %dx%d shown at %d,%d size %dx%d in a %dx%d window (%s)", gGameWidth, gGameHeight,
            gOutX, gOutY, gOutWidth, gOutHeight, window->w, window->h,
            SDL_GetPixelFormatName(window->format->format));
    UpdateDirectScreen();
    if (gGfxBench && gDirectBase != NULL) {
        gGfxBench = 0;
        RA2GfxBench(gGameWidth, gGameHeight);
    }
}

static void SetMode(unsigned int width, unsigned int height)
{
    gGameWidth = (int)width;
    gGameHeight = (int)height;
    /* As DirectDraw's SetDisplayMode on Windows: the screen takes the
       game's mode (ra2.ini's resolution), so the picture goes to the
       screen with one unscaled copy instead of being scaled. */
    if (gSwitchDisplay && !DisplayIsGameSize())
        SwitchDisplay(width, height);
    if (gScaleMode == SCALE_WINDOW)
        SDL_SetWindowSize(gSdlWindow, gGameWidth, gGameHeight);
    Layout();
}

/* Phase 8: a 32-bit window (a screen in millions of colors without a
   thousands mode, or display_mode=native on a 32-bit desktop). Every bit
   of the 32-bit pixel is a copy of one bit of the 16-bit pixel (the
   channels are widened by repeating their top bits), so the pixel is the
   OR of a table entry for its high byte and one for its low byte: two
   256-entry tables (2 KB, in the L1 cache) instead of SDL_MapRGB per
   pixel. Built again when the window's format or the game's 555/565
   choice changes. */
static Uint32 gWideHigh[256], gWideLow[256];
static Uint32 gWideFormat;
static int gWide555 = -1;

static Uint32 Wide_Pixel(const SDL_PixelFormat *format, unsigned p, int rgb555)
{
    unsigned r, g, b;

    if (rgb555) {
        r = (p >> 10) & 0x1F, g = (p >> 5) & 0x1F, b = p & 0x1F;
        g = (g << 3) | (g >> 2);
    } else {
        r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
        g = (g << 2) | (g >> 4);
    }
    return SDL_MapRGB(format, (Uint8)((r << 3) | (r >> 2)), (Uint8)g, (Uint8)((b << 3) | (b >> 2)));
}

static void Build_Wide_Tables(const SDL_PixelFormat *format)
{
    int rgb555 = RA2DDrawIsRGB555();
    unsigned i;
    Uint32 alpha;

    if (gWideFormat == format->format && gWide555 == rgb555)
        return;
    /* The bits that do not depend on the pixel (alpha) only in one table. */
    alpha = Wide_Pixel(format, 0, rgb555);
    for (i = 0; i < 256; ++i) {
        gWideHigh[i] = Wide_Pixel(format, i << 8, rgb555);
        gWideLow[i] = Wide_Pixel(format, i, rgb555) & ~alpha;
    }
    gWideFormat = format->format;
    gWide555 = rgb555;
    RA2Log("shell: 16 -> 32 bit tables for %s (%s)", SDL_GetPixelFormatName(format->format),
           rgb555 ? "RGB555" : "RGB565");
}

/* Copies game rectangle area scaled into the window surface. The game
   draws RGB555 when the window is RGB555 (RA2DDrawSetRGB555), so that
   case is a plain copy; otherwise its pixels are RGB565. */
static void ScaleArea(const unsigned short *pixels, unsigned int pitch, SDL_Surface *window, const SDL_Rect *out)
{
    int x, y;
    unsigned char *base = (unsigned char *)window->pixels;
    Uint32 format = window->format->format;
    int bytes = window->format->BytesPerPixel;
    int same = (format == SDL_PIXELFORMAT_RGB555 && RA2DDrawIsRGB555()) ||
               (format == SDL_PIXELFORMAT_RGB565 && !RA2DDrawIsRGB555());
    int unscaled = gOutWidth == gGameWidth;

    for (y = out->y; y < out->y + out->h; ++y) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels +
                                                              gRowMap[y - gOutY] * pitch);
        const unsigned short *columns = gColumnMap - gOutX;
        unsigned char *row = base + y * window->pitch;

        /* Scaled up, several window rows show the same game row. */
        if (y > out->y && gRowMap[y - gOutY] == gRowMap[y - 1 - gOutY]) {
            memcpy(row + out->x * bytes, row - window->pitch + out->x * bytes, (size_t)(out->w * bytes));
            continue;
        }

        if (same && unscaled) {
            memcpy(row + out->x * 2, from + (out->x - gOutX), (size_t)out->w * 2);
        } else if (same) {
            unsigned short *to = (unsigned short *)row;
            for (x = out->x; x < out->x + out->w; ++x)
                to[x] = from[columns[x]];
        } else if (format == SDL_PIXELFORMAT_RGB555) {
            unsigned short *to = (unsigned short *)row;
            for (x = out->x; x < out->x + out->w; ++x) {
                unsigned short p = from[columns[x]];
                to[x] = (unsigned short)(((p >> 1) & 0x7FE0) | (p & 0x1F));
            }
        } else if (bytes == 4) {
            Uint32 *to = (Uint32 *)row;
            const Uint32 *high, *low;

            Build_Wide_Tables(window->format);
            high = gWideHigh;
            low = gWideLow;
            if (unscaled) {
                const unsigned short *in = from + (out->x - gOutX);
                for (x = out->x; x < out->x + out->w; ++x) {
                    unsigned p = *in++;
                    to[x] = high[p >> 8] | low[p & 0xFF];
                }
            } else {
                for (x = out->x; x < out->x + out->w; ++x) {
                    unsigned p = from[columns[x]];
                    to[x] = high[p >> 8] | low[p & 0xFF];
                }
            }
        }
    }
}

/* Game rectangle -> covering window rectangle. */
static void OutRect(const RECT *rect, SDL_Rect *out)
{
    int left = gOutX + (int)rect->left * gOutWidth / gGameWidth;
    int top = gOutY + (int)rect->top * gOutHeight / gGameHeight;
    int right = gOutX + ((int)rect->right * gOutWidth + gGameWidth - 1) / gGameWidth;
    int bottom = gOutY + ((int)rect->bottom * gOutHeight + gGameHeight - 1) / gGameHeight;

    if (right > gOutX + gOutWidth)
        right = gOutX + gOutWidth;
    if (bottom > gOutY + gOutHeight)
        bottom = gOutY + gOutHeight;
    out->x = left;
    out->y = top;
    out->w = right - left;
    out->h = bottom - top;
}

/* The primary surface in the window buffer itself when nothing has to be
   scaled or converted (display_mode=switch on a 555 screen): presenting
   is then only the SDL update. The window surface stays the same while
   the window keeps its size. */
static void *PrimaryMemory(unsigned int width, unsigned int height, unsigned int *pitch)
{
    SDL_Surface *window = SDL_GetWindowSurface(gSdlWindow);

    if (window == NULL || window->w != (int)width || window->h != (int)height ||
        gOutWidth != (int)width || gOutHeight != (int)height || gOutX != 0 || gOutY != 0 ||
        window->format->format != (RA2DDrawIsRGB555() ? SDL_PIXELFORMAT_RGB555 : SDL_PIXELFORMAT_RGB565))
        return NULL;
    *pitch = (unsigned int)window->pitch;
    RA2Log("shell: the primary surface is the window buffer");
    return window->pixels;
}

#ifdef macintosh
/* Uses the main screen's memory when it shows exactly the game picture. */
static void UpdateDirectScreen(void)
{
    SDL_Surface *window = SDL_GetWindowSurface(gSdlWindow);
    GDHandle device = GetMainDevice();
    PixMapHandle map;
    int ok;

    gDirectBase = NULL;
    if (!gDirectAllowed || !gSwitchDisplay || window == NULL || device == NULL)
        return;
    map = (**device).gdPMap;
    ok = (**map).pixelSize == 16 && RA2DDrawIsRGB555() &&
         window->format->format == SDL_PIXELFORMAT_RGB555 &&
         (**device).gdRect.right - (**device).gdRect.left == gGameWidth &&
         (**device).gdRect.bottom - (**device).gdRect.top == gGameHeight &&
         gOutX == 0 && gOutY == 0 && gOutWidth == gGameWidth && gOutHeight == gGameHeight;
    if (!ok)
        return;
    gDirectBase = (unsigned char *)(**map).baseAddr;
    gDirectRowBytes = (**map).rowBytes & 0x3FFF;
    if (gScreenPort != NULL) {
        /* Made for the screen's earlier mode (port and visible region). */
        CloseCPort(gScreenPort);
        DisposePtr((Ptr)gScreenPort);
        gScreenPort = NULL;
    }
    if (gDirectAllowed == DIRECT_COPYBITS && gScreenPort == NULL) {
        /* A colour port on the main screen as CopyBits destination. */
        gScreenPort = (CGrafPtr)NewPtrClear(sizeof(CGrafPort));
        if (gScreenPort) {
            CGrafPtr saved;
            GDHandle savedDevice;

            GetGWorld(&saved, &savedDevice);
            OpenCPort(gScreenPort);
            SetGWorld(saved, savedDevice);
        }
    }
    if (gDirectAllowed == DIRECT_COPYBITS && gScreenPort == NULL)
        gDirectBase = NULL;
    RA2Log("shell: direct presentation (%s, row bytes %ld)",
          gDirectAllowed == DIRECT_FPU ? "FPU moves" : "CopyBits", gDirectRowBytes);
}

/* The front buffer as a PixMap (RGB555, 16 bits): CopyBits source. */
static void PresentCopyBits(const unsigned short *pixels, unsigned int pitch, const SDL_Rect *area)
{
    static PixMap source;
    Rect rect;

    source.baseAddr = (Ptr)pixels;
    source.rowBytes = (short)(pitch | 0x8000);
    source.bounds.left = 0;
    source.bounds.top = 0;
    source.bounds.right = (short)gGameWidth;
    source.bounds.bottom = (short)gGameHeight;
    source.pmVersion = 0;
    source.packType = 0;
    source.packSize = 0;
    source.hRes = source.vRes = 72L << 16;
    source.pixelType = RGBDirect;
    source.pixelSize = 16;
    source.cmpCount = 3;
    source.cmpSize = 5;
    source.pmTable = (**(**GetMainDevice()).gdPMap).pmTable;
    rect.left = (short)area->x;
    rect.top = (short)area->y;
    rect.right = (short)(area->x + area->w);
    rect.bottom = (short)(area->y + area->h);
    CopyBits((BitMap *)&source, (BitMap *)&gScreenPort->portPixMap[0][0], &rect, &rect, srcCopy, NULL);
}

/* One row of 16-bit pixels into screen memory: 8-byte FPU moves (lfd/stfd
   are the fastest way across the video bus), 16-bit moves for the ends.
   Source and destination share their alignment (both rows start 8-byte
   aligned and the rectangle starts at the same x). */
static void CopyRowToScreen(unsigned char *to, const unsigned char *from, long bytes)
{
    while (bytes > 0 && ((unsigned long)to & 7) != 0) {
        *(unsigned short *)to = *(const unsigned short *)from;
        to += 2, from += 2, bytes -= 2;
    }
    if (((unsigned long)from & 7) == 0) {
        while (bytes >= 32) {
            double a = ((const double *)from)[0], b = ((const double *)from)[1];
            double c = ((const double *)from)[2], d = ((const double *)from)[3];
            ((double *)to)[0] = a;
            ((double *)to)[1] = b;
            ((double *)to)[2] = c;
            ((double *)to)[3] = d;
            to += 32, from += 32, bytes -= 32;
        }
        while (bytes >= 8) {
            *(double *)to = *(const double *)from;
            to += 8, from += 8, bytes -= 8;
        }
    }
    while (bytes > 0) {
        *(unsigned short *)to = *(const unsigned short *)from;
        to += 2, from += 2, bytes -= 2;
    }
}

static void PresentDirect(const unsigned short *pixels, unsigned int pitch, const SDL_Rect *area)
{
    Rect shield;
    Point origin = {0, 0};
    int y;

    shield.left = (short)area->x;
    shield.top = (short)area->y;
    shield.right = (short)(area->x + area->w);
    shield.bottom = (short)(area->y + area->h);
    ShieldCursor(&shield, origin);
    for (y = area->y; y < area->y + area->h; ++y)
        CopyRowToScreen(gDirectBase + y * gDirectRowBytes + area->x * 2,
                        (const unsigned char *)pixels + y * pitch + area->x * 2, (long)area->w * 2);
    /* The Toolbox's ShowCursor (win32.h maps the name to the Win32 one). */
#pragma push_macro("ShowCursor")
#undef ShowCursor
    ShowCursor();
#pragma pop_macro("ShowCursor")
}
#else
static void UpdateDirectScreen(void)
{
}
#endif

/* Copies game rectangles (all of the picture when rects is NULL) to the
   screen. */
static void PresentRects(const unsigned short *pixels, unsigned int pitch, unsigned int width,
                         unsigned int height, const RECT *rects, unsigned int count)
{
    SDL_Surface *window = SDL_GetWindowSurface(gSdlWindow);
    SDL_Rect areas[64];
    unsigned int index;
    int used = 0;

    if (window == NULL)
        return;
#ifdef macintosh
    if (gDirectBase != NULL && pixels != window->pixels) {
        RA2_PROF_BEGIN(RA2_PROF_RENDER);
        if (rects == NULL || count > sizeof(areas) / sizeof(areas[0])) {
            RECT all = {0, 0, (LONG)width, (LONG)height};
            OutRect(&all, &areas[0]);
            if (gDirectAllowed == DIRECT_FPU)
                PresentDirect(pixels, pitch, &areas[0]);
            else
                PresentCopyBits(pixels, pitch, &areas[0]);
        } else {
            for (index = 0; index < count; ++index) {
                OutRect(&rects[index], &areas[0]);
                if (areas[0].w <= 0 || areas[0].h <= 0)
                    continue;
                if (gDirectAllowed == DIRECT_FPU)
                    PresentDirect(pixels, pitch, &areas[0]);
                else
                    PresentCopyBits(pixels, pitch, &areas[0]);
            }
        }
        RA2_PROF_END(RA2_PROF_RENDER);
        return;
    }
#endif
    RA2_PROF_BEGIN(RA2_PROF_RENDER);
    if (SDL_MUSTLOCK(window))
        SDL_LockSurface(window);
    if (rects == NULL || count > sizeof(areas) / sizeof(areas[0])) {
        RECT all = {0, 0, (LONG)width, (LONG)height};
        OutRect(&all, &areas[0]);
        if (pixels != window->pixels)
            ScaleArea(pixels, pitch, window, &areas[0]);
        used = 1;
    } else {
        for (index = 0; index < count; ++index) {
            OutRect(&rects[index], &areas[used]);
            if (areas[used].w > 0 && areas[used].h > 0) {
                if (pixels != window->pixels)
                    ScaleArea(pixels, pitch, window, &areas[used]);
                ++used;
            }
        }
    }
    if (SDL_MUSTLOCK(window))
        SDL_UnlockSurface(window);
    RA2_PROF_END(RA2_PROF_RENDER);
    if (used > 0 && SDL_UpdateWindowSurfaceRects(gSdlWindow, areas, used) != 0)
        RA2Log("shell: SDL_UpdateWindowSurfaceRects failed: %s", SDL_GetError());
}

/* The Windows pointer (cursor.c): where it is on the screen. */
static RECT gPointerRect;
static int gPointerShown;
static LONG gPointerX = -1, gPointerY = -1;
static int gPresented;

/* A picture of the game (the dirty rectangles of its primary surface):
   the Windows pointer is drawn into it for the copy to the screen (its old
   square is copied too when only parts change), then taken out again, so
   autotest shots leave it out as the reference's X screenshots do. */
static void Present(const unsigned short *pixels, unsigned int pitch, unsigned int width, unsigned int height,
                    const RECT *rects, unsigned int count)
{
    unsigned short *picture = (unsigned short *)pixels;
    RECT list[66], pointer = {0, 0, 0, 0};
    unsigned int index;
    int drawn;

    if (SDL_GetWindowSurface(gSdlWindow) == NULL || gColumnMap == NULL)
        return;
    RA2_PROF_BEGIN(RA2_PROF_PRESENT);
    if ((int)width != gGameWidth || (int)height != gGameHeight)
        SetMode(width, height);
    RA2CursorTakeChange();
    drawn = RA2CursorDraw(picture, pitch, (int)width, (int)height, (int)gMouseX, (int)gMouseY, &pointer);
    if (rects != NULL && count + 2 <= sizeof(list) / sizeof(list[0]) && (drawn || gPointerShown)) {
        for (index = 0; index < count; ++index)
            list[index] = rects[index];
        if (gPointerShown)
            list[count++] = gPointerRect;
        if (drawn)
            list[count++] = pointer;
        rects = list;
    }
    PresentRects(pixels, pitch, width, height, rects, count);
    RA2CursorUndraw(picture, pitch);
    gPointerShown = drawn;
    gPointerRect = pointer;
    gPointerX = gMouseX;
    gPointerY = gMouseY;
    gPresented = 1;
    RA2_PROF_END(RA2_PROF_PRESENT);
    RA2ProfFrame();
    RA2AutotestPresented();
}

/* Between pictures: the pointer moved or changed, so only its old and new
   squares go to the screen (two 32x32 copies). */
static void RefreshPointer(void)
{
    unsigned int width, height, pitch;
    unsigned short *picture;
    RECT list[2], pointer = {0, 0, 0, 0};
    unsigned int count = 0;
    int drawn;

    if (!gPresented || gColumnMap == NULL)
        return;
    if (!RA2CursorTakeChange() && gMouseX == gPointerX && gMouseY == gPointerY)
        return;
    picture = (unsigned short *)RA2DDrawPrimary(&width, &height, &pitch);
    if (picture == NULL || (int)width != gGameWidth || (int)height != gGameHeight)
        return;
    drawn = RA2CursorDraw(picture, pitch, (int)width, (int)height, (int)gMouseX, (int)gMouseY, &pointer);
    if (gPointerShown)
        list[count++] = gPointerRect;
    if (drawn)
        list[count++] = pointer;
    if (count > 0)
        PresentRects(picture, pitch, width, height, list, count);
    RA2CursorUndraw(picture, pitch);
    gPointerShown = drawn;
    gPointerRect = pointer;
    gPointerX = gMouseX;
    gPointerY = gMouseY;
}

/* ------------------------------------------------------------------ */

int RA2PlatformInitialize(void)
{
    SDL_Surface *surface;

    /* Before SDL_Init, which takes the desktop size. */
#ifdef macintosh
    /* Yield to other processes every 10 s by default: each yield can lose
       the CPU for a quarter of a second to a background server (RumpusFTP;
       measured in Siedler 4 PPC, its findings "Game loop and yields"). */
    Mac_YieldTicks = 600;
#endif
    LoadOptions();
    atexit(CloseLog); /* perf (Phase 5): lines logged after the shutdown */
    if (gRestoreDisplayOnly) {
        RestoreSavedDisplay();
        CloseLog();
        return 0;
    }
#ifdef macintosh
    InstallExceptionHandler(CrashHandler);
#endif
    /* Millions of colors make every picture slow: ask the player first
       (switch, go on or quit). Not in scripted runs. */
    if (gColorCheck && gAutotestScript[0] == 0 &&
        !ColorCheck((unsigned long)gGameWidth, (unsigned long)gGameHeight, gSwitchDisplay,
#if defined(RA2_LANGUAGE_GERMAN)
                    1,
#else
                    0,
#endif
                    gColorCheck == 2, SwitchDisplay, RA2Log)) {
        CloseLog();
        return 0;
    }
    if (gSwitchDisplay)
        SwitchDisplay((unsigned long)gGameWidth, (unsigned long)gGameHeight);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) {
        RestoreDisplay();
        return 0;
    }
    RA2Log("RA2 PPC startup (language %s)",
#if defined(RA2_LANGUAGE_GERMAN)
            "german"
#else
            "english"
#endif
    );
    gSdlWindow = SDL_CreateWindow(
#if defined(RA2_LANGUAGE_GERMAN)
                                  "Alarmstufe Rot 2",
#else
                                  "Red Alert 2",
#endif
                                   SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, gGameWidth,
                                  gGameHeight, SDL_WINDOW_SHOWN);
    if (gSdlWindow == NULL) {
        RA2LogAlways("shell: SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 0;
    }
    if (gScaleMode != SCALE_WINDOW) {
        if (SDL_SetWindowFullscreen(gSdlWindow, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
            RA2Log("shell: full screen failed: %s", SDL_GetError());
#ifdef macintosh
        /* The full screen window lies under the menu bar otherwise. */
        HideMenuBar();
#endif
        HideControlStrip();
    }
    surface = SDL_GetWindowSurface(gSdlWindow);
    if (surface != NULL) {
        RA2Log("shell: window surface format %s", SDL_GetPixelFormatName(surface->format->format));
        /* The game draws the screen's own format, so presenting copies. */
        RA2DDrawSetRGB555(surface->format->format == SDL_PIXELFORMAT_RGB555);
    }
    Layout();
    /* The game draws its own mouse pointer (WWMouseClass) or the shell
       draws the Windows one (cursor.c). The classic Mac backend does not
       hide the arrow for SDL_ShowCursor, so the Toolbox does. */
    SDL_ShowCursor(SDL_DISABLE);
#ifdef macintosh
    HideCursor();
#endif
    gpRA2GetCursorPos = CursorPos;
    gpRA2SetCursorPos = SetPointerPos;
    gpRA2PumpEvents = PumpEvents;
    gpRA2DDPresent = Present;
    gpRA2DDSetMode = SetMode;
    gpRA2DDPrimaryMemory = PrimaryMemory;
    RA2ProfInit(gProfileFrames, gProfileLabel);
#ifdef RA2_PROFILE
    Mac_YieldHook = YieldHook;
    LogProcesses();
#endif
    RA2AutotestInit(gAutotestScript);
    if (gRecordInput)
        RA2RecordInit();
    return 1;
}

void RA2PlatformShutdown(void)
{
    RA2AutotestShutdown();
#ifdef RA2_PROFILE
    LogProcesses();
#endif
    RA2ProfShutdown();
    RA2DSoundShutdown();
    RestoreControlStrip();
#ifdef macintosh
    InitCursor();
    ShowMenuBar();
#endif
    if (gSdlWindow)
        SDL_DestroyWindow(gSdlWindow);
    gSdlWindow = NULL;
    SDL_Quit();
    RestoreDisplay();
    CloseLog(); /* perf (Phase 5): the buffered log */
}

int main(int argc, char *argv[])
{
    int result;

    (void)argc;
    (void)argv;
    if (!RA2PlatformInitialize())
        return 1;
    result = WinMain((HINSTANCE)1, NULL, RA2WinMainArguments(), SW_SHOWNORMAL);
    RA2Log("shell: WinMain returned %d", result);
    RA2PlatformShutdown();
    return result;
}
