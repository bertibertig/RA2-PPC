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
    GScreenClass(void) {}
    virtual ~GScreenClass(void) {}

    // The display chain's interface (GScreenClass vtable 0x007A2C3C and
    // its overrides down to MouseClass 0x0079A954). The port's virtuals
    // are filled in as the layers are reconstructed; the vtable slot of
    // each is noted where it is known. Skeleton (Phase 4): empty bodies.
    virtual void One_Time(void) {}          // once at start-up
    virtual void Init_Clear(void) {}        // before a scenario
    virtual void Init_IO(void) {}           // the buttons/gadgets
    virtual void Flag_To_Redraw(bool complete) { (void)complete; }
    virtual void Draw_It(bool complete) { (void)complete; }
    // GScreenClass::Render: Draw_It, then the blit to the primary.
    virtual void Render(void) {}

    // game.exe 0x004E0C90: copy `rect` (whole surface when NULL) of
    // `surface` to the primary at the window's position, with the mouse
    // drawn into it when `mouse` is set.
    static void DoBlit(bool mouse, Surface *surface, Rect const *rect);
};

#endif
