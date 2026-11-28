// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// WWMouseClass of game.exe 1.006 (vtable 0x007AFBEC, base Mouse 0x007AFC38,
// 0x98 bytes; assert path D:\Ra2\wwmous.cpp, code 0x007717E0..0x00773710):
// the software mouse cursor. While the mouse is "captured" the cursor shape
// (an SHP frame) is drawn straight onto the primary surface with the
// pixels under it saved, and DoBlit/Render draw it into the surface they
// present so the picture never covers it. While it is released (the
// shell's Windows dialogs, focus loss) the Windows cursor is shown instead
// and this class only keeps the position and the hide count.
//
// Member offsets are the exe's; names are inferred (YRpp knows the layout
// and the vtable, docs/findings.md "Mouse cursor (m2.3)").

#ifndef RA2_WWMOUS_H
#define RA2_WWMOUS_H

#include <windows.h>

#include "Surface.h"

struct SHPStruct;

class WWMouseClass
{
public:
    WWMouseClass(Surface *surface, HWND window);  // 0x00771A20
    virtual ~WWMouseClass(void);                   // 0x00771BC0 (deleting 0x00773710)

    // 0x04 (0x00771CF0): the cursor shape: `frame` of `shape` with its hot
    // spot at `hotspot` (relative to the full SHP image). NULL is ignored.
    virtual void Set_Cursor(Point2D const &hotspot, SHPStruct const *shape, int frame);
    virtual bool Is_Hidden(void) const;           // 0x08 (0x00773690)
    virtual void Hide_Mouse(void);                // 0x0C (0x00772CA0)
    virtual void Show_Mouse(void);                // 0x10 (0x00772AC0)
    virtual void Release_Mouse(void);             // 0x14 (0x00772FA0)
    virtual void Capture_Mouse(void);             // 0x18 (0x00772DD0)
    virtual bool Is_Captured(void) const;         // 0x1C (0x007736A0)
    virtual void Conditional_Hide_Mouse(Rect area);  // 0x20 (0x007730E0)
    virtual void Conditional_Show_Mouse(void);    // 0x24 (0x007730F0)
    virtual int Get_Mouse_State(void) const;      // 0x28 (0x00771CE0): the hide count
    virtual int Get_Mouse_X(void) const;          // 0x2C (0x007736B0)
    virtual int Get_Mouse_Y(void) const;          // 0x30 (0x007736C0)
    virtual Point2D Get_Mouse_XY(void) const;     // 0x34 (0x007736D0)
    virtual void Set_Mouse_XY(int x, int y);      // 0x38 (0x007736F0)
    // 0x3C (0x00772410) / 0x40 (0x00772620): draw the cursor into a surface
    // that is about to be presented, saving what it covers, and put that
    // back afterwards; `sidebar` selects the second save buffer.
    virtual void Draw_Mouse(Surface *surface, bool sidebar);
    virtual void Erase_Mouse(Surface *surface, bool sidebar);
    // 0x44 (0x00773100): screen coordinates to window coordinates, clamped.
    virtual void Convert_Coordinate(int &x, int &y) const;

    // 0x00771C50: the window's client area in screen coordinates.
    void Calc_Confining_Rect(void);
    // 0x00773400: one pass of the mouse thread.
    void Process_Mouse(void);

private:
    bool Validate_Buffers(void);                         // 0x00771F50
    Rect Get_Cursor_Rect(void) const;                    // 0x00772170
    void Save_Background(void);                          // 0x00772250
    void Restore_Background(void);                       // 0x00772390
    void Draw_Image(Surface *surface, int dx, int dy);   // 0x00772740

    SHPStruct const *Image;   // +0x04
    int ImageFrame;           // +0x08
    int MouseState;           // +0x0C: hide count, shown at 0 (starts at -1)
    bool Captured;            // +0x10
    Point2D DrawnXY;          // +0x14: where the cursor is drawn (window)
    Point2D MouseXY;          // +0x1C: the last position read
    Surface *Screen;          // +0x24: the primary surface
    HWND Window;              // +0x28
    Rect ConfiningRect;       // +0x2C: the client area on the screen
    Point2D HotSpot;          // +0x3C
    BSurface *ScreenSave;     // +0x44: what the cursor covers on the screen
    Rect CursorRect;          // +0x48: the cursor in window coordinates
    BSurface *SurfaceSave;    // +0x58 (Draw_Mouse, sidebar false)
    Rect SurfaceSaveRect;     // +0x5C
    BSurface *SidebarSave;    // +0x6C (Draw_Mouse, sidebar true)
    Rect SidebarSaveRect;     // +0x70
    Rect UnusedRect;          // +0x80 (set empty, never read)
    int Unused90;             // +0x90 (-1)
    int Unused94;             // +0x94 (0)
};

extern WWMouseClass *WWMouse;  // 0x00839C68

// game.exe 0x007717E0 / 0x007719A0: start and stop the mouse thread
// (port: a service called from the message pump, Wwmous.cpp).
void Start_Mouse_Thread(void);
void Stop_Mouse_Thread(void);

#endif
