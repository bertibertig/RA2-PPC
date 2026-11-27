// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The qsort of game.exe's C runtime (MSVC 6, 0x00781D46), reproduced
// exactly: which of several equal keys lands where decides which duplicate
// INI entry or section a lookup finds, so the host's qsort cannot be used.
// Written from the algorithm (median element swapped to the front,
// Hoare-style partition, explicit stack, selection sort below 9 elements).

#ifndef WWLIB_WWQSORT_H
#define WWLIB_WWQSORT_H

#include <stddef.h>

void WW_qsort(void *base, size_t num, size_t width, int (*comp)(void const *, void const *));

#endif
