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
#include "Combat.h"  // Phase 7: Combat_Unqueue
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

// m6.3: see Type.h (the parse of Weapon.cpp's Report=).
void Read_Sound_List(CCINIClass &ini, char const *section, char const *entry, TypeList<int> &list)
{
    char buffer[0x200];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return;
    list.Clear();
    for (char *name = strtok(buffer, ","); name != 0; name = strtok(0, ",")) {
        int index = VocClass::Find_Index(name);
        if (index != -1)
            list.Add(index);
    }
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
        name[1] = Theaters[theater].Letter[0];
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
        operator delete((void *)Image);  // Load_Alloc_Data: operator new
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
    if (!AlternateArcticArt || Scenario_Theater() != THEATER_SNOW || ImageAllocated) {
        ArcticArtInUse = false;
    } else if (!ArcticArtInUse) {
        char name[0x100];
        snprintf(name, sizeof(name), "%sA", ImageFile);
        name[0x18] = 0;
        Copy_Name(ImageFile, name, sizeof(ImageFile));
        ArcticArtInUse = true;
    }

    char name[0x100];
    if (Theater && Scenario_Theater() != THEATER_NONE) {
        snprintf(name, sizeof(name), "%s.%s", ImageFile, Theaters[Scenario_Theater()].Suffix);
    } else {
        snprintf(name, sizeof(name), "%s.SHP", ImageFile);
        // The exe lowercases the first letter while it checks (the
        // archives do not care about case).
        if (NewTheater)
            Theater_Name(name, Scenario_Theater());
    }

    if (ImageAllocated && Image != 0)
        operator delete((void *)Image);  // Load_Alloc_Data: operator new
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

// ---------------------------------------------------------------------
// ObjectClass (m4.4: an object at rest; see Object.h).

#include "House.h"
#include "Layer.h"
#include "Logic.h"
#include "Map.h"
#include "Mouse.h"
#include "Object.h"
#include "Tag.h"  // m5.6
#include "Anim.h"  // m5.7
#include "Foot.h"  // m5.7
#include "Locomotion.h"  // m5.7 (Loco_Trace_Once)

// m5.7: once-per-kind event lines (Loco_Trace_Once, Locomotion.h).
static bool LocoTraceOnce0 = false;
#include "Rules.h"  // m5.7
#include "Scenario.h"
#include "Theater.h"
#include "Typelist.h"

// The logic list is LogicClass's (Logic.cpp, m5.1).

// The exe's ObjectClass constructor part (inside every object's
// constructor).
ObjectClass::ObjectClass(void) :
    IsSelected(false),
    AttachedTag(0),  // m5.6
    Next(0),
    Strength(0),
    IsDown(false),
    IsInLimbo(true),
    OnBridge(false),
    IsActive(true),
    InLayer(LAYER_NONE),
    RandomDraw(-1)
{
    Coord = Make_Coord(0, 0, 0);
    FallRate = 0;           // m5.7
    HasParachute = false;
    IsFallingDown = false;
    DamageOnLanding = false;
}

ObjectClass::~ObjectClass(void)
{
    // m5.1: out of the selection before the object goes (the exe's
    // UnInit; Detach_All is the caller's, Logic.h).
    if (IsSelected)
        Unselect();
    Remove_From_Layer(this);
    Logic.Remove(this);
    Attach_Tag(0);  // m5.6
    // Phase 7: out of combat's delete queue when deleted by other means
    // (the scenario clear, Load_Game; a spawn manager's nodes are queued
    // there while their vectors' loops delete them).
    Combat_Unqueue(this);
}

// m5.6: game.exe 0x005D4430 (AttachTrigger)
bool ObjectClass::Attach_Tag(TagClass *tag)
{
    if (AttachedTag != 0) {
        AttachedTag->InstanceCount--;
        AttachedTag = 0;
    }
    if (tag == 0)
        return false;
    AttachedTag = tag;
    tag->InstanceCount++;
    return true;
}

int ObjectClass::Height(void) const
{
    return Coord.Z - Map.Get_Cell_Floor_Height(Coord);
}

// game.exe 0x005D4860 (m5.2)
void ObjectClass::Set_Height(int height)
{
    CoordStruct c = Coord;
    int floor = Map.Get_Cell_Floor_Height(c);
    if (OnBridge)
        floor += 4 * CELL_HEIGHT;  // 0x008529C0 BridgeHeight (416)
    c.Z = floor + height;
    Set_Coord(c);
}

// vtable +0x74 (In_Which_Layer; the air and top
// layers by the height come with flying objects).
LayerType ObjectClass::In_Which_Layer(void) const
{
    return LAYER_GROUND;
}

// game.exe 0x005D5450
int ObjectClass::Sort_Y(void) const
{
    CoordStruct coord = Render_Coord();
    return coord.Y + coord.X;
}

CellStruct const *ObjectClass::Occupy_List(void) const
{
    static CellStruct const one[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
    return one;
}

// ObjectTypeClass vtable +0x6C (the coordinate fix-up, game.exe 0x0041C2E0
// for most types): the coordinate as given; the techno classes raise it
// to the floor (Fixup_Coord there).
CoordStruct ObjectClass::Fixup_Coord(CoordStruct const &coord) const
{
    return coord;
}

// game.exe 0x005D3890
bool ObjectClass::Unlimbo(CoordStruct const &coord, int dir)
{
    if (!IsInLimbo || IsDown)
        return false;
    if (ScenarioLoading == 0 && Can_Enter_Cell(Map[Coord_Cell(coord)]) != MOVE_OK)
        return false;
    IsInLimbo = false;
    Set_Coord(Fixup_Coord(coord));
    if (!Mark(MARK_DOWN)) {
        IsInLimbo = true;
        return false;
    }
    if (!IsActive)
        return true;
    if (In_Which_Layer() != LAYER_NONE)
        Submit_To_Layer(this);
    ObjectTypeClass const *type = Class_Of();
    // m5.1 (0x005D3890's test): a terrain object only when its type
    // spawns ore (+0x281, the ore mines); outside single player and
    // skirmish an anim of the interface's -2 kind neither (not ported).
    if (type != 0 && type->IsLogic
        && (What_Am_I() != RTTI_TERRAIN || static_cast<TerrainTypeClass const *>(type)->SpawnsTiberium))
        Logic.Submit(this);
    return true;
}

// game.exe 0x0054AB70 (MapClass::Place_Down, inferred name) through the
// occupy list: the object into each covered cell, then the occupation
// bits.
bool ObjectClass::Mark(MarkType mark)
{
    CellStruct base = Get_Cell();
    if (mark == MARK_DOWN) {
        if (IsDown)
            return false;
        for (CellStruct const *offset = Occupy_List(); offset->X != 0x7FFF; offset++) {
            CellClass *cell = Map[Make_Cell(base.X + offset->X, base.Y + offset->Y)];
            if (cell != 0)
                cell->Occupy_Down(this);
        }
        if (Occupation_Marking())
            Mark_Occupation_Bits(Coord);
        IsDown = true;
        return true;
    }
    if (mark == MARK_UP) {
        if (!IsDown)
            return false;
        for (CellStruct const *offset = Occupy_List(); offset->X != 0x7FFF; offset++) {
            CellClass *cell = Map[Make_Cell(base.X + offset->X, base.Y + offset->Y)];
            if (cell != 0)
                cell->Occupy_Up(this);
        }
        if (Occupation_Marking())
            Clear_Occupation_Bits(Coord);
        IsDown = false;
        return true;
    }
    return IsDown;
}

// vtable +0x10C: the renderer's hook (see Object.h).
void ObjectClass::Draw_It(Point2D const &point, Rect const &clip)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: ObjectClass::Draw_It (vtable +0x10C; first call for %s)", Name());
    }
}

char const *ObjectClass::Name(void) const
{
    ObjectTypeClass const *type = Class_Of();
    return type != 0 ? type->ID : "<none>";
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the logic, the selection and the click interface.

TypeList<ObjectClass *> CurrentObjects;

// game.exe 0x005D27F0. Not in limbo: the type's ambient sound (VocClass,
// the non-critical generator; not ported). Falling (+0x7A): the
// parachute and the crash (not ported). An object standing on the map
// changes nothing here.
void ObjectClass::AI(void)
{
    // m5.7: the fall (0x005D27F0 from 0x005D28A0; the ambient sounds of
    // the first part are the sound milestone's).
    if (!IsFallingDown)
        return;
    LayerType before = In_Which_Layer();
    int z = Coord.Z + FallRate;
    if (IsDown) {
        Mark(MARK_UP);
        Coord.Z = z;
        Mark(MARK_DOWN);
    } else {
        Coord.Z = z;
    }
    if (Height() < 1) {
        Set_Height(0);
        IsFallingDown = false;
        RTTIType rtti = What_Am_I();
        if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT)
            static_cast<FootClass *>(this)->Per_Cell_Process(PCP_END);  // vtable +0x174(2)
        if (Loco_Trace_Once(LocoTraceOnce0)) RA2Log("Fall: %s landed at (%d,%d) f=%d", Name(), Get_Cell().X, Get_Cell().Y, Frame);
        // 0x00420D30: the attached anims (the parachute) end.
        for (int i = 0; i < AnimClass::Array.Count(); i++) {
            AnimClass *anim = AnimClass::Array[i];
            if (anim->OwnerObject == this)
                anim->RemainingIterations = 0;
        }
    }
    if (IsInLimbo) {
        Remove_From_Layer(this);
        return;
    }
    int rate;
    int max;
    if (!HasParachute) {
        // fild; fsub [0x0079B5E8] (1.4 at the exe's precision); ftol.
        rate = (int)(long long)((double)FallRate - 1.4);
        max = Rule.NoParachuteMaxFallRate;
    } else {
        rate = FallRate - 1;
        max = Rule.ParachuteMaxFallRate;
    }
    FallRate = max < rate ? rate : max;
    if (before != In_Which_Layer()) {
        Remove_From_Layer(this);
        Submit_To_Layer(this);
    }
    if (!IsFallingDown && DamageOnLanding && Strength > 0) {
        int damage = Strength;
        Take_Damage(damage, 0, Rule.C4Warhead, 0, true, true);
    }
}

// m5.7: game.exe 0x005D4240 (Spawn_Parachuted, inferred name; the
// TechnoClass movement-zone test of a techno (IsClearToMove of its
// MovementZone) is done by Unlimbo's Can_Enter_Cell in the port).
bool ObjectClass::Spawn_Parachuted(CoordStruct const &coord)
{
    CellStruct cellxy = Coord_Cell(coord);
    if (!Map.Is_Within_Usable_Area(cellxy, false))
        return false;
    IsFallingDown = true;
    CellClass *cell = Map[cellxy];
    if (cell == 0)
        return false;
    if ((cell->Flags & 0x100) != 0) {
        OnBridge = true;
        if ((cell->Flags & 0x200) == 0)
            return false;
    }
    if (!Unlimbo(coord, 0x80))
        return false;
    Set_Coord(coord);
    AnimTypeClass *type = What_Am_I() == RTTI_BULLET ? Rule.Anims[RulesClass::AV_BOMB_PARACHUTE]
                                                     : Rule.Anims[RulesClass::AV_PARACHUTE];
    if (type != 0) {
        AnimClass *anim = new AnimClass(type, coord, 0, 1, 0x600, 0);
        anim->Set_Owner_Object(this);
        // A non-bullet's anim also gets its house (vtable +0x1CC, +0xBC) and
        // the cell's light level (+0x10A, +0xE4): drawing details.
    }
    return true;
}

// game.exe 0x005D3BD0
void ObjectClass::Detach(AbstractClass *target, bool all)
{
    // m5.6: the tag (+0x34) that goes away.
    if (target != 0 && AttachedTag != 0 && static_cast<AbstractClass *>(AttachedTag) == target)
        AttachedTag = 0;
    if (all && Next == target)
        Next = 0;
}

// game.exe 0x005D54B0 (the disguise test +0xC4/+0xCC is not ported).
bool ObjectClass::Is_Selectable(void) const
{
    ObjectTypeClass const *type = Class_Of();
    return type != 0 && type->Selectable;
}

// game.exe 0x005D2E70. ScenarioInit (0x00A40D13) lets the scenario
// reader select anything; else not in limbo, not selected yet and
// selectable. A selection of another owner than the current one's
// (the player's or not) is dropped first. Buildings of a type with
// +0xAA8 go to the front (not read yet: at the end). The cloak test
// (+0x9C, +0x32C) and the planning mode (0x00833684) are not ported;
// 0x006F6780 (the command bar refresh) neither.
bool ObjectClass::Select(void)
{
    if (!ScenarioInit && (IsInLimbo || IsSelected || !Is_Selectable()))
        return false;
    if (CurrentObjects.Count() > 0) {
        HouseClass *mine = Owner();
        HouseClass *first = CurrentObjects[0]->Owner();
        bool me = mine != 0 && mine == PlayerPtr;
        bool them = first != 0 && first == PlayerPtr;
        if (me != them || !me)
            Unselect_All();
    }
    CurrentObjects.Add(this);
    IsSelected = true;
    return true;
}

// game.exe 0x005D2DF0 (the followed object 0x0049EC40 is not ported).
void ObjectClass::Unselect(void)
{
    if (!IsSelected)
        return;
    CurrentObjects.Remove(this);
    IsSelected = false;
}

// game.exe 0x005D2BB0
int ObjectClass::What_Action(CellStruct const &cell)
{
    return ACTION_NONE;
}

// game.exe 0x005D2BA0
int ObjectClass::What_Action(ObjectClass *object)
{
    return ACTION_NONE;
}

// game.exe 0x00482BC0 (0x006F6780 and 0x0042E830, the command bar and
// the sidebar's selection refresh, are not ported).
void Unselect_All(void)
{
    while (CurrentObjects.Count() > 0)
        CurrentObjects[0]->Unselect();
}

// ---------------------------------------------------------------------
// m5.3 combat (Combat.h; docs/findings.md "Combat ... (m5.3)").

#include "Combat.h"
#include "TEvent.h"  // campaign pass 2

// game.exe 0x005D4540
double ObjectClass::Health_Ratio(void) const
{
    ObjectTypeClass const *type = Class_Of();
    if (type == 0 || type->Strength == 0)
        return 1.0;
    return (double)Strength / (double)type->Strength;
}

// ---- campaign pass 2: the tag events of damage ----
// game.exe 0x005D3D20's springs after the strength is set (TagClass::Spring
// 0x006B3DF0, the cell 0x00A72EE0): half health (2) springs 0x27 with an
// attacker and 0x2A; red (3) 0x28 with an attacker and 0x2B; the first
// damage from full strength 0x26 with an attacker, 0x29, and 0x29 again
// with the attacker. Each spring may remove the tag or the object, so
// both are tested before the next. False when the object is gone (the
// exe returns 5 then, the port the result).
static bool Damage_Tag_Events(ObjectClass *object, int old, int result, TechnoClass *source)
{
    CellStruct const none = No_Cell();
    if (result == RESULT_HALF) {
        if (source != 0 && object->AttachedTag != 0)
            object->AttachedTag->Spring(0x27, object, none, false, 0);
        if (!object->IsActive)
            return false;
        if (object->AttachedTag != 0)
            object->AttachedTag->Spring(0x2A, object, none, false, 0);
    }
    if (!object->IsActive)
        return false;
    if (result == RESULT_MAJOR) {
        if (source != 0 && object->AttachedTag != 0)
            object->AttachedTag->Spring(0x28, object, none, false, 0);
        if (!object->IsActive)
            return false;
        if (object->AttachedTag != 0)
            object->AttachedTag->Spring(0x2B, object, none, false, 0);
    }
    if (!object->IsActive)
        return false;
    ObjectTypeClass const *type = object->Class_Of();
    if (object->Strength != old && type != 0 && old == type->Strength) {
        if (source != 0 && object->AttachedTag != 0)
            object->AttachedTag->Spring(0x26, object, none, false, 0);
        if (object->AttachedTag != 0 && object->IsActive)
            object->AttachedTag->Spring(0x29, object, none, false, 0);
        if (object->AttachedTag != 0) {
            if (!object->IsActive)
                return false;
            if (source != 0)
                object->AttachedTag->Spring(0x29, object, none, false, source);
        }
    }
    return object->IsActive;
}
// ---- end ----

// game.exe 0x005D3D20 (ObjectClass::ReceiveDamage). The tag events of
// damage are Damage_Tag_Events' (campaign pass 2) and Record_The_Kill's.
int ObjectClass::Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                             TechnoClass *source, bool forced, bool no_escape)
{
    (void)no_escape;
    int old = Strength;
    if (old <= 0 || damage == 0)
        return RESULT_NONE;
    ObjectTypeClass const *type = Class_Of();
    if (type == 0)
        return RESULT_NONE;
    if (type->Immune && !forced)
        return RESULT_NONE;
    if (!forced)
        damage = Modify_Damage(damage, warhead, type->Armor, distance);
    if (damage == 0)
        return RESULT_NONE;
    int max = type->Strength;
    if (damage < 0) {
        // Healing up to the type's strength.
        int s = old - damage;
        Strength = s > max ? max : s;
        return RESULT_NONE;
    }
    int result = RESULT_LIGHT;
    int half = max >> 1;
    if (old > half && old - damage <= half)
        result = RESULT_HALF;
    if (damage > old)
        damage = old;
    int red = Ftol_Int((double)max * CombatRules.ConditionRed);
    if (old > red && old - damage <= red)
        result = RESULT_MAJOR;
    Strength = old - damage;
    if (!Damage_Tag_Events(this, old, result, source))  // campaign pass 2
        return result;
    if (Strength == 0) {
        Record_The_Kill(source);
        Combat_Detach(this);
        result = RESULT_DESTROYED;
    }
    // ---- campaign pass 2: 0x005D4050..: a hit by an attacker springs
    // "attacked by anybody" (6), then "attacked by house" (0x2C), both
    // with the attacker (TEvent 0x2C compares its house). ----
    if (result != RESULT_DESTROYED && source != 0) {
        if (IsActive && AttachedTag != 0)
            AttachedTag->Spring(TEVENT_ATTACKED_BY_ANYBODY, this, No_Cell(), false, source);
        if (IsActive && AttachedTag != 0)
            AttachedTag->Spring(0x2C, this, No_Cell(), false, source);
    }
    // ---- end ----
    return result;
}

// m5.7: vtable +0xD0 (partial: the foot's neighbour counts +0x122, the
// locomotor's occupation bits, sounds and the team bookkeeping of
// 0x004C9BD0/0x006C4480 are not ported).
bool ObjectClass::Limbo(void)
{
    if (IsInLimbo)
        return false;
    if (IsSelected)
        Unselect();
    Mark(MARK_UP);
    Remove_From_Layer(this);
    Logic.Remove(this);
    IsInLimbo = true;
    return true;
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. ObjectClass::Load (game.exe 0x005D4760;
// MissionClass and RadioClass use it as their own): AbstractClass's part,
// fix-ups for +0x30 (Next), +0x34 (the tag), +0x38 and +0x18 (not kept
// by the port), +0x94 cleared. Save is AbstractClass's (0x004100C0).

#include "Persist.h"

ObjectClass::ObjectClass(NoInitClass const &x) :
    AbstractClass(x)
{
    IsSelected = false;
    AttachedTag = 0;
    Next = 0;
    Strength = 0;
    IsDown = false;
    IsInLimbo = true;
    OnBridge = false;
    IsActive = false;
    InLayer = LAYER_NONE;
    Coord = Make_Coord(0, 0, 0);
    FallRate = 0;
    HasParachute = false;
    IsFallingDown = false;
    DamageOnLanding = false;
    RandomDraw = -1;
}

void ObjectClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.I32(0x2C, FallRate);
    image.Ptr(0x30, Next);
    // The tag's InstanceCount is in the tag's own image: the pointer is
    // taken as it is (no Attach_Tag).
    image.Ptr(0x34, AttachedTag);
    image.I32(0x6C, Strength);
    image.Bool(0x74, IsDown);
    image.Bool(0x76, IsInLimbo);
    image.Bool(0x77, IsSelected);
    image.Bool(0x78, HasParachute);
    image.Bool(0x79, OnBridge);
    image.Bool(0x7A, IsFallingDown);
    image.Bool(0x7C, DamageOnLanding);
    image.Bool(0x7D, IsActive);
    image.Enum32(0x80, InLayer);
    image.Coord(0x88, Coord);
}
