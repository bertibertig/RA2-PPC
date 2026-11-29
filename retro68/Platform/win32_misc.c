/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: Win32 odds and ends game.exe imports (see win32.h): the x87
 * control word (PowerPC uses IEEE double throughout; the game's value is
 * only remembered), machine and user names, wsprintfA/_snprintf and the
 * thread id. The registry is win32_registry.c. Taken over from Siedler 4
 * PPC. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ra2_platform.h"

static unsigned int gControlWord = 0x9001F; /* MSVC default: 53-bit, all masked */

/* Only one copy of the port runs at a time (the Process Manager starts an
   application once), so the game's "already running" mutex never exists. */
HANDLE OpenMutexA(DWORD access, BOOL inherit, LPCSTR name)
{
    (void)access; (void)inherit; (void)name;
    return NULL;
}

unsigned int _controlfp(unsigned int newValue, unsigned int mask)
{
    gControlWord = (gControlWord & ~mask) | (newValue & mask);
    return gControlWord;
}

static BOOL CopyName(LPSTR buffer, LPDWORD size, const char *name)
{
    size_t length = strlen(name);

    if (buffer == NULL || size == NULL || *size <= length) {
        if (size)
            *size = (DWORD)length + 1;
        return FALSE;
    }
    memcpy(buffer, name, length + 1);
    *size = (DWORD)length;
    return TRUE;
}

BOOL GetComputerNameA(LPSTR buffer, LPDWORD size)
{
    return CopyName(buffer, size, "MACINTOSH");
}

BOOL GetUserNameA(LPSTR buffer, LPDWORD size)
{
    return CopyName(buffer, size, "Commander");
}

/* wsprintfA writes at most 1024 characters. */
int wsprintfA(LPSTR buffer, LPCSTR format, ...)
{
    va_list arguments;
    int written;

    va_start(arguments, format);
    written = vsnprintf(buffer, 1025, format, arguments);
    va_end(arguments);
    return written > 1024 ? 1024 : written;
}

/* MSVC _snprintf: no terminator when the text fills the buffer, -1 when
   it was truncated. */
int _snprintf(char *buffer, size_t count, const char *format, ...)
{
    char text[4096];
    va_list arguments;
    int length;

    va_start(arguments, format);
    length = vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    if (length < 0)
        return -1;
    if ((size_t)length > count) {
        memcpy(buffer, text, count);
        return -1;
    }
    memcpy(buffer, text, (size_t)length < count ? (size_t)length + 1 : count);
    return length;
}

DWORD GetCurrentThreadId(void)
{
    return 0x160; /* one thread; the value Windows logged in the reference */
}

/* The test settings of the autotest command "env" (ra2_platform.h). */
#define RA2_ENV_MAX 16
static struct {
    char name[32];
    char value[64];
} gEnv[RA2_ENV_MAX];
static int gEnvCount;

void RA2SetEnv(const char *name, const char *value)
{
    int i;

    for (i = 0; i < gEnvCount; i++)
        if (strcmp(gEnv[i].name, name) == 0)
            break;
    if (i == gEnvCount) {
        if (gEnvCount == RA2_ENV_MAX)
            return;
        gEnvCount++;
    }
    strncpy(gEnv[i].name, name, sizeof(gEnv[i].name) - 1);
    gEnv[i].name[sizeof(gEnv[i].name) - 1] = 0;
    strncpy(gEnv[i].value, value, sizeof(gEnv[i].value) - 1);
    gEnv[i].value[sizeof(gEnv[i].value) - 1] = 0;
}

const char *RA2GetEnv(const char *name)
{
    int i;

    for (i = 0; i < gEnvCount; i++)
        if (strcmp(gEnv[i].name, name) == 0)
            return gEnv[i].value;
    return getenv(name);
}
