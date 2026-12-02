/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the frame counter overlay (fps.c). */
#ifndef RA2_FPS_H
#define RA2_FPS_H

#include "win32.h" /* RECT */

#ifdef __cplusplus
extern "C" {
#endif

/* options.cfg show_fps=1 at start-up; Command-F toggles it. */
void RA2FpsSetShown(int shown);
int RA2FpsShown(void);
void RA2FpsToggle(void);
/* One picture went to the screen (RA2DDrawPresent). */
void RA2FpsPicture(void);
/* Draws the counter into the primary's pixels (top left), keeping what it
   covers; 0 when off. RA2FpsUndraw puts the pixels back. */
/* Whether this present must carry the box: the text changed or the
   picture's dirty rectangles cover it (the screen keeps it otherwise). */
int RA2FpsNeeded(int allDirty, const RECT *rects, unsigned int count);
int RA2FpsDraw(unsigned short *pixels, unsigned int pitch, unsigned int width, unsigned int height, RECT *area);
void RA2FpsUndraw(unsigned short *pixels, unsigned int pitch);
/* After switching off: the box's rectangle must be presented once more. */
int RA2FpsTakeErase(RECT *area);

#ifdef __cplusplus
}
#endif

#endif
