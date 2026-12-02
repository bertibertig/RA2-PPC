// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TerrainTypeClass of game.exe 1.006 (Tdata.cpp; see Type.h).

#include "Type.h"

#include "Ccini.h"
#include "Externs.h"
#include "Rules.h"
#include "Shape.h"
#include "Persist.h"  // Phase 7

TypeList<TerrainTypeClass *> TerrainTypeClass::Array;  // 0x00A40324

// game.exe 0x006E5260
TerrainTypeClass::TerrainTypeClass(char const *name) :
    ObjectTypeClass(name),
    Foundation(0),
    AnimationRate(0),
    AnimationProbability(0.0f),
    TemperateOccupationBits(7),
    SnowOccupationBits(7),
    WaterBound(false),
    SpawnsTiberium(false),
    IsFlammable(false),
    IsAnimated(false),
    IsVeinhole(false)
{
    RadarColor[0] = RadarColor[1] = RadarColor[2] = 0;
    IsLogic = true;
    RadarInvisible = true;
    Insignificant = true;
    Strength = -1;
    Armor = 6;  // wood
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x006E5AE0
TerrainTypeClass::~TerrainTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
TerrainTypeClass::TerrainTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(TerrainTypeClass, RTTI_TERRAINTYPE, TerrainTypeClass::Array);
// (Load 0x006E5950 / Save 0x006E59C0: nothing after the image.)
// ---- end Phase 7 ----

// game.exe 0x006E5630 (all of it)
bool TerrainTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;

    // No Strength= gives the rules' tree strength (RulesClass +0xE1C).
    if (Strength == -1)
        Strength = Rule.TreeStrength;
    IsVeinhole = ini.Get_Bool(ID, "IsVeinhole", IsVeinhole);
    if (IsVeinhole) {
        IsLogic = false;
        LegalTarget = true;
    }
    WaterBound = ini.Get_Bool(ID, "WaterBound", WaterBound);
    SpawnsTiberium = ini.Get_Bool(ID, "SpawnsTiberium", SpawnsTiberium);
    IsFlammable = ini.Get_Bool(ID, "IsFlammable", IsFlammable);
    Foundation = ArtINI->Get_Foundation(ImageFile, "Foundation", Foundation);
    if (!Theater)
        Image = Retrieve_Shape(ImageFile);
    // The radar colour: frame 0's colour (frame header bytes +0x0C..+0x0E).
    SHPStruct const *shape = Get_Image();
    if (shape != 0) {
        unsigned char const *header = SHP_Frame_Header(shape, 0);
        if (header != 0) {
            RadarColor[0] = header[0x0C];
            RadarColor[1] = header[0x0D];
            RadarColor[2] = header[0x0E];
        } else {
            RadarColor[0] = RadarColor[1] = RadarColor[2] = 0;
        }
    }
    IsAnimated = ini.Get_Bool(ID, "IsAnimated", IsAnimated);
    AnimationRate = ini.Get_Int(ID, "AnimationRate", AnimationRate);
    AnimationProbability = (float)ini.Get_Double(ID, "AnimationProbability", AnimationProbability);
    TemperateOccupationBits = ini.Get_Int(ID, "TemperateOccupationBits", TemperateOccupationBits);
    SnowOccupationBits = ini.Get_Int(ID, "SnowOccupationBits", SnowOccupationBits);
    return true;
}

// game.exe 0x006E5460: Theater=yes terrain from ID.TEM etc. on a theater
// change or the first scenario.
void TerrainTypeClass::Init(TheaterType theater)
{
    if (theater == THEATER_NONE || (!ScenarioInit && theater == LastTheater))
        return;
    for (int i = 0; i < Array.Count(); i++) {
        TerrainTypeClass *type = Array[i];
        if (!type->Theater)
            continue;
        if (type->ImageAllocated && type->Image != 0)
            delete[] (char *)type->Image;
        type->ImageAllocated = false;
        type->Image = Retrieve_Shape(type->ID, Theaters[theater].Suffix);
    }
}
