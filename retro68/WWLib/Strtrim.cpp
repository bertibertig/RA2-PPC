// RA2 PPC, GNU General Public License version 3 (LICENSE).

#include "Readline.h"

#include <string.h>

// game.exe 0x006EEF10
char *strtrim(char *buffer)
{
    if (buffer == 0) {
        return buffer;
    }
    char *source = buffer;
    while (*source != '\0' && (unsigned char)*source <= ' ') {
        source++;
    }
    if (source != buffer) {
        memmove(buffer, source, strlen(source) + 1);
    }
    // `source` keeps pointing at the same address, now inside the moved
    // text (the exe tests that byte, not the first character).
    for (int index = (int)strlen(buffer) - 1; index >= 0; index--) {
        if (*source == '\0' || (unsigned char)buffer[index] > ' ') {
            break;
        }
        buffer[index] = '\0';
    }
    return buffer;
}
