// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// CellClass of game.exe 1.006 (Cell.cpp), the parts the map load needs:
// the constructor, the tile variant pattern and the tile half of
// RecalcAttributes.

#include "Cell.h"

#include "Object.h"

#include "IsometricTileType.h"
#include "Map.h"
#include "Mouse.h"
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
            // The exe draws from Randomizer::Random() (the scenario's
            // generator, not ported yet); RA2Rand stands in. The pattern
            // only picks tile variants for the display.
            value = RA2Rand() & 7;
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
    // +0x140 &= 0xFF800000 in the exe; the port's flags have no upper bits.
    Flags = 0;
    OccupierPtr = 0;
    AltOccupierPtr = 0;
    ShroudMask = -1;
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
