// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Drawing the objects of the tactical view (Phase 4 m4.4/m4.5). A port
// file that groups what game.exe spreads over Tactical.cpp, Object.cpp,
// Techno.CPP, Unit.CPP, Infantry.CPP and Building.cpp, so the parts can be
// folded into their files once the parallel work on those files settles:
//
//   - TacticalClass's layer pass (0x006A93F0 with argument 1, called by
//     Render mode 2): the five layers in order, the visibility tests,
//     ObjectClass::Render (0x005D34E0, BuildingClass 0x0043A200).
//   - TechnoClass::Draw_Object (0x006D1510): an SHP frame through the
//     house's light convert with the Z read and the alpha lighting, and
//     its shadow frame.
//   - The voxel draw of UnitClass (0x006FF690 with the staging surface
//     0x00AD0604, the cached part draw 0x006D1D00, the shadow 0x006D21E0)
//     and the Draw_It of units (0x00700E70), infantry (0x00500550) and
//     buildings (0x0043A5E0).
//   - The Z-buffered, alpha-lit and darkening blits those draws select
//     (Object_Blit). WWLib's blitters (Convert.cpp) do not have the Z/alpha
//     slots yet; Object_Blit does what the exe's BlitTransXlatAlphaZRead,
//     RLEBlitTransXlatAlphaZRead and Blit(RLE)TransDarkenZRead do, for
//     plain and RLE frames, and can serve the other object drawers
//     (terrain, overlays) until the slots exist.
//
// docs/findings.md "Drawing objects (m4.4/m4.5)".

#ifndef RA2_OBJDRAW_H
#define RA2_OBJDRAW_H

#include "Surface.h"

class ConvertClass;
class ObjectClass;
class TacticalClass;
class TechnoClass;
struct SHPStruct;

// game.exe 0x006A93F0 (argument 1): the objects of the five layers into
// TempSurface (the logic page), each through its Render.
void Draw_Object_Layers(TacticalClass &tactical);

// game.exe 0x005D34E0 (ObjectClass vtable +0xFC Render; the building's
// 0x0043A200 folded in): the object's Draw_It at its Render_Coord's
// client point, clipped to TacticalRect.
bool Render_Object(ObjectClass *object, bool force);

// Copies `width` x `height` 8-bit pixels (`pitch` bytes per row; 0 is
// transparent) to `x`, `y` inside `window` of the 16-bit `dest`, as the
// exe's object blitters do for `flags` (ShapeFlagsType): SHAPE_DARKEN
// halves the destination, SHAPE_ALPHA picks the shade from the alpha
// buffer and `brightness` (the ...Alpha blitters' alpha level; 1000 =
// normal), else the convert's middle shade. With SHAPE_ZREAD a pixel is
// drawn only where its Z value is below the Z buffer's, the row values
// from `zadjust` and the gradient `zgradient` (0..3, table 0x007CE168) as
// Bit_Blit (0x00434B40) computes them. The Z buffer is never written.
// With `rle` the pixels are an RLE (format 3) frame's rows (`pitch`
// unused), read in place as the exe's RLE blitters do: only the clipped
// rows, transparent runs skipped.
void Object_Blit(Surface &dest, Rect const &window, int x, int y, unsigned char const *pixels,
                 int pitch, int width, int height, unsigned flags, ConvertClass *convert,
                 int zadjust, int zgradient, int brightness, bool rle = false);

// CC_Draw_Shape (0x0049EEA0) for the objects: `frame` of `shape` (plain or
// RLE) through Object_Blit; SHAPE_CENTER centres the full image on `point`.
void Object_Draw_Shape(Surface &dest, ConvertClass *convert, SHPStruct const *shape, int frame,
                       Point2D const &point, Rect const &window, unsigned flags, int zadjust,
                       int zgradient, int brightness);

// game.exe 0x006D1510 (TechnoClass::Draw_Object, vtable +0x494) at rest:
// `frame` with SHAPE_ZREAD | SHAPE_ALPHA | SHAPE_CENTER (Z adjust
// `zadjust` - 2), then with `shadow` the shadow frame (frame + count / 2,
// SHAPE_DARKEN, Z adjust -Adjust_For_Z(z) - 4, gradient 0).
void Techno_Draw_Object(TechnoClass *techno, ConvertClass *convert, SHPStruct const *shape,
                        int frame, Point2D const &point, Rect const &window, int zadjust,
                        int zgradient, bool shadow, int intensity);

// game.exe 0x006D7990 (TacticalClass::StartDrawActionLineTimer): the
// action lines show for 25 frames from now (Left_Release's orders).
void Start_Action_Line_Timer(void);
// The action lines of the player's selected foot objects (0x006A45A0's
// loop, FootClass 0x004CA8B0), after the object layers.
void Draw_All_Action_Lines(void);

// Port: the voxel image cache's size (images, bytes) for the logs.
void Voxel_Cache_Stats(int &images, int &bytes);

#endif
