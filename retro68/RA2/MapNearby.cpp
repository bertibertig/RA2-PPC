// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// m5.7-jumpjet: MapClass::NearByLocation of game.exe 1.006 (Map.cpp
// 0x005502E0) with the cell tests it calls (0x00550CF0, CellClass::
// IsClearToMove 0x00478760) and the view ray of a cell (Tactical.cpp
// 0x006A6A50). The jumpjet locomotor's Move_To and Stop_Moving pick their
// cell with it; the other callers (path finder, aircraft, teams) can use
// it as well (Map.h, the m5.7-jumpjet block).

#include "Map.h"

#include <math.h>
#include <stdlib.h>

#include "Cell.h"
#include "Coord.h"

#include "Matrix3d.h"
#include "Mouse.h"
#include "Object.h"    // m5.7
#include "Scenario.h"  // m5.7
#include "Rules.h"
#include "Type.h"
#include "ra2_platform.h"

extern int Frame;  // 0x00A40D2C (Conquer.cpp)

namespace {

bool Is_Bridge_Cell(CellClass const *cell)
{
    return (cell->Flags & 0x100) != 0;
}

bool Same(CellStruct const &a, CellStruct const &b)
{
    return a.X == b.X && a.Y == b.Y;
}

// The exe's lepton-to-cell division (toward zero).
short Lepton_To_Cell(int value)
{
    return (short)(value / LEPTONS_PER_CELL);
}

// game.exe 0x00478760 (CellClass::IsClearToMove): whether an object of
// `speed` (SpeedType) and movement zone type `mzone` may stand in the cell:
// no occupation bits (`ignore_infantry` keeps only 0xE0, `ignore_vehicles`
// clears 0xA0), no wall overlay (but for the wall breakers and crushers),
// a land the speed type can move on (the bridge deck always). `zone` != -1
// also wants the cell in that movement zone (0x0054F8F0, not ported: the
// jumpjets pass -1); `level` != -1 the height level (or the bridge deck
// above it with `alt`).
bool Is_Clear_To_Move(CellClass *cell, int speed, bool ignore_infantry, bool ignore_vehicles, int zone,
                      int mzone, int level, bool alt)
{
    if (speed == 4)  // Winged
        return true;
    if (zone != -1) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported: CellClass::IsClearToMove zone test (MapClass::GetMovementZoneType 0x0054F8F0)");
        }
    }
    if (level != -1) {
        if (level == cell->Level) {
            if (Is_Bridge_Cell(cell) && !alt)
                return false;
        } else if (!Is_Bridge_Cell(cell) || level != cell->Level + 4) {
            return false;
        }
    }
    bool deck = false;
    unsigned bits;
    if ((level == -1 || level == cell->Level + 4) && Is_Bridge_Cell(cell)) {
        deck = true;
        bits = cell->AltOccupationFlags & 0xFF;
    } else {
        bits = cell->OccupationFlags & 0xFF;
    }
    if (ignore_infantry)
        bits &= 0xE0;
    if (ignore_vehicles)
        bits &= 0x5F;
    if (bits != 0)
        return false;
    int land = cell->LandType;
    if (cell->OverlayTypeIndex != -1 && cell->OverlayTypeIndex < OverlayTypeClass::Array.Count()) {
        OverlayTypeClass const *overlay = OverlayTypeClass::Array[cell->OverlayTypeIndex];
        if (overlay != 0 && overlay->Wall) {
            // 2 Destroyer, 3 AmphibiousDestroyer, 8 InfantryDestroyer; 1
            // Crusher and 4 AmphibiousCrusher over a crushable wall.
            if (mzone != 2 && mzone != 3 && mzone != 8 &&
                ((mzone != 1 && mzone != 4) || !overlay->Crushable))
                return false;
            land = LAND_CLEAR;
        }
    }
    // 0x00850EA0[land * 9 + speed] == 0.0f (0x0079A738).
    if (Rule.Land_Speed(land, speed) == 0.0f && !deck)
        return false;
    return true;
}

// game.exe 0x00550CF0 (inferred name): every cell of the width x height
// block at `cell` passes IsClearToMove (and, with `no_overlay`, has no
// overlay).
bool Block_Clear(CellStruct const &cell, int width, int height, int speed, int zone, int mzone, int level,
                 bool alt, bool no_overlay)
{
    for (int x = 0; x < width; x++) {
        for (int y = 0; y < height; y++) {
            CellClass *c = Map[Make_Cell(cell.X + x, cell.Y + y)];
            if ((no_overlay && c->OverlayTypeIndex != -1) ||
                !Is_Clear_To_Move(c, speed, false, false, zone, mzone, level, alt))
                return false;
        }
    }
    return true;
}

} // namespace

// game.exe 0x006A6A50
CellStruct Map_Visible_Cell(CoordStruct const &coord)
{
    CellStruct cell = Make_Cell(Lepton_To_Cell(coord.X), Lepton_To_Cell(coord.Y));
    CellClass *ptr = Map[cell];
    bool flag = ((ptr->Flags >> 12) & 1) != 0;
    int level = Map[cell]->Level;
    int x = cell.X * 256 + 0x80 + 0x600;
    int y = cell.Y * 256 + 0x80 + 0x600;
    for (;;) {
        x -= 8;
        y -= 8;
        CellStruct step = Make_Cell(Lepton_To_Cell(x), Lepton_To_Cell(y));
        CellClass *s = Map[step];
        int dz = s->Level - level;
        if (flag)
            dz += (Is_Bridge_Cell(s) ? 1 : 0) * 4;
        int px = x - dz * 0x80;
        int py = y - dz * 0x80;
        if (Lepton_To_Cell(px) <= cell.X && Lepton_To_Cell(py) <= cell.Y)
            return step;
        if (Same(step, cell))
            return cell;
    }
}

// game.exe 0x005502E0 (MapClass::NearByLocation)
CellStruct Map_Nearby_Location(CellStruct const &cell, int speed, int zone, int mzone, bool alt, int width,
                               int height, bool no_overlay, bool same_level, bool check_47c200,
                               bool allow_bridge, CellStruct const &closest_to, bool outer_only)
{
    enum { MAX_FOUND = 0x18 };
    CellStruct const none = Make_Cell(0, 0);  // 0x00A6F238
    int x0 = cell.X;
    int y0 = cell.Y;
    if (zone == 0xFFFF)
        zone = -1;
    int level = Map[cell]->Level;
    if (alt && Is_Bridge_Cell(Map[cell]))
        level += 4;
    int maxr = Map.MapSize.Width + Map.MapSize.Height;
    if (maxr > 0x20)
        maxr = 0x20;
    if (check_47c200) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("unported: MapClass::NearByLocation cell test 0x0047C200");
        }
    }

    CellStruct found[MAX_FOUND];
    int count = 0;
    bool visible = false;

    // One candidate: in the usable area, the block clear, the level within
    // one step, a bridge only when allowed. Without `alt` it counts as
    // found only when the view ray shows the cell itself.
    struct Local {
        static bool Test(CellStruct const &c, int speed, int zone, int mzone, bool alt, int width, int height,
                         bool no_overlay, bool same_level, bool allow_bridge, int level, CellStruct *found,
                         int &count, bool &visible)
        {
            CellClass *p = Map[c];
            if (!Map.Is_Within_Usable_Area(c, true))
                return false;
            if (!Block_Clear(c, width, height, speed, zone, mzone, -1, alt, no_overlay))
                return false;
            if (same_level && abs(level - (Is_Bridge_Cell(p) ? 4 : 0) - p->Level) >= 2)
                return false;
            if (!allow_bridge && Is_Bridge_Cell(p))
                return false;
            found[count++] = c;
            if (!alt && !Same(Map_Visible_Cell(Cell_Coord(c)), c))
                return true;
            visible = true;
            return true;
        }
    };

    for (int r = 0, neg = 0; r < maxr; r++, neg--) {
        for (int i = neg; i <= r; i++) {
            if (!outer_only)
                Local::Test(Make_Cell(x0 + i, y0 - r), speed, zone, mzone, alt, width, height, no_overlay,
                            same_level, allow_bridge, level, found, count, visible);
            if (count == MAX_FOUND)
                goto done;
            if (!outer_only || neg < i)
                Local::Test(Make_Cell(x0 + i, y0 + r), speed, zone, mzone, alt, width, height, no_overlay,
                            same_level, allow_bridge, level, found, count, visible);
            if (count == MAX_FOUND)
                goto done;
        }
        for (int j = neg + 1; j <= r - 1; j++) {
            if (!outer_only)
                Local::Test(Make_Cell(x0 - r, y0 + j), speed, zone, mzone, alt, width, height, no_overlay,
                            same_level, allow_bridge, level, found, count, visible);
            if (count == MAX_FOUND)
                goto done;
            Local::Test(Make_Cell(x0 + r, y0 + j), speed, zone, mzone, alt, width, height, no_overlay,
                        same_level, allow_bridge, level, found, count, visible);
            if (count == MAX_FOUND)
                goto done;
        }
        if (visible)
            break;
    }
done:
    if (count <= 0)
        return none;
    {
        // The candidates the view ray shows first, the hidden ones after.
        CellStruct shown[MAX_FOUND];
        CellStruct hidden[MAX_FOUND];
        int nshown = 0;
        int nhidden = 0;
        for (int i = 0; i < count; i++) {
            if (Same(Map_Visible_Cell(Cell_Coord(found[i])), found[i]))
                shown[nshown++] = found[i];
            else
                hidden[nhidden++] = found[i];
        }
        if (Same(closest_to, none)) {
            if (nshown == 0)
                return hidden[Frame % nhidden];
            return shown[Frame % nshown];
        }
        int n = nshown != 0 ? nshown : nhidden;
        CellStruct const *list = nshown != 0 ? shown : hidden;
        CellStruct best = none;
        double bestd = 100000.0;
        for (int i = 0; i < n; i++) {
            int dx = list[i].X - closest_to.X;
            int dy = list[i].Y - closest_to.Y;
            int sq = dy * dy + dx * dx;
            double d = Fast_Sqrt((double)sq);
            if (d < bestd) {
                bestd = d;
                best = list[i];
            }
        }
        return best;
    }
}

// ---- m5.7 (MapNearby.cpp): Map_Pick_Cell_On_Edge ----

namespace {

// game.exe 0x00547D70 (inferred name): the cell of a position (x, y) in
// the map's local (screen-aligned) grid, relative to LocalSize.
CellStruct Local_To_Cell(int x, int y)
{
    int lx = x + Map.LocalSize.X;
    int ly = y + Map.LocalSize.Y;
    CellStruct cell;
    cell.X = (short)(((ly + 1) >> 1) + lx);
    cell.Y = (short)(Map.MapSize.Width + (ly >> 1) - lx);
    return cell;
}

// game.exe 0x00547DF0 (inferred name): the inverse of Local_To_Cell.
void Cell_To_Local(CellStruct const &cell, int &x, int &y)
{
    int w = Map.MapSize.Width;
    int cx = cell.X;
    int cy = cell.Y;
    int d = (w & 1) != 0 ? cx - cy + 1 : cx - cy;
    x = (d >> 1) + w / 2 - Map.LocalSize.X;
    y = cy - w + cx - Map.LocalSize.Y;
}

bool Is_Empty_Cell(CellStruct const &cell)
{
    return cell.X == 0 && cell.Y == 0;
}

// A techno in the cell (0x00471660, the exe's import name
// FindTechnoNearestTo; only "is there one" is used here).
bool Has_Techno(CellClass const *cell)
{
    for (ObjectClass *o = cell->OccupierPtr; o != 0; o = o->Next)
        if (o->Is_Techno())
            return true;
    return false;
}

// game.exe 0x0049AD90 (inferred name): may `speed` enter the map at
// `edge` towards `inner`? Winged (4) always; else both cells clear to move
// (the inner one in `zone`/`mzone`) and without a techno.
bool Edge_Cell_Ok(CellStruct const &edge, CellStruct const &inner, int speed, int zone, int mzone)
{
    if (speed == 4)
        return true;
    CellClass *e = Map[edge];
    if (!Is_Clear_To_Move(e, speed, true, true, -1, 0, -1, true))
        return false;
    CellClass *i = Map[inner];
    if (!Is_Clear_To_Move(i, speed, true, true, zone, mzone, -1, true))
        return false;
    if (Has_Techno(e))
        return false;
    return !Has_Techno(i);
}

}  // namespace

// game.exe 0x0049A700
CellStruct Map_Pick_Cell_On_Edge(int edge, CellStruct const &a, CellStruct const &b, int speed,
                                 bool check_zone, int mzone)
{
    CellStruct ref = !Is_Empty_Cell(a) ? a : b;
    int zone = -1;
    // check_zone: 0x0054F8F0 (GetMovementZoneType) is not ported, any zone.
    (void)check_zone;
    int W = Map.LocalSize.Width;
    int H = Map.LocalSize.Height;
    int lx = 0, ly = 0;
    Cell_To_Local(ref, lx, ly);
    bool rows = false;  // edges 1 and 3: a column at x = X, scanned in y
    int X = 0, Y = 0, start = 0, side = edge;
    if (!Is_Empty_Cell(ref)) {
        // The nearest edge to the reference cell, no random draws.
        int dl = lx - Map.LocalSize.X;
        int dr = Map.LocalSize.X + (W - lx);
        int dx = dl < dr ? dl : dr;
        int dt = ly - 2 * Map.LocalSize.Y;
        int db = 2 * (H + Map.LocalSize.Y) - ly;
        int dy = dt < db ? dt : db;
        if (2 * dx < dy) {
            rows = true;
            start = ly - Map.LocalSize.Y;
            if (dl < W / 2) {
                X = -1;
                side = 3;
            } else {
                X = W;
                side = 1;
            }
        } else {
            start = lx - Map.LocalSize.X;
            if (dt < H) {
                Y = -1;
                side = 0;
            } else {
                Y = 2 * H;
                side = 2;
            }
        }
    } else {
        switch (edge) {
        case 1:
            rows = true;
            X = W;
            start = Scen.Random.Random_Ranged(1, 2 * H) - 1;
            break;
        case 2:
            Y = 2 * H + 2;
            start = Scen.Random.Random_Ranged(1, W) - 1;
            break;
        case 3:
            rows = true;
            start = Scen.Random.Random_Ranged(0, 2 * H) - 1;
            break;
        default:
            start = Scen.Random.Random_Ranged(1, W) - 1;
            break;
        }
    }
    CellStruct fallback = Local_To_Cell(1, W / 2);
    if (rows) {
        int step = side == 1 ? -1 : 1;
        int n = 2 * H;
        for (int i = 0; i < n; i++) {
            int y = (start + i) % n;
            CellStruct e = Local_To_Cell(X, y);
            CellStruct in = Local_To_Cell(X + step, y);
            if (Edge_Cell_Ok(e, in, speed, zone, mzone))
                return e;
        }
        return fallback;
    }
    if (side != 2) {
        int step = side != 0 ? -1 : 1;
        for (int i = 0; i < W; i++) {
            int x = (start + i) % W;
            CellStruct e = Local_To_Cell(x, Y);
            CellStruct in = Local_To_Cell(x, Y + step);
            if (Edge_Cell_Ok(e, in, speed, zone, mzone))
                return e;
        }
        return fallback;
    }
    // The bottom edge: per column the first cell below the usable area
    // (local rows 2H .. 2H+14) that may be entered; then a random one, or
    // the one nearest the reference cell. The exe collects them in a
    // DynamicVectorClass (growth 10); the port uses a fixed array.
    enum { MAX_EDGE = 512 };
    CellStruct found[MAX_EDGE];
    int count = 0;
    for (int x = 0; x < W && count < MAX_EDGE; x++) {
        for (int j = 0; j < 15; j++) {
            CellStruct c = Local_To_Cell(x, 2 * H + j);
            if (Map.Is_Within_Usable_Area(c, true))
                continue;
            if (Edge_Cell_Ok(c, ref, speed, zone, mzone)) {
                found[count++] = c;
                break;
            }
        }
    }
    CellStruct result;
    result.X = result.Y = 0;
    if (Is_Empty_Cell(ref)) {
        if (count > 0)
            result = found[Scen.Random.Random_Ranged(0, count - 1)];
        return result;
    }
    int best = -1;
    for (int i = 0; i < count; i++) {
        double dy = (double)(short)(ref.Y - found[i].Y);
        double dx = (double)(short)(ref.X - found[i].X);
        int d = (short)(int)(long long)sqrt(dx * dx + dy * dy);
        if (best == -1 || d < best) {
            result = found[i];
            best = d;
        }
    }
    return result;
}

// game.exe 0x0049A700 with empty reference cells, Winged, any zone: the
// form the aircraft use (Mission_Retreat, the paradrop plane).
CellStruct Map_Pick_Cell_On_Edge(int edge)
{
    CellStruct empty;
    empty.X = empty.Y = 0;
    return Map_Pick_Cell_On_Edge(edge, empty, empty, 4, true, 0);
}
// ---- end m5.7 ----
