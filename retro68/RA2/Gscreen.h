// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GScreenClass of game.exe 1.006 (vtable 0x007A2C3C), so far only the
// static DoBlit that presents a surface on the primary.

#ifndef RA2_GSCREEN_H
#define RA2_GSCREEN_H

class GadgetClass;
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
    // game.exe 0x004E0950 (slot 5): once at start-up; the button list
    // is emptied.
    virtual void One_Time(void);
    virtual void Init_Clear(void) {}        // before a scenario
    virtual void Init_IO(void) {}           // the buttons/gadgets
    virtual void Flag_To_Redraw(bool complete) { (void)complete; }
    virtual void Draw_It(bool complete) { (void)complete; }
    // GScreenClass::Render: Draw_It, then the blit to the primary.
    virtual void Render(void) {}

    // game.exe 0x004E0AA0 (slot 11, inferred name): `gadget` belongs to
    // the button list.
    virtual bool Is_Button_In_List(GadgetClass &gadget);
    // game.exe 0x004E0AC0 (slot 12): append `gadget` to the button list
    // (false when it is in it already).
    virtual bool Add_A_Button(GadgetClass &gadget);
    // game.exe 0x004E0B00 (slot 13): take `gadget` out of the list.
    virtual bool Remove_A_Button(GadgetClass &gadget);
    // Slot 34 (0x88), introduced by DisplayClass (0x0049E7D0, which only
    // closes a debug window); inferred name. The view or the side changed:
    // RadarClass 0x006306D0, PowerClass 0x0061D130 and SidebarClass
    // 0x006819A0 move their buttons to the new sidebar position.
    // DisplayClass::Set_View_Dimensions (0x00498C80) calls it.
    virtual void Reposition_Buttons(void) {}

    // The input gadgets of the screen (0x00A40EEC, Buttons).
    static GadgetClass *Buttons;

    // game.exe 0x004E0C90: copy `rect` (whole surface when NULL) of
    // `surface` to the primary at the window's position, with the mouse
    // drawn into it when `mouse` is set.
    static void DoBlit(bool mouse, Surface *surface, Rect const *rect);
};

#endif
