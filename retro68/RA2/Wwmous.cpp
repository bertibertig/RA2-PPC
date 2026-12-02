// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// wwmous.cpp of game.exe 1.006 (assert path D:\Ra2\wwmous.cpp): the
// software mouse cursor, WWMouseClass (Wwmous.h), and the thread that
// moves it.
//
// Port deviation, the mouse thread: the exe starts a thread at WinMain
// (0x007717E0, priority THREAD_PRIORITY_TIME_CRITICAL) that every 16 ms
// takes a mutex (0x00B2AF60) and calls Process_Mouse on the one
// WWMouseClass (0x00B2AF5C); every member function takes the same mutex.
// Mac OS 9 gives the port no preemptive threads, and drawing from the Time
// Manager (timeSetEvent) would race the game's own drawing. So the thread
// body runs from the message pump instead (RA2AddBackgroundTask, every
// >= 16 ms whenever the game calls PeekMessage/GetMessage), and the mutex
// is left out: nothing else can run in between. What the player sees is
// the same as long as the game pumps messages often, which its frame loop
// and the shell's dialogs do; a long stretch without messages (loading)
// freezes the cursor where on Windows it would keep moving. The deadlock
// warning after 10 s ("Warning: Probable deadlock occurred on Mouse
// mutex", 0x00773630 and every lock) cannot happen and is not ported.

#include "Wwmous.h"

#include "Externs.h"

#include <windows.h>

#include "Dsurface.h"
#include "Options.h"
#include "Theater.h"
#include "Shape.h"
#include "ra2_platform.h"

WWMouseClass *WWMouse = 0;  // 0x00839C68

namespace {

// The instance the thread works on (0x00B2AF5C).
WWMouseClass *MouseInstance = 0;
// The thread's state (0x00B2AF30..0x00B2AF50; 0x00B2AF64: running).
bool MouseThreadRunning = false;
int const MouseThreadInterval = 16;  // ms (0x00B2AF40)
unsigned MouseThreadPasses = 0;      // 0x00B2AF34
// Process_Mouse saw the screen unable to blit and owes a redraw
// (0x00B2AF68, inferred name).
bool MouseRedrawPending = false;
// Convert_Coordinate keeps negative Y values when set (0x00B2AF58,
// inferred name; nothing in the front end sets it).
bool MouseAllowNegativeY = false;
// The empty rectangle the constructor and Get_Cursor_Rect use
// (0x00B2AF20).
Rect const MouseEmptyRect = {0, 0, 0, 0};

// Draw_Mouse and DoBlit shift a surface narrower than the screen right of
// the sidebar unless Options.SidebarOnRight (0x00A40B30, always set) or
// ScenarioInit (0x00A40D13).

// game.exe 0x00522E80 (inferred meaning): non-zero while a recorded input
// session plays back (0x00A522AC); the mouse position then comes from the
// recording. Recording/playback is not ported.
int Input_Playback_State(void)
{
    return 0;
}

// game.exe 0x00771900: the thread's loop body (port: one pass per call
// from the message pump, see the top of the file).
void Mouse_Thread_Pass(void)
{
    if (MouseInstance != 0)
        MouseInstance->Process_Mouse();
    MouseThreadPasses++;
}

} // namespace

// game.exe 0x007717E0
void Start_Mouse_Thread(void)
{
    if (MouseThreadRunning)
        return;
    RA2AddBackgroundTask(Mouse_Thread_Pass, MouseThreadInterval);
    MouseThreadRunning = true;
}

// game.exe 0x007719A0
void Stop_Mouse_Thread(void)
{
    if (!MouseThreadRunning)
        return;
    RA2RemoveBackgroundTask(Mouse_Thread_Pass);
    MouseThreadRunning = false;
}

// game.exe 0x00771A20
WWMouseClass::WWMouseClass(Surface *surface, HWND window) :
    Image(0),
    ImageFrame(0),
    MouseState(-1),
    Captured(false),
    Screen(surface),
    Window(window),
    ConfiningRect(MouseEmptyRect),
    ScreenSave(0),
    CursorRect(MouseEmptyRect),
    SurfaceSave(0),
    SurfaceSaveRect(MouseEmptyRect),
    SidebarSave(0),
    SidebarSaveRect(MouseEmptyRect),
    UnusedRect(MouseEmptyRect),
    Unused90(-1),
    Unused94(0)
{
    DrawnXY.X = 0;
    DrawnXY.Y = 0;
    MouseXY.X = 0;
    MouseXY.Y = 0;
    Calc_Confining_Rect();
    // The hot spot starts at the middle of the client area (the exe's
    // choice; Set_Cursor replaces it).
    HotSpot.X = ConfiningRect.Width / 2 + ConfiningRect.X;
    HotSpot.Y = ConfiningRect.Height / 2 + ConfiningRect.Y;
    MouseInstance = this;
    ::ShowCursor(FALSE);
}

// game.exe 0x00771BC0
WWMouseClass::~WWMouseClass(void)
{
    if (MouseInstance == this)
        MouseInstance = 0;
    delete ScreenSave;
    ScreenSave = 0;
    delete SurfaceSave;
    SurfaceSave = 0;
    delete SidebarSave;
    SidebarSave = 0;
}

// game.exe 0x00771C50
void WWMouseClass::Calc_Confining_Rect(void)
{
    RECT client;
    GetClientRect(Window, &client);
    POINT topleft;
    topleft.x = client.left;
    topleft.y = client.top;
    ClientToScreen(Window, &topleft);
    POINT bottomright;
    bottomright.x = client.right;
    bottomright.y = client.bottom;
    ClientToScreen(Window, &bottomright);
    ConfiningRect = Make_Rect(topleft.x, topleft.y, bottomright.x - topleft.x, bottomright.y - topleft.y);
    RA2Log("Calc_Confining_Rect(%d,%d,%d,%d)", (int)topleft.x, (int)topleft.y,
           (int)(bottomright.x - topleft.x), (int)(bottomright.y - topleft.y));
}

// game.exe 0x00771CE0
int WWMouseClass::Get_Mouse_State(void) const
{
    return MouseState;
}

// game.exe 0x00771CF0
void WWMouseClass::Set_Cursor(Point2D const &hotspot, SHPStruct const *shape, int frame)
{
    if (shape == 0)
        return;
    if (!Is_Captured()) {
        Image = shape;
        ImageFrame = frame;
        HotSpot = hotspot;
        return;
    }
    if (!Is_Hidden())
        Restore_Background();
    Image = shape;
    ImageFrame = frame;
    HotSpot = hotspot;
    if (!Is_Hidden()) {
        Save_Background();
        Draw_Image(Screen, 0, 0);
    }
}

// game.exe 0x00771F50: a save buffer of the full image's size (Screen's
// pixel size) for the screen and for each Draw_Mouse target; smaller ones
// are replaced. False without an image or when one is missing.
bool WWMouseClass::Validate_Buffers(void)
{
    if (Image == 0)
        return false;
    int width = SHP_Get_Width(Image);
    int height = SHP_Get_Height(Image);
    BSurface **buffers[3] = {&ScreenSave, &SurfaceSave, &SidebarSave};
    for (int i = 0; i < 3; i++) {
        BSurface *&buffer = *buffers[i];
        if (buffer != 0 && (buffer->Get_Width() < width || buffer->Get_Height() < height)) {
            delete buffer;
            buffer = 0;
        }
    }
    if (Screen != 0) {
        for (int i = 0; i < 3; i++) {
            BSurface *&buffer = *buffers[i];
            if (buffer == 0)
                buffer = new BSurface(width, height, Screen->Get_Bytes_Per_Pixel());
        }
    }
    return ScreenSave != 0 && SurfaceSave != 0 && SidebarSave != 0;
}

// game.exe 0x00772170: the frame's rectangle with the hot spot at the
// cursor position (window coordinates); all zero without an image.
Rect WWMouseClass::Get_Cursor_Rect(void) const
{
    if (Image == 0)
        return MouseEmptyRect;
    // SHPStruct::GetFrameBounds inline: the empty rectangle for a bad frame.
    Rect rect = SHP_Get_Frame_Bounds(Image, ImageFrame);
    rect.X += DrawnXY.X - HotSpot.X;
    rect.Y += DrawnXY.Y - HotSpot.Y;
    return rect;
}

// game.exe 0x00772250: keep what the cursor will cover on the screen.
void WWMouseClass::Save_Background(void)
{
    if (!Validate_Buffers() || Screen == 0)
        return;
    CursorRect = Get_Cursor_Rect();
    Rect to = Make_Rect(0, 0, CursorRect.Width, CursorRect.Height);
    Rect from = Make_Rect(ConfiningRect.X + CursorRect.X, ConfiningRect.Y + CursorRect.Y, CursorRect.Width,
                          CursorRect.Height);
    ScreenSave->Copy_From(to, *Screen, from, false, true);
}

// game.exe 0x00772390: put it back.
void WWMouseClass::Restore_Background(void)
{
    if (CursorRect.Width <= 0 || CursorRect.Height <= 0 || Screen == 0 || ScreenSave == 0)
        return;
    Rect to = Make_Rect(ConfiningRect.X + CursorRect.X, ConfiningRect.Y + CursorRect.Y, CursorRect.Width,
                        CursorRect.Height);
    Rect from = Make_Rect(0, 0, CursorRect.Width, CursorRect.Height);
    Screen->Copy_From(to, *ScreenSave, from, false, true);
}

// game.exe 0x00772410
void WWMouseClass::Draw_Mouse(Surface *surface, bool sidebar)
{
    if (Is_Hidden() || !Is_Captured() || surface == 0 || surface == Screen)
        return;

    // How far the surface sits right of the screen's origin (DoBlit puts a
    // narrower surface right of the sidebar).
    int xoffset = 0;
    BSurface *save;
    Rect *rect;
    if (sidebar) {
        // With the sidebar on the right (0x00A40B30) it sits right of the
        // tactical view: -TacticalRect.Width (0x00839638).
        if (Options.SidebarOnRight)
            xoffset = -TacticalRect.Width;
        save = SidebarSave;
        rect = &SidebarSaveRect;
    } else {
        if (!Options.SidebarOnRight && !ScenarioInit) {
            int sidebarwidth = SidebarSurface != 0 ? SidebarSurface->Get_Width() : 0;
            xoffset = surface->Get_Width() - ScreenRect.Width;
            if (-sidebarwidth > xoffset)
                xoffset = -sidebarwidth;
        }
        save = SurfaceSave;
        rect = &SurfaceSaveRect;
    }
    if (save == 0 || ScreenSave == 0) {
        rect->Width = 0;
        return;
    }

    *rect = CursorRect;
    rect->X += xoffset;
    Rect whole = Make_Rect(0, 0, rect->Width, rect->Height);
    save->Copy_From(whole, *surface, *rect, false, true);
    // The screen's save buffer gets the same pixels: once the surface is
    // on the screen, they are what lies under the cursor there.
    if (sidebar && rect->X < 0 && -rect->X < ScreenSave->Get_Width()) {
        Rect to = Make_Rect(-rect->X, 0, rect->Width, rect->Height);
        Rect from = Make_Rect(0, rect->Y, rect->Width, rect->Height);
        ScreenSave->Copy_From(to, *surface, from, false, true);
    } else {
        ScreenSave->Copy_From(whole, *surface, *rect, false, true);
    }
    Draw_Image(surface, xoffset, 0);
}

// game.exe 0x00772620
void WWMouseClass::Erase_Mouse(Surface *surface, bool sidebar)
{
    if (Is_Hidden() || !Is_Captured() || surface == 0 || surface == Screen)
        return;
    if (SurfaceSave == 0 || SidebarSave == 0)
        return;
    BSurface *save = sidebar ? SidebarSave : SurfaceSave;
    Rect rect = sidebar ? SidebarSaveRect : SurfaceSaveRect;
    surface->Copy_From(rect, *save, Make_Rect(0, 0, rect.Width, rect.Height), false, true);
}

// game.exe 0x00772740: draw the cursor frame into `surface` at the cursor
// rectangle moved by dx, dy; on the screen inside the client area, else
// inside the whole surface. The frame data is taken as raw 8-bit pixels
// (MOUSE.SHP has no RLE frames) through the mouse palette (0x008323C8).
void WWMouseClass::Draw_Image(Surface *surface, int dx, int dy)
{
    if (Image == 0 || surface == 0 || MouseDrawer == 0)
        return;
    Point2D point;
    point.X = CursorRect.X + dx;
    point.Y = CursorRect.Y + dy;
    int width = CursorRect.Width;
    int height = CursorRect.Height;
    BSurface pixels(width, height, 1, (void *)SHP_Get_Frame_Data(Image, ImageFrame));
    Rect window = surface == Screen ? ConfiningRect : surface->Get_Rect();
    Blit_With_Convert(surface, MouseDrawer, pixels, Make_Rect(0, 0, width, height), point, window, 0, 0, 0,
                      0, 1000, 0);
}

// game.exe 0x00772AC0
void WWMouseClass::Show_Mouse(void)
{
    if (MouseState == 0)
        return;
    MouseState++;
    if (MouseState == 0) {
        if (!Is_Captured()) {
            while (::ShowCursor(TRUE) < 0) {
            }
        } else {
            Save_Background();
            Draw_Image(Screen, 0, 0);
        }
    }
    if (MouseState > 0)
        MouseState = 0;
}

// game.exe 0x00772CA0
void WWMouseClass::Hide_Mouse(void)
{
    if (MouseState == 0) {
        if (!Is_Captured()) {
            while (::ShowCursor(FALSE) >= 0) {
            }
        } else {
            Restore_Background();
        }
    }
    MouseState--;
}

// game.exe 0x00772DD0
void WWMouseClass::Capture_Mouse(void)
{
    // The exe also returns for a NULL this (callers test WWMouse).
    if (Is_Captured())
        return;
    RA2Log("Capture_Mouse()");
    Captured = true;
    if (!Is_Hidden()) {
        Save_Background();
        Draw_Image(Screen, 0, 0);
    }
    ::ShowCursor(FALSE);
}

// game.exe 0x00772FA0
void WWMouseClass::Release_Mouse(void)
{
    // The exe also returns for a NULL this (callers test WWMouse).
    if (!Is_Captured())
        return;
    RA2Log("Release_Mouse()");
    Captured = false;
    if (!Is_Hidden()) {
        Restore_Background();
        while (::ShowCursor(TRUE) < 0) {
        }
    }
}

// game.exe 0x007730E0
void WWMouseClass::Conditional_Hide_Mouse(Rect area)
{
    (void)area;
    Hide_Mouse();
}

// game.exe 0x007730F0
void WWMouseClass::Conditional_Show_Mouse(void)
{
    Show_Mouse();
}

// game.exe 0x00773100
void WWMouseClass::Convert_Coordinate(int &x, int &y) const
{
    x -= ConfiningRect.X;
    y -= ConfiningRect.Y;
    if (x < 0)
        x = 0;
    if (y < 0 && !MouseAllowNegativeY)
        y = 0;
    if (x >= ConfiningRect.Width)
        x = ConfiningRect.Width - 1;
    if (y >= ConfiningRect.Height)
        y = ConfiningRect.Height - 1;
}

// game.exe 0x00773400: read the pointer and, when it moved and the cursor
// is drawn (captured, shown, the game in focus), move it on the screen.
void WWMouseClass::Process_Mouse(void)
{
    if (Screen == 0)
        return;
    int x;
    int y;
    if (Input_Playback_State() != 0) {
        x = MouseXY.X;
        y = MouseXY.Y;
    } else {
        POINT point;
        GetCursorPos(&point);
        x = point.x;
        y = point.y;
        Convert_Coordinate(x, y);
        MouseXY.X = x;
        MouseXY.Y = y;
    }
    bool pending = MouseRedrawPending;
    if (!Screen->Can_Blit() && !pending) {
        DrawnXY.X = x;
        DrawnXY.Y = y;
        MouseRedrawPending = true;
        return;
    }
    if (x != DrawnXY.X || y != DrawnXY.Y || pending) {
        if (Is_Captured() && !Is_Hidden() && GameInFocus)
            Restore_Background();
        DrawnXY.X = x;
        DrawnXY.Y = y;
        if (Is_Captured() && !Is_Hidden() && GameInFocus) {
            Save_Background();
            Draw_Image(Screen, 0, 0);
        }
    }
    MouseRedrawPending = false;
}

// game.exe 0x00773690
bool WWMouseClass::Is_Hidden(void) const
{
    return MouseState < 0;
}

// game.exe 0x007736A0
bool WWMouseClass::Is_Captured(void) const
{
    return Captured;
}

// game.exe 0x007736B0
int WWMouseClass::Get_Mouse_X(void) const
{
    return MouseXY.X;
}

// game.exe 0x007736C0
int WWMouseClass::Get_Mouse_Y(void) const
{
    return MouseXY.Y;
}

// game.exe 0x007736D0
Point2D WWMouseClass::Get_Mouse_XY(void) const
{
    return MouseXY;
}

// game.exe 0x007736F0
void WWMouseClass::Set_Mouse_XY(int x, int y)
{
    MouseXY.X = x;
    MouseXY.Y = y;
}
