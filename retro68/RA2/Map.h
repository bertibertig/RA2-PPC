// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MapClass of game.exe 1.006 (Map.cpp; the one map object 0x008324E0 is a
// MouseClass: MapClass <- GScreenClass ... <- MouseClass, vtable
// 0x0079A954). Only the cell store and what the map load needs; the
// display layers (DisplayClass, RadarClass, ...) follow with the renderer.
// Offsets are those of the exe's object.
//
// Cells: a 512 x 512 array of cell pointers indexed x + y * 512 (cell
// coordinates of the isometric grid). A map of [Map] Size=x,y,w,h holds
// the cells with  w < x + y,  x - y < w,  y - x < w,  x + y <= w + 2h
// (a diamond in the array, a w x h rectangle of half-shifted rows on the
// screen); there are (2w - 1) * h + ... of them (Map.cpp).

#ifndef RA2_MAP_H
#define RA2_MAP_H

#include "Cell.h"
#include "Gscreen.h"
#include "Surface.h"

class CCINIClass;
class Straw;
class HouseClass;
struct CoordStruct;

enum {
    MAP_CELL_W = 512,           // cells per array row
    MAP_CELL_TOTAL = 0x40000    // 512 * 512
};

class MapClass : public GScreenClass
{
public:
    MapClass(void);

    // game.exe 0x00548070 (MapClass::operator[]): the cell, or the work
    // cell 0x00A6F9F8 (coordinates set to `cell`) when there is none.
    CellClass *operator[](CellStruct const &cell);
    CellClass *Cell_Ptr(int x, int y);  // the cell or 0 (no work cell)
    // game.exe 0x0054AAB0
    bool Coordinates_Legal(CellStruct const &cell) const;

    // vtable +0x60 (game.exe 0x00548490, MapClass::vf18; inferred name
    // Init_Cells, not the display chain's Init_Clear of slot 7): every
    // cell back to its constructed state.
    void Init_Cells(void);
    // vtable +0x5C (game.exe 0x005483D0, MapClass::vf17, inferred name
    // Free_Cells): every cell deleted and its pointer cleared (the
    // scenario clear 0x0065D370 calls it before a map is read), so the
    // iterator, which stops at the first missing cell, never walks into
    // the cells of a bigger map read before.
    void Free_Cells(void);
    // vtable +0x70 (game.exe 0x005484E0 through RadarClass 0x00630300;
    // inferred name Set_Map_Dimensions): MapSize, the cell diamond (new
    // cells at level `level`). With `discard` false the exe saves the old
    // cells and moves them by the size change (the map editor's resize;
    // not ported); the map load passes true.
    void Set_Map_Dimensions(Rect const &size, bool discard, int level);

    // game.exe 0x0055A550 / 0x0055A490 (inferred names): walks the map's
    // cells row by row of the screen (x + 1, y - 1), 0 at the end.
    void Iterator_Reset(void);
    CellClass *Iterator_Next(void);

    // game.exe 0x0054E1E0 (inferred name): the unpacked IsoMapPack5
    // records into the cells; returns the number of cells set (port).
    int Read_IsoMapPack5(Straw &straw);

    // DisplayClass::Read_INI (game.exe 0x0049CFD0, DisplayClass vf20,
    // Display.cpp): [Map], the theater, waypoints, cell tags and the
    // IsoMapPack.
    void Read_INI(CCINIClass &ini);

    int Cell_Count(void) const;

    // m4.4 (objects and sight).
    // game.exe 0x0055A280 (GetCellFloorHeight): the floor height under a
    // coordinate (the work cell's for a coordinate off the map).
    int Get_Cell_Floor_Height(CoordStruct const &coord);
    // game.exe 0x0055A660 (IsWithinUsableArea): the cell lies in the
    // map's LocalSize (with `level`, raised by the cell's height level).
    bool Is_Within_Usable_Area(CellStruct const &cell, bool level);
    // perf (combat): the same test for a cell of the map itself (no
    // second lookup of the cell; Can_Enter_Cell in the path search).
    bool Is_Within_Usable_Area(CellClass const *cell);
    // game.exe 0x00549C50 (Sight_From, inferred name; the parts a house's
    // own look needs): the cells within `sight` (at most 10) of the
    // coordinate, shifted by its height, are unshrouded when `house` is
    // the player (or allied to it); then RevealArea3 with sight + 3.
    // Returns the cells newly revealed.
    int Sight_From(CoordStruct const &coord, int sight, HouseClass *house);
    // game.exe 0x0054A550 (RevealArea3): the shroud value (+0x120) of the
    // cells within `radius` (3..11) is recomputed; changed cells are
    // marked for redraw.
    void Reveal_Area3(CoordStruct const &coord, int inner, int radius);
    // The revealed cells (the check mode's count).
    int Revealed_Count(void);

    Rect MapSize;           // +0xE8 [Map] Size (X, Y forced to 0)
    Rect LocalSize;         // +0xF8 [Map] LocalSize (DisplayClass)
    int IterX;              // +0x108
    int IterY;              // +0x10C
    int IterLeft;           // +0x110
    CellClass **IterCell;   // +0x114
    int ArrayX;             // +0x120 (1)
    int ArrayY;             // +0x124 (1)
    int ArrayWidth;         // +0x128 w + h - 1
    int ArrayHeight;        // +0x12C w + h - 1
    CellClass **Cells;      // +0x138 (MAP_CELL_TOTAL pointers)
    int CellArraySize;      // +0x13C
    int IsoMapPackCells;    // port: the cells the last IsoMapPack5 set
};

// The map object 0x008324E0 is a MouseClass (Mouse.h, the end of the
// display chain); include Mouse.h to use it.
// ---- m5.7-jumpjet (MapNearby.cpp) ----
// game.exe 0x005502E0 (MapClass::NearByLocation): a cell near `cell`
// (rings of growing radius, at most 0x18 candidates, at most 32 rings)
// where a `width` x `height` block is clear to move for `speed`/`mzone`
// (CellClass::IsClearToMove; `zone` -1 for any movement zone), in the
// map's usable area, with `same_level` within one height level, with
// `allow_bridge` also on a bridge, with `no_overlay` without overlay;
// `outer_only` tests only the ring's +X side. The candidates the screen
// shows (Map_Visible_Cell) win; among them the one nearest `closest_to`,
// or with an empty `closest_to` the one at Frame % count. Empty (0,0)
// when there is none. `check_47c200` (0x0047C200) is not ported.
CellStruct Map_Nearby_Location(CellStruct const &cell, int speed, int zone, int mzone, bool alt, int width,
                               int height, bool no_overlay, bool same_level, bool check_47c200,
                               bool allow_bridge, CellStruct const &closest_to, bool outer_only);
// game.exe 0x006A6A50 (inferred name): the cell the screen shows at the
// position of `coord`'s cell (a higher cell in front can hide it).
CellStruct Map_Visible_Cell(CoordStruct const &coord);
// ---- end ----
// ---- m5.7 (MapNearby.cpp) ----
// game.exe 0x0049A700 (MapClass::PickCellOnEdge): a cell on the map's
// `edge` (0 north .. 3 west, in the local screen-aligned grid) where
// `speed` may enter. With a reference cell (`a`, else `b`) the edge
// nearest it, scanned from it; without, a Scen.Random start (and for the
// south edge a random one of the candidates).
CellStruct Map_Pick_Cell_On_Edge(int edge, CellStruct const &a, CellStruct const &b, int speed,
                                 bool check_zone, int mzone);
// The aircraft's form: empty reference cells, Winged.
CellStruct Map_Pick_Cell_On_Edge(int edge);
// ---- end m5.7 ----

class MouseClass;
extern MouseClass Map;          // 0x008324E0
extern CellClass WorkCell;      // 0x00A6F9F8 (returned for cells off the map)
extern int MapRightEdge;        // 0x00A70A1C (MapSize.Width, inferred name)
extern int MapBottomEdge;       // 0x00A70A20 (Width + 2 * Height, inferred name)

#endif
