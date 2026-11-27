// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LCW_Comp, reconstructed from game.exe 1.006 0x00534D40 (hand-written
// x86 in the exe, a relative of EA's LCWCOMP.ASM). Greedy: at each
// position a run of at least 65 equal bytes becomes a fill; otherwise the
// longest earlier match (the last of equal length) becomes a copy, short
// relative when 3-10 bytes within 4095, else absolute; shorter matches
// become literals. The string instructions of the exe are written out as
// loops with the same counts, including the reads past the source end that
// the run test (src[0x40]) and inputs of 0 or 1 bytes make.

#include "Lcw.h"

typedef unsigned char Byte;

// game.exe 0x00534D40
int LCW_Comp(void const *source, void *dest, int length)
{
    Byte const *const src_start = (Byte const *)source;
    Byte const *const end = src_start + length;
    Byte *const dst_start = (Byte *)dest;
    Byte const *s = src_start;
    Byte *out = dst_start;

    *out++ = 0x81;
    *out++ = *s++;
    Byte *lit = dst_start;      // the open literal command byte
    bool lit_open = true;

    do {
        Byte const *search = src_start;
        unsigned long best_len = 1;
        Byte const *best_pos = 0;

    check_run:
        {
            Byte b = *s;
            if (b == s[0x40]) {
                // repe scasb over end - s bytes; run = mismatch - s, or one
                // less than the remaining count when all are equal.
                unsigned long cnt = (unsigned long)(end - s);
                Byte const *p = s;
                while (cnt != 0) {
                    cnt--;
                    if (*p++ != b) {
                        break;
                    }
                }
                p--;
                unsigned long run = (unsigned long)(p - s);
                if (run >= 0x41) {
                    lit_open = false;
                    s = p;
                    *out++ = 0xFE;
                    *out++ = (Byte)run;
                    *out++ = (Byte)(run >> 8);
                    *out++ = b;
                    goto check_run;
                }
            }
            // repne scasb for b in [search, s).
            for (;;) {
                unsigned long cnt = (unsigned long)(s - search);
                if (cnt == 0) {
                    goto emit;
                }
                bool found = false;
                while (cnt != 0) {
                    cnt--;
                    if (*search++ == b) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    goto emit;
                }
                // search is one past the match start.
                if (s[best_len - 1] != search[best_len - 2]) {
                    continue;
                }
                Byte const *m = search - 1;
                Byte const *a = s;
                unsigned long n = (unsigned long)(end - s);
                bool equal = true;
                while (n != 0) {
                    n--;
                    equal = (*a++ == *m++);
                    if (!equal) {
                        break;
                    }
                }
                if (equal) {
                    m++;
                }
                unsigned long len = (unsigned long)(m - search);
                if (len >= best_len) {
                    best_len = len;
                    best_pos = search - 1;
                }
                goto check_run;
            }
        }

    emit:
        if (best_len <= 2) {
            if (!lit_open) {
                lit = out;
                *out++ = 0x80;
            }
            while (*lit == 0xBF) {
                lit = out;
                *out++ = 0x80;
            }
            (*lit)++;
            *out++ = *s++;
            lit_open = true;
        } else {
            unsigned long dist = (unsigned long)(s - best_pos);
            if (best_len <= 10 && dist <= 0xFFF) {
                *out++ = (Byte)((((best_len - 3) << 4) & 0xFF) + (dist >> 8));
                *out++ = (Byte)dist;
            } else {
                unsigned long pos = (unsigned long)(best_pos - src_start);
                if (best_len <= 0x40) {
                    *out++ = (Byte)((best_len - 3) | 0xC0);
                } else {
                    *out++ = 0xFF;
                    *out++ = (Byte)best_len;
                    *out++ = (Byte)(best_len >> 8);
                }
                *out++ = (Byte)pos;
                *out++ = (Byte)(pos >> 8);
            }
            s += best_len;
            lit_open = false;
        }
    } while (s < end);

    *out++ = 0x80;
    return (int)(out - dst_start);
}
