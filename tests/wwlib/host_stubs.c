/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* The few platform symbols win32_file.c needs that the WWLib host test
   does not link (log, INI cache, file mappings). */

#include "win32.h"


void RA2Log(const char *format, ...)
{
    (void)format;
}

void RA2IniInvalidate(void)
{
}

int RA2CloseMapping(void *handle)
{
    (void)handle;
    return 0;
}
