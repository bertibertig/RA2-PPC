/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* The platform symbols the CSF host test links instead of the platform
   layer: the log (to stderr when CSF_TEST_LOG is set), the INI cache and
   file mappings win32_file.c refers to, and MessageBoxA. */

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "win32.h"

void RA2Log(const char *format, ...)
{
    va_list args;
    if (getenv("CSF_TEST_LOG") == NULL)
        return;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
}

void RA2IniInvalidate(void)
{
}

int RA2CloseMapping(void *handle)
{
    (void)handle;
    return 0;
}

int MessageBoxA(HWND window, LPCSTR text, LPCSTR caption, UINT type)
{
    (void)window;
    printf("MSGBOX caption=\"%s\" text=\"%s\" type=%u\n", caption, text, type);
    return 1;
}
