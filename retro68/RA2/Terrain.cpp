// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TerrainClass of game.exe 1.006 (Terrain.cpp; see Terrain.h).

#include "Terrain.h"

#include <stdlib.h>

#include "Ccini.h"
#include "Cell.h"
#include "Convert.h"
#include "Dsurface.h"
#include "Externs.h"
#include "LightConvert.h"
#include "Map.h"
#include "Mixfile.h"
#include "Mouse.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"
#include "Scenario.h"
#include "Shape.h"
#include "Tactical.h"
#include "Theater.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<TerrainClass *> Terrains;

namespace {

// 0x00851A70: the eight neighbour cells, north (-Y) first, clockwise
// (filled at start-up).
signed char const NeighbourX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
signed char const NeighbourY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// 0x008323BC: the convert the ore mines (SpawnsTiberium) are drawn
// through. Init_Game (0x00511C0F..0x00511CAA) makes it from UNITSNO.PAL
// (6-bit components << 2) over the theater palette with 53 shades and
// 0x00511E1B copies 0x008323B4 here. That part of Init_Game is not ported;
// the port makes the same convert on first use.
ConvertClass *Ore_Mine_Convert(void)
{
    static ConvertClass *convert = 0;
    if (convert == 0) {
        unsigned char palette[768];
        unsigned char const *data = (unsigned char const *)MixFileClass::Retrieve("UNITSNO.PAL");
        for (int i = 0; i < 768; i++)
            palette[i] = data != 0 ? (unsigned char)(data[i] << 2) : 0;
        convert = new ConvertClass(palette, TheaterPalette, PrimarySurface, 0x35, false);
    }
    return convert;
}

// The shape's frame rectangle as 0x006E4910 reads it from the header
// (x, y, width, height of the frame record); `ok` false without the
// frame.
Rect Frame_Record(SHPStruct const *shape, int frame, bool &ok)
{
    unsigned char const *header = SHP_Frame_Header(shape, frame);
    ok = header != 0;
    if (!ok)
        return Make_Rect(0, 0, 0, 0);
    return Make_Rect((WWInt16)WW_Get_LE16(header), (WWInt16)WW_Get_LE16(header + 2),
                     (WWInt16)WW_Get_LE16(header + 4), (WWInt16)WW_Get_LE16(header + 6));
}

}  // namespace

// game.exe 0x006E33D0
TerrainClass::TerrainClass(TerrainTypeClass *type, CellStruct const &cell) :
    Stage(0),
    Type(type),
    FieldB4(0),
    Crumbling(0)
{
    ScreenPoint.X = 0;
    ScreenPoint.Y = 0;
    StageRate = 0;  // m5.1
    StageStep = 1;
    Strength = type != 0 ? type->Strength : 0;
    // 0x00AC0368: the invalid cell (-1, -1 in the port's sense: none).
    if (cell.X != -1 || cell.Y != -1) {
        CoordStruct coord = Cell_Coord(cell, 0);
        if (!Unlimbo(coord, 0)) {
            // ObjectClass::UnInit: the object goes away. The port keeps it
            // in limbo (not drawn); the vector still lists it.
            RA2Log("Terrain: %s at %d,%d not placed", Name(), cell.X, cell.Y);
        }
    }
    // The StageClass timer restarts (frame counter 0x00A40D2C, rate 0).
    Terrains.Add(this);
    // Phase 7: the unique ID table (0x006E33D0 adds the object, the
    // destructor 0x006E3620 takes it out; TerrainClass::Load re-adds it).
    Unique_ID_Register(this);
}

TerrainClass::~TerrainClass(void)
{
    Unique_ID_Unregister(this);
    if (IsDown)
        Mark(MARK_UP);
    Terrains.Remove(this);
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. The load constructor adds nothing to the
// terrain vector (Get_All lists the loaded objects) and takes no unique
// ID.
TerrainClass::TerrainClass(NoInitClass const &x) :
    ObjectClass(x),
    Stage(0),
    Type(0),
    FieldB4(0),
    Crumbling(0),
    StageRate(0),
    StageStep(1)
{
    ScreenPoint.X = 0;
    ScreenPoint.Y = 0;
}

// The image (200 bytes): ObjectClass's part, StageClass at +0x98 (stage,
// its CDTimerClass +0x9C, rate +0xA8, step +0xAC), the type +0xB0, the
// bytes +0xB4/+0xB5 and the screen point +0xC0 (verified on the 344/746
// terrains of ALL01T/SOV01T: strength 200, +0xAC 1, types announced
// TerrainTypes, screen points of the map's extent).
void TerrainClass::Persist(PersistImage &image)
{
    ObjectClass::Persist(image);
    image.I32(0x98, Stage);
    Persist_Timer(image, 0x9C, StageTimer);
    image.I32(0xA8, StageRate);
    image.I32(0xAC, StageStep);
    image.Ptr(0xB0, Type);
    image.U8(0xB4, FieldB4);
    image.U8(0xB5, Crumbling);
    image.I32(0xC0, ScreenPoint.X);
    image.I32(0xC4, ScreenPoint.Y);
}

// game.exe 0x006E4570's fix-up: the object goes back into the unique ID
// table under its saved ID (the cells' occupier lists, occupation bits
// and TerrainAround counts come with the cells).
void TerrainClass::Persist_Loaded(void)
{
    Unique_ID_Unregister(this);
    Unique_ID_Register(this);
}

PERSIST_FACTORY(TerrainClass, RTTI_TERRAIN);

ObjectTypeClass const *TerrainClass::Class_Of(void) const
{
    return Type;
}

// game.exe 0x006E5850 (TerrainTypeClass vtable +0x6C)
CoordStruct TerrainClass::Fixup_Coord(CoordStruct const &coord) const
{
    CoordStruct c = coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (c.Z < floor)
        c.Z = floor;
    return c;
}

// game.exe 0x006E47D0
bool TerrainClass::Unlimbo(CoordStruct const &coord, int dir)
{
    if (!ObjectClass::Unlimbo(coord, dir))
        return false;
    CellStruct cell = Coord_Cell(coord);
    for (int i = 0; i < 8; i++) {
        CellClass *neighbour = Map[Make_Cell(cell.X + NeighbourX[i], cell.Y + NeighbourY[i])];
        if (neighbour != 0)
            neighbour->TerrainAround++;
    }
    // Coords_To_Client of the Render_Coord plus TacPos.
    ScreenPoint = TacticalClass::Coords_To_Screen(Render_Coord());
    if (Type != 0 && Type->SpawnsTiberium) {
        // The ore mine's cell loses its overlay.
        CellClass *ptr = Map[cell];
        if (ptr != 0) {
            ptr->OverlayTypeIndex = -1;
            ptr->OverlayData = 0;
        }
    }
    return true;
}

// The type's occupation bits (theater 1 = snow) as cell bits 2..4.
static unsigned Terrain_Occupation_Bits(TerrainTypeClass const *type)
{
    if (type == 0)
        return 0;
    unsigned bits = (unsigned)(Scen.Theater == THEATER_SNOW ? type->SnowOccupationBits
                                                            : type->TemperateOccupationBits);
    unsigned flags = 0;
    if (bits & 1)
        flags |= 0x04;
    if (bits & 2)
        flags |= 0x08;
    if (bits & 4)
        flags |= 0x10;
    return flags;
}

// game.exe 0x006E38F0
void TerrainClass::Mark_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell != 0)
        cell->OccupationFlags |= Terrain_Occupation_Bits(Type);
}

// game.exe 0x006E3850
void TerrainClass::Clear_Occupation_Bits(CoordStruct const &coord)
{
    CellClass *cell = Map[Coord_Cell(coord)];
    if (cell != 0)
        cell->OccupationFlags &= ~Terrain_Occupation_Bits(Type);
}

bool TerrainClass::Is_Drawn_In_Layers(void) const
{
    return (Type != 0 && Type->IsAnimated) || Crumbling != 0;
}

// game.exe 0x006E4910
Rect TerrainClass::Redraw_Rect(void) const
{
    SHPStruct const *shape = Type != 0 ? Type->Get_Image() : 0;  // vtable +0x68
    if (shape == 0)
        return Make_Rect(0, 0, 0, 0);
    int count = SHP_Get_Frame_Count(shape);
    bool ok0, ok1;
    Rect r0 = Frame_Record(shape, 0, ok0);
    if (count == 0)
        r0 = Make_Rect(0, 0, 0, 0);
    Rect r1 = Frame_Record(shape, count / 2, ok1);
    Rect r;
    if (r0.Width < 1 || r0.Height < 1) {
        r = r1;
    } else if (r1.Width < 1 || r1.Height < 1) {
        r = r0;
    } else {
        // The union as the exe computes it (one pixel more on the right or
        // bottom when the shadow frame sticks out).
        r = r0;
        if (r1.X < r.X) {
            r.Width += r.X - r1.X;
            r.X = r1.X;
        }
        if (r1.Y < r.Y) {
            r.Height += r.Y - r1.Y;
            r.Y = r1.Y;
        }
        if (r.X + r.Width < r1.Width + r1.X)
            r.Width = (r1.X - r.X) + 1 + r1.Width;
        if (r.Height + r.Y < r1.Y + r1.Height)
            r.Height = (r1.Y - r.Y) + 1 + r1.Height;
    }
    r.X += -SHP_Get_Width(shape) / 2 + (ScreenPoint.X - TacticalMap->TacPos.X);
    r.Y += -SHP_Get_Height(shape) / 2 + (ScreenPoint.Y - TacticalMap->TacPos.Y);
    return r;
}

// game.exe 0x006E4430
bool TerrainClass::Render(Rect const &rect, bool force)
{
    if (!force || !IsDown || IsInLimbo)
        return false;
    Rect clip = Intersect(TacticalRect, rect);
    Rect r = Redraw_Rect();
    int x = r.X + TacticalRect.X;
    int y = r.Y + TacticalRect.Y;
    if (!(clip.X < x + r.Width && clip.Y < y + r.Height && x < clip.X + clip.Width &&
          y < clip.Y + clip.Height))
        return false;
    Point2D point;
    TacticalMap->Coords_To_Client(Render_Coord(), point);
    if (clip.X > TacticalRect.X)
        point.X += TacticalRect.X - clip.X;
    if (clip.Y > TacticalRect.Y)
        point.Y += TacticalRect.Y - clip.Y;
    Draw_It(point, clip);
    return true;
}

// game.exe 0x006E3990
void TerrainClass::Draw_It(Point2D const &point, Rect const &clip)
{
    CellClass *cell = Map[Get_Cell()];
    SHPStruct const *shape = Type != 0 ? Type->Get_Image() : 0;  // vtable +0x68
    if (cell == 0 || shape == 0 || TempSurface == 0)
        return;
    int frame = 0;
    if (Type->IsAnimated)
        frame = Stage;
    else if (Crumbling != 0)
        frame = Stage + Crumbling;
    else if (Strength < 2)
        frame = 1;  // the damaged frame
    Point2D at = point;
    int z = TacticalClass::Adjust_For_Z(Coord.Z);  // vtable +0x1B8: Coord.Z
    if (cell->LightConvert == 0)
        cell->Init_Light_Convert(0, 0x10000, 0, 1000, 1000, 1000);
    ConvertClass *convert = cell->LightConvert;
    int brightness = cell->IntensityTerrain;
    if (Type->SpawnsTiberium) {
        convert = Ore_Mine_Convert();
        brightness = cell->IntensityNormal;
        at.Y -= 16;
    }
    unsigned flags = Is_Drawn_In_Layers()
                         ? (unsigned)(SHAPE_ZREAD & 0x2000) | SHAPE_ALPHA | SHAPE_0x400 | SHAPE_CENTER
                         : (unsigned)SHAPE_ZREADWRITE | SHAPE_ALPHA | SHAPE_0x400 | SHAPE_CENTER;
    CC_Draw_Shape(TempSurface, convert, shape, frame, at, clip, flags, 0, -z - 12, 2, brightness, 0,
                  0, 0, 0);
    // 0x007D88D5 (shadows, always 1): the shadow frame through the cell's
    // convert.
    CC_Draw_Shape(TempSurface, cell->LightConvert, shape, SHP_Get_Frame_Count(shape) / 2 + frame,
                  at, clip, flags | SHAPE_DARKEN, 0, -z - 3, 0, 1000, 0, 0, 0, 0);
}

// game.exe 0x006E4260
int TerrainClass::Read_INI(CCINIClass &ini)
{
    static char const section[] = "Terrain";
    int count = ini.Entry_Count(section);
    int placed = 0;
    for (int index = 0; index < count; index++) {
        char const *entry = ini.Get_Entry(section, index);
        char text[0x80];
        TerrainTypeClass *type = 0;
        if (ini.Get_String(section, entry, "", text, sizeof(text)) != 0)
            type = TerrainTypeClass::Find_Or_Make(text);
        int number = atoi(entry);
        CellStruct cell;
        if (NewINIFormat < 4)
            cell = Make_Cell(number % 128, number / 128);
        else
            cell = Make_Cell(number % 1000, number / 1000);
        if (type == 0)
            continue;
        TerrainClass *terrain = new TerrainClass(type, cell);
        if (!terrain->IsInLimbo)
            placed++;
    }
    return placed;
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the terrain object's logic.

#if defined(__GNUC__)
#define RA2_TERRAIN_WEAK __attribute__((weak))
#else
#define RA2_TERRAIN_WEAK
#endif

// game.exe 0x006E3F10
void TerrainClass::AI(void)
{
    ObjectClass::AI();
    if (Type == 0)
        return;
    if (Type->IsAnimated && StageRate == 0) {
        // Randomizer::Random: one draw per frame while at rest.
        int r = Scen.Random.Random();
        int a = r < 0 ? -r : r;
        if ((double)(a % 1000000) * 0.000001 < (double)Type->AnimationProbability) {
            Stage = 0;
            StageRate = Type->AnimationRate;
            StageTimer.Set(StageRate);
        }
    }
    if (StageTimer.Remaining() != 0 || StageRate == 0)
        return;
    Stage += StageStep;
    StageTimer.Set(StageRate);
    SHPStruct const *shape = Type->Get_Image();
    int count = SHP_Get_Frame_Count(shape);
    if (Crumbling != 0 && Stage == count - 1) {
        // vtable +0xF0: the fallen tree goes away (no burning trees in
        // the port yet).
        RA2Log("unported (m5.3): a fallen tree's removal (TerrainClass vtable +0xF0)");
        return;
    }
    if (Type->SpawnsTiberium && Type->IsAnimated && Stage == count / 2) {
        Stage = 0;
        StageRate = 0;
        StageTimer.Set(0);
        // CellClass::SpreadTiberium(true) on the mine's cell.
        Terrain_Spread_Tiberium(this);
    }
}

// The ore mine's CellClass::SpreadTiberium: not ported, draws nothing.
RA2_TERRAIN_WEAK void Terrain_Spread_Tiberium(TerrainClass *terrain)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: CellClass::SpreadTiberium of an ore mine (%s)", terrain->Name());
    }
}
