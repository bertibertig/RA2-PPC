// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ShapeButtonClass of game.exe 1.006 (Shapebtn.h). Ancestor: Westwood's
// SHAPEBTN.CPP (EA's Red Alert source, GPL-3; docs/licenses.md).

#include "Shapebtn.h"

#include "Dsurface.h"
#include "Externs.h"
#include "Shape.h"

ConvertClass *NormalDrawer = 0;  // 0x008323C4 (inferred name)

// game.exe 0x00675020
ShapeButtonClass::ShapeButtonClass(void)
    : ToggleClass(0, 0, 0, 0, 0), IsFlashOn(false), FlashRate(0), FlashCountdown(0),
      IsReflectingState(false), DrawX(0), DrawY(0), IsOnSidebar(false), Drawer(NormalDrawer),
      IsDrawn(false), IsAlpha(false), Shape(0), IsAllocated(false)
{
}

// game.exe 0x00675060
ShapeButtonClass::ShapeButtonClass(unsigned id, SHPStruct const *shape, int x, int y, int w, int h,
                                   bool alpha)
    : ToggleClass(id, x, y, 0, 0), IsFlashOn(false), FlashRate(0), FlashCountdown(0),
      IsReflectingState(false), DrawX(0), DrawY(0), IsOnSidebar(false), Drawer(NormalDrawer),
      IsDrawn(false), IsAlpha(alpha), Shape(shape), IsAllocated(false)
{
    if (shape != 0) {
        Width = SHP_Get_Width(shape);
        Height = SHP_Get_Height(shape);
    }
    if (w != 0)
        Width = w;
    if (h != 0)
        Height = h;
}

// game.exe 0x006750F0 (the destructor body)
ShapeButtonClass::~ShapeButtonClass(void)
{
    Clear_Shape();
}

// game.exe 0x00675130
void ShapeButtonClass::Set_Shape(SHPStruct const *shape, int w, int h)
{
    Clear_Shape();
    Shape = shape;
    if (shape == 0) {
        Width = 0;
        Height = 0;
    } else {
        Width = SHP_Get_Width(shape);
        Height = SHP_Get_Height(shape);
    }
    if (w != 0)
        Width = w;
    if (h != 0)
        Height = h;
}

// game.exe 0x006751A0
void ShapeButtonClass::Clear_Shape(void)
{
    if (IsAllocated && Shape != 0) {
        operator delete((void *)Shape);
        Shape = 0;
        IsAllocated = false;
        Width = 0;
        Height = 0;
    }
}

// game.exe 0x006751E0
bool ShapeButtonClass::Draw_Me(bool forced)
{
    if (!ControlClass::Draw_Me(forced) || Shape == 0)
        return false;
    int frame;
    if (IsDisabled)
        frame = 2;
    else if (!IsReflectingState)
        frame = IsPressed ? 1 : 0;
    else if (IsFlashOn)
        frame = (IsOn ? 1 : 0) + 3;
    else
        frame = IsOn ? 1 : 0;
    Surface *surface = IsOnSidebar ? (Surface *)SidebarSurface : (Surface *)TempSurface;
    Point2D point;
    point.X = DrawX + X;
    point.Y = DrawY + Y;
    CC_Draw_Shape(surface, Drawer, Shape, frame, point, ScreenRect, IsAlpha ? 0x800 : 0);
    IsDrawn = true;
    return true;
}

// game.exe 0x006752D0
bool ShapeButtonClass::Start_Flashing(int rate, int delay, bool on)
{
    if (FlashRate != 0)
        return false;
    FlashRate = rate;
    FlashCountdown = rate + delay;
    IsFlashOn = on;
    return true;
}

// game.exe 0x00675300
bool ShapeButtonClass::Stop_Flashing(void)
{
    if (FlashRate == 0)
        return false;
    IsFlashOn = false;
    FlashCountdown = 0;
    FlashRate = 0;
    return true;
}

// game.exe 0x00675320
bool ShapeButtonClass::AI(void)
{
    if (!IsDisabled) {
        if (FlashCountdown != 0 && --FlashCountdown == 0) {
            IsFlashOn = !IsFlashOn;
            FlashCountdown = FlashRate;
            return true;
        }
    } else if (FlashRate != 0) {
        IsFlashOn = false;
        FlashCountdown = 0;
        FlashRate = 0;
        return true;
    }
    return false;
}
