// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TacticalClass of game.exe 1.006 (Tactical.CPP; 0xE18 bytes, the one
// object at *0x0083996C, YRpp "TacticalClass"): the tactical view, the
// isometric map seen through the tactical rect (TacticalRect 0x00839630,
// the screen minus the sidebar and the bottom strip). It converts between
// world coordinates (leptons: 256 per cell, heights 104 per level) and
// screen pixels, keeps the view position, and renders the view in layers:
// the terrain (tiles, smudges, overlays, terrain objects) into the tile
// surface, which keeps it between frames (scrolling only draws the strips
// that come into view), then the objects and the shroud onto the
// composite surface.
//
// Phase 7: an AbstractClass as in the exe (the COM interfaces are the
// first 0x24 bytes there; the save games persist it as "Tactical").
// Offsets of the exe's object in the comments.
//
// Screen coordinates: a lepton coordinate (x, y, z) is at
//   sx = (x * 30 - y * 30) / 256,  sy = (x * 15 + y * 15) / 256 - Adjust_For_Z(z)
// (each product halved with truncation first, as the exe computes it).
// The view position TacPos is the screen point at the rect's top left
// corner; client coordinates are screen minus TacPos.

#ifndef RA2_TACTICAL_H
#define RA2_TACTICAL_H

#include "Cell.h"
#include "Matrix3d.h"
#include "Surface.h"

class TacticalClass : public AbstractClass
{
public:
    // game.exe 0x006A24B0 (AbstractClass's base constructor 0x0040FF10:
    // no unique ID)
    TacticalClass(void);
    // ---- Phase 7: save games (Persist.h; Tactical.cpp) ----
    virtual RTTIType What_Am_I(void) const { return RTTI_TACTICALMAP; }
    virtual int Size_Of(void) const { return 0xE18; }
    // Load 0x006AC320 / Save 0x006AC400 (nothing after the image). The
    // singleton is loaded into TacticalMap (Persist_Load_Into).
    explicit TacticalClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    // game.exe 0x006A27A0 (YRpp CoordsToScreen): the screen point of a
    // lepton coordinate.
    static Point2D Coords_To_Screen(CoordStruct const &coord);
    // game.exe 0x006A2970 (YRpp AdjustForZ): the screen rise of a height
    // in leptons (15 pixels per level of 104).
    static int Adjust_For_Z(int height);
    // game.exe 0x006A29D0 (YRpp CoordsToClient): the point relative to
    // the view; false when it is more than 360 x 180 pixels outside it.
    bool Coords_To_Client(CoordStruct const &coord, Point2D &point) const;
    // game.exe 0x006A66B0 (YRpp SetTacticalPosition): centre the view on
    // `coord` (clamped to the map's LocalSize unless the scenario is being
    // set up).
    void Set_Tactical_Position(CoordStruct const &coord);
    // game.exe 0x006A65A0 (inferred name Set_View): the view's rect
    // (0x00ABE560), the position clamped again.
    void Set_View(Rect const &rect);
    // game.exe 0x006A8C80 (inferred name Clamp_Position): the centre point
    // clamped into the map's LocalSize; true when it moved.
    bool Clamp_Position(Point2D &center) const;
    // game.exe 0x006A8B70 (inferred name Scroll): move the target position
    // `distance` pixels in direction `dir` (0 north .. 7 north-west).
    void Scroll(int dir, int distance);
    // game.exe 0x006AA840 (inferred name Can_Scroll): -1 when the view
    // cannot move in direction `dir` (it is at the edge), else `dir`.
    int Can_Scroll(int dir) const;
    // game.exe 0x006A2DD0 (vtable +0x44, YRpp Update): move to the target
    // position (clamped). The camera moves (+0xC8..0xDC) and the frame
    // timer (+0xDA0..) are not ported.
    void AI(void);
    // game.exe 0x006A45A0 (YRpp Render): `mode` 0 scrolls the kept layers
    // (or clears the buffers for a complete redraw), 1 draws the terrain
    // into the tile surface and copies it to the logic page, 2 draws the
    // objects and the shroud onto `surface`, 3 all of it.
    void Render(Surface *surface, bool complete, int mode);

    // The terrain passes of Render mode 1 for the rect `rect` (tactical
    // coordinates, i.e. surface coordinates of the tile surface).
    // game.exe 0x006A7BA0 (pass 0x006A3670): every cell's tile and smudge.
    void Draw_Tiles(Rect const &rect);
    // game.exe 0x006A7350 (pass 0x006A3B20): the overlays.
    void Draw_Overlays(Rect const &rect);
    // game.exe 0x006A9E10 (pass 0x006A4350): the terrain objects (trees).
    void Draw_Terrain_Objects(Rect const &rect);

    // Hooks for the parts of Render that belong to the object and shroud
    // reconstruction (each logs "unported" once until it is filled in):
    // game.exe 0x006A3EF0 -> 0x006A7820 (inferred name Draw_Shroud_Alpha):
    // the shroud (and fog) of every cell in `rect` written into the alpha
    // buffer (CellClass::Draw_Shroud 0x00475520), before the tiles read it
    // (mode 1). The shroud has no pass of its own in mode 2: the objects'
    // ...Alpha blitters read the same buffer.
    void Draw_Shroud_Alpha(Rect const &rect);
    // game.exe 0x006A8D40 (YRpp GetOcclusion): the shroud frame of a cell
    // (`fog`: the fog flags +0x140 bit 1/0 instead of the sight flags
    // SIGHT_REVEALED/SIGHT_MAPPED): -2 when the cell is dark, -1 when it is
    // clear or only mapped, else the frame of SHROUD.SHP that matches the
    // dark neighbours (1..46).
    static int Get_Occlusion(CellStruct const &cell, bool fog);
    // game.exe 0x006A4100 -> 0x006A9F60: the buildings drawn into the tile
    // layer (mode 1, after the terrain objects).
    void Draw_Tile_Layer_Buildings(Rect const &rect);
    // game.exe 0x006A45A0 mode 2 (from 0x006AB360 to 0x006A7E80): the
    // layers (ground, surface, air, top), the animations, the radial
    // indicators, the selection boxes and the shroud edges onto the logic
    // page (the composite surface), clipped to TacticalRect.
    void Draw_Objects_And_Shroud(void);
    // game.exe 0x006A45A0 mode 2/3, after the objects (0x006A5061..
    // 0x006A5252): the countdowns at the view's bottom right, one line
    // each from the bottom up: the mission timer (Scen +0x7C8, while it
    // runs), the supers of ShowTimers (Super.h) and every house's
    // blackout (+0x1EC, MSG:BlackoutTime).
    void Draw_Timers(void);
    // Port (check mode): the view centre set directly to the screen point
    // `center`, unclamped (a comparison with a reference whose view was
    // moved the same way).
    void Set_View_Center(Point2D const &center)
    {
        Center = center;
        Target = center;
        Update_Position();
        PositionChanged = true;
    }

    Point2D TacPos;          // +0xB0 the screen point at the view's top left
    Point2D LastTacPos;      // +0xB8 TacPos at the last render
    int DirtyCellCount;      // +0xE0 cells to redraw (list +0xE4; not ported)
    Point2D Center;          // +0xD64 the screen point at the view's centre
    Point2D LastCenter;      // +0xD6C
    Point2D Target;          // +0xD74 where the view moves to
    bool IsToRedraw;         // +0xD7C (inferred name)
    bool PositionChanged;    // +0xD7D (inferred name)
    CellStruct VisibleCell;  // +0xD80 (two ints in the exe) the cell at the top left
    int VisibleCellsAcross;  // +0xD88
    int VisibleCellsDown;    // +0xD8C
    Matrix3D IsoMatrix;      // +0xDE4 screen pixels -> leptons

private:
    // game.exe 0x006A9170 (inferred name Update_Position): TacPos and the
    // visible cells from Center.
    void Update_Position(void);
    // The constructor's projection matrix (port helper, Phase 7).
    void Init_Iso_Matrix(void);
};

extern TacticalClass *TacticalMap;  // 0x0083996C
extern Rect TacticalView;           // 0x00ABE560 the view's rect (a copy of TacticalRect)
// 0x00ABFD6C: a complete redraw of the kept layers is pending.
extern bool TacticalComplete;

#endif
