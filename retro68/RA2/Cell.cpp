// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// CellClass of game.exe 1.006 (Cell.cpp), the parts the map load needs:
// the constructor, the tile variant pattern and the tile half of
// RecalcAttributes.

#include "Cell.h"


#include "Dsurface.h"
#include "Externs.h"
#include "Object.h"
#include "Random.h"

#include "IsometricTileType.h"
#include "LightConvert.h"
#include "Mixfile.h"
#include "Shape.h"
#include "Zbuffer.h"
#include "Map.h"
#include "Mouse.h"
#include "Scenario.h"
#include "Logic.h"  // skirmish AI pass: Damage_Wall
#include "MapZones.h"  // Phase 7 m7.4: Damage_Wall
#include "Tactical.h"
#include "Tiberium.h"
#include "Type.h"
#include "ra2_platform.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"
// m5.4: Tiberium growth and spread.
#include "Building.h"
#include "Rules.h"
#include "Terrain.h"
#include "Building.h"  // m5.7-jumpjet (Height_With_Objects)

namespace {

// 0x007D2B90: the variant of a tile with fewer than 5 variants by
// (y & 3) << 2 | x & 3.
int const SmallVariantPattern[16] = {0, 1, 2, 3, 3, 2, 1, 0, 2, 3, 0, 1, 1, 0, 3, 2};

// 0x007D2BD0: the eight neighbours of the random pattern.
int const PatternNeighbours[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0},
                                     {1, 0},   {-1, 1}, {0, 1},  {1, 1}};

// 0x00850AA8 (made once, flag 0x00850C47): an 8 x 8 pattern of values
// 0..7 where no value equals one of its (wrapped) neighbours, as far as
// 64 draws manage.
int RandomPattern[64];
bool RandomPatternMade = false;

void Make_Random_Pattern(void)
{
    RandomPatternMade = true;
    for (int i = 0; i < 64; i++)
        RandomPattern[i] = -1;
    for (int i = 0; i < 64; i++) {
        int value = 0;
        for (int tries = 0; tries < 64; tries++) {
            // The non-critical generator 0x00839218: the first skirmish
            // of a process makes the pattern from the first 105 or so
            // draws after Init_Random (checked against ra2ref's
            // 0x00850AA8); later games keep it.
            value = NonCriticalRandom.Random() & 7;
            bool clash = false;
            for (int n = 0; n < 8 && !clash; n++) {
                int index = i + PatternNeighbours[n][1] * 8 + PatternNeighbours[n][0];
                if (index < 0)
                    index += 64;
                if (index > 63)
                    index -= 64;
                clash = RandomPattern[index] == value;
            }
            if (!clash)
                break;
        }
        RandomPattern[i] = value;
    }
    char text[64 * 2 + 1];
    for (int i = 0; i < 64; i++) {
        text[i * 2] = (char)('0' + RandomPattern[i]);
        text[i * 2 + 1] = ' ';
    }
    text[127] = 0;
    RA2Log("Tile variant pattern (after %u non-critical draws): %s", NonCriticalRandom.Draws, text);
}

bool RecalcLogged = false;

} // namespace

// game.exe 0x00470F10
CellClass::CellClass(void)
{
    Clear();
}

void CellClass::Clear(void)
{
    // 0x00850BD8: the default cell coordinate (BSS, 0,0).
    MapCoords.X = 0;
    MapCoords.Y = 0;
    IsoTileTypeIndex = ISOTILE_NONE;
    OverlayTypeIndex = -1;
    SmudgeTypeIndex = -1;
    Passability = 0;
    BaseOwners = 0;  // AI base pass
    LandType = LAND_CLEAR;
    TubeIndex = -1;
    Unknown118 = 0xFF;
    IsIceGrowthAllowed = 0;
    SubTile = 0;
    Level = 0;
    SlopeIndex = 0;
    Height = 0;
    OverlayData = 0;
    SmudgeData = 0;
    LightConvert = 0;
    Intensity = 0x10000;
    Ambient = 0;
    IntensityNormal = 1000;
    IntensityTerrain = 1000;
    IntensityObject = 1000;
    TintRed = 1000;
    TintGreen = 1000;
    TintBlue = 1000;
    // +0x140 &= 0xFF800000 in the exe; the port's flags have no upper bits.
    Flags = 0;
    OccupierPtr = 0;
    CellTag = 0;  // m5.6
    AltOccupierPtr = 0;
    ShroudMask = -2;
    FogMask = -2;
    TerrainAround = 0;
    NeedsRedraw = false;
    OccupationFlags = 0;
    AltOccupationFlags = 0;
    SightFlags = 0;
    InfantryOwner = -1;     // m5.2-W
    AltInfantryOwner = -1;  // m5.2-W
    // ---- m5.7-jumpjet ----
    Jumpjet = 0;
    // ---- end ----
    PersistFogged = false;  // Phase 7
}

// ---- Phase 7: save games (Persist.h) ----

CellClass::CellClass(NoInitClass const &x) :
    AbstractClass(x),
    PersistFogged(false)
{
    MapCoords.X = -1;
    MapCoords.Y = -1;
}

namespace {

// The cell of a save's image: the port's cell at its coordinates (+0x24,
// +0x26), 0 for one outside the port's map (logged once).
AbstractClass *Persist_Match_Cell(PersistImage &image)
{
    short x = (short)image.Get16(0x24);
    short y = (short)image.Get16(0x26);
    CellClass *cell = Map.Cell_Ptr(x, y);
    if (cell == 0) {
        static bool logged = false;
        if (!logged)
            Persist_Log("cell (%d,%d) of the save is not on the port's map (further ones not logged)", x, y);
        logged = true;
    }
    return cell;
}

} // namespace

PERSIST_MATCH_FACTORY(CellClass, RTTI_CELL, Persist_Match_Cell);

// The image of Load 0x00478CB0 / Save 0x00478ED0. Loaded: the run-time
// state (overlay and its stage or ore, smudge, the tag, the objects and
// their occupation bits, the infantry spots' owners, the AI base bits,
// the land type, shroud and fog). Written only: the static map data the
// scenario load already gave the port's cells (tile, height, ramp, tube,
// passability; the exe zeroes +0x34 and +0x4C after its load) and the
// light (a cache the port recomputes: +0x104..+0x114). Not kept by the
// port: +0x2C bridge owner cell, +0x30, +0x40 rubble building type, +0x50
// wall owner, +0x5C..+0xD8 (cloak/sensor bits, redraw rectangle), +0xF0
// radiation level and +0xF8 its RadSite, +0x130..+0x13C.
void CellClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    if (image.Loading) {
        PersistFogged = image.Get32(0x28) != 0;
    } else {
        image.Cell(0x24, MapCoords);
        image.I32(0x38, IsoTileTypeIndex);
        image.I32(0x4C, Passability);
        image.I32(0x104, Intensity);
        image.I16(0x108, Ambient);
        image.I16(0x10A, IntensityNormal);
        image.I16(0x10C, IntensityTerrain);
        image.I16(0x10E, IntensityObject);
        image.I16(0x110, TintRed);
        image.I16(0x112, TintGreen);
        image.I16(0x114, TintBlue);
        image.I16(0x116, TubeIndex);
        image.U8(0x118, Unknown118);
        image.U8(0x119, IsIceGrowthAllowed);
        image.U8(0x11A, SubTile);
        image.I8(0x11B, Level);
        image.U8(0x11C, SlopeIndex);
        image.I8(0x11D, Height);
    }
    image.Ptr(0x3C, CellTag);
    image.I32(0x44, OverlayTypeIndex);
    image.I32(0x48, SmudgeTypeIndex);
    image.I32(0x54, InfantryOwner);
    image.I32(0x58, AltInfantryOwner);
    image.U32(0xDC, BaseOwners);
    image.Ptr(0xE0, Jumpjet);
    image.Ptr(0xE4, OccupierPtr);
    image.Ptr(0xE8, AltOccupierPtr);
    image.I32(0xEC, LandType);
    image.U8(0x11E, OverlayData);
    image.U8(0x11F, SmudgeData);
    image.I8(0x120, ShroudMask);
    image.I8(0x121, FogMask);
    image.U8(0x122, TerrainAround);
    image.U32(0x124, OccupationFlags);
    image.U32(0x128, AltOccupationFlags);
    image.U32(0x12C, SightFlags);
    // +0x140: the port keeps the low 23 bits (Clear keeps the upper ones
    // in the exe).
    unsigned flags = Flags & 0x007FFFFF;
    image.U32(0x140, flags);
    if (image.Loading) {
        Flags = flags & 0x007FFFFF;
        // 0x00478E8F: the overlays 0xB3 and 0xF2 do not survive a load.
        if (OverlayTypeIndex == 0xB3 || OverlayTypeIndex == 0xF2) {
            OverlayTypeIndex = -1;
            OverlayData = 0;
        }
    }
}

// The fogged objects (+0x28; only when the image's pointer is set): u32
// count, then the FoggedObjectClass pointers. Dropped on load; the port
// writes none (the pointer stays 0).
bool CellClass::Persist_Extra(PersistStream &stream)
{
    if (!stream.Loading || !PersistFogged)
        return true;
    PersistFogged = false;
    return Persist_Unkept_List(stream, 4);
}

// ---- end Phase 7 ----

// game.exe 0x00473B30
void CellClass::Occupy_Down(ObjectClass *object)
{
    if (object == 0)
        return;
    ObjectClass **list = object->OnBridge ? &AltOccupierPtr : &OccupierPtr;
    if (object->What_Am_I() == RTTI_BUILDING && *list != 0) {
        ObjectClass *last = *list;
        while (last->Next != 0)
            last = last->Next;
        last->Next = object;
        object->Next = 0;
    } else {
        object->Next = *list;
        *list = object;
    }
}

void CellClass::Occupy_Up(ObjectClass *object)
{
    if (object == 0)
        return;
    ObjectClass **list = object->OnBridge ? &AltOccupierPtr : &OccupierPtr;
    for (ObjectClass **link = list; *link != 0; link = &(*link)->Next)
        if (*link == object) {
            *link = object->Next;
            object->Next = 0;
            return;
        }
}

TechnoClass *CellClass::Techno(void) const
{
    for (ObjectClass *object = OccupierPtr; object != 0; object = object->Next)
        if (object->Is_Techno())
            return (TechnoClass *)object;
    return 0;
}

ObjectClass *CellClass::Find_Object(int rtti) const
{
    for (ObjectClass *object = OccupierPtr; object != 0; object = object->Next)
        if (object->What_Am_I() == rtti)
            return object;
    return 0;
}

// m5.2-D: the ramp planes of GetFloorHeight. 0x007D27E8 RampPlanes[20]
// (built on the first call from LevelHeight 104): per ramp (SlopeIndex
// 1..20) the height in levels per lepton step in X and Y (times
// LevelHeight / 256), the offset C and the extra offset D (leptons) and
// the cap Max. Ramps 1..4 the four sides, 5..8 and 9..12 the inner and
// outer corners, 13..16 the double-height corners, 17..20 the half-height
// tiles.
namespace {
struct RampPlaneType {
    double A;       // per (x & 0xFF) * LevelHeight / 256
    double B;       // per (y & 0xFF) * LevelHeight / 256
    double C;
    double Max;
    double D;
};
RampPlaneType const RampPlanes[20] = {
    {1, 0, 0, 104, 0},     {0, 1, 0, 104, 0},     {-1, 0, 104, 104, 0},  {0, -1, 104, 104, 0},
    {1, 1, -104, 104, 0},  {-1, 1, 0, 104, 0},    {-1, -1, 104, 104, 0}, {1, -1, 0, 104, 0},
    {1, 1, 0, 104, 0},     {-1, 1, 104, 104, 0},  {-1, -1, 208, 104, 0}, {1, -1, 104, 104, 0},
    {1, 1, 0, 208, 0},     {-1, 1, 104, 208, 0},  {-1, -1, 208, 208, 0}, {1, -1, 104, 208, 0},
    {0, 0, 0, 52, 52},     {0, 0, 104, 52, -52},  {0, 0, 0, 52, 52},     {0, 0, 104, 52, -52},
};
} // namespace
// m5.2-D end

// game.exe 0x004706C0 (m5.2-D: with the ramp planes). The base is
// ftol(Level * 104 + 0.5); on a ramp the plane's height at the lepton
// within the cell, clamped to 0..Max, is added (ftol, truncation).
int CellClass::Floor_Height(int x, int y) const
{
    int base = (int)((double)(Level * CELL_HEIGHT) + 0.5);
    if (SlopeIndex == 0 || SlopeIndex > 20)
        return base;
    RampPlaneType const &r = RampPlanes[SlopeIndex - 1];
    double const k = (double)CELL_HEIGHT * (1.0 / 256.0);
    double h = (double)(y & 0xFF) * r.B * k + (double)(x & 0xFF) * r.A * k + r.C + r.D;
    if (h < 0.0)
        h = 0.0;
    if (!(h <= r.Max))
        h = r.Max;
    return (int)((double)base + h);
}

// game.exe 0x004767A0
int CellClass::Tile_Variant(int tile, int count) const
{
    if (!RandomPatternMade)
        Make_Random_Pattern();
    int x = MapCoords.X;
    int y = MapCoords.Y;
    if (SubTile != 0) {
        IsometricTileTypeClass *type = IsoTileTypes[tile];
        TMPImage *image = type->Get_Image();
        if (image == 0)
            return 0;
        // The cell of the tile's top-left corner, in tile-sized blocks.
        int width = image->Width;
        y = (short)(y - (short)(SubTile / width)) / image->Height;
        x = (short)(x - (short)(SubTile % width)) / width;
    }
    if (count < 5)
        return SmallVariantPattern[(y & 3) << 2 | (x & 3)];
    return RandomPattern[(x & 7) + (y & 7) * 8];
}

// game.exe 0x00472540 (partial)
void CellClass::Recalc_Attributes(int level)
{
    if (this == &WorkCell)
        return;
    if (!RecalcLogged) {
        RecalcLogged = true;
        RA2Log("unported: CellClass::RecalcAttributes overlays (OverlayTypes 0x00A35DEC), SetupLAT, "
               "tubes, tile animations, shadow casters, the Rules +0x584 cliff test, radar 0x00478F40");
    }
    if (IsoTileTypeIndex >= IsoTileTypeCount)
        IsoTileTypeIndex = ISOTILE_NONE;
    if (IsoTileTypeIndex == ISOTILE_NONE) {
        LandType = LAND_CLEAR;
        SlopeIndex = 0;
        Overlay_Land_Type();  // m5.8
        return;
    }
    IsometricTileTypeClass *type = IsoTileTypes[IsoTileTypeIndex];
    bool has = type->Has_Cell(SubTile, false);
    if (SlopeIndex != 0 && !has)
        has = type->Has_Cell(SubTile, true);
    if (!has) {
        IsoTileTypeIndex = ISOTILE_NONE;
        SubTile = 0;
        LandType = LAND_CLEAR;
        SlopeIndex = 0;
        Overlay_Land_Type();  // m5.8
        return;
    }
    SlopeIndex = (unsigned char)type->Ramp_Type(SubTile);
    LandType = type->Land_Type(SubTile);
    if (level != -1)
        Level = (signed char)level;
    int width = 0;
    int height = 0;
    type->Cell_Size(SubTile, &width, &height);
    Height = (signed char)((height - 30) / 15);
    Overlay_Land_Type();  // m5.8
}

// m5.8: the overlay part of game.exe 0x00472540 (0x00472596 and
// 0x00472AA8): a tiberium overlay makes the cell LAND_TIBERIUM (its
// type's Land= when that is not clear); on a slope above 4 the exe drops
// the overlay, the port keeps it and the tile's land type. Another
// overlay gives its Land= when it is a wall (4), 9 or NoUseTileLandType.
void CellClass::Overlay_Land_Type(void)
{
    if (OverlayTypeIndex < 0 || OverlayTypeIndex >= OverlayTypeClass::Array.Count())
        return;
    OverlayTypeClass *overlay = OverlayTypeClass::Array[OverlayTypeIndex];
    if (TiberiumClass::From_Overlay(OverlayTypeIndex) != -1) {
        if (SlopeIndex > 4)
            return;
        LandType = overlay->Land == LAND_CLEAR ? LAND_TIBERIUM : overlay->Land;
        return;
    }
    if (overlay->Land == 4 || overlay->Land == 9 || overlay->NoUseTileLandType)
        LandType = overlay->Land;
}

// game.exe 0x00479440. The light sources (LightSourceClass, the list
// 0x00A6E81C) and the ion storm lighting (0x0051FC50/0x0051FC60) are not
// ported: no light sources, no ion storm.
void CellClass::Process_Colour_Components(int *mult, int *lightsum, int *normal, int *terrain,
                                          int *object, int *red, int *green, int *blue) const
{
    if ((MapCoords.X == 0 && MapCoords.Y == 0) || (MapCoords.X == -1 && MapCoords.Y == -1)) {
        *mult = 0x10000;
        *lightsum = 0;
        *normal = 1000;
        *terrain = 1000;
        *object = 1000;
        *red = 1000;
        *green = 1000;
        *blue = 1000;
        return;
    }
    *normal = Scen.AmbientCurrent * 1000 / 100;
    *red = Scen.Red * 1000 / 100;
    *green = Scen.Green * 1000 / 100;
    *blue = Scen.Blue * 1000 / 100;
    *lightsum = 0;
    int base = *normal + *lightsum;
    *normal = base + (Scen.Level * Level - Scen.Ground);
    *object = base + ((Level + 4) * Scen.Level - Scen.Ground);
    if (*normal > 1999)
        *normal = 2000;
    *terrain = *normal;
    // 0x005383C0 (LightConvert.cpp, fastcall): the colour to 0..2000; the
    // strongest channel (red, then green, then blue on ties) becomes 1000,
    // its factor (c * 65536 * 0.001, truncated) the multiplier, the others
    // c * 65536 / factor (red: the unrounded x87 product, else the int).
    int r = *red < 0 ? 0 : *red > 1999 ? 2000 : *red;
    int g = *green < 0 ? 0 : *green > 1999 ? 2000 : *green;
    int b = *blue < 0 ? 0 : *blue > 1999 ? 2000 : *blue;
    *mult = 0x10000;
    if (r != 1000 || g != 1000 || b != 1000) {
        int m;
        if (g <= r && b <= r) {
            double x = (double)r * 65536.0 * 0.001;
            m = (int)x;
            if (m >= 0x42) {
                r = 1000;
                g = (int)((double)g * 65536.0 / x);
                b = (int)((double)b * 65536.0 / x);
            }
        } else if (r < g && b <= g) {
            m = (int)((double)g * 65536.0 * 0.001);
            if (m >= 0x42) {
                g = 1000;
                r = (int)((double)r * 65536.0 / m);
                b = (int)((double)b * 65536.0 / m);
            }
        } else {
            m = (int)((double)b * 65536.0 * 0.001);
            if (m >= 0x42) {
                b = 1000;
                r = (int)((double)r * 65536.0 / m);
                g = (int)((double)g * 65536.0 / m);
            }
        }
        if (m < 0x42) {
            *mult = 0x10000;
            r = g = b = 1000;
            *terrain = 0;
        } else {
            *mult = m;
            *terrain = m * *terrain >> 16;
        }
    }
    if (*terrain > 1999)
        *terrain = 2000;
    *red = r;
    *green = g;
    *blue = b;
    *object = *object * *mult >> 16;
    if (*object > 1999)
        *object = 2000;
    if (*normal < 0)
        *normal = 0;
    if (*terrain < 0)
        *terrain = 0;
    if (*object < 0)
        *object = 0;
}

// game.exe 0x004790F0. The exe counts the cells per light convert only in
// the front end flag 0x00A40958's state; the port always counts.
void CellClass::Init_Light_Convert(LightConvertClass *convert, int intensity, int ambient,
                                   int red, int green, int blue)
{
    (void)intensity;
    (void)ambient;
    (void)red;
    (void)green;
    (void)blue;
    int mult, lightsum, normal, terrain, object, r, g, b;
    if (convert == 0) {
        if ((MapCoords.X == 0 && MapCoords.Y == 0) || (MapCoords.X == -1 && MapCoords.Y == -1)) {
            LightConvert = Get_Light_Convert(1000, 1000, 1000);
            if (LightConvert != 0)
                LightConvert->RefCount++;
            IntensityNormal = 1000;
            IntensityTerrain = 1000;
            IntensityObject = 1000;
            TintRed = 1000;
            TintGreen = 1000;
            TintBlue = 1000;
            Intensity = 0x10000;
            Ambient = 0;
            return;
        }
        Process_Colour_Components(&mult, &lightsum, &normal, &terrain, &object, &r, &g, &b);
        if (LightConvert != 0) {
            int cr = r, cg = g, cb = b;
            Scenario_Lighting(cr, cg, cb);
            if (LightConvert->Red != cr || LightConvert->Green != cg || LightConvert->Blue != cb) {
                LightConvert->RefCount--;
                LightConvert = 0;
            }
        }
        if (LightConvert == 0) {
            LightConvert = Get_Light_Convert(r, g, b);
            if (LightConvert != 0)
                LightConvert->RefCount++;
        }
    } else {
        // The exe takes the arguments as the light here.
        mult = intensity;
        lightsum = ambient;
        normal = red;
        terrain = green;
        object = blue;
        if (LightConvert != 0)
            LightConvert->RefCount--;
        LightConvert = convert;
        convert->RefCount++;
        r = convert->Red;
        g = convert->Green;
        b = convert->Blue;
    }
    Intensity = mult;
    Ambient = (short)lightsum;
    IntensityNormal = (short)normal;
    IntensityTerrain = (short)terrain;
    IntensityObject = (short)object;
    TintRed = (short)r;
    TintGreen = (short)g;
    TintBlue = (short)b;
}

// game.exe 0x004752B0
Rect CellClass::Shape_Rect(void) const
{
    CoordStruct corner = {MapCoords.X * 256, MapCoords.Y * 256, 0};
    Point2D client;
    TacticalMap->Coords_To_Client(corner, client);
    Rect rect = Make_Rect(client.X - 30, client.Y + TacticalRect.Y - Level * 15, 60, 30);
    if (IsoTileTypeIndex == ISOTILE_NONE)
        return rect;
    if (IsoTileTypeIndex < 0 || IsoTileTypeIndex >= IsoTileTypeCount) {
        RA2Log("Invalid tile at (%d,%d)", MapCoords.X, MapCoords.Y);
        return rect;
    }
    TMPImage *image = IsoTileTypes[IsoTileTypeIndex]->Get_Image();
    if (image == 0)
        return rect;
    int last = image->Width * image->Height - 1;
    int index = SubTile < last ? SubTile : last;
    TMPCell const *cell = image->Cells[index];
    if (cell != 0 && (cell->Flags & 1) != 0) {
        int above = cell->Y - cell->ExtraY;
        if (above < 0)
            above = 0;
        rect.Y -= above;
        rect.Height = 30 + above;
    }
    return rect;
}

// game.exe 0x00475680. 0x00A35F28 counts the tiles drawn (port: not kept).
void CellClass::Draw_Tile(Point2D const &point, Rect const &clip, bool dirty)
{
    if (dirty)
        return;
    if (LightConvert == 0)
        Init_Light_Convert(0, 0x10000, 0, 1000, 1000, 1000);
    IsometricTileTypeClass *type;
    int subtile;
    int variant = 0;
    if (IsoTileTypeIndex == ISOTILE_NONE) {
        // 0x00A52F00: the theater's ClearTile.
        int clear = TheaterTileSets[TS_CLEAR_TILE];
        if (clear < 0 || clear >= IsoTileTypeCount)
            return;
        type = IsoTileTypes[clear];
        subtile = 0;
        variant = Tile_Variant(clear, type->VariantCount);
    } else {
        type = IsoTileTypes[IsoTileTypeIndex];
        subtile = SubTile;
        if (type->VariantCount >= 2) {
            // 0x0052B730: a damaged cell picks the damaged variant.
            TMPCell const *cell = type->Get_Cell(subtile);
            if (cell != 0 && (cell->Flags & 4) != 0)
                variant = (Flags >> 13) & 1;
            else
                variant = Tile_Variant(IsoTileTypeIndex, type->VariantCount);
        }
    }
    int y = point.Y - Level * 15;
    if (type->Get_Image() != 0 && LightConvert != 0) {
        type->Draw(LightConvert, subtile, TempSurface, point.X, TacticalRect.Y + y, clip, Level,
                   IntensityTerrain, true, variant);
    }
    if (SmudgeTypeIndex != -1 && SmudgeTypeIndex < SmudgeTypeClass::Array.Count()) {
        Point2D at;
        at.X = point.X + 30 - clip.X;
        at.Y = TacticalRect.Y + y - clip.Y;
        SmudgeTypeClass::Array[SmudgeTypeIndex]->Draw_It(at, clip, SmudgeData, Level * 104,
                                                         MapCoords);
    }
}

namespace {

// 0x00850C1C SHROUD.SHP and 0x00850C18 FOG.SHP (loaded on first use, flag
// 0x00850C45; MixFileClass::Retrieve) and 0x00850BF0 FOG.SHP again for
// the fog pass (flag 0x00850C46).
SHPStruct const *ShroudShape = 0;
SHPStruct const *FogShape = 0;
bool ShroudShapesLoaded = false;

// 0x0079DAD0: the alpha shapes' transparent value.
unsigned char const ALPHA_TRANSPARENT = 0xFE;

// Scen +0x000 bit 0x1000 (fog of war). The session's FogOfWar option is
// not ported; a skirmish starts without fog.
bool Fog_Of_War(void)
{
    return false;
}

void Load_Shroud_Shapes(void)
{
    if (!ShroudShapesLoaded) {
        ShroudShapesLoaded = true;
        ShroudShape = (SHPStruct const *)MixFileClass::Retrieve("SHROUD.SHP");
        FogShape = (SHPStruct const *)MixFileClass::Retrieve("FOG.SHP");
        if (ShroudShape == 0 || FogShape == 0)
            RA2Log("SHROUD.SHP or FOG.SHP not found");
    }
}

// The clipping both alpha shape writers share: the frame's rectangle at
// `point` clipped to `clip`; false when nothing is left. Out: the logic
// page rectangle, the first source pixel and the frame's row length. A
// bad frame has an empty rectangle (0x00850BC0).
bool Clip_Alpha_Frame(SHPStruct const *shape, int frame, Point2D const &point, Rect const &clip,
                      Rect &dest, unsigned char const *&source, int &pitch)
{
    if (shape == 0)
        return false;
    Rect bounds = SHP_Get_Frame_Bounds(shape, frame);
    int top = point.Y + bounds.Y;
    int bottom = top + bounds.Height;
    int left = point.X + bounds.X;
    int right = left + bounds.Width;
    if (bottom < clip.Y + 1 || clip.Y + clip.Height <= point.Y)
        return false;
    if (right < clip.X + 1 || clip.X + clip.Width <= point.X)
        return false;
    int y0 = top > clip.Y ? top : clip.Y;
    int y1 = bottom < clip.Y + clip.Height ? bottom : clip.Y + clip.Height;
    int x0 = left > clip.X ? left : clip.X;
    int x1 = right < clip.X + clip.Width ? right : clip.X + clip.Width;
    unsigned char const *data = SHP_Get_Frame_Data(shape, frame);
    if (data == 0 || y0 >= y1 || x0 >= x1)
        return false;
    source = data + bounds.Width * (y0 - top) + (x0 - left);
    pitch = bounds.Width;
    dest = Make_Rect(x0, y0, x1 - x0, y1 - y0);
    return true;
}

// game.exe 0x00474260 (inferred name Draw_Shroud_Shape): the frame's
// pixels (an uncompressed frame of SHROUD.SHP, FOG.SHP with fog of war)
// written into the alpha buffer, 0xFE transparent. The buffer's row is
// the logic page's row minus TacticalRect.Y, its column the page's column
// (the exe does not subtract TacticalRect.X, 0 with the sidebar on the
// right). The exe has a second loop without the wrap test for a block
// that ends before the buffer does; same values.
void Draw_Shroud_Shape(Point2D const &point, Rect const &clip, int frame)
{
    Load_Shroud_Shapes();
    SHPStruct const *shape = Fog_Of_War() ? FogShape : ShroudShape;
    Rect dest;
    unsigned char const *source;
    int pitch;
    if (ABuffer == 0 || !Clip_Alpha_Frame(shape, frame, point, clip, dest, source, pitch))
        return;
    for (int y = 0; y < dest.Height; y++) {
        unsigned short *to = ABuffer->Get_Buffer(dest.X, dest.Y + y - TacticalRect.Y);
        unsigned char const *from = source + y * pitch;
        // perf (Phase 5): the row in runs up to the ring buffer's end, the
        // wrap tested once per run (same values as the per-pixel wrap).
        int x = 0;
        while (x < dest.Width) {
            int run = dest.Width - x;
            int left = (int)(ABuffer->BufferEnd - to);
            if (left < run)
                run = left;
            for (int end = x + run; x < end; x++, to++) {
                unsigned char value = from[x];
                if (value != ALPHA_TRANSPARENT)
                    *to = value;
            }
            to = ABuffer->Wrap(to);
        }
    }
}

// game.exe 0x00474510 (inferred name Draw_Fog_Shape): FOG.SHP into the
// alpha buffer: a value below 0x80 replaces a full (0x7F) entry, else the
// entry becomes entry - 0x7F + value, at least 0.
void Draw_Fog_Shape(Point2D const &point, Rect const &clip, int frame)
{
    Load_Shroud_Shapes();
    Rect dest;
    unsigned char const *source;
    int pitch;
    if (ABuffer == 0 || !Clip_Alpha_Frame(FogShape, frame, point, clip, dest, source, pitch))
        return;
    for (int y = 0; y < dest.Height; y++) {
        unsigned short *to = ABuffer->Get_Buffer(dest.X, dest.Y + y - TacticalRect.Y);
        unsigned char const *from = source + y * pitch;
        for (int x = 0; x < dest.Width; x++) {
            unsigned char value = from[x];
            if (value < 0x80) {
                if (*to == 0x7F) {
                    *to = value;
                } else {
                    int sum = *to - 0x7F + value;
                    *to = (unsigned short)(sum < 1 ? 0 : sum);
                }
            }
            to = ABuffer->Wrap(to + 1);
        }
    }
}

} // namespace

// game.exe 0x00475520. The fog half reads the cells' fog flags (+0x140
// bits 0..1, not kept by the port) and runs only with fog of war (and
// PlayerPtr +0x13D clear).
void CellClass::Draw_Shroud(Point2D const &point, Rect const &clip)
{
    int frame = TacticalClass::Get_Occlusion(MapCoords, false);
    ShroudMask = (signed char)frame;
    if (frame == -2)
        frame = 15;
    else if (frame == -1)
        frame = 0;
    Draw_Shroud_Shape(point, clip, frame);
    frame = TacticalClass::Get_Occlusion(MapCoords, true);
    FogMask = (signed char)frame;
    if (Fog_Of_War()) {
        if (frame == -2)
            frame = 15;
        else if (frame == -1)
            frame = 0;
        Draw_Fog_Shape(point, clip, frame);
    }
}

namespace {

// 0x007D2B18: the bridge frame step for a bridge start (OverlayData 0 or
// 9) by the cell's position (y & 3) << 2 | (x & 3).
int const BridgeFrameStep[16] = {0, 1, 2, 3, 3, 2, 1, 0, 2, 3, 0, 1, 1, 0, 3, 2};

enum {
    OVERLAY_BRIDGE_CELL = 0x80,  // Flags bit 7: a bridge over the cell
    OVERLAY_TRACK_RAMP = 0x7E,   // the overlay drawn with the ramps' Z shapes
    OVERLAY_HIGH_BRIDGE = 0xEF,  // one more level up
    OVERLAY_SKIP_A7 = 0xA7,      // never drawn by DrawOverlay
    OVERLAY_SKIP_B2 = 0xB2
};

OverlayTypeClass *Overlay_Type(int index)
{
    if (index < 0 || index >= OverlayTypeClass::Array.Count())
        return 0;
    return OverlayTypeClass::Array[index];
}

// The frame rectangle of `frame` (the empty 0x00850BC0 for a bad frame).
Rect Frame_Rect(SHPStruct const *shape, int frame)
{
    if (frame < 0 || frame >= SHP_Get_Frame_Count(shape))
        return Make_Rect(0, 0, 0, 0);
    return SHP_Get_Frame_Bounds(shape, frame);
}

} // namespace

// game.exe 0x00475440 (with 0x005DC050, OverlayTypeClass's offset).
Point2D CellClass::Overlay_Offset(void) const
{
    int y = 0;
    OverlayTypeClass const *type = Overlay_Type(OverlayTypeIndex);
    if (type != 0) {
        if (type->Tiberium || type->Wall || type->ArrayIndex == OVERLAY_TRACK_RAMP || type->Crate)
            y = -12;
        if (type->Land == LAND_RAILROAD)
            y--;
    }
    if (OverlayTypeIndex == OVERLAY_TRACK_RAMP)
        y--;
    if (Flags & OVERLAY_BRIDGE_CELL) {
        y -= 16;
        if (OverlayData >= 9 && OverlayData <= 17)
            y -= 15;
    } else if (OverlayTypeIndex == OVERLAY_HIGH_BRIDGE) {
        y -= 15;
    }
    Point2D offset;
    offset.X = 30;
    offset.Y = y + TacticalRect.Y - Level * 15 + 15;
    return offset;
}

// The image DrawOverlay and GetContainingRect draw: a tiberium overlay's
// image by the cell's position (and ramp); 0 for rubble (the building's
// rubble, +0x40, is not ported) and a tiberium of no TiberiumClass.
SHPStruct const *CellClass::Overlay_Image(void) const
{
    OverlayTypeClass const *type = Overlay_Type(OverlayTypeIndex);
    if (type == 0)
        return 0;
    if (!type->Tiberium)
        return type->IsRubble ? 0 : type->Get_Image();
    int index = TiberiumClass::From_Overlay(OverlayTypeIndex);
    if (index < 0 || index >= TiberiumClass::Array.Count())
        return 0;
    TiberiumClass const *tiberium = TiberiumClass::Array[index];
    if (tiberium->Image == 0 || tiberium->FlatCount <= 0)
        return 0;
    int spot = MapCoords.Y * MapCoords.X;
    int image;
    if (SlopeIndex == 0) {
        image = spot % tiberium->FlatCount + tiberium->Image->ArrayIndex;
    } else {
        int per = tiberium->SlopeCount / 4;
        if (per <= 0)
            return 0;
        image = spot % per + (SlopeIndex - 1) * per + tiberium->Image->ArrayIndex
                + tiberium->FlatCount;
    }
    OverlayTypeClass const *shape = Overlay_Type(image);
    return shape != 0 ? shape->Get_Image() : 0;
}

// game.exe 0x00474EB0 (CellClass::GetContainingRect)
Rect CellClass::Overlay_Rect(void) const
{
    OverlayTypeClass const *type = Overlay_Type(OverlayTypeIndex);
    SHPStruct const *image = type != 0 ? Overlay_Image() : 0;
    if (image == 0)
        return Make_Rect(0, 0, 0, 0);
    CoordStruct corner = {MapCoords.X * 256, MapCoords.Y * 256, 0};
    Point2D client;
    TacticalMap->Coords_To_Client(corner, client);
    Point2D offset = Overlay_Offset();
    int frame = type->Crate ? 0 : OverlayData;
    Rect bounds = Frame_Rect(image, frame);
    return Make_Rect(client.X + offset.X - 30 - SHP_Get_Width(image) / 2 + bounds.X,
                     client.Y + offset.Y - SHP_Get_Height(image) / 2 + bounds.Y, bounds.Width,
                     bounds.Height);
}

// game.exe 0x00475100 (the overlay's shadow frame: the second half of the
// overlay type's own image)
Rect CellClass::Overlay_Shadow_Rect(void) const
{
    OverlayTypeClass const *type = Overlay_Type(OverlayTypeIndex);
    SHPStruct const *image = type != 0 ? type->Get_Image() : 0;
    if (image == 0)
        return Make_Rect(0, 0, 0, 0);
    int data = type->Crate ? 0 : OverlayData;
    int frame = SHP_Get_Frame_Count(image) / 2 + data;
    CoordStruct corner = {MapCoords.X * 256, MapCoords.Y * 256, 0};
    Point2D client;
    TacticalMap->Coords_To_Client(corner, client);
    Point2D offset = Overlay_Offset();
    int x = client.X + offset.X - 30;
    int y = client.Y + offset.Y;
    if ((Flags & OVERLAY_BRIDGE_CELL) && OverlayData > 8 && OverlayData < 18) {
        x -= 15;
        y += 7;
    }
    Rect bounds = Frame_Rect(image, frame);
    return Make_Rect(x - SHP_Get_Width(image) / 2 + bounds.X,
                     y - SHP_Get_Height(image) / 2 + bounds.Y, bounds.Width, bounds.Height);
}

// game.exe 0x004749C0. The exe skips a bridge already drawn in this frame
// for the same clip (+0x64..+0x74, +0x118); the port draws it again (the
// Z test keeps the first). The Z shapes of ramps (0x00A52EAC) are not
// passed: CC_Draw_Shape's Z shape is not ported.
void CellClass::Draw_Overlay(Point2D const &point, Rect const &clip)
{
    if (OverlayTypeIndex == OVERLAY_SKIP_A7 || OverlayTypeIndex == OVERLAY_SKIP_B2)
        return;
    OverlayTypeClass const *type = Overlay_Type(OverlayTypeIndex);
    if (type == 0)
        return;
    Point2D offset = Overlay_Offset();
    int levels = Level + ((Flags & OVERLAY_BRIDGE_CELL) ? 4 : 0);
    Point2D at;
    at.X = point.X + offset.X - clip.X;
    at.Y = point.Y + offset.Y - clip.Y;
    if (LightConvert == 0)
        Init_Light_Convert(0, 0x10000, 0, 1000, 1000, 1000);
    unsigned const flags = SHAPE_ZREADWRITE | SHAPE_ALPHA | SHAPE_0x400 | SHAPE_CENTER;
    int zadjust = -levels * 15 - 2;
    SHPStruct const *image = type->Get_Image();
    if (Flags & OVERLAY_BRIDGE_CELL) {
        int frame = OverlayData;
        if (frame == 0 || frame == 9)
            frame += BridgeFrameStep[(MapCoords.Y & 3) << 2 | (MapCoords.X & 3)];
        CC_Draw_Shape(TempSurface, LightConvert, image, frame, at, clip, flags, 0, zadjust, 0,
                      IntensityObject, 0, 0, 0, 0);
        return;
    }
    int frame = OverlayData;
    int zgradient = 0;
    int brightness = IntensityTerrain;
    if (type->Tiberium) {
        image = Overlay_Image();
        if (image == 0)
            return;
        brightness = 1000;
    } else if (type->Wall) {
        zgradient = 2;
        brightness = IntensityNormal;
    } else if (type->ArrayIndex != OVERLAY_TRACK_RAMP) {
        int flat = type->DrawFlat ? 0 : -15;
        if (type->IsARock)
            flat = 0;
        zadjust += flat;
        zgradient = type->DrawFlat ? 0 : 2;
        if (type->Crate)
            frame = 0;
        else if (type->IsRubble)
            return;  // the building's rubble (+0x40) is not ported
    }
    CC_Draw_Shape(TempSurface, LightConvert, image, frame, at, clip, flags, 0, zadjust, zgradient,
                  brightness, 0, 0, 0, 0);
}

// game.exe 0x00474830
void CellClass::Draw_Overlay_Shadow(Point2D const &point, Rect const &clip)
{
    OverlayTypeClass const *type = Overlay_Type(OverlayTypeIndex);
    if (type == 0)
        return;
    SHPStruct const *image = type->Get_Image();
    Point2D offset = Overlay_Offset();
    Point2D at;
    at.X = point.X + offset.X - clip.X;
    at.Y = point.Y + offset.Y - clip.Y;
    if ((Flags & OVERLAY_BRIDGE_CELL) && OverlayData > 8 && OverlayData < 18) {
        at.X -= 15;
        at.Y += 7;
    }
    if (LightConvert == 0)
        Init_Light_Convert(0, 0x10000, 0, 1000, 1000, 1000);
    int data = OverlayData;
    if (type->Crate)
        data = 0;
    else if (type->IsRubble)
        return;  // the building's rubble (+0x40) is not ported
    if (image == 0)
        return;
    int frame = SHP_Get_Frame_Count(image) / 2 + data;
    CC_Draw_Shape(TempSurface, LightConvert, image, frame, at, clip,
                  SHAPE_ZREADWRITE | SHAPE_0x400 | SHAPE_CENTER | SHAPE_DARKEN, 0,
                  -Level * 15 - 2, 0, 1000, 0, 0, 0, 0);
}

// ---------------------------------------------------------------------
// m5.4: Tiberium growth and spread, the cell side (the heaps are in
// Tiberium.cpp). The exe compares the percentages against 1e-5
// (0x0079C520).

namespace {

double const TIBERIUM_MIN_PERCENTAGE = 1e-5;

// 0x00851A70: the eight neighbour cells, north (-Y) first, clockwise.
short const AdjacentX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
short const AdjacentY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

} // namespace

// game.exe 0x00476AC0
CellClass *CellClass::Adjacent_Cell(int dir)
{
    if ((unsigned)dir >= 8)
        return this;
    CellStruct cell;
    cell.X = (short)(MapCoords.X + AdjacentX[dir]);
    cell.Y = (short)(MapCoords.Y + AdjacentY[dir]);
    return Map[cell];
}

// game.exe 0x0047A220
int CellClass::Tiberium_Type(void) const
{
    return TiberiumClass::From_Overlay(OverlayTypeIndex);
}

// game.exe 0x004788E0
bool CellClass::Can_Tiberium_Grow(void) const
{
    if (!Scen.TiberiumGrowthEnabled)
        return false;
    int type = Tiberium_Type();
    if (type == -1)
        return false;
    TiberiumClass const *tiberium = TiberiumClass::Array[type];
    if (SlopeIndex != 0)
        return false;
    if ((int)OverlayData >= tiberium->ImageCount - 1)
        return false;
    return !(tiberium->GrowthPercentage < TIBERIUM_MIN_PERCENTAGE);
}

// game.exe 0x00478950. The stage is compared with half the tiberium's
// list index, not with its stage count (as in the exe).
bool CellClass::Can_Tiberium_Spread(void) const
{
    if ((Scen.Special & SPECIAL_TSPREAD) == 0)
        return false;
    int type = Tiberium_Type();
    if (type == -1)
        return false;
    if ((int)OverlayData <= type / 2)
        return false;
    if (SlopeIndex != 0)
        return false;
    if (TiberiumClass::Array[type]->SpreadPercentage < TIBERIUM_MIN_PERCENTAGE)
        return false;
    return OccupierPtr == 0;
}

// game.exe 0x004789D0
bool CellClass::Grow_Tiberium(void)
{
    if (!Can_Tiberium_Grow())
        return false;
    return Place_Tiberium(Tiberium_Type(), 1);
}

// game.exe 0x00478A40
bool CellClass::Spread_Tiberium(bool force)
{
    if (!force && !Can_Tiberium_Spread())
        return false;
    int type = Tiberium_Type();
    if (type == -1) {
        if (!force)
            return false;
        type = 0;
    }
    TiberiumClass const *tiberium = TiberiumClass::Array[type];
    int first = Scen.Random.Random_Ranged(0, 7);
    for (int i = 0; i < 8; i++) {
        CellClass *cell = Adjacent_Cell((i + first) & 7);
        if (cell != 0 && cell->Can_Tiberium_Be_Placed(tiberium))
            return cell->Place_Tiberium(type, 3);
    }
    return false;
}

// game.exe 0x00478BA0. 0x00A40958 (FrontEndMenus, the exe's in-game flag
// as far as these checks go) gates the occupier tests.
bool CellClass::Can_Tiberium_Be_Placed(TiberiumClass const *tiberium)
{
    (void)tiberium;
    if (!Map.Is_Within_Usable_Area(MapCoords, true))
        return false;
    if ((Flags & 0x500) != 0)
        return false;
    if (FrontEndMenus) {
        // The first building here: a living one blocks unless its type
        // is Invisible or InvisibleInGame.
        ObjectClass *object = OccupierPtr;
        while (object != 0 && object->What_Am_I() != RTTI_BUILDING)
            object = object->Next;
        if (object != 0 && object->Strength > 0) {
            BuildingTypeClass const *type = static_cast<BuildingClass *>(object)->Type;
            if (!type->Invisible && !type->InvisibleInGame)
                return false;
        }
        // The first terrain object here: an ore mine blocks.
        object = OccupierPtr;
        while (object != 0 && object->What_Am_I() != RTTI_TERRAIN)
            object = object->Next;
        if (object != 0 && static_cast<TerrainClass *>(object)->Type->SpawnsTiberium)
            return false;
    }
    if (LandType < 0 || LandType >= RulesClass::LAND_TYPES || !Rule.LandBuildable[LandType])
        return false;
    if (OverlayTypeIndex != -1)
        return false;
    if (SlopeIndex != 0)
        return false;
    if (IsoTileTypeIndex >= 0 && IsoTileTypeIndex < IsoTileTypeCount
        && !IsoTileTypes[IsoTileTypeIndex]->AllowTiberium) {
        return false;
    }
    return true;
}

// game.exe 0x0047C3A0. The new overlay is the exe's OverlayClass
// (0x005DA7D0) unlimboed here: its Mark sets the overlay with stage 0 and
// recalculates the cell. The dirty rectangles (0x006A3020) and the radar
// (0x00631570) are left to the port's full redraw.
bool CellClass::Place_Tiberium(int tiberium, int amount)
{
    TiberiumClass *type = TiberiumClass::Array[tiberium];
    if (amount >= type->ImageCount)
        return false;
    if (Can_Tiberium_Be_Placed(type)) {
        int image;
        if (SlopeIndex != 0)
            image = type->Image->ArrayIndex + SlopeIndex * 2 + type->FlatCount
                + Scen.Random.Random_Ranged(0, 1) - 2;
        else
            image = type->Image->ArrayIndex + Scen.Random.Random_Ranged(0, 11);
        OverlayTypeIndex = image;
        OverlayData = 0;
        Recalc_Attributes(-1);
        type->Register_Growth(MapCoords);
        OverlayData = (unsigned char)amount;
        return true;
    }
    if (!Scen.TiberiumGrowthEnabled)
        return false;
    int current = Tiberium_Type();
    if (current == -1 || SlopeIndex != 0)
        return false;
    TiberiumClass const *have = TiberiumClass::Array[current];
    if ((int)OverlayData >= have->ImageCount - 1 || have->GrowthPercentage < TIBERIUM_MIN_PERCENTAGE)
        return false;
    if (current != tiberium)
        return false;
    int stage = (unsigned char)(OverlayData + amount);
    if (stage >= type->ImageCount - 1)
        stage = type->ImageCount - 1;
    OverlayData = (unsigned char)stage;
    type->Register_Spread(MapCoords);
    return true;
}
// ---- end m5.4 ----

// m5.2: the cell's centre on its floor (the target point of a move to the
// cell, NavCom->vtable +0x4C in FootClass::Assign_Destination).
CoordStruct CellClass::Center_Coord(void) const
{
    CoordStruct c;
    c.X = MapCoords.X * 256 + 128;
    c.Y = MapCoords.Y * 256 + 128;
    c.Z = Floor_Height(c.X, c.Y);
    return c;
}

// ---- m5.7-jumpjet ----
// game.exe 0x0047CF30
bool CellClass::Set_Jumpjet(TechnoClass *techno)
{
    if (techno == 0) {
        Jumpjet = 0;
        return true;
    }
    if (Jumpjet != 0 && Jumpjet != techno)
        return false;
    Jumpjet = techno;
    return true;
}

// game.exe 0x0047A290
int CellClass::Height_With_Objects(void) const
{
    int height = Floor_Height(0x80, 0x80);
    if (FrontEndMenus) {
        for (ObjectClass *o = OccupierPtr; o != 0; o = o->Next) {
            if (o->What_Am_I() == RTTI_BUILDING) {
                // The type's vtable +0x7C (the dimensions; Z = Height * 104).
                BuildingTypeClass const *type = static_cast<BuildingClass *>(o)->Type;
                return height + (type != 0 ? type->Height * CELL_HEIGHT : 0);
            }
        }
    }
    // 0x00471660 (FindTechnoNearestTo, not on the bridge, nothing
    // excluded): any techno in the cell.
    for (ObjectClass *o = OccupierPtr; o != 0; o = o->Next) {
        if (o->Is_Techno())
            return height + 0x55;
    }
    return height;
}

// game.exe 0x00476460
bool CellClass::Is_Spot_Free(int spot, bool alt) const
{
    if (spot == 0 || spot == 1)
        return false;
    unsigned flags = alt ? AltOccupationFlags : OccupationFlags;
    return (flags & 0xFF & (1u << spot)) == 0;
}
// ---- end ----

// ---------------------------------------------------------------------
// m5.8 economy: harvesting a cell (docs/findings.md "Economy ... (m5.8)").

// game.exe 0x00475DB0 (the dirty rectangle of the cell is not kept: the
// port redraws the view every frame; the radar cell update 0x00631570 is
// the radar's)
int CellClass::Reduce_Tiberium(int amount)
{
    int index = Tiberium_Type();
    if (amount < 1 || index == -1 || index >= TiberiumClass::Array.Count())
        return 0;
    TiberiumClass *tiberium = TiberiumClass::Array[index];
    // At stage 11 the exe asks the growth heap to take the cell back; its
    // Register_Growth refuses stage 11 (0x006EA8A1), so this does nothing.
    if (OverlayData == 11)
        tiberium->Register_Growth(MapCoords);
    int stage = OverlayData;
    if (stage + 1 > amount) {
        OverlayData = (unsigned char)(OverlayData - amount);
        return amount;
    }
    OverlayTypeIndex = -1;
    OverlayData = 0;
    Recalc_Attributes(-1);
    TiberiumClass::Clear_Spread_Flags(MapCoords);
    for (int dir = 0; dir < 8; dir++) {
        CellStruct n = Make_Cell(MapCoords.X + AdjacentX[dir], MapCoords.Y + AdjacentY[dir]);
        if (Map.Coordinates_Legal(n) && !tiberium->Spread_Flag(n))
            tiberium->Register_Spread(n);
    }
    return stage;
}

// game.exe 0x00475FE0 (skirmish AI pass). Below the overlay's Strength=
// (and outside the scenario's init) a hit damages the wall with the chance
// damage / Strength (Scen.Random_Ranged(0, Strength) < damage); each hit
// steps the damage stage (OverlayData's high nibble; the low one is the
// wall's connection frame). At the next-to-last stage of a wall with more
// than two stages its undamaged neighbours (N, E, S, W) of the same type
// take 200. The wall goes at the last stage, at the next-to-last when it
// connects to nothing, or at once with -1: the overlay is cleared, the
// cell recalculated and every pointer to it announced as gone. Not ported
// (the port redraws the view every frame; the rest is named in the
// findings): the dirty rectangles (0x006A3020), the cell's +0x50, the
// radar (0x00631570), the neighbours' wall frames (0x00475960) and
// the neighbours' +0x122 count (the port does not count walls there).
bool CellClass::Damage_Wall(int damage)
{
    if (OverlayTypeIndex == -1)
        return false;
    OverlayTypeClass *type = Overlay_Type(OverlayTypeIndex);
    if (type == 0 || !type->Wall)
        return false;
    // 0x00A40774 (scenario init, taken as 0 as in Bullet.cpp).
    if (damage != -1 && damage < type->OverlayStrength) {
        if (!(Scen.Random.Random_Ranged(0, type->OverlayStrength) < damage))
            return false;
    }
    OverlayData = (unsigned char)(OverlayData + 0x10);
    int levels = type->DamageLevels;
    if ((OverlayData >> 4) == levels - 1 && levels > 2) {
        for (int dir = 0; dir < 8; dir += 2) {
            CellClass *n = Adjacent_Cell(dir);
            if (n == 0 || n->OverlayTypeIndex == -1)
                continue;
            OverlayTypeClass const *ntype = Overlay_Type(n->OverlayTypeIndex);
            if (ntype != 0 && ntype->Wall && n->OverlayTypeIndex == OverlayTypeIndex && n->OverlayData < 0x10)
                n->Damage_Wall(200);
        }
    }
    if (damage != -1) {
        int stage = OverlayData >> 4;
        if (stage < levels) {
            if (stage != levels - 1 || (OverlayData & 0x0F) != 0)
                return false;
        }
    }
    OverlayTypeIndex = -1;
    OverlayData = 0;
    Recalc_Attributes(-1);
    // Phase 7 m7.4 (ALL05): the exe updates the zones here (ResetZones
    // 0x0054FB20, RecalculateSubZones 0x00566340); the port rebuilds them
    // all (Map_Init_Zones), so a breach in a wall opens the way (the
    // prison fence's Grizzly).
    Map_Init_Zones();
    Detach_All(this, true);
    return true;
}

// game.exe 0x0047A230
int CellClass::Tiberium_Value(void) const
{
    int index = Tiberium_Type();
    if (index == -1 || index >= TiberiumClass::Array.Count())
        return 0;
    return TiberiumClass::Array[index]->Value * (OverlayData + 1);
}
