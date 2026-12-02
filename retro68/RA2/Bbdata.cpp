// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BulletTypeClass of game.exe 1.006 (Bbdata.cpp; see Type.h). Partial:
// the flight flags, the references and the image; CourseLockDuration and
// the elevation/cliff flags follow with combat.

#include "Type.h"

#include "Ccini.h"
#include "Externs.h"
#include "Persist.h"  // Phase 7

TypeList<BulletTypeClass *> BulletTypeClass::Array;  // 0x00A35CF4

// game.exe 0x004644E0
BulletTypeClass::BulletTypeClass(char const *name) :
    ObjectTypeClass(name),
    ROT(0),
    Arm(0),
    Acceleration(3),
    Elasticity(0.75),
    Arcing(false),
    Floater(false),
    High(false),
    Shadow(true),
    Inviso(false),
    Proximity(false),
    Ranged(false),
    Inaccurate(false),
    FlakScatter(false),
    AA(false),
    AG(true),
    Degenerates(false),
    Bouncy(false),
    Airburst(false),
    Cluster(1),
    Scalable(false),
    Vertical(false),
    FirersPalette(false),
    Rotates(false),
    Flat(false),
    AirburstWeapon(0),
    ShrapnelWeapon(0),
    ShrapnelCount(0),
    DetonationAltitude(0),
    Trailer(0),
    SpawnDelay(3),
    AnimLow(0),
    AnimHigh(0),
    AnimRate(0),
    AnimPalette(false)
{
    Color[0] = Color[1] = Color[2] = 0;
    IsLogic = true;
    RadarInvisible = true;
    Insignificant = true;
    Immune = true;
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x004651A0
BulletTypeClass::~BulletTypeClass(void)
{
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
BulletTypeClass::BulletTypeClass(NoInitClass const &x) :
    ObjectTypeClass(x)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(BulletTypeClass, RTTI_BULLETTYPE, BulletTypeClass::Array);
// (Load 0x00464FB0 / Save 0x00465040: nothing after the image.)
// ---- end Phase 7 ----

// game.exe 0x00464800 (partial; see the file comment)
bool BulletTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;

    Arm = ini.Get_Int(ID, "Arm", Arm);
    ROT = ini.Get_Int(ID, "ROT", ROT);
    Elasticity = ini.Get_Double(ID, "Elasticity", Elasticity);
    Acceleration = ini.Get_Int(ID, "Acceleration", Acceleration);
    ini.Get_RGB(ID, "Color", Color, Color);
    Arcing = ini.Get_Bool(ID, "Arcing", Arcing);
    Floater = ini.Get_Bool(ID, "Floater", Floater);
    High = ini.Get_Bool(ID, "VeryHigh", High);
    Shadow = ini.Get_Bool(ID, "Shadow", Shadow);
    Inviso = ini.Get_Bool(ID, "Inviso", Inviso);
    Proximity = ini.Get_Bool(ID, "Proximity", Proximity);
    Ranged = ini.Get_Bool(ID, "Ranged", Ranged);
    Inaccurate = ini.Get_Bool(ID, "Inaccurate", Inaccurate);
    FlakScatter = ini.Get_Bool(ID, "FlakScatter", FlakScatter);
    AA = ini.Get_Bool(ID, "AA", AA);
    AG = ini.Get_Bool(ID, "AG", AG);
    Degenerates = ini.Get_Bool(ID, "Degenerates", Degenerates);
    Bouncy = ini.Get_Bool(ID, "Bouncy", Bouncy);
    Airburst = ini.Get_Bool(ID, "Airburst", Airburst);
    Cluster = ini.Get_Int(ID, "Cluster", Cluster);
    Scalable = ini.Get_Bool(ID, "Scalable", Scalable);
    // 0x00464B..: an Image= in the rules section redirects the art.
    char buffer[0x80];
    if (ini.Get_String(ID, "Image", "", ImageFile, sizeof(ImageFile)) > 0) {
        CCINIClass &art = *ArtINI;
        if (art.Get_String(ImageFile, "Trailer", "", buffer, sizeof(buffer)) != 0)
            Trailer = AnimTypeClass::Find_Or_Make(buffer);
        SpawnDelay = art.Get_Int(ImageFile, "SpawnDelay", SpawnDelay);
        Rotates = art.Get_Bool(ImageFile, "Rotates", Rotates);
        Flat = art.Get_Bool(ImageFile, "Flat", Flat);
    }
    if (ini.Get_String(ID, "AirburstWeapon", "", buffer, sizeof(buffer)) != 0)
        AirburstWeapon = WeaponTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "ShrapnelWeapon", "", buffer, sizeof(buffer)) != 0)
        ShrapnelWeapon = WeaponTypeClass::Find_Or_Make(buffer);
    ShrapnelCount = ini.Get_Int(ID, "ShrapnelCount", ShrapnelCount);
    DetonationAltitude = ini.Get_Int(ID, "DetonationAltitude", DetonationAltitude);
    Vertical = ini.Get_Bool(ID, "Vertical", Vertical);
    FirersPalette = ini.Get_Bool(ID, "FirersPalette", FirersPalette);
    CCINIClass &art = *ArtINI;
    AnimLow = (unsigned char)art.Get_Int(ImageFile, "AnimLow", AnimLow);
    AnimHigh = (unsigned char)art.Get_Int(ImageFile, "AnimHigh", AnimHigh);
    AnimRate = (unsigned char)art.Get_Int(ImageFile, "AnimRate", AnimRate);
    AnimPalette = art.Get_Bool(ImageFile, "AnimPalette", AnimPalette);
    if (!Inviso)
        Load_Image();
    if (Voxel)
        Load_Voxel();
    return true;
}
