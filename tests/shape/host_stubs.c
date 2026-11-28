/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* The platform symbols the shape host test links without the platform
   layer: the log (to stderr, so "unported:" lines show), the INI cache
   and file mappings win32_file.c refers to. */

#include "win32.h"

#include <stdarg.h>
#include <stdio.h>

void RA2Log(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fputs("LOG ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
}

void RA2LogAlways(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fputs("LOG ", stderr);
    vfprintf(stderr, format, args);
    fputc('\n', stderr);
    va_end(args);
}

void RA2IniInvalidate(void)
{
}

int RA2CloseMapping(void *handle)
{
    (void)handle;
    return 0;
}
