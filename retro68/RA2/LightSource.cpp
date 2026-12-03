// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LightSourceClass of game.exe 1.006 (see LightSource.h): the save-game
// carrier of Phase 7.

#include "LightSource.h"

#include "Persist.h"

TypeList<LightSourceClass *> LightSourceClass::Array;

LightSourceClass::LightSourceClass(NoInitClass const &x) :
    AbstractClass(x),
    Intensity(0),
    DetailLevel(0),
    Visibility(0),
    IsActive(false)
{
    Tint[0] = Tint[1] = Tint[2] = 0;
    Location.X = Location.Y = Location.Z = 0;
}

LightSourceClass::~LightSourceClass(void)
{
    Array.Remove(this);
}

// The image (0x4C bytes) after the AbstractClass part, as YRpp names the
// fields (facts only). Verified on the 18/36 lights of ALL01T/SOV01T:
// intensities 10, 200 and -149 (the negative ones darken), tints 10..750,
// detail level 2, locations at cell centres (+0x80) inside the map,
// visibilities 3500, 4000 and 5000, +0x48 set.
void LightSourceClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.I32(0x24, Intensity);
    for (int i = 0; i < 3; i++)
        image.I32(0x28 + 4 * i, Tint[i]);
    image.I32(0x34, DetailLevel);
    image.Coord(0x38, Location);
    image.I32(0x44, Visibility);
    image.Bool(0x48, IsActive);
}

void LightSourceClass::Clear_All(void)
{
    while (Array.Count() > 0)
        delete Array[Array.Count() - 1];
}

PERSIST_FACTORY(LightSourceClass, RTTI_LIGHTSOURCE);
