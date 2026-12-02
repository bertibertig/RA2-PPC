// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// CellClass of game.exe 1.006 (Cell.cpp; vtable 0x0079DB04, 0x148 bytes):
// one cell of the isometric map. Derives (since m5.1) as in the exe
// from AbstractClass (the first 0x24 bytes) with the COM interfaces of
// IPersistStream. Only the fields the map load fills are here; the
// original offsets are in the comments, names after YRpp where they match.

#ifndef RA2_CELL_H
#define RA2_CELL_H

// m5.2: CellStruct and CoordStruct live in CoordTypes.h (AbstractClass
// needs them; cells are AbstractClass objects as in the exe).
#include "Abstract.h"

struct Rect;
struct Point2D;
class LightConvertClass;
struct SHPStruct;

inline bool operator==(CellStruct const &a, CellStruct const &b) { return a.X == b.X && a.Y == b.Y; }
inline bool operator!=(CellStruct const &a, CellStruct const &b) { return !(a == b); }

enum {
    ISOTILE_NONE = 0xFFFF   // IsoTileTypeIndex of a cell without tile
};

// The LandType of the exe (TS/RA2 order).
enum LandType {
    LAND_CLEAR, LAND_ROAD, LAND_WATER, LAND_ROCK, LAND_WALL, LAND_TIBERIUM, LAND_BEACH,
    LAND_ROUGH, LAND_ICE, LAND_RAILROAD, LAND_TUNNEL, LAND_WEEDS
};

class ObjectClass;
class TechnoClass;

// CellClass +0x124 OccupationFlags (m4.4).
enum {
    OCCUPY_SPOTS = 0x1F,        // 1 << spot: the infantry spots (0 centre, 1..4)
    OCCUPY_UNIT = 0x20,         // a unit
    OCCUPY_BUILDING = 0x40      // a building
};

// CellClass +0x12C SightFlags (m4.4; Unshroud 0x0047C900 sets 0x18).
enum {
    SIGHT_REVEALED = 0x08,      // the player has seen the cell (no black shroud)
    SIGHT_MAPPED = 0x10
};

// Phase 5 m5.1: an AbstractClass as in the exe (a cell can be a target
// or a destination: Assign_Target, Assign_Destination, the events'
// TargetClass with RTTI_CELL). The constructor takes a unique ID as the
// exe's does (0x00470F10 calls 0x0040FFD0).
class CellClass : public AbstractClass
{
public:
    // m5.2: vtable +0x48 / +0x4C (inferred): the cell's centre on its floor.
    virtual CoordStruct Center_Coord(void) const;

    // game.exe 0x00470F10; the exe also runs it again on an existing cell
    // to clear it (Init_Clear, the IsoMapPack readers' work cell).
    CellClass(void);
    // ---- Phase 5 m5.1 ----
    virtual RTTIType What_Am_I(void) const { return RTTI_CELL; }  // vtable +0x2C
    virtual int Size_Of(void) const { return 0x148; }
    // ---- end m5.1 ----
    // ---- Phase 7: save games (Persist.h; Cell.cpp) ----
    // The load constructor (a save's cell outside the port's map is read
    // into one and deleted). A save's cells are matched by their
    // coordinates (+0x24) to the port's cells, which the scenario load
    // made: Load 0x00478CB0 / Save 0x00478ED0.
    explicit CellClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    // The loaded image had a fogged-object vector (+0x28; its count and
    // pointers follow the image). The port keeps no fogged objects.
    bool PersistFogged;
    // ---- end Phase 7 ----
    void Clear(void);

    // game.exe 0x0047A450
    void Set_Map_Coords(CellStruct const &cell) { MapCoords = cell; }
    // game.exe 0x004767A0 (inferred name): which of a tile's `count`
    // variants this cell shows (by its coordinates; tiles with 5 or more
    // variants use a random 8x8 pattern made once).
    int Tile_Variant(int tile, int count) const;
    // game.exe 0x00472540 (CellClass::RecalcAttributes), part: the land
    // type, ramp and height from the tile; `level` (-1 keep) sets the
    // level. Overlays, LAT, tubes, tile animations and the radar are not
    // ported yet (logged once).
    void Recalc_Attributes(int level);

    // game.exe 0x004790F0 (YRpp InitLightConvert): the cell's light and
    // its light convert; with `convert` that one is taken over (its
    // colour), else the scenario's [Lighting] at the cell's level
    // (Process_Colour_Components) picks or makes one. Cells (0,0) and
    // (-1,-1) get the default light.
    void Init_Light_Convert(LightConvertClass *convert, int intensity, int ambient, int red,
                            int green, int blue);
    // game.exe 0x00479440 (YRpp ProcessColourComponents): the light of
    // the cell from [Lighting] (Ambient, Level, Ground, Red/Green/Blue)
    // and the light sources (none yet). Outputs: the 16.16 multiplier, the
    // light sources' sum, the normal, terrain and object intensities (0..2000)
    // and the colour (0..2000 each, the strongest channel scaled to 1000).
    void Process_Colour_Components(int *mult, int *lightsum, int *normal, int *terrain,
                                   int *object, int *red, int *green, int *blue) const;
    // game.exe 0x004752B0 (inferred name Shape_Rect): the cell's screen
    // rectangle in the tactical view (its tile cell with the extra image
    // above it; 60 x 30 without a tile).
    Rect Shape_Rect(void) const;
    // game.exe 0x00475680 (inferred name Draw_Tile): the tile cell at
    // `point` (the cell's left corner, tactical client coordinates) clipped
    // to `clip` onto the logic page, then the smudge. `dirty` (the exe's
    // third argument) draws nothing.
    void Draw_Tile(Point2D const &point, Rect const &clip, bool dirty);

    CellStruct MapCoords;           // +0x24
    LightConvertClass *LightConvert;  // +0x34 (0 until the cell is first drawn)
    int IsoTileTypeIndex;           // +0x38 (ISOTILE_NONE)
    int OverlayTypeIndex;           // +0x44 (-1) the raw OverlayPack value
    int SmudgeTypeIndex;            // +0x48 (-1)
    int Passability;                // +0x4C
    // AI base pass: one bit per house (1 << ArrayIndex) for the cells of
    // its AI base area, each building's foundation grown by AIBaseSpacing
    // (BuildingClass 0x004510D0 / 0x004513B0, read by the AI placement
    // search 0x004F03C0).
    unsigned BaseOwners;            // +0xDC
    int LandType;                   // +0xEC
    // The light (names after YRpp; 1000 = normal).
    int Intensity;                  // +0x104 the 16.16 colour multiplier
    short Ambient;                  // +0x108 the light sources' sum
    short IntensityNormal;          // +0x10A (tiberium)
    short IntensityTerrain;         // +0x10C (tiles, overlays, smudges)
    short IntensityObject;          // +0x10E (level + 4; inferred name)
    short TintRed;                  // +0x110
    short TintGreen;                // +0x112
    short TintBlue;                 // +0x114
    short TubeIndex;                // +0x116 (-1)
    unsigned char Unknown118;       // +0x118 (0xFF)
    unsigned char IsIceGrowthAllowed;  // +0x119 the 11th byte of an IsoMapPack5 record
    unsigned char SubTile;          // +0x11A the cell of the tile's TMP block (YRpp "Height")
    signed char Level;              // +0x11B height level
    unsigned char SlopeIndex;       // +0x11C ramp type of the TMP cell
    signed char Height;             // +0x11D (block height - 30) / 15 of the TMP cell
    unsigned char OverlayData;      // +0x11E
    unsigned char SmudgeData;       // +0x11F the smudge's frame
    unsigned Flags;                 // +0x140 (bit 2 waypoint, bit 13 damaged tile, bit 16 shadow, bit 17 tile animation)

    // The objects (m4.4). game.exe 0x00473B30 (Occupy_Down, inferred
    // name): an object into the occupier list; buildings at the end,
    // everything else at the head. Occupy_Up takes it out.
    void Occupy_Down(ObjectClass *object);
    void Occupy_Up(ObjectClass *object);
    // game.exe 0x00471660 (YRpp FindTechnoNearestTo; the port without the
    // distance): the first techno in the occupier list, 0 without one.
    TechnoClass *Techno(void) const;
    // game.exe 0x00471760 (YRpp FindObjectOfType): the first object of
    // the RTTI kind.
    ObjectClass *Find_Object(int rtti) const;
    // game.exe 0x0047C900: SightFlags 0x18 (and the +0x140 bit 5 for a
    // cell with +0x130 set, which the port does not track).
    void Unshroud(void) { SightFlags |= SIGHT_REVEALED | SIGHT_MAPPED; }
    bool Is_Revealed(void) const { return (SightFlags & SIGHT_REVEALED) != 0; }
    // game.exe 0x004706C0 (GetFloorHeight): the height of the floor at a
    // coordinate in the cell (Level * 104, plus the ramp's plane; m5.2-D).
    int Floor_Height(int x, int y) const;

    ObjectClass *OccupierPtr;       // +0xE4 the first object in the cell (ObjectClass::Next links the rest)
    ObjectClass *AltOccupierPtr;    // +0xE8 on the bridge
    // game.exe 0x00475520 (inferred name Draw_Shroud): the cell's shroud
    // frame (TacticalClass::Get_Occlusion) into ShroudMask and its
    // SHROUD.SHP frame into the alpha buffer at `point` (the cell's 60 x 30
    // box at ground level, logic page coordinates) clipped to `clip`; the
    // fog the same with FOG.SHP when the scenario has fog of war.
    void Draw_Shroud(Point2D const &point, Rect const &clip);
    // The overlay (OverlayTypeIndex, frame OverlayData) of the tile pass
    // (TacticalClass::Draw_Overlays): `point` is the cell's corner at
    // ground level in view coordinates less 30, `clip` the logic page
    // rectangle being drawn. game.exe 0x004749C0 (DrawOverlay): the image
    // through the lit Z read/write blitters; 0x00474830 (inferred name
    // Draw_Overlay_Shadow): the second half's frame darkens.
    void Draw_Overlay(Point2D const &point, Rect const &clip);
    void Draw_Overlay_Shadow(Point2D const &point, Rect const &clip);
    // game.exe 0x00474EB0 (GetContainingRect) and 0x00475100 (inferred
    // name Overlay_Shadow_Rect): the logic page rectangles of the two
    // frames (empty without an image).
    Rect Overlay_Rect(void) const;
    Rect Overlay_Shadow_Rect(void) const;
    // game.exe 0x00475440 (inferred name Overlay_Offset): the overlay's
    // centre from the cell's point, with the tactical rect's Y.
    Point2D Overlay_Offset(void) const;
    // The image DrawOverlay picks (a tiberium's by position; port helper).
    SHPStruct const *Overlay_Image(void) const;

    signed char ShroudMask;         // +0x120 the shroud frame (Get_Occlusion: -2 dark, -1 clear, 1..46 an edge)
    signed char FogMask;            // +0x121 the fog frame (the same for the fog flags +0x140)
    unsigned char TerrainAround;    // +0x122 terrain objects in the eight neighbour cells (TerrainClass::Unlimbo; inferred name)
    bool NeedsRedraw;               // +0x138 (TacticalClass::RegisterCellAsVisible)
    unsigned OccupationFlags;       // +0x124 OCCUPY_*
    unsigned AltOccupationFlags;    // +0x128 on the bridge
    unsigned SightFlags;            // +0x12C SIGHT_*
    // m5.2-W: the house (ArrayIndex) of the infantry on the cell's spots
    // (InfantryClass 0x00508410 sets it, 0x005084A0 clears it with spots
    // 2..4; -1 none), on the ground and on the bridge deck.
    int InfantryOwner;              // +0x54 (-1)
    int AltInfantryOwner;           // +0x58 (-1)

    // m5.6: the cell's tag ([CellTags]; Tag.h Cell_Tag/Cell_Replace_Tag).
    class TagClass *CellTag;        // +0x3C
    // m5.4: Tiberium growth and spread (the heaps are in Tiberium.cpp).
    // game.exe 0x00476AC0 (Adjacent_Cell): the neighbour in direction
    // `dir` (0 north, clockwise; the work cell off the map); this cell
    // for 8 and above.
    CellClass *Adjacent_Cell(int dir);
    // game.exe 0x0047A220 (inferred name Tiberium_Type): the tiberium of
    // the overlay (TiberiumClass::From_Overlay), -1 for none.
    int Tiberium_Type(void) const;
    // m5.8: the overlay part of RecalcAttributes (the land type of an ore
    // or wall overlay; Cell.cpp).
    void Overlay_Land_Type(void);
    // game.exe 0x004788E0 (inferred name Can_Tiberium_Grow): growth on
    // (Scen +0x222A), a tiberium overlay below its last stage on a flat
    // cell, GrowthPercentage not below 1e-5.
    bool Can_Tiberium_Grow(void) const;
    // game.exe 0x00478950 (inferred name Can_Tiberium_Spread): spread on
    // (Scen.Special 0x80), a tiberium overlay whose stage exceeds the
    // tiberium's list index / 2 (sic) on a flat, empty cell,
    // SpreadPercentage not below 1e-5.
    bool Can_Tiberium_Spread(void) const;
    // game.exe 0x004789D0 (inferred name Grow_Tiberium): the overlay one
    // stage on (Place_Tiberium(type, 1)) when Can_Tiberium_Grow.
    bool Grow_Tiberium(void);
    // game.exe 0x00478A40 (SpreadTiberium): with Can_Tiberium_Spread (or
    // `force`, the ore mines: tiberium 0 without an overlay) one draw
    // picks the first of the eight neighbours to try; the first that can
    // take tiberium gets stage 3.
    bool Spread_Tiberium(bool force);
    // game.exe 0x00478BA0 (inferred name Can_Tiberium_Be_Placed; the
    // tiberium argument is unused): in the usable area, no flags 0x500,
    // in the game no living visible building nor ore mine here, buildable
    // land, no overlay, flat, a tile that allows tiberium.
    bool Can_Tiberium_Be_Placed(class TiberiumClass const *tiberium);
    // game.exe 0x0047C3A0 (inferred name Place_Tiberium): a new overlay of
    // the tiberium (one draw picks the image) at stage `amount`,
    // registered for growth; or, on a cell of the same tiberium that can
    // grow, `amount` stages more (at most the last), offered to the
    // spread. False when neither (or `amount` reaches the stage count).
    bool Place_Tiberium(int tiberium, int amount);
    // m5.4 end
    // m5.6 end
    // ---- m5.7-jumpjet ----
    // The jumpjet that holds the cell while it hovers there (+0xE0).
    TechnoClass *Jumpjet;           // +0xE0
    // game.exe 0x0047CF30 (inferred name Set_Jumpjet): `techno` takes the
    // cell when it is free or its own (true); 0 frees it (true).
    bool Set_Jumpjet(TechnoClass *techno);
    // game.exe 0x004132E0 (inferred name): another jumpjet than `techno`
    // holds the cell.
    bool Jumpjet_Taken(TechnoClass const *techno) const { return Jumpjet != 0 && Jumpjet != techno; }
    // game.exe 0x0047A290 (inferred name Height_With_Objects): the floor
    // at the cell's centre, plus a building's height (only while
    // FrontEndMenus is set, as in the exe) or 0x55 for any techno there.
    int Height_With_Objects(void) const;
    // game.exe 0x00476460 (inferred name Is_Spot_Free): the infantry spot's
    // occupation bit (on the bridge deck with `alt`); spots 0 and 1 are
    // never free.
    bool Is_Spot_Free(int spot, bool alt) const;
    // ---- end ----
    // m5.8: game.exe 0x00475DB0 (CellClass::ReduceTiberium): `amount`
    // stages off the overlay (the stage-11 cell back into the growth);
    // a cell with no more than `amount` loses its ore (the neighbours
    // offered to the spread) and answers its last stage number.
    int Reduce_Tiberium(int amount);
    // game.exe 0x00475FE0 (CellClass::DamageWall): a wall overlay here
    // takes `damage` (-1: destroyed at once); true when it was destroyed.
    bool Damage_Wall(int damage);
    // game.exe 0x0047A230 (GetContainedTiberiumValue): Value x (stage + 1).
    int Tiberium_Value(void) const;
};

#endif
