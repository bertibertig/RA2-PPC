// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ObjectTypeClass of game.exe 1.006 (Object.cpp; see Type.h) and the INI
// helpers the type readers share. The object instances (ObjectClass)
// follow with the game logic.

#include "Type.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Ccfile.h"
#include "Externs.h"
#include "Mixfile.h"
#include "Shape.h"
#include "Vocclass.h"
#include "ra2_platform.h"

namespace {

void Copy_Name(char *dest, char const *source, int size)
{
    strncpy(dest, source, (size_t)(size - 1));
    dest[size - 1] = 0;
}

int Shape_Dimension(SHPStruct const *shape)
{
    int width = SHP_Get_Width(shape);
    int height = SHP_Get_Height(shape);
    int size = height < width ? width : height;
    return size < 9 ? 8 : size;
}

} // namespace

// The exe's ReadString-into-0x80 + VocClass::Find_Index pattern: the
// default stays when the entry is missing, empty or names no sound.
int Read_Sound(CCINIClass &ini, char const *section, char const *entry, int defvalue)
{
    char buffer[0x80];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return defvalue;
    int index = VocClass::Find_Index(buffer);
    return index == -1 ? defvalue : index;
}

// _makepath(0, 0, name, extension) + MixFileClass::Retrieve (0x005956C0).
SHPStruct const *Retrieve_Shape(char const *name, char const *extension)
{
    char file[0x104];
    if (extension[0] == '.')
        extension++;
    snprintf(file, sizeof(file), "%s.%s", name, extension);
    return (SHPStruct const *)MixFileClass::Retrieve(file);
}

// game.exe 0x005D7BD0
void Theater_Name(char *name, TheaterType theater)
{
    if (theater == THEATER_NONE)
        return;
    char first = name[0];
    char second = name[1];
    if (first >= 'A' && first <= 'Z')
        first += ' ';
    if (second >= 'A' && second <= 'Z')
        second += ' ';
    if ((first == 'g' || first == 'n' || first == 'c') && (second == 'a' || second == 't'))
        name[1] = Theaters[theater].Letter;
}

// The comma lists of the techno and anim readers (0x00782EC2 is strtok):
// a new list only when the entry has text.
template<class T>
void Read_Type_List(CCINIClass &ini, char const *section, char const *entry, TypeList<T *> &list)
{
    char buffer[0x200];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return;
    list.Clear();
    for (char *name = strtok(buffer, ","); name != 0; name = strtok(0, ",")) {
        T *type = T::Find_Or_Make(name);
        if (type != 0)
            list.Add(type);
    }
}

template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<BuildingTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<AnimTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<VoxelAnimTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<ParticleSystemTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<WeaponTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<UnitTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<InfantryTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<AircraftTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<SmudgeTypeClass *> &);
template void Read_Type_List(CCINIClass &, char const *, char const *, TypeList<TerrainTypeClass *> &);

// game.exe 0x005D57F0
ObjectTypeClass::ObjectTypeClass(char const *name) :
    AbstractTypeClass(name),
    Armor(0),
    Strength(0),
    Image(0),
    ImageAllocated(false),
    AlphaImage(0),
    NoSpawnAlt(false),
    MaxDimension(0),
    CrushSound(-1),
    AmbientSound(-1),
    AlternateArcticArt(false),
    ArcticArtInUse(false),
    Theater(false),
    Crushable(false),
    Bombable(true),
    RadarInvisible(false),
    Selectable(true),
    LegalTarget(true),
    Insignificant(false),
    Immune(false),
    IsLogic(false),
    AllowCellContent(true),
    Voxel(false),
    NewTheater(false),
    HasRadialIndicator(false),
    IgnoresFirestorm(false),
    UseLineTrail(false),
    LineTrailColorDecrement(0x10)
{
    RadialColor[0] = RadialColor[1] = RadialColor[2] = 0;
    LineTrailColor[0] = LineTrailColor[1] = LineTrailColor[2] = 0x80;
    memset(&MainVoxel, 0, sizeof(MainVoxel));
    memset(&TurretVoxel, 0, sizeof(TurretVoxel));
    memset(&BarrelVoxel, 0, sizeof(BarrelVoxel));
    memset(ChargerTurrets, 0, sizeof(ChargerTurrets));
    memset(ChargerBarrels, 0, sizeof(ChargerBarrels));
    Copy_Name(ImageFile, ID, sizeof(ImageFile));
    AlphaImageFile[0] = 0;
}

ObjectTypeClass::~ObjectTypeClass(void)
{
    Free_Voxels();
    if (ImageAllocated && Image != 0)
        delete[] (char *)Image;
    Image = 0;
}

void ObjectTypeClass::Free_Voxels(void)
{
    Voxel_Free(MainVoxel);
    Voxel_Free(TurretVoxel);
    Voxel_Free(BarrelVoxel);
    for (int i = 0; i < 15; i++) {
        Voxel_Free(ChargerTurrets[i]);
        Voxel_Free(ChargerBarrels[i]);
    }
}

// game.exe 0x005D7810. The type's own section of `ini` (the rules), then
// the ImageFile section of ART.INI. Voxel types load nothing here (the
// techno reader does, Load_Voxel); the rest get their shape.
bool ObjectTypeClass::Read_INI(CCINIClass &ini)
{
    if (!AbstractTypeClass::Read_INI(ini))
        return false;

    char buffer[0x80];
    Copy_Name(buffer, ImageFile, sizeof(ImageFile));
    ini.Get_String(ID, "Image", buffer, ImageFile, sizeof(ImageFile));
    Copy_Name(buffer, AlphaImageFile, sizeof(AlphaImageFile));
    ini.Get_String(ID, "AlphaImage", buffer, AlphaImageFile, sizeof(AlphaImageFile));
    CrushSound = Read_Sound(ini, ID, "CrushSound", CrushSound);
    AmbientSound = Read_Sound(ini, ID, "AmbientSound", AmbientSound);
    Crushable = ini.Get_Bool(ID, "Crushable", Crushable);
    Bombable = ini.Get_Bool(ID, "Bombable", Bombable);
    NoSpawnAlt = ini.Get_Bool(ID, "NoSpawnAlt", NoSpawnAlt);
    AlternateArcticArt = ini.Get_Bool(ID, "AlternateArcticArt", AlternateArcticArt);
    RadarInvisible = ini.Get_Bool(ID, "RadarInvisible", RadarInvisible);
    Selectable = ini.Get_Bool(ID, "Selectable", Selectable);
    LegalTarget = ini.Get_Bool(ID, "LegalTarget", LegalTarget);
    Armor = ini.Get_Armor(ID, "Armor", Armor);
    Strength = ini.Get_Int(ID, "Strength", Strength);
    Immune = ini.Get_Bool(ID, "Immune", Immune);
    Insignificant = ini.Get_Bool(ID, "Insignificant", Insignificant);
    HasRadialIndicator = ini.Get_Bool(ID, "HasRadialIndicator", HasRadialIndicator);
    ini.Get_RGB(ID, "RadialColor", RadialColor, RadialColor);
    IgnoresFirestorm = ini.Get_Bool(ID, "IgnoresFirestorm", IgnoresFirestorm);

    CCINIClass &art = *ArtINI;
    UseLineTrail = art.Get_Bool(ImageFile, "UseLineTrail", UseLineTrail);
    art.Get_RGB(ImageFile, "LineTrailColor", LineTrailColor, LineTrailColor);
    LineTrailColorDecrement = art.Get_Int(ImageFile, "LineTrailColorDecrement", LineTrailColorDecrement);
    Theater = art.Get_Bool(ImageFile, "Theater", Theater);
    NewTheater = art.Get_Bool(ImageFile, "NewTheater", NewTheater);
    Voxel = art.Get_Bool(ImageFile, "Voxel", Voxel);
    if (!Voxel)
        Load_Image();
    if (AlphaImageFile[0] != 0)
        AlphaImage = Retrieve_Shape(AlphaImageFile);
    return true;
}

// game.exe 0x005D7630
void ObjectTypeClass::Load_Image(void)
{
    if (!AlternateArcticArt || ScenarioTheater != THEATER_SNOW || ImageAllocated) {
        ArcticArtInUse = false;
    } else if (!ArcticArtInUse) {
        char name[0x100];
        snprintf(name, sizeof(name), "%sA", ImageFile);
        name[0x18] = 0;
        Copy_Name(ImageFile, name, sizeof(ImageFile));
        ArcticArtInUse = true;
    }

    char name[0x100];
    if (Theater && ScenarioTheater != THEATER_NONE) {
        snprintf(name, sizeof(name), "%s.%s", ImageFile, Theaters[ScenarioTheater].Extension);
    } else {
        snprintf(name, sizeof(name), "%s.SHP", ImageFile);
        // The exe lowercases the first letter while it checks (the
        // archives do not care about case).
        if (NewTheater)
            Theater_Name(name, ScenarioTheater);
    }

    if (ImageAllocated && Image != 0)
        delete[] (char *)Image;
    Image = 0;
    ImageAllocated = false;
    Image = (SHPStruct const *)MixFileClass::Retrieve(name);
    if (Image != 0)
        MaxDimension = Shape_Dimension(Image);
}

// game.exe 0x005D6730 (for units with TurretCount, the charge turrets of
// 0x005D6150 and 0x005D63F0 are not loaded yet: RA2's rules use them only
// for the Prism tank and Tesla-style turrets, which are SHP types).
void ObjectTypeClass::Load_Voxel(void)
{
    char name[0x100];
    snprintf(name, sizeof(name), "%s.VXL", ImageFile);
    CCFileClass file(name);
    if (!file.Is_Available())
        return;

    if (Voxel_Load(MainVoxel, ImageFile) != VOXEL_LOADED) {
        Free_Voxels();
        return;
    }

    bool unit = What_Am_I() == RTTI_UNITTYPE;
    bool turret = unit ? static_cast<TechnoTypeClass *>(this)->Turret : true;
    bool ok = true;
    if (unit && !turret) {
        // 0x005D6830..: the APC's water image and NoSpawnAlt's alternate
        // body take the turret slot.
        if (_stricmp(ID, "APC") == 0) {
            snprintf(name, sizeof(name), "%sW", ImageFile);
            ok = Voxel_Load(TurretVoxel, name) != VOXEL_FAILED;
        } else if (NoSpawnAlt) {
            snprintf(name, sizeof(name), "%sWO", ImageFile);
            ok = Voxel_Load(TurretVoxel, name) != VOXEL_FAILED;
        }
    } else {
        snprintf(name, sizeof(name), "%sTUR", ImageFile);
        ok = Voxel_Load(TurretVoxel, name) != VOXEL_FAILED;
    }
    if (ok && !(unit && !turret)) {
        snprintf(name, sizeof(name), "%sBARL", ImageFile);
        ok = Voxel_Load(BarrelVoxel, name) != VOXEL_FAILED;
    }
    if (!ok) {
        Free_Voxels();
        return;
    }

    int biggest = 0;
    int sections = Voxel_Section_Count(MainVoxel);
    for (int i = 0; i < sections; i++) {
        int size[3];
        if (!Voxel_Section_Size(MainVoxel, i, size))
            continue;
        for (int k = 0; k < 3; k++)
            if (size[k] > biggest)
                biggest = size[k];
    }
    MaxDimension = biggest < 8 ? 8 : biggest;
}

// The voxel library's stand-ins until it is linked (Voxel.h): weak, so
// the library's own definitions win.
__attribute__((weak)) VoxelLoadResult Voxel_Load(VoxelStruct &voxel, char const *name)
{
    static bool logged = false;
    if (!logged) {
        RA2Log("unported: voxel library (VXL/HVA), first voxel %s", name);
        logged = true;
    }
    voxel.VXL = 0;
    voxel.HVA = 0;
    return VOXEL_MISSING;
}

__attribute__((weak)) void Voxel_Free(VoxelStruct &voxel)
{
    voxel.VXL = 0;
    voxel.HVA = 0;
}

__attribute__((weak)) int Voxel_Section_Count(VoxelStruct const &)
{
    return 0;
}

__attribute__((weak)) bool Voxel_Section_Size(VoxelStruct const &, int, int size[3])
{
    size[0] = size[1] = size[2] = 0;
    return false;
}
