// RA2 PPC, GNU General Public License version 3 (LICENSE).

#include "Readline.h"
#include "Straw.h"

#include <string.h>

// game.exe 0x00639670
int Read_Line(Straw &file, char *buffer, int size, bool &eof)
{
    if (size == 0 || buffer == 0) {
        return 0;
    }
    int count = 0;
    char c;
    for (;;) {
        if (file.Get(&c, 1) != 1) {
            eof = true;
            break;
        }
        if (c == '\n') {
            break;
        }
        if (c == '\r') {
            continue;
        }
        if (count + 1 < size) {
            buffer[count++] = c;
        }
    }
    buffer[count] = '\0';
    return (int)strlen(buffer);
}
