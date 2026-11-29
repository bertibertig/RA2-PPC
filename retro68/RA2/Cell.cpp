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
#include "Tactical.h"
#include "Type.h"
#include "ra2_platform.h"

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
    AltOccupierPtr = 0;
    ShroudMask = -2;
    FogMask = -2;
    NeedsRedraw = false;
    OccupationFlags = 0;
    AltOccupationFlags = 0;
    SightFlags = 0;
}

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

// game.exe 0x004706C0
int CellClass::Floor_Height(int x, int y) const
{
    static bool logged = false;
    if (SlopeIndex != 0 && !logged) {
        logged = true;
        RA2Log("unported: the ramp planes of CellClass::GetFloorHeight 0x004706C0 (ramps give their base level)");
    }
    return Level * CELL_HEIGHT;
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
        LandType = LAND_CLEAR;  // the overlay's land type when there is one (not ported)
        SlopeIndex = 0;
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
        for (int x = 0; x < dest.Width; x++) {
            unsigned char value = from[x];
            if (value != ALPHA_TRANSPARENT)
                *to = value;
            to = ABuffer->Wrap(to + 1);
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
