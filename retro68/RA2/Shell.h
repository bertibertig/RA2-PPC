// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The front-end shell art (Shell.cpp, file name inferred).

#ifndef RA2_SHELL_H
#define RA2_SHELL_H

#include "Surface.h"

class ConvertClass;

void Init_Shell_Art(void);                                  // 0x006F1B60
void Create_Convert_From_File(char const *name, unsigned char **palette,
                              ConvertClass **convert);      // 0x006F1FA0
void Draw_Shell(Surface *surface, Rect const &window, bool no_buttons);  // 0x006F3A20
int Shell_Button_Count(void);                               // 0x00AC102C

#endif
