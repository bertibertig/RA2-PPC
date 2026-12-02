/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the shell of the 32-bit Linux host build (tools/host_run.sh)
 * in place of sdl.c: no window, no input device, the log on stderr. A
 * debugging aid (gdb, fast turnaround); the Mac stays the reference.
 * Taken over from Siedler 4 PPC.
 *
 * RA2_ROOT          bundle folder (the virtual root of all paths)
 * RA2_HOST_SECONDS  close the game window after this many seconds
 * RA2_HOST_SHOT     BMP of the primary surface, written when the window
 *                   is closed after RA2_HOST_SECONDS, or at
 * RA2_HOST_SHOT_AT  this many seconds
 * RA2_HOST_ESCAPE_AT  Escape is pressed (and released 0.2 s later)
 * RA2_HOST_AUDIO_DUMP  WAV file (22050 Hz 16-bit stereo) of what the game
 *                   plays through DirectSound (dsound.cpp); the host
 *                   build is otherwise silent
 * RA2_HOST_SCRIPT   input script, one command per line ('#' comments):
 *                   wait <ms>, tick <n>, trace, move <x> <y>, click <x> <y>,
 *                   down|up <x> <y> [right] (game picture coordinates),
 *                   key <Escape|Return|Space|letter|...>,
 *                   shot <file.bmp> [pointer] (with the Windows pointer
 *                   as the screen would show it, cursor.c),
 *                   env <name> <value> (RA2GetEnv, ra2_platform.h),
 *                   wait_log <text>, expect_log <ms> <text>,
 *                   fail_log <text> (a later line with it: result=fail),
 *                   timeout <s> (from the start; result=timeout), quit;
 *                   the window closes at its end, after the line
 *                   "host script: result=pass|fail|timeout" (exit code
 *                   1 unless pass)
 */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <malloc.h>

#include "ra2_trace.h"
#include "win32.h"
#include "ddraw.h"
#include "fps.h"
#include "ra2_autotest.h"
#include "ra2_platform.h"

static DWORD gStartTick;
static DWORD gRunMilliseconds;
static int gCloseSent;

/* The script's wait_log text: the script pauses until a log line has it. */
static char gWaitLog[96];

/* m5.6: the newest lines logged since the script's last wait or wait_log began,
   so that a wait_log for a line that came while a fast load ran through
   the previous commands does not wait forever. */
#define RECENT_LINES 64
static char gRecent[RECENT_LINES][128];
static int gRecentCount;

/* The script's own lines ("host script: wait_log <text>") name the text
   too: they never count. */
static int ScriptLine(const char *line)
{
    return strncmp(line, "host script:", 12) == 0;
}

static int RecentHas(const char *text)
{
    int i;

    /* m5.2: not the script's own echo ("host script: wait_log <text>"
       always has the text, so every wait_log passed at once). */
    for (i = 0; i < gRecentCount && i < RECENT_LINES; i++)
        if (!ScriptLine(gRecent[i]) && strstr(gRecent[i], text) != NULL)
            return 1;
    return 0;
}

/* expect_log: the text still awaited and until when (GetTickCount). */
static char gExpectLog[96];
static DWORD gExpectUntil;

/* fail_log: a text that ends the script with result=fail when a log line
   has it (e.g. the frame limit of a game the AI should have won). */
static char gFailLog[96];
static int gFailSeen;

static void WriteLog(const char *format, va_list arguments)
{
    char line[1024];

    vsnprintf(line, sizeof(line), format, arguments);
    if (gWaitLog[0] != 0 && !ScriptLine(line) && strstr(line, gWaitLog) != NULL)
        gWaitLog[0] = 0;
    if (gExpectLog[0] != 0 && !ScriptLine(line) && strstr(line, gExpectLog) != NULL)
        gExpectLog[0] = 0;
    if (gFailLog[0] != 0 && !ScriptLine(line) && strstr(line, gFailLog) != NULL)
        gFailSeen = 1;
    /* A ring: the newest RECENT_LINES lines. */
    strncpy(gRecent[gRecentCount % RECENT_LINES], line, sizeof(gRecent[0]) - 1);
    gRecent[gRecentCount % RECENT_LINES][sizeof(gRecent[0]) - 1] = 0;
    gRecentCount++;
    fprintf(stderr, "%7lu %s\n", (unsigned long)(GetTickCount() - gStartTick), line);
}

void RA2Log(const char *format, ...)
{
#if defined(RA2_DEBUG_BUILD)
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
#else
    (void)format;
#endif
}

void RA2LogAlways(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    WriteLog(format, arguments);
    va_end(arguments);
}

/* glibc's heap: the bytes in use (arena and mmap'ed blocks). */
void RA2LogMemory(const char *where)
{
    struct mallinfo2 info = mallinfo2();
    RA2LogAlways("memory: %s: in use %lu KB (arena %lu KB, mmap %lu KB)", where,
                 (unsigned long)((info.uordblks + info.hblkhd) / 1024), (unsigned long)(info.uordblks / 1024),
                 (unsigned long)(info.hblkhd / 1024));
}

static LONG gMouseX, gMouseY;

/* The primary surface as a 24-bit BMP (RGB565 expanded), with the
   Windows pointer if asked. */
static void WriteShot(const char *path, int pointer)
{
    unsigned int width, height, pitch, x, y;
    const unsigned short *pixels = RA2DDrawPrimary(&width, &height, &pitch);
    unsigned char header[54] = {'B', 'M'};
    unsigned int row = (width * 3 + 3) & ~3u, size = 54 + row * height;
    unsigned char *line;
    FILE *file;
    RECT drawn;

    if (pixels == NULL || (file = fopen(path, "wb")) == NULL)
        return;
    if (pointer)
        RA2CursorDraw((unsigned short *)pixels, pitch, (int)width, (int)height, (int)gMouseX, (int)gMouseY, &drawn);
    RECT fpsBox;
    RA2FpsDraw((unsigned short *)pixels, pitch, width, height, &fpsBox);  /* only when shown */
    RA2WriteLE32(header + 2, size);
    RA2WriteLE32(header + 10, 54);
    RA2WriteLE32(header + 14, 40);
    RA2WriteLE32(header + 18, width);
    RA2WriteLE32(header + 22, height);
    RA2WriteLE16(header + 26, 1);
    RA2WriteLE16(header + 28, 24);
    fwrite(header, 1, sizeof(header), file);
    line = (unsigned char *)calloc(row, 1);
    for (y = height; y-- > 0;) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels + y * pitch);
        for (x = 0; x < width; ++x) {
            unsigned p = from[x], r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
            line[x * 3] = (unsigned char)((b << 3) | (b >> 2));
            line[x * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
            line[x * 3 + 2] = (unsigned char)((r << 3) | (r >> 2));
        }
        fwrite(line, 1, row, file);
    }
    free(line);
    fclose(file);
    RA2FpsUndraw((unsigned short *)pixels, pitch);
    if (pointer)
        RA2CursorUndraw((unsigned short *)pixels, pitch);
    RA2Log("host: primary surface %ux%u written to %s%s", width, height, path,
           pointer && RA2CursorVisible() ? " (with the pointer)" : "");
}

/* RA2_HOST_SCRIPT: the subset of the autotest commands (ra2_autotest.c)
   the host needs to walk through the menus. */
static FILE *gScript;
static DWORD gScriptWait;
static UINT gKeyUp;
static DWORD gKeyUpAt;

static void CursorPos(LONG *x, LONG *y)
{
    *x = gMouseX;
    *y = gMouseY;
}

static void SetPointerPos(int x, int y)
{
    gMouseX = x;
    gMouseY = y;
}

static LPARAM MouseLParam(void)
{
    return (LPARAM)((gMouseY << 16) | (gMouseX & 0xffff));
}

static unsigned int gScriptTick;
static DWORD gScriptTimeout; /* "timeout <s>": GetTickCount() limit, 0 none */
static int gScriptFailed;

/* The script's end: its result, then the window closes. */
static void ScriptFinish(const char *result)
{
    if (gScript != NULL)
        fclose(gScript);
    gScript = NULL;
    if (gExpectLog[0] != 0 && strcmp(result, "pass") == 0) {
        RA2LogAlways("host script: FAIL expect_log: no line with '%s'", gExpectLog);
        result = "fail";
    }
    gExpectLog[0] = 0;
    gScriptFailed = strcmp(result, "pass") != 0;
    RA2LogAlways("host script: result=%s, closing the window", result);
    PostMessageA(RA2MainWindow(), WM_CLOSE, 0, 0);
}

static void ScriptStep(void)
{
    char line[512], command[16], argument[480], name[32], value[64];
    int x, y;

    if (gKeyUp && GetTickCount() >= gKeyUpAt) {
        RA2SetKeyState((int)gKeyUp, 0);
        RA2PostInput(WM_KEYUP, gKeyUp, 0xC0000001);
        gKeyUp = 0;
    }
    if (gScript != NULL && RA2MainWindow()) {
        if (gFailSeen) {
            RA2LogAlways("host script: FAIL fail_log: a line with '%s'", gFailLog);
            gFailSeen = 0;
            gExpectLog[0] = 0;
            ScriptFinish("fail");
            return;
        }
        if (gScriptTimeout != 0 && (long)(GetTickCount() - gScriptTimeout) >= 0) {
            ScriptFinish("timeout");
            return;
        }
        if (gExpectLog[0] != 0 && (long)(GetTickCount() - gExpectUntil) >= 0) {
            RA2LogAlways("host script: FAIL expect_log: no line with '%s'", gExpectLog);
            gExpectLog[0] = 0;
            ScriptFinish("fail");
            return;
        }
    }
    while (gScript != NULL && GetTickCount() >= gScriptWait && g_nRA2LogicTick >= gScriptTick && gWaitLog[0] == 0 &&
           RA2MainWindow()) {
        gScriptTick = 0;               /* reached; the next game counts from 0 again */
        if (!fgets(line, sizeof(line), gScript)) {
            ScriptFinish("pass");
            return;
        }
        if (line[0] == '#' || sscanf(line, "%15s %479[^\n]", command, argument) < 1)
            continue;
        RA2Log("host script: %s", strtok(line, "\n"));
        if (strcmp(command, "trace") == 0) {
            RA2TraceOpen();
        } else if (strcmp(command, "tick") == 0) {
            gScriptTick = (unsigned int)atoi(argument);
        } else if (strcmp(command, "wait_log") == 0) {
            strncpy(gWaitLog, argument, sizeof(gWaitLog) - 1);
            gWaitLog[sizeof(gWaitLog) - 1] = 0;
            if (RecentHas(gWaitLog))
                gWaitLog[0] = 0;
            gRecentCount = 0;
        } else if (strcmp(command, "expect_log") == 0) {
            char *text;
            unsigned long ms = strtoul(argument, &text, 10);

            while (*text == ' ' || *text == '\t')
                ++text;
            if (ms == 0 || *text == 0) {
                RA2LogAlways("host script: FAIL expect_log needs <ms> <text>");
                ScriptFinish("fail");
                return;
            }
            strncpy(gExpectLog, text, sizeof(gExpectLog) - 1);
            gExpectLog[sizeof(gExpectLog) - 1] = 0;
            gExpectUntil = GetTickCount() + (DWORD)ms;
        } else if (strcmp(command, "fail_log") == 0) {
            strncpy(gFailLog, argument, sizeof(gFailLog) - 1);
            gFailLog[sizeof(gFailLog) - 1] = 0;
        } else if (strcmp(command, "timeout") == 0) {
            gScriptTimeout = gStartTick + (DWORD)atoi(argument) * 1000;
        } else if (strcmp(command, "quit") == 0) {
            ScriptFinish("pass");
            return;
        } else if (strcmp(command, "wait") == 0) {
            gRecentCount = 0;
            gScriptWait = GetTickCount() + (DWORD)atoi(argument);
        } else if (strcmp(command, "move") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            gMouseX = x;
            gMouseY = y;
            RA2PostInput(WM_MOUSEMOVE, 0, MouseLParam());
        } else if (strcmp(command, "click") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
            gMouseX = x;
            gMouseY = y;
            RA2PostInput(WM_MOUSEMOVE, 0, MouseLParam());
            RA2PostInput(WM_LBUTTONDOWN, MK_LBUTTON, MouseLParam());
            RA2PostInput(WM_LBUTTONUP, 0, MouseLParam());
        } else if ((strcmp(command, "down") == 0 || strcmp(command, "up") == 0) &&
                   sscanf(argument, "%d %d", &x, &y) == 2) {
            int right = strstr(argument, "right") != NULL, down = command[0] == 'd';

            gMouseX = x;
            gMouseY = y;
            RA2SetKeyState(right ? VK_RBUTTON : VK_LBUTTON, down);
            RA2PostInput(WM_MOUSEMOVE, 0, MouseLParam());
            RA2PostInput(right ? (down ? WM_RBUTTONDOWN : WM_RBUTTONUP) : (down ? WM_LBUTTONDOWN : WM_LBUTTONUP),
                        0, MouseLParam());
        } else if (strcmp(command, "key") == 0) {
            UINT key = strcmp(argument, "Escape") == 0 ? VK_ESCAPE : strcmp(argument, "Return") == 0 ? VK_RETURN
                     : strcmp(argument, "Space") == 0 ? VK_SPACE : strcmp(argument, "Left") == 0 ? VK_LEFT
                     : strcmp(argument, "Right") == 0 ? VK_RIGHT : strcmp(argument, "Up") == 0 ? VK_UP
                     : strcmp(argument, "Down") == 0 ? VK_DOWN : strcmp(argument, "Backspace") == 0 ? VK_BACK
                     : strcmp(argument, "F12") == 0 ? VK_F12
                     : strncmp(argument, "Keypad ", 7) == 0 ? (UINT)(VK_NUMPAD0 + argument[7] - '0')
                     : (UINT)(unsigned char)argument[0];

            RA2SetKeyState((int)key, 1);
            RA2PostInput(WM_KEYDOWN, key, 0x00000001);
            gKeyUp = key;
            gKeyUpAt = GetTickCount() + 150;
        } else if (strcmp(command, "shot") == 0) {
            char *flag = strchr(argument, ' ');

            if (flag != NULL)
                *flag++ = 0;
            WriteShot(argument, flag != NULL && strcmp(flag, "pointer") == 0);
        } else if (strcmp(command, "env") == 0 && sscanf(argument, "%31s %63s", name, value) == 2) {
            RA2SetEnv(name, value);
        } else if (strcmp(command, "expect_exit") == 0) {
            /* The game quits by itself: no more commands, no WM_CLOSE. */
            gScriptWait = 0xFFFFFFFFUL;
            return;
        } else {
            RA2Log("host script: unknown command %s", command);
        }
    }
}

/* The Mac's autotest runner (ra2_autotest.c) is not in the host build;
   the host script stands in for it. */
int RA2AutotestActive(void)
{
    return gScript != NULL;
}

/* The host ends through RA2_HOST_SECONDS (the window is closed). */
int RA2AutotestShouldQuit(void)
{
    return 0;
}

static double EnvSeconds(const char *name)
{
    const char *value = getenv(name);
    return value && *value ? atof(value) : -1.0;
}

static void PumpEvents(BOOL wait)
{
    static int shotDone, escapeState;
    double now = (GetTickCount() - gStartTick) / 1000.0;
    double shotAt = EnvSeconds("RA2_HOST_SHOT_AT"), escapeAt = EnvSeconds("RA2_HOST_ESCAPE_AT");

    ScriptStep();
    if (shotAt >= 0 && !shotDone && now >= shotAt && getenv("RA2_HOST_SHOT")) {
        WriteShot(getenv("RA2_HOST_SHOT"), 0);
        shotDone = 1;
    }
    if (escapeAt >= 0 && escapeState == 0 && now >= escapeAt) {
        RA2Log("host: Escape pressed");
        RA2PostInput(WM_KEYDOWN, VK_ESCAPE, 0x00010001);
        escapeState = 1;
    } else if (escapeState == 1 && now >= escapeAt + 0.2) {
        RA2PostInput(WM_KEYUP, VK_ESCAPE, 0xC0010001);
        escapeState = 2;
    }
    if (gRunMilliseconds && !gCloseSent && GetTickCount() - gStartTick >= gRunMilliseconds &&
        RA2MainWindow()) {
        RA2Log("host: %lu ms elapsed, closing the window", (unsigned long)gRunMilliseconds);
        if (getenv("RA2_HOST_SHOT") && EnvSeconds("RA2_HOST_SHOT_AT") < 0)
            WriteShot(getenv("RA2_HOST_SHOT"), 0);
        PostMessageA(RA2MainWindow(), WM_CLOSE, 0, 0);
        gCloseSent = 1;
    }
    if (wait) {
        /* GetMessage with an empty queue: let the clock move on. */
        struct timespec pause = {0, 1000000};
        nanosleep(&pause, NULL);
    }
}

int RA2PlatformInitialize(void)
{
    const char *seconds = getenv("RA2_HOST_SECONDS");

    gStartTick = GetTickCount();
    if (seconds && *seconds)
        gRunMilliseconds = (DWORD)(atof(seconds) * 1000.0);
    gpRA2PumpEvents = PumpEvents;
    gpRA2GetCursorPos = CursorPos;
    gpRA2SetCursorPos = SetPointerPos;
    if (getenv("RA2_SHOW_FPS") && strcmp(getenv("RA2_SHOW_FPS"), "1") == 0)
        RA2FpsSetShown(1);  /* fps.c; the Mac's options.cfg show_fps=1 */
    if (getenv("RA2_HOST_SCRIPT") && (gScript = fopen(getenv("RA2_HOST_SCRIPT"), "r")) == NULL)
        RA2LogAlways("host: script %s not found", getenv("RA2_HOST_SCRIPT"));
    RA2Log("RA2 host build startup (root %s)", getenv("RA2_ROOT") ? getenv("RA2_ROOT") : ".");
    return 1;
}

void RA2PlatformShutdown(void)
{
    RA2DSoundShutdown(); /* closes RA2_HOST_AUDIO_DUMP */
}

int main(void)
{
    int result;

    if (!RA2PlatformInitialize())
        return 1;
    result = WinMain((HINSTANCE)1, NULL, RA2WinMainArguments(), SW_SHOWNORMAL);
    RA2Log("host: WinMain returned %d", result);
    RA2PlatformShutdown();
    return gScriptFailed ? 1 : result;
}

void RA2LoadYield(void)
{
}
