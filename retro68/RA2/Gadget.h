// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GadgetClass of game.exe 1.006 (Gadget.cpp; vtable 0x007A3A64 family):
// the base of the in-game buttons, a doubly linked list of screen
// rectangles. Only what the sidebar, the radar buttons and the command
// bar use so far (m4.3): the members, position/size, redraw and enable
// flags, and the list the GScreenClass button chain is (Add_A_Button /
// Remove_A_Button). Input (GadgetClass::Input 0x004CF330, Clicked,
// focus, sticky handling) follows with the game loop. The member offsets
// are those of the exe's object. Ancestor: Westwood's GADGET.H (EA's Red
// Alert source, GPL-3; docs/licenses.md).

#ifndef RA2_GADGET_H
#define RA2_GADGET_H

class GadgetClass
{
public:
    enum {
        LEFTPRESS = 0x01,
        LEFTHELD = 0x02,
        LEFTRELEASE = 0x04,
        LEFTUP = 0x08,
        RIGHTPRESS = 0x10,
        RIGHTHELD = 0x20,
        RIGHTRELEASE = 0x40,
        RIGHTUP = 0x80,
        KEYBOARD = 0x100
    };

    // game.exe 0x004CEFE0
    GadgetClass(int x, int y, int w, int h, unsigned flags, bool sticky = false);
    // game.exe 0x004CF080
    virtual ~GadgetClass(void);

    // game.exe 0x004CF190 / 0x004CF1A0
    GadgetClass *Get_Next(void) const { return Next; }
    GadgetClass *Get_Prev(void) const { return Prev; }
    // game.exe 0x004CF170 (Remove): takes the gadget out of its list and
    // returns the list's head (LinkClass::Remove).
    GadgetClass *Remove(void);
    // LinkClass::Add_Tail (port helper of Add_A_Button): appends this
    // gadget behind the last one of `list`.
    GadgetClass &Add_Tail(GadgetClass &list);
    // LinkClass::Zap (0x0040D...): forget the neighbours.
    void Zap(void) { Next = 0; Prev = 0; }
    GadgetClass *Head_Of_List(void);

    // game.exe 0x004CF140 / 0x004CF150 (vtable +0x50 / +0x54)
    virtual void Enable(void);
    virtual void Disable(void);
    // game.exe 0x004CF160 (inferred name Is_Enabled): !IsDisabled.
    bool Is_Enabled(void) const { return !IsDisabled; }
    bool Is_Disabled(void) const { return IsDisabled; }

    // game.exe 0x004CF660 (vtable +0x64) / 0x004CF680
    virtual void Set_Position(int x, int y);
    void Set_Size(int w, int h);
    // game.exe 0x004CF5A0 (vtable +0x48)
    virtual void Flag_To_Redraw(void);
    // game.exe 0x004CF240 (vtable +0x6C, Draw_Me): true when the gadget
    // must be drawn (forced or flagged); clears the flag.
    virtual bool Draw_Me(bool forced = false);
    // game.exe 0x004CF260: Draw_Me of every gadget of the list.
    void Draw_All(bool forced = true);

    // game.exe 0x0049ECD0 (GetID; vtable +0x24): 0 for a plain gadget.
    virtual unsigned Get_ID(void) const { return 0; }

    GadgetClass *Next;   // +0x04 (LinkClass)
    GadgetClass *Prev;   // +0x08
    int X;               // +0x0C
    int Y;               // +0x10
    int Width;           // +0x14
    int Height;          // +0x18
    bool IsToRepaint;    // +0x1C
    bool IsSticky;       // +0x1D
    bool IsDisabled;     // +0x1E
    unsigned Flags;      // +0x20
};

#endif
