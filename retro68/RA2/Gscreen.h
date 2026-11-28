// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GScreenClass of game.exe 1.006 (vtable 0x007A2C3C), so far only the
// static DoBlit that presents a surface on the primary.

#ifndef RA2_GSCREEN_H
#define RA2_GSCREEN_H

class Surface;
struct Rect;

class GScreenClass
{
public:
    // game.exe 0x004E0C90: copy `rect` (whole surface when NULL) of
    // `surface` to the primary at the window's position, with the mouse
    // drawn into it when `mouse` is set.
    static void DoBlit(bool mouse, Surface *surface, Rect const *rect);
};

#endif
