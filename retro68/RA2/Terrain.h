// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TerrainClass of game.exe 1.006 (Terrain.cpp; vtable 0x007AD3CC, 200
// bytes): the trees, rocks, lamps and other [Terrain] objects of a map, an
// ObjectClass with a StageClass (the animation stage) at +0x98. The port
// keeps what a map at rest needs: the reader, Unlimbo/Mark with the cell's
// occupation bits, the draw with its shadow and the redraw rectangle.
// The AI (vf17 0x006E3F10: the animation of the ore mines, which draws
// from the scenario generator, and the falling of a burnt tree) belongs
// to the simulation (Phase 5).

#ifndef RA2_TERRAIN_H
#define RA2_TERRAIN_H

#include "Ftimer.h"
#include "Object.h"
#include "Surface.h"
#include "Typelist.h"

class TerrainTypeClass;
class CCINIClass;

class TerrainClass : public ObjectClass
{
public:
    // game.exe 0x006E33D0: a terrain object of `type`; unless `cell` is
    // the invalid cell it is put down at the cell's centre (z 0, raised to
    // the floor by the type). Added to the terrain vector.
    TerrainClass(TerrainTypeClass *type, CellStruct const &cell);
    virtual ~TerrainClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h) ----
    // Load 0x006E4570 (ObjectClass's, the unique ID re-registered, +0xB0
    // swizzled), Save 0x006E4700 (AbstractClass's); no extras.
    explicit TerrainClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    virtual RTTIType What_Am_I(void) const { return RTTI_TERRAIN; }  // vtable +0x2C
    virtual int Size_Of(void) const { return 200; }
    virtual ObjectTypeClass const *Class_Of(void) const;  // vtable +0x84 (0x006E4900)
    // TerrainTypeClass vtable +0x6C (game.exe 0x006E5850): at least the
    // floor.
    virtual CoordStruct Fixup_Coord(CoordStruct const &coord) const;
    // vtable +0xD4 (game.exe 0x006E47D0): ObjectClass::Unlimbo, then
    // the eight neighbour cells count the object (+0x122), the screen
    // point of the Render_Coord is kept (+0xC0) and an ore mine clears
    // its cell's overlay.
    virtual bool Unlimbo(CoordStruct const &coord, int dir);
    // vtable +0xE8 / +0xEC (game.exe 0x006E38F0 / 0x006E3850): the type's
    // TemperateOccupationBits (SnowOccupationBits in snow) as the cell's
    // occupation bits 4, 8 and 0x10.
    virtual void Mark_Occupation_Bits(CoordStruct const &coord);
    virtual void Clear_Occupation_Bits(CoordStruct const &coord);
    // vtable +0xFC (game.exe 0x006E4430): Draw_It when the redraw
    // rectangle meets `clip` (intersected with the tactical rect), the
    // point made relative to the clip; true when drawn. The exe draws
    // only with `force` or the redraw flag +0x75 unless the scenario is
    // starting (0x00A40D13) or 0x00B263D8 is 0; the port has no redraw
    // flag, so the callers force it.
    bool Render(Rect const &clip, bool force);
    // vtable +0x10C (game.exe 0x006E3990)
    virtual void Draw_It(Point2D const &point, Rect const &clip);
    // vtable +0x124 (game.exe 0x006E4910): the union of frame 0 and the
    // shadow frame (count / 2) around the image's centre at the kept screen
    // point, relative to the tactical view (TacPos).
    Rect Redraw_Rect(void) const;
    // Animated (TerrainType +0x283) or falling (+0xB5) objects are drawn
    // by the layer pass, the rest by the tile pass (Tactical.cpp).
    bool Is_Drawn_In_Layers(void) const;

    // game.exe 0x006E4260 (inferred name Read_INI): [Terrain] entries
    // "cell=TYPE" (the cell number as x + y * 1000, or x + y * 128 before
    // NewINIFormat 4). Returns the number of objects placed (port).
    static int Read_INI(CCINIClass &ini);

    // ---- Phase 5 m5.1 ----
    // vtable +0x5C (game.exe 0x006E3F10): ObjectClass::AI; an animated
    // type (+0x283) at rest draws Scen.Random every frame and starts its
    // animation when abs(r) % 1000000 * 1e-6 < AnimationProbability; the
    // stage steps on its timer (AnimationRate). A falling tree that
    // reaches its last frame goes away (not ported: no burning trees);
    // an ore mine (+0x281) halfway through spreads ore
    // (CellClass::SpreadTiberium: logged, not ported).
    virtual void AI(void);
    // ---- end m5.1 ----

    int Stage;                  // +0x98 StageClass: the animation stage
    TerrainTypeClass *Type;     // +0xB0
    unsigned char FieldB4;      // +0xB4 (0 from the constructor; not read at rest)
    unsigned char Crumbling;    // +0xB5 the falling tree's frame offset (0: standing)
    Point2D ScreenPoint;        // +0xC0 Coords_To_Screen of the Render_Coord at Unlimbo

    // ---- Phase 5 m5.1: the rest of StageClass ----
    CDTimerClass StageTimer;    // +0x9C StageClass's timer
    int StageRate;              // +0xA8 (0: at rest)
    int StageStep;              // +0xAC (1)
    // ---- end m5.1 ----
};

// m5.1: an ore mine's CellClass::SpreadTiberium (weak default: logged,
// nothing spread; m5.4 supplies it in Tiberium.cpp).
void Terrain_Spread_Tiberium(TerrainClass *terrain);

// 0x00A40944 (count 0x00A40950): every terrain object.
extern TypeList<TerrainClass *> Terrains;

#endif
