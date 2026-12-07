// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TacticalClass of game.exe 1.006 (Tactical.h).

#include "Tactical.h"
#include "Persist.h"  // Phase 7

#include "Objdraw.h"

#include <stdio.h>
#include <string.h>

#include "Bitfont.h"     // Draw_Timers
#include "ColorScheme.h"
#include "Dialog.h"
#include "Dsurface.h"
#include "Externs.h"
#include "Layer.h"
#include "Map.h"
#include "Mouse.h"
#include "House.h"
#include "Production.h"  // m5.8: Draw_Placement_Grid
#include "Session.h"
#include "Stringtable.h"
#include "Super.h"
#include "Trigger.h"
#include "Type.h"
#include "Terrain.h"
#include "Theater.h"
#include "Zbuffer.h"
#include "Dirtyrec.h"  // port (Phase 8 spike): render_dirty
#include "ra2_platform.h"
#include "ra2_prof.h"
#include "ra2_copy.h"

TacticalClass *TacticalMap = 0;  // 0x0083996C
Rect TacticalView = {0, 0, 0, 0};  // 0x00ABE560
bool TacticalComplete = false;   // 0x00ABFD6C

namespace {

float Float_Bits(unsigned bits)
{
    union {
        unsigned u;
        float f;
    } value;
    value.u = bits;
    return value.f;
}

// 0x00ABE490: the screen rise per lepton of height, computed by the
// static initialisers 0x006A20E0.. (15 pixels per 104 leptons through the
// projection; value from the x86 oracle).
double const ZScale = 0.14350360082660085;

// 0x00ABE570 / 0x00ABE4E0 (made on first use): the eight directions.
int const DirX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
int const DirY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

void Log_Once(bool &logged, char const *text)
{
    if (!logged) {
        logged = true;
        RA2Log("%s", text);
    }
}

bool DirtyLogged = false;
bool BuildingLogged = false;
bool ObjectsLogged = false;
bool ShadowLogged = false;
bool FogLogged = false;

} // namespace

// game.exe 0x006A24B0. The exe builds the projection matrix from
// rotations (identity, Rotate_X 0x00ABE4D0, Rotate_Z 0x00ABE5C8, Scale
// 0x007A8844 / 0x00ABE4C0); the port takes the result's bits (the x86
// oracle), the same floats.
TacticalClass::TacticalClass(void) :
    AbstractClass(NoInitClass())  // 0x0040FF10: no unique ID
{
    UniqueID = -1;
    TacPos.X = TacPos.Y = 0;
    LastTacPos.X = LastTacPos.Y = 0;
    DirtyCellCount = 0;
    Center.X = Center.Y = 0;
    LastCenter.X = LastCenter.Y = 0;
    Target.X = Target.Y = 0;
    IsToRedraw = true;
    PositionChanged = false;
    VisibleCell.X = VisibleCell.Y = 0;
    VisibleCellsAcross = 0;
    VisibleCellsDown = 0;
    Init_Iso_Matrix();
    TacticalMap = this;
}

void TacticalClass::Init_Iso_Matrix(void)
{
    memset(&IsoMatrix, 0, sizeof(IsoMatrix));
    IsoMatrix.Row[0][0] = Float_Bits(0x408888CE);
    IsoMatrix.Row[0][1] = Float_Bits(0x410888CE);
    IsoMatrix.Row[1][0] = Float_Bits(0xC08888CE);
    IsoMatrix.Row[1][1] = Float_Bits(0x410888CE);
    IsoMatrix.Row[2][2] = 1.0f;
}

// ---- Phase 7: save games (Persist.h) ----

TacticalClass::TacticalClass(NoInitClass const &x) :
    AbstractClass(x)
{
    // Only the fields Persist does not fill.
    DirtyCellCount = 0;
    IsToRedraw = true;
    PositionChanged = false;
    TacPos.X = TacPos.Y = 0;
    LastTacPos.X = LastTacPos.Y = 0;
    Center.X = Center.Y = 0;
    LastCenter.X = LastCenter.Y = 0;
    Target.X = Target.Y = 0;
    VisibleCell.X = VisibleCell.Y = 0;
    VisibleCellsAcross = VisibleCellsDown = 0;
    Init_Iso_Matrix();
}

namespace {
// The singleton: a save's Tactical is read into TacticalMap.
AbstractClass *Persist_Match_Tactical(PersistImage &)
{
    return TacticalMap;
}
} // namespace
PERSIST_MATCH_FACTORY(TacticalClass, RTTI_TACTICALMAP, Persist_Match_Tactical);

// The view position. Not kept by the port: the camera (+0xA8..+0xDC), the
// dirty cell list (+0xE0 count, +0xE4 cells: written empty; the exe's
// load swizzles it and zeroes +0xDB0), the frame timer (+0xDA0..) and the
// matrix +0xDE4 (constant, made by the constructor).
void TacticalClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.I32(0xB0, TacPos.X);
    image.I32(0xB4, TacPos.Y);
    image.I32(0xB8, LastTacPos.X);
    image.I32(0xBC, LastTacPos.Y);
    if (!image.Loading)
        image.I32(0xE0, DirtyCellCount = 0);
    image.I32(0xD64, Center.X);
    image.I32(0xD68, Center.Y);
    image.I32(0xD6C, LastCenter.X);
    image.I32(0xD70, LastCenter.Y);
    image.I32(0xD74, Target.X);
    image.I32(0xD78, Target.Y);
    image.Bool(0xD7C, IsToRedraw);
    image.Bool(0xD7D, PositionChanged);
    int x = VisibleCell.X, y = VisibleCell.Y;
    image.I32(0xD80, x);
    image.I32(0xD84, y);
    VisibleCell.X = (short)x;
    VisibleCell.Y = (short)y;
    image.I32(0xD88, VisibleCellsAcross);
    image.I32(0xD8C, VisibleCellsDown);
}

// 0x006AC320 after the image: the centre clamped to the map (unless the
// scenario is being set up), the target on it, TacPos and the visible
// cells again, PositionChanged.
void TacticalClass::Persist_Loaded(void)
{
    DirtyCellCount = 0;
    Point2D center = Center;
    if (Clamp_Position(center) && !ScenarioInit)
        Center = center;
    Target = Center;
    Update_Position();
    PositionChanged = true;
    TacticalMap = this;
}

// ---- end Phase 7 ----

// game.exe 0x006A27A0
Point2D TacticalClass::Coords_To_Screen(CoordStruct const &coord)
{
    int sx = coord.X * 60 / 2 + -coord.Y * 60 / 2;
    int sy = coord.X * 30 / 2 + coord.Y * 30 / 2;
    Point2D point;
    point.X = sx / 256;
    point.Y = sy / 256 - Adjust_For_Z(coord.Z);
    return point;
}

// game.exe 0x006A2970 (x87: h * K + (h >= 728) + 0.5, truncated)
int TacticalClass::Adjust_For_Z(int height)
{
    return (int)((double)height * ZScale + (double)(height >= 728 ? 1 : 0) + 0.5);
}

// game.exe 0x006A29D0
bool TacticalClass::Coords_To_Client(CoordStruct const &coord, Point2D &point) const
{
    point = Coords_To_Screen(coord);
    point.X -= TacPos.X;
    point.Y -= TacPos.Y;
    if (point.X < -360 || point.X > TacticalView.Width + 360)
        return false;
    if (point.Y < -180)
        return false;
    return point.Y <= TacticalView.Height + 180;
}

// game.exe 0x006A8C80. MapSize at 0x008325C8, LocalSize at 0x008325D8
// (Map +0xE8, +0xF8); the view size from TacticalRect.
bool TacticalClass::Clamp_Position(Point2D &center) const
{
    Rect const &map = Map.MapSize;
    Rect const &local = Map.LocalSize;
    int minx = TacticalRect.Width / 2 + (local.X * 2 - map.Width) * 30;
    int maxx = local.Width * 60 - TacticalRect.Width + minx;
    int miny = (map.Width + local.Y * 2 - 5) * 15 + TacticalRect.Height / 2;
    int maxy = (local.Height * 60 + 0x10E) / 2 - TacticalRect.Height + miny;
    bool moved = false;
    if (center.Y < miny) {
        moved = true;
        center.Y = miny;
    } else if (center.Y > maxy) {
        center.Y = maxy;
        moved = true;
    }
    if (center.X < minx) {
        center.X = minx;
        return true;
    }
    if (center.X > maxx) {
        center.X = maxx;
        return true;
    }
    return moved;
}

// game.exe 0x006A9170
void TacticalClass::Update_Position(void)
{
    TacPos.X = Center.X - TacticalView.Width / 2;
    TacPos.Y = Center.Y - TacticalView.Height / 2;
    Vector3 screen;
    screen.X = (float)(TacPos.X - 60);
    screen.Y = (float)(TacPos.Y - 30);
    screen.Z = 0.0f;
    Vector3 leptons = Matrix3D::Transform(IsoMatrix, screen);
    int x = (int)leptons.X;
    int y = (int)leptons.Y;
    VisibleCell.X = (short)(x / 256);
    VisibleCell.Y = (short)(y / 256);
    VisibleCellsAcross = TacticalView.Width / 60 + 2;
    VisibleCellsDown = TacticalView.Height / 15 + 4;
}

// game.exe 0x006A66B0
void TacticalClass::Set_Tactical_Position(CoordStruct const &coord)
{
    Point2D screen = Coords_To_Screen(coord);
    Point2D clamped = screen;
    if (Clamp_Position(clamped) && !ScenarioInit)
        screen = clamped;
    Center = screen;
    Target = screen;
    Update_Position();
    PositionChanged = true;
}

// game.exe 0x006A65A0
void TacticalClass::Set_View(Rect const &rect)
{
    TacticalView = rect;
    Point2D target = Target;
    if (Clamp_Position(target) && !ScenarioInit)
        Target = target;
    Center = Target;
    Update_Position();
    PositionChanged = true;
}

// game.exe 0x006A8B70
void TacticalClass::Scroll(int dir, int distance)
{
    int x = Center.X + DirX[dir & 7] * distance;
    int y = Center.Y + DirY[dir & 7] * distance;
    if (x != Center.X || y != Center.Y) {
        Target.X += x - Center.X;
        Target.Y += y - Center.Y;
    }
}

// game.exe 0x006AA840. The exe returns the direction left after clamping
// (table 0x007F6930); the port only needs whether the view can move.
int TacticalClass::Can_Scroll(int dir) const
{
    Point2D next;
    next.X = Center.X + DirX[dir & 7];
    next.Y = Center.Y + DirY[dir & 7];
    Point2D clamped = next;
    if (Clamp_Position(clamped) && !ScenarioInit)
        next = clamped;
    if (next.X == Center.X && next.Y == Center.Y)
        return -1;
    return dir;
}

// game.exe 0x006A2DD0 (partial)
void TacticalClass::AI(void)
{
    if (Target.X != Center.X || Target.Y != Center.Y) {
        Point2D target = Target;
        Point2D clamped = target;
        if (Clamp_Position(clamped) && !ScenarioInit)
            target = clamped;
        Center = target;
        Target = target;
        Update_Position();
        PositionChanged = true;
    }
}

// game.exe 0x006A7BA0
void TacticalClass::Draw_Tiles(Rect const &rect)
{
    Vector3 screen;
    screen.X = (float)(rect.X + TacPos.X - TacticalRect.X);
    screen.Y = (float)(rect.Y + TacPos.Y - TacticalRect.Y);
    screen.Z = 0.0f;
    Vector3 leptons = Matrix3D::Transform(IsoMatrix, screen);
    int lx = (int)leptons.X;
    int ly = (int)leptons.Y;
    int startx = (short)(lx / 256) - 2;
    int starty = (short)(ly / 256);
    int rows = rect.Height / 15 + 17;
    int columns = rect.Width / 60 + 4;
    for (int row = 0; row < rows; row++) {
        CellStruct cell;
        cell.X = (short)(startx + row / 2);
        cell.Y = (short)(starty + (row + 1) / 2);
        for (int column = 0; column < columns; column++) {
            if (Map.Coordinates_Legal(cell)) {
                CellClass *ptr = Map[cell];
                Rect shape = Intersect(rect, ptr->Shape_Rect());
                CoordStruct corner = {cell.X * 256, cell.Y * 256, 0};
                Point2D point;
                Coords_To_Client(corner, point);
                point.X -= 30;
                if (shape.Width > 0 && shape.Height > 0)
                    ptr->Draw_Tile(point, rect, false);
            }
            cell.X++;
            cell.Y--;
        }
    }
}

// game.exe 0x006A7350. The walk starts 4 cells left and 2 up of the
// cell under the rect's corner (leptons clamped to 0) and runs the rows
// bottom up (h / 15 + 22 of them, w / 60 + 4 cells each); a cell with an
// overlay whose rectangle meets `rect` draws it at its corner (Z 0) less
// 30. Then the same walk for the shadows.
void TacticalClass::Draw_Overlays(Rect const &rect)
{
    Vector3 screen;
    screen.X = (float)(rect.X + TacPos.X - TacticalRect.X);
    screen.Y = (float)(rect.Y + TacPos.Y - TacticalRect.Y);
    screen.Z = 0.0f;
    Vector3 leptons = Matrix3D::Transform(IsoMatrix, screen);
    int lx = (int)leptons.X;
    int ly = (int)leptons.Y;
    if (lx < 0)
        lx = 0;
    if (ly < 0)
        ly = 0;
    int startx = (short)(lx / 256) - 4;
    int starty = (short)(ly / 256) - 2;
    int columns = rect.Width / 60 + 4;
    int last = rect.Height / 15 + 21;
    for (int pass = 0; pass < 2; pass++) {
        for (int row = last; row >= 0; row--) {
            CellStruct cell;
            cell.X = (short)(startx + row / 2);
            cell.Y = (short)(starty + (row + 1) / 2);
            for (int column = 0; column < columns; column++) {
                if (Map.Coordinates_Legal(cell)) {
                    CellClass *ptr = Map[cell];
                    if (ptr->OverlayTypeIndex != -1) {
                        Rect box = pass == 0 ? ptr->Overlay_Rect() : ptr->Overlay_Shadow_Rect();
                        box = Intersect(rect, box);
                        if (box.Width > 0 && box.Height > 0) {
                            CoordStruct corner = {cell.X * 256, cell.Y * 256, 0};
                            Point2D point;
                            Coords_To_Client(corner, point);
                            point.X -= 30;
                            if (pass == 0)
                                ptr->Draw_Overlay(point, rect);
                            else
                                ptr->Draw_Overlay_Shadow(point, rect);
                        }
                    }
                }
                cell.X++;
                cell.Y--;
            }
        }
    }
}

// game.exe 0x006A9E10 (called with force 1 and the same rect twice from
// 0x006A4350): the ground layer's terrain objects from the last to the
// first; those the layer pass draws (animated, falling), inactive ones and
// those whose redraw rect misses `rect` are skipped.
void TacticalClass::Draw_Terrain_Objects(Rect const &rect)
{
    LayerClass &layer = Layers[LAYER_GROUND];
    for (int i = layer.Count() - 1; i >= 0; i--) {
        ObjectClass *object = layer[i];
        if (object->What_Am_I() != RTTI_TERRAIN || !object->IsActive)
            continue;
        TerrainClass *terrain = (TerrainClass *)object;
        if (terrain->Is_Drawn_In_Layers())
            continue;
        Rect r = terrain->Redraw_Rect();
        int x = r.X + TacticalRect.X;
        int y = r.Y + TacticalRect.Y;
        if (x < rect.X + rect.Width && y < rect.Y + rect.Height && rect.X < r.Width + x &&
            rect.Y < r.Height + y)
            terrain->Render(rect, true);
    }
}

// game.exe 0x006A7820 (called from 0x006A3EF0 with the whole view for a
// complete redraw, else with the strips that came into view; its dirty
// cell and redraw rect parts are not ported). The same walk as the tile
// pass; each cell's 60 x 30 box at ground level (Z 0, whatever the cell's
// height), clipped to `rect` and the tactical rect.
void TacticalClass::Draw_Shroud_Alpha(Rect const &rect)
{
    Vector3 screen;
    screen.X = (float)(rect.X + TacPos.X - TacticalRect.X);
    screen.Y = (float)(rect.Y + TacPos.Y - TacticalRect.Y);
    screen.Z = 0.0f;
    Vector3 leptons = Matrix3D::Transform(IsoMatrix, screen);
    int lx = (int)leptons.X;
    int ly = (int)leptons.Y;
    if (lx < 0)
        lx = 0;
    if (ly < 0)
        ly = 0;
    int startx = (short)(lx / 256) - 2;
    int starty = (short)(ly / 256);
    int rows = rect.Height / 15 + 17;
    int columns = rect.Width / 60 + 4;
    for (int row = 0; row < rows; row++) {
        CellStruct cell;
        cell.X = (short)(startx + row / 2);
        cell.Y = (short)(starty + (row + 1) / 2);
        for (int column = 0; column < columns; column++) {
            if (Map.Coordinates_Legal(cell)) {
                CellClass *ptr = Map[cell];
                CoordStruct corner = {cell.X * 256, cell.Y * 256, 0};
                Point2D point = Coords_To_Screen(corner);
                point.X -= TacPos.X + 30;
                point.Y -= TacPos.Y;
                Rect box = Make_Rect(point.X, point.Y + TacticalRect.Y, 60, 30);
                box = Intersect(TacticalRect, Intersect(rect, box));
                if (box.Width > 0 && box.Height > 0) {
                    Point2D at;
                    at.X = TacticalRect.X + point.X;
                    at.Y = TacticalRect.Y + point.Y;
                    ptr->Draw_Shroud(at, box);
                }
            }
            cell.X++;
            cell.Y--;
        }
    }
}

namespace {

// The edges of SHROUD.SHP (and FOG.SHP) by frame, the exe's table
// 0x007AC3BC in the form of its rule: frames 1..14 show the dark sides of
// the diamond (high nibble: NE 1 = cell y-1, SE 2 = x+1, SW 4 = y+1, NW 8
// = x-1), 15 is all dark; frames 16..46 add the dark corners whose two
// sides are clear (low nibble: N 1 = x-1,y-1, E 2 = x+1,y-1, S 4 =
// x+1,y+1, W 8 = x-1,y+1).
unsigned char const ShroudFrameEdges[47] = {
    0x00, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80, 0x90, 0xA0, 0xB0, 0xC0, 0xD0, 0xE0, 0xF0,
    0x14, 0x28, 0x38, 0x41, 0x61, 0x82, 0x94, 0xC2, 0x18, 0x21, 0x42, 0x84, 0x1C, 0x29, 0x43, 0x86,
    0x01, 0x02, 0x04, 0x08, 0x03, 0x06, 0x0C, 0x09, 0x07, 0x0E, 0x0D, 0x0B, 0x05, 0x0A, 0x0F};

// 0x007AC3BC: the frame by the mask of dark neighbours (GetOcclusion's
// bits: 0x40 x-1,y-1; 0x80 y-1; 0x01 x+1,y-1; 0x20 x-1; 0x02 x+1; 0x10
// x-1,y+1; 0x08 y+1; 0x04 x+1,y+1); built from ShroudFrameEdges.
signed char OcclusionFrame[256];
bool OcclusionFrameMade = false;

void Make_Occlusion_Frames(void)
{
    OcclusionFrameMade = true;
    for (int mask = 0; mask < 256; mask++) {
        int sides = ((mask & 0x80) ? 1 : 0) | ((mask & 0x02) ? 2 : 0) | ((mask & 0x08) ? 4 : 0)
                    | ((mask & 0x20) ? 8 : 0);
        int corners = 0;
        if ((mask & 0x40) && !(sides & (8 | 1)))
            corners |= 1;
        if ((mask & 0x01) && !(sides & (1 | 2)))
            corners |= 2;
        if ((mask & 0x04) && !(sides & (2 | 4)))
            corners |= 4;
        if ((mask & 0x10) && !(sides & (4 | 8)))
            corners |= 8;
        int edges = sides << 4 | corners;
        int frame = -1;
        if (sides == 15)
            frame = -2;
        else if (edges != 0)
            for (int i = 1; i < 47; i++)
                if (ShroudFrameEdges[i] == edges)
                    frame = i;
        OcclusionFrame[mask] = (signed char)frame;
    }
}

} // namespace

// game.exe 0x006A8D40
int TacticalClass::Get_Occlusion(CellStruct const &cell, bool fog)
{
    if (!OcclusionFrameMade)
        Make_Occlusion_Frames();
    // The fog flags (+0x140): bit 1 like SIGHT_REVEALED, bit 0 like
    // SIGHT_MAPPED.
    unsigned any = fog ? 3 : (SIGHT_REVEALED | SIGHT_MAPPED);
    unsigned seen = fog ? 2 : SIGHT_REVEALED;
    CellClass *centre = Map[cell];
    unsigned flags = fog ? centre->Flags : centre->SightFlags;
    int result = (flags & any) == 0 ? -2 : -1;
    if ((flags & seen) == 0)
        return result;
    static int const dx[8] = {-1, 0, 1, -1, 1, -1, 0, 1};
    static int const dy[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
    static int const bit[8] = {0x40, 0x80, 0x01, 0x20, 0x02, 0x10, 0x08, 0x04};
    int mask = 0;
    for (int i = 0; i < 8; i++) {
        CellStruct next;
        next.X = (short)(cell.X + dx[i]);
        next.Y = (short)(cell.Y + dy[i]);
        CellClass *ptr = Map[next];
        if (((fog ? ptr->Flags : ptr->SightFlags) & seen) == 0)
            mask |= bit[i];
    }
    return OcclusionFrame[mask];
}

void TacticalClass::Draw_Tile_Layer_Buildings(Rect const &rect)
{
    (void)rect;
    Log_Once(BuildingLogged, "unported: TacticalClass buildings in the tile layer (0x006A4100, "
                             "0x006A9F60)");
}

void TacticalClass::Draw_Objects_And_Shroud(void)
{
    RA2ProfScope zone(RA2_PROF_LAYERS);
    Draw_Placement_Grid();      // m5.8: 0x006A5670(0)
    Draw_Object_Layers(*this);  // 0x006A93F0(1): the five layers (Objdraw.cpp)
    Draw_All_Action_Lines();    // 0x006A4F1D..: the selection's action lines
    // The rest of mode 2 (the shroud edges, the animations, the radial
    // indicators: 0x006AB360 .. 0x006A7E80) follows here.
    Log_Once(ObjectsLogged, "unported: TacticalClass mode 2: animations, radial indicators and "
                            "the shroud edges (0x006AB360 .. 0x006A7E80)");
}

namespace {

// The colour scheme `index` (ColorSchemes 0x00AB6EFC; 0 when the port has
// not built the schemes).
ColorScheme const *Scheme_At(int index)
{
    if (index < 0 || index >= ColorSchemes.Count())
        return 0;
    return ColorSchemes[index];
}

// game.exe 0x006A5280 (fastcall line, scheme; seconds, caption, flash
// time, flash; inferred name Print_Timer): "caption  mm:ss" (or
// "h:mm:ss") right-aligned at the view's bottom right, `line` lines up,
// in the scheme's colour on a black box. At 0 seconds with a flash state
// it toggles once a second (Audio_Get_Time) and shows in scheme 0 while
// set. `blinktime` is the 64-bit time as two ints (low, high).
void Print_Timer(int line, ColorScheme const *scheme, int seconds, wchar_t const *caption,
                 int *blinktime, bool *blink)
{
    BitFont *font = Font_Ptr((TextPrintType)0x4618);
    int hours = seconds / 60 / 60;
    wchar_t text[256];
    if (caption == 0)
        caption = L"";
    {
        // Formatted as the exe's L"%s  %02d:%02d" / L"%s  %d:%02d:%02d".
        int minutes = seconds / 60 % 60;
        int secs = seconds % 60;
        char digits[32];
        if (hours == 0)
            snprintf(digits, sizeof(digits), "  %02d:%02d", minutes, secs);
        else
            snprintf(digits, sizeof(digits), "  %d:%02d:%02d", hours, minutes, secs);
        int n = 0;
        for (; caption[n] != 0 && n < 200; n++)
            text[n] = caption[n];
        for (int i = 0; digits[i] != 0; i++)
            text[n++] = (wchar_t)(unsigned char)digits[i];
        text[n] = 0;
    }
    if (seconds == 0 && blinktime != 0 && blink != 0) {
        unsigned long long next = (unsigned long long)(unsigned)blinktime[0]
                                  | (unsigned long long)(unsigned)blinktime[1] << 32;
        unsigned long long now = (unsigned long long)Audio_Get_Time();
        if (next <= now) {
            next = now + 1000;
            blinktime[0] = (int)(unsigned)next;
            blinktime[1] = (int)(unsigned)(next >> 32);
            *blink = !*blink;
        }
        if (*blink)
            scheme = Scheme_At(0);
    }
    if (scheme == 0 || font == 0 || CompositeSurface == 0)
        return;
    Point2D point;
    point.X = TacticalRect.Width - 3;
    point.Y = TacticalRect.Height - (font->Get_Line_Height() + 2) * (line + 1);
    // 0x00497B40 takes the text as its format again.
    Fancy_Text_Print_Wide(text, CompositeSurface, CompositeSurface->Get_Rect(), point, scheme, 0,
                          (TextPrintType)0x4618);
}

} // namespace

void TacticalClass::Draw_Timers(void)
{
    int line = 0;
    // The mission timer while it runs, in the player's colour.
    if (TriggerScen.MissionTimer.Start != -1 && PlayerPtr != 0) {
        Print_Timer(line, Scheme_At(PlayerPtr->ColorSchemeIndex), TriggerScen.MissionTimer.Remaining() / 15,
                    TriggerScen.MissionTimerText, 0, 0);
        line = 1;
    }
    // The supers, in their owner's colour; in a campaign one on hold
    // that has not started charging is left out.
    for (int i = 0; i < ShowTimers.Count(); i++) {
        SuperClass *super = ShowTimers[i];
        if (super->IsSuspended && SessionType == 0 && super->Time_Left() == super->Type->RechargeTime)
            continue;
        Print_Timer(line, super->Owner != 0 ? Scheme_At(super->Owner->ColorSchemeIndex) : 0,
                    super->Time_Left() / 15, super->Type->UINameText, super->ChargeDrainTimer,
                    &super->BlinkState);
        line++;
    }
    // Every house's blackout (a spied power plant), in the house's colour.
    for (int i = 0; i < Houses.Count(); i++) {
        HouseClass *house = Houses[i];
        int left = house->BlackoutTimer.Remaining();
        if (left > 0) {
            Print_Timer(line, Scheme_At(house->ColorSchemeIndex), left / 15,
                        StringTable::LoadString("MSG:BlackoutTime"), 0, 0);
            line++;
        }
    }
    // Port: a log line when the number of countdowns changes (autotests).
    static int LastLines = 0;
    if (line != LastLines) {
        RA2LogAlways("Draw_Timers: %d countdown line(s) (%d supers listed) at frame %d", line, ShowTimers.Count(), Frame);
        LastLines = line;
    }
}

namespace {

// Port: set by a scroll that also shifted the composite surface's memory
// (Shift_Both), so that Render mode 1 copies only the strips drawn into
// the tile surface instead of the whole view (the rest is equal already).
bool CompositeShifted = false;

// Port: the exe's shifted copy of the kept terrain (Copy_From `from` of
// `tile` to `to` of `composite`, before the two swap) that also moves the
// same pixels inside `tile` itself, in one pass (the second write comes
// from the row just written, in the cache). After the swap the composite
// then holds the shifted terrain too; mode 1 copies only the new strips.
// False (nothing done) when the rectangles do not lie inside both
// surfaces; the caller copies as the exe does then.
bool Shift_Both(DSurface &composite, Rect const &to, DSurface &tile, Rect const &from)
{
    if (to.Width != from.Width || to.Height != from.Height || to.Width <= 0 || to.Height <= 0)
        return false;
    if (composite.Get_Bytes_Per_Pixel() != 2 || tile.Get_Bytes_Per_Pixel() != 2
        || composite.Get_Pitch() != tile.Get_Pitch())
        return false;
    Rect const *rects[2] = {&to, &from};
    for (int i = 0; i < 2; i++) {
        Rect const &r = *rects[i];
        if (r.X < 0 || r.Y < 0 || r.X + r.Width > tile.Get_Width() || r.Y + r.Height > tile.Get_Height()
            || r.X + r.Width > composite.Get_Width() || r.Y + r.Height > composite.Get_Height())
            return false;
    }
    unsigned char *c = (unsigned char *)composite.Lock(0, 0);
    if (c == 0)
        return false;
    unsigned char *t = (unsigned char *)tile.Lock(0, 0);
    if (t == 0) {
        composite.Unlock();
        return false;
    }
    int pitch = tile.Get_Pitch();
    size_t bytes = (size_t)to.Width * 2;
    // Moving down: bottom-up, so that no source row of `tile` is
    // overwritten before it is read.
    bool up = to.Y > from.Y;
    for (int i = 0; i < to.Height; i++) {
        int row = up ? to.Height - 1 - i : i;
        unsigned char *dc = c + (to.Y + row) * pitch + to.X * 2;
        unsigned char const *src = t + (from.Y + row) * pitch + from.X * 2;
        unsigned char *dt = t + (to.Y + row) * pitch + to.X * 2;
        RA2CopyPixels(dc, src, bytes);
        memcpy(dt, dc, bytes);
    }
    tile.Unlock();
    composite.Unlock();
    return true;
}

// perf (Phase 5): port stand-in for the exe's dirty cells and redraw
// rects (0x006A33F0, +0xE0, 0x00ABE5B4; not reconstructed yet): the
// visible cells whose shroud edge changed (MapClass::Reveal_Area3 sets
// CellClass::NeedsRedraw) are redrawn in their rectangles in Render mode
// 1: cells up to DIRTY_AREA_PER_FRAME pixels of their rectangles a frame
// (the rest the next frames), overlapping rectangles merged. Until the
// sidebar mis-mapping was fixed, complete redraws after each production
// change did this for the whole view (100 ms on the G3).
enum { DIRTY_CELLS_PER_FRAME = 24, DIRTY_AREA_PER_FRAME = 40000 };

Rect Union_Rect(Rect const &a, Rect const &b)
{
    int x0 = a.X < b.X ? a.X : b.X;
    int y0 = a.Y < b.Y ? a.Y : b.Y;
    int x1 = a.X + a.Width > b.X + b.Width ? a.X + a.Width : b.X + b.Width;
    int y1 = a.Y + a.Height > b.Y + b.Height ? a.Y + a.Height : b.Y + b.Height;
    return Make_Rect(x0, y0, x1 - x0, y1 - y0);
}

// Merges two rectangles where their union is no larger than both apart
// (the overlap pays for the corners the union adds).
int Merge_Rects(Rect *rects, int count)
{
    bool merged = true;
    while (merged) {
        merged = false;
        for (int i = 0; i < count && !merged; i++) {
            for (int j = i + 1; j < count; j++) {
                Rect u = Union_Rect(rects[i], rects[j]);
                if (u.Width * u.Height <= rects[i].Width * rects[i].Height +
                                              rects[j].Width * rects[j].Height) {
                    rects[i] = u;
                    rects[j] = rects[--count];
                    merged = true;
                    break;
                }
            }
        }
    }
    return count;
}

// A cell's redraw rectangle: its tile with the extra image, its diamond
// at ground level (the shroud), and 48 pixels above for overlays (ore,
// walls), clipped to the view.
Rect Dirty_Cell_Rect(CellClass const *cell)
{
    Rect rect = cell->Shape_Rect();
    Rect ground = rect;
    ground.Y = rect.Y + rect.Height - 30 + cell->Level * 15;
    ground.Height = 30;
    int top = rect.Y < ground.Y ? rect.Y : ground.Y;
    int bottom = rect.Y + rect.Height > ground.Y + 30 ? rect.Y + rect.Height : ground.Y + 30;
    rect.Y = top - 48;
    rect.Height = bottom - rect.Y;
    return Intersect(TacticalRect, rect);
}

// The visible cells with NeedsRedraw (the walk of Draw_Tiles over the
// view); takes up to `room` of them, clearing their flags, or with
// `room` 0 clears every visible flag (a complete redraw draws them all).
int Collect_Dirty_Cells(TacticalClass &tactical, Rect *rects, int room)
{
    Rect const &view = TacticalRect;
    Vector3 screen;
    screen.X = (float)tactical.TacPos.X;
    screen.Y = (float)tactical.TacPos.Y;
    screen.Z = 0.0f;
    Vector3 leptons = Matrix3D::Transform(tactical.IsoMatrix, screen);
    int startx = (short)((int)leptons.X / 256) - 2;
    int starty = (short)((int)leptons.Y / 256);
    int rows = view.Height / 15 + 17;
    int columns = view.Width / 60 + 4;
    int count = 0;
    int area = 0;
    for (int row = 0; row < rows; row++) {
        CellStruct cell;
        cell.X = (short)(startx + row / 2);
        cell.Y = (short)(starty + (row + 1) / 2);
        for (int column = 0; column < columns; column++) {
            if (Map.Coordinates_Legal(cell)) {
                CellClass *ptr = Map[cell];
                if (ptr->NeedsRedraw) {
                    if (room == 0) {
                        ptr->NeedsRedraw = false;
                    } else if (count < room && area < DIRTY_AREA_PER_FRAME) {
                        Rect r = Dirty_Cell_Rect(ptr);
                        ptr->NeedsRedraw = false;
                        if (r.Width > 0 && r.Height > 0) {
                            rects[count++] = r;
                            area += r.Width * r.Height;
                            if (count == room)
                                count = Merge_Rects(rects, count);
                        }
                    }
                }
            }
            cell.X++;
            cell.Y--;
        }
    }
    return Merge_Rects(rects, count);
}

// Empties a rectangle of the view in a Z or alpha ring buffer (as Fill
// does for the whole buffer before a complete redraw).
void Fill_Buffer_Rect(ZBufferClass *buffer, Rect const &rect, unsigned short value)
{
    if (buffer == 0)
        return;
    for (int y = 0; y < rect.Height; y++) {
        unsigned short *to = buffer->Get_Buffer(rect.X, rect.Y + y - TacticalRect.Y);
        int x = 0;
        while (x < rect.Width) {
            int run = rect.Width - x;
            int left = (int)(buffer->BufferEnd - to);
            if (left < run)
                run = left;
            for (int end = x + run; x < end; x++)
                *to++ = value;
            to = buffer->Wrap(to);
        }
    }
}

} // namespace

// game.exe 0x006A45A0. Simplified where the exe handles state the port
// does not have yet: the redraw rect list (0x00ABE5B4, count 0x00ABE5C0)
// and the dirty cells (+0xE0) are logged; the visible-objects update
// (0x006AA180, 0x006AA090, 0x006AA300) and the parts of mode 2 sit in
// the hooks above.
void TacticalClass::Render(Surface *surface, bool complete, int mode)
{
    (void)surface;
    int dx = LastTacPos.X - TacPos.X;  // the exe's sign: old minus new
    int dy = LastTacPos.Y - TacPos.Y;
    if (mode == 0) {
        int ax = dx < 0 ? -dx : dx;
        int ay = dy < 0 ? -dy : dy;
        if (ax < TacticalRect.Width && ay < TacticalRect.Height) {
            TacticalComplete = false;
        } else {
            complete = true;
            TacticalComplete = true;
        }
    } else if (TacticalComplete) {
        complete = true;
    }
    if (complete) {
        dx = 0;
        dy = 0;
    }
    // perf (Phase 5): the dirty cells (Collect_Dirty_Cells above).
    Rect dirty[DIRTY_CELLS_PER_FRAME];
    int dirtyCount = 0;
    if (mode == 1 || mode == 3)
        dirtyCount = Collect_Dirty_Cells(*this, dirty, complete ? 0 : DIRTY_CELLS_PER_FRAME);
    bool changed = complete || dirtyCount > 0 || IsToRedraw || PositionChanged || Center.X != LastCenter.X
                   || Center.Y != LastCenter.Y || TacPos.X != LastTacPos.X
                   || TacPos.Y != LastTacPos.Y;
    if (changed) {
        if (dx == 0 && dy == 0) {
            if (complete && (mode == 0 || mode == 3)) {
                if (ZBuffer != 0)
                    ZBuffer->Fill(0xFFFF);
                if (ABuffer != 0)
                    ABuffer->Fill(0x7F);
            }
        } else if (mode == 0 || mode == 3) {
            // The kept terrain moved: copy it shifted from the tile surface
            // to the composite one, shift the buffers, swap the surfaces.
            Rect to = TacticalRect;
            Rect from = TacticalRect;
            if (dx > 0) {
                to.X += dx;
                to.Width -= dx;
                from.Width -= dx;
            } else if (dx < 0) {
                from.X -= dx;
                from.Width += dx;
                to.Width += dx;
            }
            if (dy > 0) {
                to.Y += dy;
                to.Height -= dy;
                from.Height -= dy;
            } else if (dy < 0) {
                from.Y -= dy;
                from.Height += dy;
                to.Height += dy;
            }
            RA2ProfScope zone(RA2_PROF_SCROLL);
            CompositeShifted = Shift_Both(*CompositeSurface, to, *TileSurface, from);
            if (!CompositeShifted)
                CompositeSurface->Copy_From(to, *TileSurface, from, false, true);
            if (ZBuffer != 0)
                ZBuffer->Shift(-dx, -dy, 0xFFFF);
            if (ABuffer != 0)
                ABuffer->Shift(-dx, -dy, 0x7F);
            DSurface *composite = CompositeSurface;
            CompositeSurface = TileSurface;
            TileSurface = composite;
            TempSurface = CompositeSurface;
        }
        if (mode == 0)
            return;

        // The strips that came into view (all of it when complete).
        Rect strips[2 + DIRTY_CELLS_PER_FRAME];
        int count = 0;
        if (complete) {
            strips[count++] = TacticalRect;
        } else {
            if (dx != 0) {
                int w = dx < 0 ? -dx : dx;
                Rect strip = TacticalRect;
                if (dx < 0)
                    strip.X = TacticalRect.X + TacticalRect.Width - w;
                strip.Width = w;
                strips[count++] = strip;
            }
            if (dy != 0) {
                int h = dy < 0 ? -dy : dy;
                Rect strip = TacticalRect;
                if (dy < 0)
                    strip.Y = TacticalRect.Y + TacticalRect.Height - h;
                strip.Height = h;
                strips[count++] = strip;
            }
        }
        // perf (Phase 5): the dirty cells' rectangles, their Z and alpha
        // emptied first as a complete redraw does.
        for (int i = 0; i < dirtyCount; i++) {
            Fill_Buffer_Rect(ZBuffer, dirty[i], 0xFFFF);
            Fill_Buffer_Rect(ABuffer, dirty[i], 0x7F);
            strips[count++] = dirty[i];
        }
        if (DirtyCellCount > 0)
            Log_Once(DirtyLogged, "unported: TacticalClass dirty cells and redraw rects "
                                  "(0x006A33F0, +0xE0, 0x00ABE5B4)");
        DSurface *page = TempSurface;
        TempSurface = TileSurface;
        for (int i = 0; i < count; i++) {
            Rect r = Intersect(TacticalRect, strips[i]);
            if (r.Width <= 0 || r.Height <= 0)
                continue;
            if (Dirty_Frame_Active)
                Dirty_Restored.Add(r);  // port (render_dirty): copied to the composite below
            {
                RA2ProfScope zone(RA2_PROF_SHROUD);
                Draw_Shroud_Alpha(r);
            }
            {
                RA2ProfScope zone(RA2_PROF_TILES);
                Draw_Tiles(r);
            }
            Log_Once(FogLogged, "unported: TacticalClass fogged objects (0x006A3D00, 0x004C1010)");
            {
                RA2ProfScope zone(RA2_PROF_OVERLAY);
                Draw_Overlays(r);
            }
            {
                RA2ProfScope zone(RA2_PROF_TERRAIN);
                Draw_Terrain_Objects(r);
            }
            Log_Once(ShadowLogged, "unported: TacticalClass tile shadow casters (0x006A38D0, "
                                   "0x006A8240, 0x00475D60)");
            Draw_Tile_Layer_Buildings(r);
        }
        TempSurface = page;
        DirtyCellCount = 0;
        if (CompositeShifted && mode == 1) {
            // Port (Shift_Both): the composite holds the shifted terrain;
            // only the strips drawn into the tile surface are copied.
            RA2ProfScope zone(RA2_PROF_TCOPY);
            for (int i = 0; i < count; i++) {
                Rect r = Intersect(TacticalRect, strips[i]);
                if (r.Width > 0 && r.Height > 0)
                    TempSurface->Copy_From(r, *TileSurface, r, false, true);
            }
            CompositeShifted = false;
            Dirty_Present_All = true;  // port (render_dirty): the whole view moved
            LastCenter = Center;
            LastTacPos = TacPos;
            return;
        }
    }
    CompositeShifted = false;
    LastCenter = Center;
    LastTacPos = TacPos;
    if (mode == 1 || mode == 3) {
        RA2ProfScope zone(RA2_PROF_TCOPY);
        // Port (Phase 8 spike, render_dirty): without a scroll or a
        // complete redraw only the rectangles the last frame drew into and
        // the strips drawn now go back to the terrain (Dirtyrec.h).
        if (mode != 1 || complete || dx != 0 || dy != 0 || !Dirty_Restore(*TempSurface, *TileSurface, TacticalRect)) {
            TempSurface->Copy_From(TacticalRect, *TileSurface, TacticalRect, false, true);
            Dirty_Present_All = true;
        }
    }
    if (mode == 2 || mode == 3) {
        Draw_Objects_And_Shroud();
        Draw_Timers();
        IsToRedraw = false;
        PositionChanged = false;
    }
}
