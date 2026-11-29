// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// GScreenClass of game.exe 1.006 (Gscreen.h). Assert file Gscreen.cpp by
// code order (functions.csv).

#include "Gscreen.h"

#include "Externs.h"
#include "Gadget.h"

#include <windows.h>

#include "Dsurface.h"
#include "Options.h"
#include "Tactical.h"
#include "Theater.h"
#include "Wwmous.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

extern int OpenDialogs;  // 0x00A40D34 (Ownrdraw.cpp)

// Screen shake offsets (0x008324E4, 0x008324E8), set by explosions.
int ScreenShakeX = 0;
int ScreenShakeY = 0;

GadgetClass *GScreenClass::Buttons = 0;  // 0x00A40EEC

// game.exe 0x004E0950
void GScreenClass::One_Time(void)
{
    Buttons = 0;
}

// game.exe 0x004E0AA0
bool GScreenClass::Is_Button_In_List(GadgetClass &gadget)
{
    return gadget.Head_Of_List() == Buttons;
}

// game.exe 0x004E0AC0
bool GScreenClass::Add_A_Button(GadgetClass &gadget)
{
    if (Is_Button_In_List(gadget))
        return false;
    if (Buttons == 0)
        Buttons = &gadget;
    else
        gadget.Add_Tail(*Buttons);
    return true;
}

// game.exe 0x004E0B00
bool GScreenClass::Remove_A_Button(GadgetClass &gadget)
{
    if (!Is_Button_In_List(gadget))
        return false;
    Buttons = gadget.Remove();
    return true;
}

// game.exe 0x004E09A0
void GScreenClass::Redraw_Sidebar(int redraw)
{
    if (redraw != 0) {
        if (IsToRedraw != 2)
            IsToRedraw = redraw;
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported: RedrawSidebar's 0x0055ACC0");
        }
    }
}

// game.exe 0x004E0C90
void GScreenClass::DoBlit(bool mouse, Surface *surface, Rect const *rect)
{
    Rect whole;
    if (rect == 0) {
        whole = surface->Get_Rect();
        rect = &whole;
    }
    RECT client;
    if (!GetClientRect(MainWindow, &client))
        return;
    POINT origin;
    origin.x = client.left;
    origin.y = client.top;
    if (!ClientToScreen(MainWindow, &origin))
        return;

    Rect dest = Make_Rect(origin.x, origin.y, surface->Get_Width(), surface->Get_Height());
    if (ScreenShakeX != 0) {
        if (ScreenShakeX > 0) {
            dest.X += ScreenShakeX;
            dest.Width -= ScreenShakeX;
        } else {
            dest.Width += ScreenShakeX;
        }
    }
    if (ScreenShakeY != 0) {
        if (ScreenShakeY > 0) {
            dest.Y += ScreenShakeY;
            dest.Height -= ScreenShakeY;
        } else {
            dest.Height += ScreenShakeY;
        }
    }

    // A surface narrower than the screen sits right of a sidebar on the
    // left; with Options.SidebarOnRight (0x00A40B30, always set) or
    // ScenarioInit (0x00A40D13) it stays at the left edge.
    if (!Options.SidebarOnRight && !ScenarioInit && SidebarSurface != 0) {
        int gap = ScreenRect.Width - dest.Width;
        if (gap > SidebarSurface->Get_Width())
            gap = SidebarSurface->Get_Width();
        dest.X += gap < 1 ? 0 : gap;
    }

    // Unported: scaling (0x0083996C, the stretched video modes) and the
    // tool tip strip; the source is clipped to the destination size.
    Rect source = *rect;
    if (dest.Width <= source.Width)
        source.Width = dest.Width;
    if (dest.Height <= source.Height)
        source.Height = dest.Height;
    if (ScreenShakeY < 0)
        source.Y -= ScreenShakeY;
    if (ScreenShakeX < 0)
        source.X -= ScreenShakeX;
    if (ScreenShakeX != 0 || ScreenShakeY != 0)
        RA2Log("unported: DoBlit border fill while the screen shakes");

    // The cursor goes into the surface for the copy, so the copy does not
    // wipe it off the screen (only while the mouse is captured).
    if (mouse && WWMouse != 0)
        WWMouse->Draw_Mouse(surface, false);
    // A DirectDraw blit (the primary's window clipper leaves the open
    // dialogs out) while dialogs are open (0x00A40D34), else the copy.
    PrimarySurface->Copy_From(dest, *surface, source, false, OpenDialogs == 0);
    if (mouse && WWMouse != 0) {
        // The exe waits 50 ms here, every time.
        Sleep(50);
        WWMouse->Erase_Mouse(surface, false);
    }
}

// game.exe 0x004E0B30. Not ported yet: the sidebar blit when it changed
// (0x00ABCD85), the gadget list's draw (0x00A40EEC), MessageListClass::Draw,
// the tool tips (0x008399B0) and the debug display (0x00A3D8C4).
void GScreenClass::Render(void)
{
    DSurface *page = TempSurface;
    TempSurface = CompositeSurface;
    if (WWMouse != 0)
        WWMouse->Erase_Mouse(CompositeSurface, false);
    int redraw = IsToRedraw;
    IsToRedraw = 0;
    bool complete = redraw != 0;
    if (TacticalMap != 0) {
        TacticalMap->Render(CompositeSurface, complete, 0);
        TacticalMap->Render(CompositeSurface, complete, 1);
    }
    {
        RA2ProfScope zone(RA2_PROF_DRAWIT);
        Draw_It(redraw == 2);
    }
    if (TacticalMap != 0)
        TacticalMap->Render(CompositeSurface, complete, 2);
    if (WWMouse != 0)
        WWMouse->Draw_Mouse(CompositeSurface, false);
    Blit_Display();
    TempSurface = page;
}

// game.exe 0x004E0C50
void GScreenClass::Blit_Display(void)
{
    RA2ProfScope zone(RA2_PROF_DOBLIT);
    DoBlit(false, CompositeSurface, 0);
}
