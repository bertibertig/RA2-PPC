// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GadgetClass of game.exe 1.006 (Gadget.h). Ancestor: Westwood's
// GADGET.CPP (EA's Red Alert source, GPL-3; docs/licenses.md).

#include "Gadget.h"

namespace {

// The gadgets with the keyboard focus, the sticky one and the last
// pressed one (0x00865FF0..0x00865FF8, inferred meaning); the destructor
// forgets them. Focus and sticky input are not ported yet.
GadgetClass *StuckOn = 0;    // 0x00865FF8
GadgetClass *LastList = 0;   // 0x00865FF0
GadgetClass *Focused = 0;    // 0x00865FF4

} // namespace

// game.exe 0x004CEFE0
GadgetClass::GadgetClass(int x, int y, int w, int h, unsigned flags, bool sticky)
    : Next(0), Prev(0), X(x), Y(y), Width(w), Height(h), IsToRepaint(false), IsSticky(sticky),
      IsDisabled(false), Flags(flags)
{
    // A sticky gadget always takes the press and release of the left button.
    if (sticky)
        Flags |= LEFTPRESS | LEFTRELEASE;
}

// game.exe 0x004CF080
GadgetClass::~GadgetClass(void)
{
    if (this == StuckOn) {
        Flags &= ~0x100u;
        StuckOn = 0;
    }
    if (this == LastList)
        LastList = 0;
    if (this == Focused)
        Focused = 0;
    Remove();
}

GadgetClass *GadgetClass::Head_Of_List(void)
{
    GadgetClass *head = this;
    while (head->Prev != 0)
        head = head->Prev;
    return head;
}

// game.exe 0x004CF170 (and LinkClass::Remove)
GadgetClass *GadgetClass::Remove(void)
{
    GadgetClass *head = Head_Of_List();
    GadgetClass *next = Next;
    if (Prev != 0)
        Prev->Next = Next;
    if (Next != 0)
        Next->Prev = Prev;
    if (head == this)
        head = next;
    Zap();
    return head;
}

// LinkClass::Add_Tail
GadgetClass &GadgetClass::Add_Tail(GadgetClass &list)
{
    GadgetClass *last = &list;
    while (last->Next != 0)
        last = last->Next;
    last->Next = this;
    Prev = last;
    Next = 0;
    return *this;
}

// game.exe 0x004CF140
void GadgetClass::Enable(void)
{
    IsDisabled = false;
    IsToRepaint = true;
    // vtable +0x54: the focus is dropped (not ported).
}

// game.exe 0x004CF150
void GadgetClass::Disable(void)
{
    IsDisabled = true;
    IsToRepaint = true;
}

// game.exe 0x004CF660
void GadgetClass::Set_Position(int x, int y)
{
    X = x;
    Y = y;
}

// game.exe 0x004CF680
void GadgetClass::Set_Size(int w, int h)
{
    Width = w;
    Height = h;
}

// game.exe 0x004CF5A0
void GadgetClass::Flag_To_Redraw(void)
{
    IsToRepaint = true;
}

// game.exe 0x004CF240
bool GadgetClass::Draw_Me(bool forced)
{
    if (!forced && !IsToRepaint)
        return false;
    IsToRepaint = false;
    return true;
}

// game.exe 0x004CF260
void GadgetClass::Draw_All(bool forced)
{
    for (GadgetClass *gadget = this; gadget != 0; gadget = gadget->Get_Next())
        gadget->Draw_Me(forced);
}
