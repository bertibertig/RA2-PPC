// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LCW_Uncompress, reconstructed from game.exe 1.006 0x00534B50 (the C
// version of EA's LCWUNCMP.CPP compiled by MSVC 6). Commands:
//   0cccpppp pppppppp      copy c+3 bytes from dest - p (relative, overlapping)
//   10cccccc               copy c bytes from the source (0x80 alone: end)
//   11cccccc pppp          copy c+3 bytes from dest start + p
//   0xFE cccc vv           fill c bytes with v
//   0xFF cccc pppp         copy c bytes from dest start + p
// Words are little-endian in the stream.

#include "Lcw.h"

#include <string.h>

// game.exe 0x00534B50
int LCW_Uncomp(void const *source, void *dest, unsigned long)
{
    unsigned char const *s = (unsigned char const *)source;
    unsigned char *const start = (unsigned char *)dest;
    unsigned char *d = start;
    for (;;) {
        unsigned char op = *s++;
        if ((op & 0x80) == 0) {
            unsigned count = (op >> 4) + 3;
            unsigned char *c = d - (s[0] + ((op & 0x0F) << 8));
            s++;
            while (count--) {
                *d++ = *c++;
            }
        } else if ((op & 0x40) == 0) {
            if (op == 0x80) {
                return (int)(d - start);
            }
            unsigned count = op & 0x3F;
            memcpy(d, s, count);
            d += count;
            s += count;
        } else if (op == 0xFE) {
            unsigned long count = s[0] | (s[1] << 8);
            unsigned char data = s[2];
            s += 3;
            // Bytes up to the next word boundary (1..4), then two words per
            // step over count & ~3, then the last count & 3 bytes.
            unsigned long pad = 4 - ((unsigned long)d & 3);
            count -= pad;
            while (pad--) {
                *d++ = data;
            }
            unsigned char *end = d + (count & ~3UL);
            unsigned char *w = d;
            while (w < end) {
                memset(w, data, 8);
                w += 8;
            }
            d = end;
            for (unsigned long n = count & 3; n != 0; n--) {
                *d++ = data;
            }
        } else if (op == 0xFF) {
            unsigned count = s[0] | (s[1] << 8);
            unsigned char *c = start + (s[2] | (s[3] << 8));
            s += 4;
            while (count--) {
                *d++ = *c++;
            }
        } else {
            unsigned count = (op & 0x3F) + 3;
            unsigned char *c = start + (s[0] | (s[1] << 8));
            s += 2;
            while (count--) {
                *d++ = *c++;
            }
        }
    }
}
