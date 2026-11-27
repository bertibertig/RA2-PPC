// RA2 PPC, GNU General Public License version 3 (LICENSE).

#include "Wwqsort.h"

namespace {

const size_t CUTOFF = 8;

void Swap(char *a, char *b, size_t width)
{
    if (a != b) {
        while (width--) {
            char tmp = *a;
            *a++ = *b;
            *b++ = tmp;
        }
    }
}

// Selection sort: repeatedly moves the largest element (the first of
// equal maxima) to the end.
void Short_Sort(char *lo, char *hi, size_t width, int (*comp)(void const *, void const *))
{
    while (hi > lo) {
        char *max = lo;
        for (char *p = lo + width; p <= hi; p += width) {
            if (comp(p, max) > 0) {
                max = p;
            }
        }
        Swap(max, hi, width);
        hi -= width;
    }
}

}

// game.exe 0x00781D46
void WW_qsort(void *base, size_t num, size_t width, int (*comp)(void const *, void const *))
{
    if (num < 2 || width == 0) {
        return;
    }
    char *lostk[30];
    char *histk[30];
    int stkptr = 0;
    char *lo = (char *)base;
    char *hi = (char *)base + width * (num - 1);

    for (;;) {
        size_t size = (size_t)(hi - lo) / width + 1;
        if (size <= CUTOFF) {
            Short_Sort(lo, hi, width, comp);
        } else {
            char *mid = lo + (size / 2) * width;
            Swap(mid, lo, width);
            char *loguy = lo;
            char *higuy = hi + width;
            for (;;) {
                do {
                    loguy += width;
                } while (loguy <= hi && comp(loguy, lo) <= 0);
                do {
                    higuy -= width;
                } while (higuy > lo && comp(higuy, lo) >= 0);
                if (higuy < loguy) {
                    break;
                }
                Swap(loguy, higuy, width);
            }
            Swap(lo, higuy, width);
            if (higuy - 1 - lo >= hi - loguy) {
                if (lo + width < higuy) {
                    lostk[stkptr] = lo;
                    histk[stkptr] = higuy - width;
                    ++stkptr;
                }
                if (loguy < hi) {
                    lo = loguy;
                    continue;
                }
            } else {
                if (loguy < hi) {
                    lostk[stkptr] = loguy;
                    histk[stkptr] = hi;
                    ++stkptr;
                }
                if (lo + width < higuy) {
                    hi = higuy - width;
                    continue;
                }
            }
        }
        --stkptr;
        if (stkptr < 0) {
            return;
        }
        lo = lostk[stkptr];
        hi = histk[stkptr];
    }
}
