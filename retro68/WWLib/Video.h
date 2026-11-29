// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The DirectDraw set-up of game.exe 1.006 (Westwood's DDRAW.CPP; renamed
// Video.cpp in the port because Platform/ddraw.cpp is the DirectDraw
// implementation itself).

#ifndef WWLIB_VIDEO_H
#define WWLIB_VIDEO_H

#include <windows.h>

// The mode Set_Video_Mode set (0x008523E0, 0x008523E4, 0x008523E8).
extern int VideoWidth;
extern int VideoHeight;
extern int VideoBitsPerPixel;

void Prep_Direct_Draw(void);                                            // game.exe 0x00495970
bool Set_Video_Mode(HWND window, int width, int height, int bitsperpixel);  // game.exe 0x00495C90
void Reset_Video_Mode(void);                                            // game.exe 0x00495A60
void Check_Overlapped_Blit_Capability(void);                            // game.exe 0x004957E0
// game.exe 0x004962A0 (inferred name): the modes in the range with `bits`
// per pixel, (width, height) pairs sorted, ended by (0, 0); new[] or NULL.
int *Get_Video_Modes(int minwidth, int minheight, int maxwidth, int maxheight, int bits);

#endif
