// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TacticalClass of game.exe 1.006 (Tactical.h).

#include "Tactical.h"

#include "Objdraw.h"

#include <string.h>

#include "Dsurface.h"
#include "Externs.h"
#include "Map.h"
#include "Mouse.h"
#include "Theater.h"
#include "Zbuffer.h"
#include "ra2_platform.h"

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
bool ShroudLogged = false;
bool BuildingLogged = false;
bool ObjectsLogged = false;
bool ShadowLogged = false;
bool FogLogged = false;

} // namespace

// game.exe 0x006A24B0. The exe builds the projection matrix from
// rotations (identity, Rotate_X 0x00ABE4D0, Rotate_Z 0x00ABE5C8, Scale
// 0x007A8844 / 0x00ABE4C0); the port takes the result's bits (the x86
// oracle), the same floats.
TacticalClass::TacticalClass(void)
{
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
    memset(&IsoMatrix, 0, sizeof(IsoMatrix));
    IsoMatrix.Row[0][0] = Float_Bits(0x408888CE);
    IsoMatrix.Row[0][1] = Float_Bits(0x410888CE);
    IsoMatrix.Row[1][0] = Float_Bits(0xC08888CE);
    IsoMatrix.Row[1][1] = Float_Bits(0x410888CE);
    IsoMatrix.Row[2][2] = 1.0f;
    TacticalMap = this;
}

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

// game.exe 0x006A7350 (CellClass::DrawOverlay 0x004749C0, the shadow
// 0x00474830). Not reconstructed yet: the overlay objects and their Z/alpha
// blitters (TransXlatAlphaZReadWrite) follow.
void TacticalClass::Draw_Overlays(Rect const &rect)
{
    (void)rect;
    static bool logged = false;
    Log_Once(logged, "unported: TacticalClass overlays (0x006A7350, CellClass::DrawOverlay "
                     "0x004749C0)");
}

// game.exe 0x006A9E10. Not reconstructed yet (TerrainClass).
void TacticalClass::Draw_Terrain_Objects(Rect const &rect)
{
    (void)rect;
    static bool logged = false;
    Log_Once(logged, "unported: TacticalClass terrain objects (0x006A9E10, TerrainClass)");
}

void TacticalClass::Draw_Shroud_Alpha(Rect const &rect)
{
    (void)rect;
    Log_Once(ShroudLogged, "unported: TacticalClass shroud/fog into the alpha buffer (0x006A3EF0, "
                           "0x006A7820, CellClass 0x00475520); the view is fully lit");
}

void TacticalClass::Draw_Tile_Layer_Buildings(Rect const &rect)
{
    (void)rect;
    Log_Once(BuildingLogged, "unported: TacticalClass buildings in the tile layer (0x006A4100, "
                             "0x006A9F60)");
}

void TacticalClass::Draw_Objects_And_Shroud(void)
{
    Draw_Object_Layers(*this);  // 0x006A93F0(1): the five layers (Objdraw.cpp)
    // The rest of mode 2 (the shroud edges, the animations, the radial
    // indicators: 0x006AB360 .. 0x006A7E80) follows here.
    Log_Once(ObjectsLogged, "unported: TacticalClass mode 2: animations, radial indicators and "
                            "the shroud edges (0x006AB360 .. 0x006A7E80)");
}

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
    bool changed = complete || IsToRedraw || PositionChanged || Center.X != LastCenter.X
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
        Rect strips[2];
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
        if (DirtyCellCount > 0)
            Log_Once(DirtyLogged, "unported: TacticalClass dirty cells and redraw rects "
                                  "(0x006A33F0, +0xE0, 0x00ABE5B4)");
        DSurface *page = TempSurface;
        TempSurface = TileSurface;
        for (int i = 0; i < count; i++) {
            Rect r = Intersect(TacticalRect, strips[i]);
            if (r.Width <= 0 || r.Height <= 0)
                continue;
            Draw_Shroud_Alpha(r);
            Draw_Tiles(r);
            Log_Once(FogLogged, "unported: TacticalClass fogged objects (0x006A3D00, 0x004C1010)");
            Draw_Overlays(r);
            Draw_Terrain_Objects(r);
            Log_Once(ShadowLogged, "unported: TacticalClass tile shadow casters (0x006A38D0, "
                                   "0x006A8240, 0x00475D60)");
            Draw_Tile_Layer_Buildings(r);
        }
        TempSurface = page;
        DirtyCellCount = 0;
    }
    LastCenter = Center;
    LastTacPos = TacPos;
    if (mode == 1 || mode == 3)
        TempSurface->Copy_From(TacticalRect, *TileSurface, TacticalRect, false, true);
    if (mode == 2 || mode == 3) {
        Draw_Objects_And_Shroud();
        IsToRedraw = false;
        PositionChanged = false;
    }
}
