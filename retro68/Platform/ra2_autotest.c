/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the autotest runner (see ra2_autotest.h), taken over from
 * Siedler 4 PPC (itself from JA2 PPC's ja2_autotest.c); Siedler 4's game
 * commands (view, camera, tile, entities, net) are left out until RA2's
 * counterparts exist. It runs from the shell's event pump, which
 * the platform layer calls wherever the game polls input (PeekMessage,
 * GetAsyncKeyState in the movie loop), so it also works while a movie
 * plays.
 *
 * Script format, one command per line, '#' starts a comment:
 *
 *   wait <ms>            pause the script (game keeps running)
 *   frames <n>           pause for n pictures shown
 *   wait_log <text>      pause until the game logs a line containing
 *                        <text> (e.g. the game loop's start: the map load
 *                        takes ~1 s on the host, over a minute on a G3);
 *                        a line logged since the last wait/wait_log
 *                        (e.g. during a key's hold) counts too
 *   expect_log <ms> <text>  the game must log a line containing <text>
 *                        within <ms> from here (the script goes on); if
 *                        it does not, the test fails at once (e.g. the
 *                        map read after "Spiel starten": a wrong map
 *                        fails instead of hanging in a later wait_log)
 *   fail_log <text>      every later log line containing <text> is a
 *                        failure (as on the host, e.g. "FAILED")
 *   move <x> <y>         move the mouse to game picture coordinates
 *   click <x> <y> [right]
 *   down|up <x> <y> [right]  press or release a button there (drags)
 *   key <name> [ms]      SDL key name (Escape, Return, Space, Q, F1, ...);
 *                        held for 150 ms (or ms), as the movie loop polls
 *                        the key's down state
 *   shot <name>          save the next picture (after 500 ms without one:
 *                        the current one) (the game's own primary
 *                        surface, 640x480 or 800x600, before scaling) to
 *                        <name>.bmp; the game draws its pointer itself,
 *                        so it is in the picture as in ra2ref;
 *                        "shot <name> pointer" adds the Windows pointer
 *                        of the front end (cursor.c)
 *   mark <label>         profiler marker (profile builds) + log line
 *   log <text>           log line
 *   seed <n>             reseed the game's rand() (MSVC generator)
 *   env <name> <value>   a port test setting the game reads instead of an
 *                        environment variable (RA2GetEnv): RA2_SEED (the
 *                        skirmish seed, as ra2ref's 0x00A40D3C),
 *                        RA2_AI_COUNTRY, RA2_START_CHECK, RA2_VIEW_CENTER;
 *                        before the game reads it (the seed: before the
 *                        skirmish starts)
 *   file <windows path>  fail unless the game would find that file (the
 *                        platform's path mapping, HFS short names)
 *   trace                the logic trace on (RA2TRACE.txt), before the game
 *                        starts to have its init lines too
 *   tick <n>             pause the script until logic tick n has run, so that
 *                        the next input reaches the same tick as in the
 *                        reference
 *   timeout <s>          watchdog, quits with result=timeout (default 600)
 *   quit                 end the test and quit the game
 *   expect_exit          the game quits by itself next (e.g. "Spiel
 *                        beenden"): the script stops here and the exit
 *                        counts as the end of the test
 *
 * Recording (options.cfg record_input=1, playtests): the player's own
 * input is written to RA2INPUT.txt in this format, so that a playtest can
 * be run again as a script (docs/playtest.md): "tick <n>" when the logic
 * tick moved since the last input, else "wait <ms>", then "down"/"up"
 * with the game picture position and "key <name>". A "# t=<ms>" comment
 * before each input gives the time since the start (screenshots taken by
 * tools/playtest.sh shot carry the same clock).
 *
 * Screen checks (expect/waitfor in JA2) follow once the game's screens are
 * reconstructed. The end of the script behaves like "quit". */

#include "ra2_autotest.h"

#include <SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ra2_platform.h"
#include "ra2_prof.h"
#include "ra2_trace.h"

/* The DirectDraw primary surface and its format (ddraw.cpp). */
const unsigned short *RA2DDrawPrimary(unsigned int *width, unsigned int *height, unsigned int *pitch);
int RA2DDrawIsRGB555(void);

#define AUTOTEST_MAX_LINES 8192
#define AUTOTEST_LINE_LENGTH 96
#define AUTOTEST_LOG_NAME "RA2AUTOTEST.log"
#define AUTOTEST_KEY_HOLD_MS 150

static int gActive;
static int gQuit;
static char (*gLines)[AUTOTEST_LINE_LENGTH];
static int gLineCount;
static int gNextLine;
#define AUTOTEST_SHOT_IDLE_MS 500
static Uint32 gStartTicks;
static Uint32 gWaitUntilTicks;
static char gWaitLog[96];
/* The lines logged since the last wait or wait_log began (as host.c): a
   wait_log for a line that came while the script was still at an earlier
   command (e.g. during a key's hold) does not wait forever. */
#define AUTOTEST_RECENT_LINES 32
static char gRecent[AUTOTEST_RECENT_LINES][96];
static int gRecentCount;
static char gExpectLog[96]; /* expect_log: the text still awaited */
static char gFailLog[96];   /* fail_log: a text no later line may have */
static Uint32 gExpectUntil;
static Uint32 gShotRequested; /* SDL_GetTicks() of the pending "shot" */
static unsigned long gWaitFrames;
static unsigned int gWaitLogicTick;
static unsigned long gFrame;
static Uint32 gTimeoutMs = 600000;
static int gFailures;
static int gExpectExit; /* expect_exit: the game's own exit ends the test */
static int gShots;
static int gMouseX, gMouseY;
static SDL_Keycode gHeldKey = SDLK_UNKNOWN;
static Uint32 gReleaseTicks;
static char gPendingShot[32];
static int gShotPointer; /* "shot <name> pointer": with the Windows pointer */

static void AutotestLog(const char *format, ...)
{
    va_list arguments;
    char line[200];
    FILE *file;

    va_start(arguments, format);
    vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    RA2Log("autotest: %s", line);
    file = fopen(AUTOTEST_LOG_NAME, "a");
    if (file != NULL) {
        fprintf(file, "t=%lu f=%lu %s\n", (unsigned long)(SDL_GetTicks() - gStartTicks), gFrame, line);
        fclose(file);
    }
}

void RA2AutotestInit(const char *script)
{
    FILE *file;
    char line[AUTOTEST_LINE_LENGTH];

    if (script == NULL || *script == 0)
        return;
    remove(AUTOTEST_LOG_NAME);
    gStartTicks = SDL_GetTicks();
    file = fopen(script, "r");
    if (file == NULL) {
        AutotestLog("result=error script %s not found", script);
        gQuit = 1;
        return;
    }
    gLines = malloc(sizeof(*gLines) * AUTOTEST_MAX_LINES);
    if (gLines == NULL) {
        fclose(file);
        AutotestLog("result=error out of memory");
        gQuit = 1;
        return;
    }
    while (gLineCount < AUTOTEST_MAX_LINES && fgets(line, sizeof(line), file) != NULL) {
        char *text = line;
        char *end;
        size_t length = strlen(line);

        /* A line longer than the buffer (a long comment): drop its rest,
           which fgets would otherwise return as a command of its own. */
        if (length > 0 && line[length - 1] != '\n' && !feof(file)) {
            int c;
            while ((c = fgetc(file)) != EOF && c != '\n')
                ;
        }
        while (*text == ' ' || *text == '\t')
            ++text;
        end = text + strlen(text);
        while (end > text && (end[-1] == '\r' || end[-1] == '\n' || end[-1] == ' ' || end[-1] == '\t'))
            --end;
        *end = 0;
        if (*text == 0 || *text == '#')
            continue;
        strcpy(gLines[gLineCount++], text);
    }
    fclose(file);
    gActive = 1;
    AutotestLog("start script=%s commands=%d", script, gLineCount);
}

int RA2AutotestActive(void)
{
    return gActive;
}

int RA2AutotestShouldQuit(void)
{
    return gQuit;
}

static void PushMouseMotion(int x, int y)
{
    SDL_Event event;

    memset(&event, 0, sizeof(event));
    event.type = SDL_MOUSEMOTION;
    event.motion.x = x;
    event.motion.y = y;
    event.motion.xrel = x - gMouseX;
    event.motion.yrel = y - gMouseY;
    gMouseX = x;
    gMouseY = y;
    SDL_PushEvent(&event);
}

static void PushMouseButton(Uint32 type, Uint8 button, int x, int y)
{
    SDL_Event event;

    memset(&event, 0, sizeof(event));
    event.type = type;
    event.button.button = button;
    event.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
    event.button.clicks = 1;
    event.button.x = x;
    event.button.y = y;
    SDL_PushEvent(&event);
}

static void PushKey(Uint32 type, SDL_Keycode key)
{
    SDL_Event event;

    memset(&event, 0, sizeof(event));
    event.type = type;
    event.key.state = type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
    event.key.keysym.sym = key;
    event.key.keysym.scancode = SDL_GetScancodeFromKey(key);
    SDL_PushEvent(&event);
}

/* The game picture as a bottom-up 24-bit BMP (RGB565 or RGB555 source). */
static int SaveShot(const char *path)
{
    unsigned int width, height, pitch, x, y;
    const unsigned short *pixels = RA2DDrawPrimary(&width, &height, &pitch);
    unsigned long rowBytes, size;
    POINT mouse;
    RECT drawn;
    int rgb555 = RA2DDrawIsRGB555();
    unsigned char header[54], *row;
    FILE *file;

    if (pixels == NULL)
        return 0;
    if (gShotPointer) {
        /* cursor.c draws the pointer only into the picture it presents. */
        GetCursorPos(&mouse);
        RA2CursorDraw((unsigned short *)pixels, pitch, (int)width, (int)height, (int)mouse.x, (int)mouse.y,
                      &drawn);
    }
    rowBytes = (width * 3 + 3) & ~3UL;
    size = 54 + rowBytes * height;
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    RA2WriteLE32(header + 2, (unsigned int)size);
    RA2WriteLE32(header + 10, 54);
    RA2WriteLE32(header + 14, 40);
    RA2WriteLE32(header + 18, width);
    RA2WriteLE32(header + 22, height);
    RA2WriteLE16(header + 26, 1);
    RA2WriteLE16(header + 28, 24);
    RA2WriteLE32(header + 34, (unsigned int)(rowBytes * height));
    row = (unsigned char *)calloc(1, rowBytes);
    file = row ? fopen(path, "wb") : NULL;
    if (file == NULL) {
        free(row);
        if (gShotPointer)
            RA2CursorUndraw((unsigned short *)pixels, pitch);
        return 0;
    }
    fwrite(header, 1, sizeof(header), file);
    for (y = height; y-- > 0;) {
        const unsigned short *from = (const unsigned short *)((const unsigned char *)pixels + y * pitch);
        for (x = 0; x < width; ++x) {
            unsigned short p = from[x];
            unsigned r, g, b;

            if (rgb555) {
                r = (p >> 10) & 0x1F;
                g = (p >> 4) & 0x3E; /* 5 bits widened to the 6-bit scale */
                g |= g >> 5;
            } else {
                r = (p >> 11) & 0x1F;
                g = (p >> 5) & 0x3F;
            }
            b = p & 0x1F;
            row[x * 3] = (unsigned char)((b << 3) | (b >> 2));
            row[x * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
            row[x * 3 + 2] = (unsigned char)((r << 3) | (r >> 2));
        }
        fwrite(row, 1, rowBytes, file);
    }
    fclose(file);
    free(row);
    if (gShotPointer)
        RA2CursorUndraw((unsigned short *)pixels, pitch);
    return 1;
}

static void TakeShot(const char *name)
{
    char path[32];

    /* HFS names are limited to 31 characters. */
    snprintf(path, sizeof(path), "%.27s.bmp", name);
    if (!SaveShot(path)) {
        ++gFailures;
        AutotestLog("FAIL shot %s", path);
        return;
    }
    ++gShots;
    AutotestLog("shot %s", path);
}


void RA2AutotestPresented(void)
{
    if (!gActive)
        return;
    ++gFrame;
    if (gWaitFrames > 0)
        --gWaitFrames;
    if (gPendingShot[0]) {
        TakeShot(gPendingShot);
        gPendingShot[0] = 0;
    }
}

static void Finish(const char *reason)
{
    if (gExpectLog[0] != 0) {
        ++gFailures;
        AutotestLog("FAIL expect_log: no line with '%s'", gExpectLog);
        gExpectLog[0] = 0;
    }
    AutotestLog("result=%s failures=%d shots=%d frames=%lu",
                gFailures == 0 && strcmp(reason, "done") == 0 ? "pass" : reason, gFailures, gShots, gFrame);
    RA2TraceFlush();
    gActive = 0;
    gQuit = 1;
}

/* Runs one command. Returns 1 when the script must yield. */
static int RunCommand(char *line)
{
    char *command = strtok(line, " \t");
    char *argument = strtok(NULL, "");
    int x = 0, y = 0;
    char extra[16] = "";

    while (argument != NULL && (*argument == ' ' || *argument == '\t'))
        ++argument;
    if (argument == NULL)
        argument = "";
    if (strcmp(command, "wait") == 0) {
        gRecentCount = 0;
        gWaitUntilTicks = SDL_GetTicks() + (Uint32)strtoul(argument, NULL, 10);
        return 1;
    }
    if (strcmp(command, "wait_log") == 0) {
        int i;

        strncpy(gWaitLog, argument, sizeof(gWaitLog) - 1);
        gWaitLog[sizeof(gWaitLog) - 1] = 0;
        for (i = 0; i < gRecentCount && i < AUTOTEST_RECENT_LINES; i++)
            if (gWaitLog[0] != 0 && strstr(gRecent[i], gWaitLog) != NULL) {
                AutotestLog("wait_log: '%s' came already", gWaitLog);
                gWaitLog[0] = 0;
            }
        gRecentCount = 0;
        return gWaitLog[0] != 0;
    }
    if (strcmp(command, "expect_log") == 0) {
        char *text;
        unsigned long ms = strtoul(argument, &text, 10);

        while (*text == ' ' || *text == '\t')
            ++text;
        if (ms == 0 || *text == 0) {
            ++gFailures;
            AutotestLog("FAIL expect_log needs <ms> <text>: %s", argument);
            return 0;
        }
        /* Logged before it is armed: the line names the text itself. */
        AutotestLog("expect_log %lu ms: %s", ms, text);
        strncpy(gExpectLog, text, sizeof(gExpectLog) - 1);
        gExpectLog[sizeof(gExpectLog) - 1] = 0;
        gExpectUntil = SDL_GetTicks() + (Uint32)ms;
        return 0;
    }
    if (strcmp(command, "fail_log") == 0) {
        strncpy(gFailLog, argument, sizeof(gFailLog) - 1);
        gFailLog[sizeof(gFailLog) - 1] = 0;
        return 0;
    }
    if (strcmp(command, "trace") == 0) {
        RA2TraceOpen();
        return 0;
    }
    if (strcmp(command, "tick") == 0) {
        gWaitLogicTick = (unsigned int)strtoul(argument, NULL, 10);
        return 1;
    }
    if (strcmp(command, "frames") == 0) {
        gWaitFrames = strtoul(argument, NULL, 10);
        return 1;
    }
    if (strcmp(command, "move") == 0 && sscanf(argument, "%d %d", &x, &y) == 2) {
        RA2ShellGameToWindow(&x, &y);
        PushMouseMotion(x, y);
        return 1;
    }
    if (strcmp(command, "click") == 0 && sscanf(argument, "%d %d %15s", &x, &y, extra) >= 2) {
        Uint8 button = strcmp(extra, "right") == 0 ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;

        AutotestLog("click %d,%d", x, y);
        RA2ShellGameToWindow(&x, &y);
        PushMouseMotion(x, y);
        PushMouseButton(SDL_MOUSEBUTTONDOWN, button, x, y);
        PushMouseButton(SDL_MOUSEBUTTONUP, button, x, y);
        return 1;
    }
    if ((strcmp(command, "down") == 0 || strcmp(command, "up") == 0) &&
        sscanf(argument, "%d %d %15s", &x, &y, extra) >= 2) {
        Uint8 button = strcmp(extra, "right") == 0 ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;

        AutotestLog("%s %d,%d", command, x, y);
        RA2ShellGameToWindow(&x, &y);
        PushMouseMotion(x, y);
        PushMouseButton(command[0] == 'd' ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP, button, x, y);
        return 1;
    }
    if (strcmp(command, "key") == 0) {
        /* "key <name> <ms>": held that long (the last word all digits). */
        unsigned long hold = AUTOTEST_KEY_HOLD_MS;
        char *last = strrchr(argument, ' ');
        SDL_Keycode key;

        if (last != NULL && last[1] != 0 && strspn(last + 1, "0123456789") == strlen(last + 1)) {
            hold = strtoul(last + 1, NULL, 10);
            *last = 0;
        }
        key = SDL_GetKeyFromName(argument);

        if (key == SDLK_UNKNOWN) {
            ++gFailures;
            AutotestLog("FAIL unknown key name '%s'", argument);
            return 0;
        }
        PushKey(SDL_KEYDOWN, key);
        gHeldKey = key;
        gReleaseTicks = SDL_GetTicks() + hold;
        AutotestLog("key %s (%lu ms)", argument, hold);
        return 1;
    }
    if (strcmp(command, "shot") == 0) {
        char *flag;

        snprintf(gPendingShot, sizeof(gPendingShot), "%s", argument);
        gShotPointer = 0;
        if ((flag = strchr(gPendingShot, ' ')) != NULL) {
            *flag++ = 0;
            gShotPointer = strcmp(flag, "pointer") == 0;
        }
        /* Taken when the next picture is shown, or after
           AUTOTEST_SHOT_IDLE_MS from the current one when the game shows
           none (a static screen). */
        gWaitFrames = 1;
        gShotRequested = SDL_GetTicks();
        return 1;
    }
    if (strcmp(command, "mark") == 0) {
        RA2_PROF_MARK(argument);
        AutotestLog("mark %s", argument);
        return 0;
    }
    if (strcmp(command, "log") == 0) {
        AutotestLog("log %s", argument);
        return 0;
    }
    if (strcmp(command, "seed") == 0) {
        RA2Srand((unsigned int)strtoul(argument, NULL, 10));
        AutotestLog("seed %s", argument);
        return 0;
    }
    if (strcmp(command, "env") == 0) {
        char name[32], value[64];
        if (sscanf(argument, "%31s %63s", name, value) == 2) {
            RA2SetEnv(name, value);
            AutotestLog("env %s %s", name, value);
        } else {
            ++gFailures;
            AutotestLog("FAIL env needs a name and a value: %s", argument);
        }
        return 0;
    }
    if (strcmp(command, "file") == 0) {
        long size = RA2FileSize(argument);
        if (size < 0) {
            ++gFailures;
            AutotestLog("FAIL file %s not found", argument);
        } else {
            AutotestLog("ok file %s (%ld bytes)", argument, size);
        }
        return 0;
    }
    if (strcmp(command, "timeout") == 0) {
        gTimeoutMs = (Uint32)strtoul(argument, NULL, 10) * 1000;
        return 0;
    }
    if (strcmp(command, "quit") == 0) {
        gNextLine = gLineCount;
        return 1;
    }
    if (strcmp(command, "expect_exit") == 0) {
        gExpectExit = 1;
        return 1;
    }
    ++gFailures;
    AutotestLog("FAIL bad command '%s %s'", command, argument);
    return 0;
}

void RA2AutotestStep(void)
{
    if (!gActive)
        return;
    if (gHeldKey != SDLK_UNKNOWN) {
        if ((Sint32)(SDL_GetTicks() - gReleaseTicks) < 0)
            return;
        PushKey(SDL_KEYUP, gHeldKey);
        gHeldKey = SDLK_UNKNOWN;
        return;
    }
    if (SDL_GetTicks() - gStartTicks > gTimeoutMs) {
        Finish("timeout");
        return;
    }
    if (gExpectLog[0] != 0 && (Sint32)(SDL_GetTicks() - gExpectUntil) >= 0) {
        ++gFailures;
        AutotestLog("FAIL expect_log: no line with '%s'", gExpectLog);
        gExpectLog[0] = 0;
        Finish("fail");
        return;
    }
    if (gPendingShot[0] && SDL_GetTicks() - gShotRequested >= AUTOTEST_SHOT_IDLE_MS) {
        AutotestLog("no new picture for %d ms, shot from the current one", AUTOTEST_SHOT_IDLE_MS);
        TakeShot(gPendingShot);
        gPendingShot[0] = 0;
        gWaitFrames = 0;
    }
    if (gWaitFrames > 0 || gExpectExit)
        return;
    if (gWaitLogicTick != 0) {
        if (g_nRA2LogicTick < gWaitLogicTick)
            return;
        gWaitLogicTick = 0;
    }
    if (gWaitUntilTicks != 0) {
        if ((Sint32)(SDL_GetTicks() - gWaitUntilTicks) < 0)
            return;
        gWaitUntilTicks = 0;
    }
    if (gWaitLog[0] != 0)
        return;
    while (gNextLine < gLineCount) {
        char line[AUTOTEST_LINE_LENGTH];

        strcpy(line, gLines[gNextLine++]);
        if (RunCommand(line))
            return;
    }
    Finish("done");
}

/* ------------------------------------------------------------------ */
/* Recording the player's input (record_input=1)                        */

#define RECORD_NAME "RA2INPUT.txt"

static FILE *gRecord;
static Uint32 gRecordStart;
static Uint32 gRecordLast;
static unsigned int gRecordTick;

void RA2RecordInit(void)
{
    if (gActive)
        return; /* a script plays: its own input is not the player's */
    gRecord = fopen(RECORD_NAME, "w");
    if (gRecord == NULL)
        return;
    gRecordStart = gRecordLast = SDL_GetTicks();
    fprintf(gRecord, "# RA2 PPC playtest input (record_input=1); replay: autotest=" RECORD_NAME "\n"
                     "timeout 36000\n");
    fflush(gRecord);
}

static void RecordTime(void)
{
    Uint32 now = SDL_GetTicks();

    fprintf(gRecord, "# t=%lu\n", (unsigned long)(now - gRecordStart));
    if (g_nRA2LogicTick != gRecordTick && g_nRA2LogicTick != 0) {
        gRecordTick = g_nRA2LogicTick;
        fprintf(gRecord, "tick %u\n", gRecordTick);
    } else if (now - gRecordLast >= 20) {
        fprintf(gRecord, "wait %lu\n", (unsigned long)(now - gRecordLast));
    }
    gRecordLast = now;
}

void RA2RecordButton(int down, int x, int y, int right)
{
    if (gRecord == NULL)
        return;
    RecordTime();
    fprintf(gRecord, "%s %d %d%s\n", down ? "down" : "up", x, y, right ? " right" : "");
    fflush(gRecord); /* the game may crash: keep what came before */
}

void RA2RecordKey(int key)
{
    /* Modifiers alone are no input of their own (Ctrl-click is recorded
       as the right button it becomes). */
    if (gRecord == NULL || (key >= SDLK_LCTRL && key <= SDLK_RGUI) || key == SDLK_CAPSLOCK)
        return;
    RecordTime();
    fprintf(gRecord, "key %s\n", SDL_GetKeyName((SDL_Keycode)key));
    fflush(gRecord);
}

void RA2AutotestShutdown(void)
{
    if (gRecord != NULL) {
        fprintf(gRecord, "# t=%lu end\nquit\n", (unsigned long)(SDL_GetTicks() - gRecordStart));
        fclose(gRecord);
        gRecord = NULL;
    }
    if (gActive)
        Finish(gExpectExit ? "done" : "interrupted");
    free(gLines);
    gLines = NULL;
}

/* Every log line (RA2Log/RA2LogAlways, also in release builds): ends a
   wait_log, meets an expect_log (not the runner's own lines). */
void RA2AutotestLogLine(const char *line)
{
    if (strncmp(line, "autotest: ", 10) == 0)
        return;
    if (gWaitLog[0] != 0 && strstr(line, gWaitLog) != NULL)
        gWaitLog[0] = 0;
    strncpy(gRecent[gRecentCount % AUTOTEST_RECENT_LINES], line, sizeof(gRecent[0]) - 1);
    gRecent[gRecentCount % AUTOTEST_RECENT_LINES][sizeof(gRecent[0]) - 1] = 0;
    gRecentCount++;
    if (gExpectLog[0] != 0 && strncmp(line, "autotest: ", 10) != 0 && strstr(line, gExpectLog) != NULL)
        gExpectLog[0] = 0;
    if (gFailLog[0] != 0 && strstr(line, gFailLog) != NULL) {
        ++gFailures;
        AutotestLog("FAIL fail_log: a line with '%s'", gFailLog);
    }
}
