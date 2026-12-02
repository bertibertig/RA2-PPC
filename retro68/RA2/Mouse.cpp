// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MouseClass of game.exe 1.006 (Mouse.cpp) and the map object.

#include "Mouse.h"

#include <windows.h>

#include "Externs.h"
#include "Shape.h"
#include "Wwmous.h"
#include "ra2_platform.h"

MouseClass Map;  // 0x008324E0

namespace {

// 0x007E2AF8 MouseControl (24 bytes a row): the first frame of MOUSE.SHP,
// the frame count, the rate (system timer ticks per frame, 0 still), the
// first small frame (-1 none) and the hot spot's X and Y: 12345 (0x3039)
// the shape's centre, 54321 (0xD431) its far edge, else 0.
struct MouseControlStruct {
    short StartFrame;
    short FrameCount;
    short FrameRate;
    short SmallFrame;
    unsigned short X;
    unsigned short Y;
};

enum { HS_MID = 12345, HS_END = 54321 };

MouseControlStruct const MouseControl[MOUSE_COUNT] = {
    {0, 1, 0, 1, 0, 0},              // 0x00 normal
    {2, 1, 0, -1, HS_MID, 0},        // 0x01 scroll N
    {3, 1, 0, -1, HS_END, 0},        // NE
    {4, 1, 0, -1, HS_END, HS_MID},   // E
    {5, 1, 0, -1, HS_END, HS_END},   // SE
    {6, 1, 0, -1, HS_MID, HS_END},   // S
    {7, 1, 0, -1, 0, HS_END},        // SW
    {8, 1, 0, -1, 0, HS_MID},        // W
    {9, 1, 0, -1, 0, 0},             // NW
    {10, 1, 0, -1, HS_MID, 0},       // 0x09 cannot scroll N
    {11, 1, 0, -1, HS_END, 0},
    {12, 1, 0, -1, HS_END, HS_MID},
    {13, 1, 0, -1, HS_END, HS_END},
    {14, 1, 0, -1, HS_MID, HS_END},
    {15, 1, 0, -1, 0, HS_END},
    {16, 1, 0, -1, 0, HS_MID},
    {17, 1, 0, -1, 0, 0},
    {18, 13, 4, -1, HS_MID, HS_MID},   // 0x11 select
    {31, 10, 4, 42, HS_MID, HS_MID},   // 0x12 move
    {41, 1, 0, 52, HS_MID, HS_MID},    // 0x13 no move
    {53, 5, 4, 63, HS_MID, HS_MID},    // 0x14 attack
    {58, 5, 4, 63, HS_MID, HS_MID},    // 0x15 attack out of range
    {68, 5, 4, 73, HS_MID, HS_MID},
    {78, 10, 4, -1, HS_MID, HS_MID},
    {88, 1, 0, -1, HS_MID, HS_MID},
    {89, 10, 4, 100, HS_MID, HS_MID},  // 0x19 enter
    {99, 1, 0, 63, HS_MID, HS_MID},    // 0x1A no enter
    {110, 9, 4, -1, HS_MID, HS_MID},   // 0x1B deploy
    {119, 1, 0, -1, HS_MID, HS_MID},   // 0x1C no deploy
    {120, 9, 4, -1, HS_MID, HS_MID},
    {129, 10, 4, -1, HS_MID, HS_MID},  // 0x1E sell
    {139, 10, 4, -1, HS_MID, HS_MID},  // 0x1F sell unit
    {149, 1, 0, -1, HS_MID, HS_MID},   // 0x20 no sell
    {150, 20, 4, -1, HS_MID, HS_MID},
    {170, 20, 4, -1, HS_MID, HS_MID},
    {190, 1, 0, -1, HS_MID, HS_MID},
    {191, 7, 0, -1, HS_MID, HS_MID},
    {199, 5, 0, -1, HS_MID, HS_MID},
    {204, 5, 0, -1, HS_MID, HS_MID},
    {209, 5, 0, -1, HS_MID, HS_MID},
    {214, 5, 0, -1, HS_MID, HS_MID},
    {219, 5, 0, -1, HS_MID, HS_MID},
    {224, 5, 0, -1, HS_MID, HS_MID},
    {229, 5, 0, -1, HS_MID, HS_MID},
    {234, 5, 0, -1, HS_MID, HS_MID},
    {239, 10, 0, -1, HS_MID, HS_MID},
    {249, 10, 0, -1, HS_MID, HS_MID},
    {259, 10, 0, -1, HS_MID, HS_MID},
    {269, 10, 0, -1, HS_MID, HS_MID},
    {356, 1, 0, -1, HS_MID, HS_MID},
    {279, 20, 4, -1, HS_MID, HS_MID},
    {299, 10, 0, -1, HS_MID, HS_MID},
    {309, 10, 4, -1, HS_MID, HS_MID},
    {319, 10, 4, -1, HS_MID, HS_MID},
    {329, 10, 0, -1, HS_MID, HS_MID},
    {339, 6, 0, -1, HS_MID, HS_MID},
    {345, 1, 0, -1, HS_MID, HS_MID},
    {346, 5, 0, -1, HS_MID, HS_MID},
    {357, 12, 0, -1, HS_MID, HS_MID},
    {369, 15, 0, -1, HS_MID, HS_MID},
    {384, 1, 0, -1, HS_MID, HS_MID},
    {385, 1, 0, -1, HS_MID, HS_MID},
    {386, 1, 0, -1, HS_MID, HS_MID},
    {387, 1, 0, -1, HS_MID, HS_MID},
    {388, 1, 0, -1, HS_MID, HS_MID},
    {389, 1, 0, -1, HS_MID, HS_MID},
    {390, 1, 0, -1, HS_MID, HS_MID},
    {391, 1, 0, -1, HS_MID, HS_MID},
    {392, 1, 0, -1, HS_MID, HS_MID},
    {393, 1, 0, -1, HS_MID, HS_MID},
    {394, 10, 4, -1, HS_MID, HS_MID},
    {404, 9, 4, -1, HS_MID, HS_MID},
    {413, 9, 4, -1, HS_MID, HS_MID},
    {422, 9, 4, -1, HS_MID, HS_MID},
    {431, 1, 0, -1, HS_MID, HS_MID},
    {432, 1, 0, -1, HS_MID, HS_MID},
    {433, 1, 0, -1, HS_MID, HS_MID},
    {434, 1, 0, -1, HS_MID, HS_MID},
    {435, 15, 4, -1, HS_MID, HS_MID},
};

// 0x00A70F64 / 0x00A70FA4: MouseClass's MOUSE.SHP (loaded by One_Time)
// and whether it was read into a block of its own.
SHPStruct *MapMouseShape = 0;
bool MapMouseShapeAllocated = false;

// 0x00A70FA5: a shape was set once (the first Override always sets).
bool MouseShapeSet = false;
// 0x00A70F70 / 0x00A70F78: the animation timer on the system timer
// (start, ticks left).
int AnimStart = -1;
int AnimLeft = 0;

// SystemTimer::GetTime (0x0069A430): timeGetTime / 16, about 60 a second.
int System_Time(void)
{
    return (int)(timeGetTime() >> 4);
}

int Anim_Remaining(void)
{
    if (AnimStart == -1)
        return AnimLeft;
    int passed = System_Time() - AnimStart;
    return passed < AnimLeft ? AnimLeft - passed : 0;
}

// The common tail of 0x0059F250 / 0x0059F390 / 0x0059F090: the frame and
// the hot spot of the shape's row to WWMouseClass::Set_Cursor.
void Show_Cursor(int mouse, bool small, int offset)
{
    if (WWMouse == 0 || MapMouseShape == 0 || mouse < 0 || mouse >= MOUSE_COUNT)
        return;
    MouseControlStruct const &row = MouseControl[mouse];
    int frame = row.StartFrame;
    if (small && row.SmallFrame != -1)
        frame = row.SmallFrame;
    Point2D hotspot;
    hotspot.X = 0;
    hotspot.Y = 0;
    if (row.X == HS_MID)
        hotspot.X = SHP_Get_Width(MapMouseShape) / 2;
    if (row.X == HS_END)
        hotspot.X = SHP_Get_Width(MapMouseShape);
    if (row.Y == HS_MID)
        hotspot.Y = SHP_Get_Height(MapMouseShape) / 2;
    if (row.Y == HS_END)
        hotspot.Y = SHP_Get_Height(MapMouseShape);
    WWMouse->Set_Cursor(hotspot, MapMouseShape, frame + offset);
}

}  // namespace

// game.exe 0x0059F4F0 (0x0059FEF0 frees it at the end)
void MouseClass::One_Time(void)
{
    ScrollClass::One_Time();
    MapMouseShape = (SHPStruct *)Load_Whole_File_Ex("MOUSE.SHP", &MapMouseShapeAllocated);
    if (MapMouseShape == 0)
        RA2Log("MouseClass::One_Time: MOUSE.SHP not found");
}

// game.exe 0x0059F390
void MouseClass::AI(unsigned &input, Point2D const &mouse)
{
    MouseControlStruct const &row = MouseControl[CurrentMouseShape];
    if (row.FrameRate != 0 && Anim_Remaining() == 0) {
        MouseFrame = (MouseFrame + 1) % row.FrameCount;
        AnimStart = System_Time();
        AnimLeft = row.FrameRate;
        Show_Cursor(CurrentMouseShape, IsSmall, MouseFrame);
    }
    ScrollClass::AI(input, mouse);
}

// game.exe 0x0059F060
void MouseClass::Set_Default_Mouse(int mouse, bool small)
{
    NormalMouseShape = mouse;
    Override_Mouse_Shape(mouse, small);
}

// game.exe 0x0059F250
bool MouseClass::Override_Mouse_Shape(int mouse, bool small)
{
    if (mouse < 0 || mouse >= MOUSE_COUNT)
        return false;
    if (MouseControl[mouse].SmallFrame == -1)
        small = false;
    if (MouseShapeSet && (MapMouseShape == 0 || (mouse == CurrentMouseShape && small == IsSmall)))
        return false;
    MouseShapeSet = true;
    AnimStart = System_Time();
    AnimLeft = MouseControl[mouse].FrameRate;
    MouseFrame = 0;
    Show_Cursor(mouse, small, 0);
    CurrentMouseShape = mouse;
    IsSmall = small;
    return true;
}

// game.exe 0x0059F080
void MouseClass::Revert_Mouse_Shape(void)
{
    Override_Mouse_Shape(NormalMouseShape, false);
}

// game.exe 0x0059F090
void MouseClass::Mouse_Small(bool small)
{
    if (IsSmall == small)
        return;
    IsSmall = small;
    Show_Cursor(CurrentMouseShape, small, MouseFrame);
}
