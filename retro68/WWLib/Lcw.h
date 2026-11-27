// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Westwood LCW ("Format80") compression as in game.exe 1.006.

#ifndef WWLIB_LCW_H
#define WWLIB_LCW_H

// game.exe 0x00534B50. Returns the number of bytes written. `length` is
// unused, as in the exe. Long fills (0xFE) first write up to the next
// 4-byte boundary of dest, then 8 bytes per step: up to 4 bytes past the
// run are overwritten; a fill shorter than the alignment gap is undefined
// (the count underflows, as in the exe).
int LCW_Uncomp(void const *source, void *dest, unsigned long length = 0);

// game.exe 0x00534D40. Returns the compressed size. Inputs of 0 or 1 bytes
// read past the source end and decode differently (as in the exe).
int LCW_Comp(void const *source, void *dest, int length);

#endif
