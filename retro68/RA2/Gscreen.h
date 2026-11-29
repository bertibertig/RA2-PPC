// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GScreenClass of game.exe 1.006 (vtable 0x007A2C3C), so far only the
// static DoBlit that presents a surface on the primary.

#ifndef RA2_GSCREEN_H
#define RA2_GSCREEN_H

class GadgetClass;
class Surface;
struct Rect;
struct Point2D;

class GScreenClass
{
public:
    GScreenClass(void) : IsToRedraw(0) {}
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
    // vtable +0x1C (game.exe 0x004E0980 sets 2): a redraw on the next
    // Render (complete: everything, else the layers' own flags).
    virtual void Flag_To_Redraw(bool complete) { IsToRedraw = complete ? 2 : (IsToRedraw ? IsToRedraw : 1); }
    // game.exe 0x004E09A0 (MapClass::RedrawSidebar): flags the stretched
    // screen's redraw (0x0083996C +0xD7D, not ported); only with `redraw`
    // 1 or 2 also the map (IsToRedraw, unless already 2) and 0x0055ACC0.
    // RedrawSidebar(0) (the credits tab) leaves the tactical view alone.
    void Redraw_Sidebar(int redraw);
    // vtable +0x28 (MouseClass 0x0059F390 down to ScrollClass 0x00669630):
    // the layers' per-frame input handling; `input` the key of this frame
    // (0 none), `mouse` the pointer in screen coordinates.
    virtual void AI(unsigned &input, Point2D const &mouse) { (void)input; (void)mouse; }
    // vtable +0x40 (the end of the chain: TabClass 0x006A12D0).
    virtual void Draw_It(bool complete) { (void)complete; }
    // game.exe 0x004E0B30 (vtable +0x48 area): the tactical view's three
    // render modes around Draw_It onto the composite surface, the cursor,
    // then Blit_Display.
    virtual void Render(void);
    // vtable +0x44 (game.exe 0x004E0C50): the composite surface to the
    // primary (DoBlit without the cursor).
    virtual void Blit_Display(void);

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

    int IsToRedraw;  // +0x0C 0, 1 or 2 (complete); Render clears it
};

#endif
