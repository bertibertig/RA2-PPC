// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// BuildingTypeClass of game.exe 1.006 (Bdata.cpp; see Type.h).

#include "Type.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Externs.h"
#include "Mixfile.h"
#include "Rules.h"
#include "Shape.h"
#include "ra2_platform.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"

TypeList<BuildingTypeClass *> BuildingTypeClass::Array;  // 0x00A35CDC

namespace {

// 0x007CFC40 (BuildCat names and values)
struct BuildCatName {
    char const *Name;
    int Value;
};
BuildCatName const BuildCats[] = {
    {"DontCare", 0}, {"Tech", 1}, {"Power", 3}, {"Resource", 2}, {"Infrastructure", 4}, {"Combat", 5},
};

// game.exe 0x0046A520 / 0x00457A80: 0 (DontCare) for an unknown name.
int Read_BuildCat(CCINIClass &ini, char const *section, int defvalue)
{
    char const *def = "";
    for (unsigned i = 0; i < sizeof(BuildCats) / sizeof(BuildCats[0]); i++)
        if (BuildCats[i].Value == defvalue)
            def = BuildCats[i].Name;
    char buffer[0x20];
    ini.Get_String(section, "BuildCat", def, buffer, sizeof(buffer));
    for (unsigned i = 0; i < sizeof(BuildCats) / sizeof(BuildCats[0]); i++)
        if (_stricmp(BuildCats[i].Name, buffer) == 0)
            return BuildCats[i].Value;
    return 0;
}

// The art.ini names of the building anims, in the exe's reading order,
// with the slot (memory order) they go to and whether the Powered keys
// are read.
struct AnimKey {
    char const *Name;
    int Slot;
    bool Powered;
};
AnimKey const AnimKeys[] = {
    {"ActiveAnim", BuildingTypeClass::ANIM_ACTIVE, true},
    {"ActiveAnimTwo", BuildingTypeClass::ANIM_ACTIVE_TWO, true},
    {"ActiveAnimThree", BuildingTypeClass::ANIM_ACTIVE_THREE, true},
    {"ActiveAnimFour", BuildingTypeClass::ANIM_ACTIVE_FOUR, true},
    {"SuperAnim", BuildingTypeClass::ANIM_SUPER, true},
    {"SuperAnimTwo", BuildingTypeClass::ANIM_SUPER_TWO, true},
    {"SuperAnimThree", BuildingTypeClass::ANIM_SUPER_THREE, true},
    {"SuperAnimFour", BuildingTypeClass::ANIM_SUPER_FOUR, true},
    {"SpecialAnim", BuildingTypeClass::ANIM_SPECIAL, true},
    {"SpecialAnimTwo", BuildingTypeClass::ANIM_SPECIAL_TWO, true},
    {"SpecialAnimThree", BuildingTypeClass::ANIM_SPECIAL_THREE, true},
    {"ProductionAnim", BuildingTypeClass::ANIM_PRODUCTION, false},
    {"IdleAnim", BuildingTypeClass::ANIM_IDLE, false},
    {"PreProductionAnim", BuildingTypeClass::ANIM_PREPRODUCTION, false},
};

void Read_Anim_Triple(CCINIClass &art, char const *section, char const *entry, int value[3])
{
    char def[0x40];
    char buffer[0x40];
    sprintf(def, "%d,%d,%d", value[0], value[1], value[2]);
    if (art.Get_String(section, entry, def, buffer, sizeof(buffer)) > 0)
        sscanf(buffer, "%d,%d,%d", &value[0], &value[1], &value[2]);
}

// One anim slot (0x0045ADxx..0x0045C...): the name, Damaged (default the
// name), Garrisoned (default the name), then the position keys.
void Read_Building_Anim(CCINIClass &art, char const *section, char const *name, bool powered,
                        BuildingAnimStruct &anim)
{
    char entry[0x40];
    char buffer[0x10];
    if (art.Get_String(section, name, "", buffer, sizeof(buffer)) != 0)
        Copy_Type_Name(anim.Anim, buffer, sizeof(anim.Anim));
    sprintf(entry, "%sDamaged", name);
    if (art.Get_String(section, entry, "", buffer, sizeof(buffer)) != 0)
        Copy_Type_Name(anim.Damaged, buffer, sizeof(anim.Damaged));
    else if (anim.Damaged[0] == 0)
        Copy_Type_Name(anim.Damaged, anim.Anim, sizeof(anim.Damaged));
    sprintf(entry, "%sGarrisoned", name);
    if (art.Get_String(section, entry, "", buffer, sizeof(buffer)) != 0)
        Copy_Type_Name(anim.Garrisoned, buffer, sizeof(anim.Garrisoned));
    else if (anim.Garrisoned[0] == 0)
        Copy_Type_Name(anim.Garrisoned, anim.Anim, sizeof(anim.Garrisoned));
    if (anim.Anim[0] == 0 && anim.Damaged[0] == 0 && anim.Garrisoned[0] == 0)
        return;
    sprintf(entry, "%sX", name);
    anim.Position[0] = art.Get_Int(section, entry, anim.Position[0]);
    sprintf(entry, "%sY", name);
    anim.Position[1] = art.Get_Int(section, entry, anim.Position[1]);
    sprintf(entry, "%sZAdjust", name);
    anim.Position[2] = art.Get_Int(section, entry, anim.Position[2]);
    sprintf(entry, "%sYSort", name);
    anim.YSort = art.Get_Int(section, entry, anim.YSort);
    if (powered) {
        sprintf(entry, "%sPowered", name);
        anim.Powered = art.Get_Bool(section, entry, anim.Powered);
        sprintf(entry, "%sPoweredLight", name);
        anim.PoweredLight = art.Get_Bool(section, entry, anim.PoweredLight);
    }
}

// The NewTheater/'G' shape loader of 0x00458EA0: NAME.SHP with the
// theater letter, else with 'G'.
SHPStruct const *Retrieve_Theater_Shape(char const *base, TheaterType theater)
{
    char name[0x104];
    snprintf(name, sizeof(name), "%s.SHP", base);
    Theater_Name(name, theater);
    SHPStruct const *shape = (SHPStruct const *)MixFileClass::Retrieve(name);
    if (shape == 0) {
        Generic_Name(name);
        shape = (SHPStruct const *)MixFileClass::Retrieve(name);
    }
    return shape;
}

} // namespace

// game.exe 0x00457AC0 (the defaults the port keeps)
BuildingTypeClass::BuildingTypeClass(char const *name) :
    TechnoTypeClass(name),
    Buildup(0),
    BuildupAllocated(false),
    BuildCat(0),
    ToOverlay(0),
    FreeUnit(0),
    BuildupSound(-1),  // m6.3: 0x00457B91
    PackupSound(-1),
    Adjacent(3),
    FactoryType(0),
    Power(0),
    Drain(0),
    ExtraPower(0),
    ExtraDrain(0),
    Foundation(0),
    Height(2),
    OccupyHeight(2),
    MidPoint(0),
    DoorStages(0),
    BuildupStart(0),
    BuildupFrames(0),
    BuildupRate(0),
    DeployingAnim(0),
    UnderDoorAnim(0),
    RoofDeployingAnim(0),
    UnderRoofDoorAnim(0),
    DoorAnim(0),
    SpecialZOverlay(0),
    SpecialZOverlayZAdjust(0),
    BibShape(0),
    NormalZAdjust(0),
    ExtraLight(0),
    BaseNormal(true),
    Bib(false),
    Wall(false),
    Capturable(false),
    Powered(false),
    TogglePower(true),
    CanBeOccupied(false),
    MaxNumberOccupants(0),
    Upgrades(0),
    NumberImpassableRows(-1),
    Radar(false),
    Flat(false),
    Recoilless(false),
    BridgeRepairHut(false),
    Gate(false),
    ConstructionYard(false),
    Refinery(false),
    WeaponsFactory(false),
    LaserFencePost(false),
    LaserFence(false),
    Helipad(false),
    SuperWeapon(-1),
    SuperWeapon2(-1),
    GateStages(9),
    PowersUpToLevel(-1),
    DamagedDoor(false),
    InvisibleInGame(false),
    TerrainPalette(false),
    PlaceAnywhere(false),
    DemandLoad(false),
    DemandLoadBuildup(false),
    FreeBuildup(false),
    CanHideThings(true),
    CanBeHidden(true),
    LeaveRubble(false),
    NumberOfDocks(0),
    WaterBound(false),
    AIBuildThis(false),  // m5.5
    IsBaseDefense(false),  // finishing pass (skirmish-ai)
    WantsExtraSpace(false),  // AI base pass
    ProtectWithWall(false),
    CloakGenerator(false),
    // m5.8
    UnitRepair(false), DockUnload(false), Cloning(false), WeederBuilding(false), Hospital(false),
    Armory(false), OrePurifier(false), GDIBarracks(false), NODBarracks(false)
{
    ExitCoord[0] = ExitCoord[1] = ExitCoord[2] = 0;  // m5.8
#if RA2_YURI
    Grinding = false;  // m9.3
#endif
    BuildupFile[0] = 0;
    PowersUpBuilding[0] = 0;
    ImageName[0] = 0;
    PrimaryFirePixelOffset[0] = PrimaryFirePixelOffset[1] = 0;
    SecondaryFirePixelOffset[0] = SecondaryFirePixelOffset[1] = 0;
    ZShapePointMove[0] = ZShapePointMove[1] = 0;
    QueueingCell[0] = QueueingCell[1] = 0;
    AnimIdle[0] = AnimIdle[1] = 0;
    AnimIdle[2] = 1;
    AnimActive[0] = AnimActive[1] = 0;
    AnimActive[2] = 1;
    AnimAux1[0] = AnimAux1[1] = 0;
    AnimAux1[2] = 1;
    AnimAux2[0] = AnimAux2[1] = 0;
    AnimAux2[2] = 1;
    memset(Anims, 0, sizeof(Anims));
    memset(DockingOffsets, 0, sizeof(DockingOffsets));
    ArrayIndex = Array.Count();
    Array.Add(this);
}

// game.exe 0x0045ED30 (deleting destructor)
BuildingTypeClass::~BuildingTypeClass(void)
{
    if (BuildupAllocated && Buildup != 0)
        operator delete((void *)Buildup);  // Load_Alloc_Data: operator new
    Array.Remove(this);
}

// ---- Phase 7: save games (Persist.h) ----
// The load constructor: an empty type for a save's record the port has
// no type for (read, then deleted); it is in no list.
BuildingTypeClass::BuildingTypeClass(NoInitClass const &x) :
    TechnoTypeClass(x),
    Buildup(0),
    BuildupAllocated(false)
{
}

// A save's type is matched by its ID in the port's list (the port
// re-creates every type from the INI files).
PERSIST_TYPE_FACTORY(BuildingTypeClass, RTTI_BUILDINGTYPE, BuildingTypeClass::Array);

// Load 0x0045DD90 / Save 0x0045E020: after TechnoTypeClass's vectors the
// DockingOffsets (VectorClass<CoordStruct> +0x1404: u32 count, 12 bytes
// each). Art data: dropped on load, the port's offsets on save.
bool BuildingTypeClass::Persist_Extra(PersistStream &stream)
{
    if (!TechnoTypeClass::Persist_Extra(stream))
        return false;
    if (stream.Loading)
        return Persist_Unkept_List(stream, 12);
    int count = NumberOfDocks < 0 ? 0 : (NumberOfDocks > MAX_DOCKS ? MAX_DOCKS : NumberOfDocks);
    stream.I32(count);
    for (int i = 0; i < count; i++)
        for (int j = 0; j < 3; j++)
            stream.I32(DockingOffsets[i][j]);
    return !stream.Failed;
}
// ---- end Phase 7 ----

// game.exe 0x00459A00. Read in the exe's order: the rules keys of what
// placing, powering and producing a building needs, then the art part
// (sizes, foundation, buildup, the anim slots, the docks). Skipped (logged
// by RulesClass): the sounds but BuildupSound/PackupSound (m6.3), the light tints, the spotlight, the smoke
// locations, the occupy offsets (AddOccupy/RemoveOccupy), the voxel
// turret anim (0x00459640) and the PowerUp%dAnim upgrade anims.
bool BuildingTypeClass::Read_INI(CCINIClass &ini)
{
    if (!TechnoTypeClass::Read_INI(ini))
        return false;

    char buffer[0x80];
    BuildCat = Read_BuildCat(ini, ID, BuildCat);
    Radar = ini.Get_Bool(ID, "Radar", Radar);
    // 0x0045A6xx: WaterBound= (default: SpeedType is Float) makes the
    // speed type Float (5) or none (-1).
    WaterBound = ini.Get_Bool(ID, "WaterBound", SpeedType == 5);
    SpeedType = WaterBound ? 5 : -1;
    Adjacent = ini.Get_Int(ID, "Adjacent", Adjacent);
    Capturable = ini.Get_Bool(ID, "Capturable", Capturable);
    Powered = ini.Get_Bool(ID, "Powered", Powered);
    Bib = ini.Get_Bool(ID, "Bib", Bib);
    CanBeOccupied = ini.Get_Bool(ID, "CanBeOccupied", CanBeOccupied);
    MaxNumberOccupants = ini.Get_Int(ID, "MaxNumberOccupants", MaxNumberOccupants);
    NumberImpassableRows = ini.Get_Int(ID, "NumberImpassableRows", NumberImpassableRows);
    BaseNormal = ini.Get_Bool(ID, "BaseNormal", BaseNormal);
    Wall = ini.Get_Bool(ID, "Wall", Wall);
    Helipad = ini.Get_Bool(ID, "Helipad", Helipad);
    // 0x0046A4B0: Factory= is an RTTI name (AircraftType, UnitType, ...).
    if (ini.Get_String(ID, "Factory", "", buffer, sizeof(buffer)) != 0)
        FactoryType = RTTI_From_Name(buffer);
    if (ini.Get_String(ID, "FreeUnit", "", buffer, sizeof(buffer)) != 0)
        FreeUnit = UnitTypeClass::Find_Or_Make(buffer);
    // 0x0045A06F: TogglePower= (Is_Powered_On 0x00450360 reads it).
    TogglePower = ini.Get_Bool(ID, "TogglePower", TogglePower);
    // m6.3: 0x0045A08x (after HoverPad=, IsTemple=, IsPlug=, TogglePower=).
    BuildupSound = Read_Sound(ini, ID, "BuildupSound", BuildupSound);
    PackupSound = Read_Sound(ini, ID, "PackupSound", PackupSound);
    Gate = ini.Get_Bool(ID, "Gate", Gate);
    ConstructionYard = ini.Get_Bool(ID, "ConstructionYard", ConstructionYard);
    Refinery = ini.Get_Bool(ID, "Refinery", Refinery);
    WeaponsFactory = ini.Get_Bool(ID, "WeaponsFactory", WeaponsFactory);
    // m5.8
    UnitRepair = ini.Get_Bool(ID, "UnitRepair", UnitRepair);
    DockUnload = ini.Get_Bool(ID, "DockUnload", DockUnload);
    Cloning = ini.Get_Bool(ID, "Cloning", Cloning);
#if RA2_YURI
    Grinding = ini.Get_Bool(ID, "Grinding", Grinding);  // m9.3 (gamemd.exe 0x0045FE50, +0x16AD)
#endif
    WeederBuilding = ini.Get_Bool(ID, "Weeder", WeederBuilding);
    Hospital = ini.Get_Bool(ID, "Hospital", Hospital);
    Armory = ini.Get_Bool(ID, "Armory", Armory);
    OrePurifier = ini.Get_Bool(ID, "OrePurifier", OrePurifier);
    GDIBarracks = ini.Get_Bool(ID, "GDIBarracks", GDIBarracks);
    NODBarracks = ini.Get_Bool(ID, "NODBarracks", NODBarracks);
    {
        char exit[0x40];
        if (ini.Get_String(ID, "ExitCoord", "", exit, sizeof(exit)) != 0)
            sscanf(exit, "%d,%d,%d", &ExitCoord[0], &ExitCoord[1], &ExitCoord[2]);
    }
    LaserFencePost = ini.Get_Bool(ID, "LaserFencePost", LaserFencePost);
    LaserFence = ini.Get_Bool(ID, "LaserFence", LaserFence);
    // 0x0046A410: a superweapon's heap index (0x0069F790, no new type).
    if (ini.Get_String(ID, "SuperWeapon", "", buffer, sizeof(buffer)) != 0)
        SuperWeapon = SuperWeaponTypeClass::Find_Index(buffer);
    if (ini.Get_String(ID, "SuperWeapon2", "", buffer, sizeof(buffer)) != 0)
        SuperWeapon2 = SuperWeaponTypeClass::Find_Index(buffer);
    InvisibleInGame = ini.Get_Bool(ID, "InvisibleInGame", InvisibleInGame);
    ini.Get_String(ID, "PowersUpBuilding", PowersUpBuilding, PowersUpBuilding, sizeof(PowersUpBuilding));
    PowersUpToLevel = ini.Get_Int(ID, "PowersUpToLevel", PowersUpToLevel);
    BridgeRepairHut = ini.Get_Bool(ID, "BridgeRepairHut", BridgeRepairHut);
    LeaveRubble = ini.Get_Bool(ID, "LeaveRubble", LeaveRubble);
    PlaceAnywhere = ini.Get_Bool(ID, "PlaceAnywhere", PlaceAnywhere);
    AIBuildThis = ini.Get_Bool(ID, "AIBuildThis", AIBuildThis);  // m5.5
    IsBaseDefense = ini.Get_Bool(ID, "IsBaseDefense", IsBaseDefense);  // finishing pass (skirmish-ai)
    WantsExtraSpace = ini.Get_Bool(ID, "WantsExtraSpace", WantsExtraSpace);  // AI base pass
    ProtectWithWall = ini.Get_Bool(ID, "ProtectWithWall", ProtectWithWall);
    CloakGenerator = ini.Get_Bool(ID, "CloakGenerator", CloakGenerator);
    // 0x0045A9xx: negative Power= / ExtraPower= are drains.
    int power = ini.Get_Int(ID, "Power", Power > 0 ? Power : -Drain);
    Power = power < 0 ? 0 : power;
    Drain = power < 0 ? -power : 0;
    power = ini.Get_Int(ID, "ExtraPower", ExtraPower > 0 ? ExtraPower : -ExtraDrain);
    ExtraPower = power;
    if (power < 0) {
        ExtraDrain = -power;
        ExtraPower = 0;
    }

    CCINIClass &art = *ArtINI;
    Height = art.Get_Int(ImageFile, "Height", Height);
    OccupyHeight = art.Get_Int(ImageFile, "OccupyHeight", Height);
    Recoilless = art.Get_Bool(ImageFile, "Recoilless", Recoilless);
    Flat = art.Get_Bool(ImageFile, "Flat", Flat);
    if (art.Get_String(ImageFile, "ToOverlay", "", buffer, sizeof(buffer)) != 0)
        ToOverlay = OverlayTypeClass::Find_Or_Make(buffer);
    Foundation = art.Get_Foundation(ImageFile, "Foundation", Foundation);
    int foundation = art.Get_Foundation(ID, "Foundation", Foundation);
    if (foundation != 0)
        Foundation = foundation;
    MidPoint = art.Get_Int(ImageFile, "MidPoint", MidPoint);
    DoorStages = art.Get_Int(ImageFile, "DoorStages", DoorStages);
    DamagedDoor = art.Get_Bool(ImageFile, "DamagedDoor", DamagedDoor);
    TerrainPalette = art.Get_Bool(ImageFile, "TerrainPalette", TerrainPalette);
    GateStages = art.Get_Int(ImageFile, "GateStages", GateStages);
    art.Get_Point2D(ImageFile, "PrimaryFirePixelOffset", PrimaryFirePixelOffset, PrimaryFirePixelOffset);
    art.Get_Point2D(ImageFile, "SecondaryFirePixelOffset", SecondaryFirePixelOffset, SecondaryFirePixelOffset);
    SpecialZOverlayZAdjust = art.Get_Int(ImageFile, "SpecialZOverlayZAdjust", SpecialZOverlayZAdjust);
    NormalZAdjust = art.Get_Int(ImageFile, "NormalZAdjust", NormalZAdjust);
    art.Get_Point2D(ImageFile, "ZShapePointMove", ZShapePointMove, ZShapePointMove);
    ExtraLight = (short)art.Get_Int(ImageFile, "ExtraLight", ExtraLight);
    DemandLoad = art.Get_Bool(ImageFile, "DemandLoad", DemandLoad);
    DemandLoadBuildup = art.Get_Bool(ImageFile, "DemandLoadBuildup", DemandLoadBuildup);
    FreeBuildup = art.Get_Bool(ImageFile, "FreeBuildup", FreeBuildup);
    CanHideThings = ini.Get_Bool(ID, "CanHideThings", CanHideThings);
    CanBeHidden = ini.Get_Bool(ID, "CanBeHidden", CanBeHidden);
    art.Get_Point2D(ImageFile, "QueueingCell", QueueingCell, QueueingCell);
    if (art.Get_String(ImageFile, "Buildup", "", buffer, 0x10) != 0)
        Copy_Type_Name(BuildupFile, buffer, sizeof(BuildupFile));
    Load_Building_Images(Scenario_Theater());
    Read_Anim_Triple(art, ImageFile, "AnimIdle", AnimIdle);
    Read_Anim_Triple(art, ImageFile, "AnimActive", AnimActive);
    Read_Anim_Triple(art, ImageFile, "AnimAux1", AnimAux1);
    Read_Anim_Triple(art, ImageFile, "AnimAux2", AnimAux2);
    for (unsigned i = 0; i < sizeof(AnimKeys) / sizeof(AnimKeys[0]); i++)
        Read_Building_Anim(art, ImageFile, AnimKeys[i].Name, AnimKeys[i].Powered, Anims[AnimKeys[i].Slot]);
    // The turret anim's keys are in the rules section.
    Read_Building_Anim(ini, ID, "TurretAnim", false, Anims[ANIM_TURRET]);
    Upgrades = ini.Get_Int(ID, "Upgrades", Upgrades);
    NumberOfDocks = ini.Get_Int(ID, "NumberOfDocks", NumberOfDocks);
    for (int i = 0; i < NumberOfDocks && i < MAX_DOCKS; i++) {
        char entry[0x20];
        sprintf(entry, "DockingOffset%d", i);
        art.Get_Point3D(ImageFile, entry, DockingOffsets[i], DockingOffsets[i]);
    }
    return true;
}

void *Load_Alloc_Data(FileClass &file);  // Init.cpp, game.exe 0x00495230

// game.exe 0x00458CE0
SHPStruct const *BuildingTypeClass::Get_Image(void) const
{
    if (Image != 0 || !DemandLoad || ImageName[0] == 0)
        return Image;
    // The exe changes the type through its const-less vtable slot.
    BuildingTypeClass *self = const_cast<BuildingTypeClass *>(this);
    CCFileClass file(ImageName);
    self->Image = (SHPStruct const *)Load_Alloc_Data(file);
    if (Image == 0) {
        char name[0x14];
        strncpy(name, ImageName, 0x13);
        name[0x13] = 0;
        Generic_Name(name);
        CCFileClass generic(name);
        self->Image = (SHPStruct const *)Load_Alloc_Data(generic);
    }
    if (Image != 0)
        self->ImageAllocated = true;
    return Image;
}

// game.exe 0x00458EA0
void BuildingTypeClass::Load_Building_Images(TheaterType theater)
{
    if (!DemandLoadBuildup && BuildupFile[0] != 0) {
        SHPStruct const *shape = Retrieve_Theater_Shape(BuildupFile, theater);
        // The exe reads the file from disk (ReadWholeFile) when it is not
        // in a cached archive; the port looks only in the archives.
        Buildup = shape;
        if (shape != 0) {
            int frames = SHP_Get_Frame_Count(shape) / 2;
            if (Gate)
                frames = GateStages + 1;
            BuildupStart = 0;
            BuildupFrames = frames;
            // _ftol (0x0077F110) truncates.
            BuildupRate = frames > 0 ? (int)(Rule.BuildupTime * 900.0 / frames) : 1;
        }
    }

    CCINIClass &art = *ArtINI;
    char buffer[0x40];
    if (art.Get_String(ImageFile, "DeployingAnim", "", buffer, sizeof(buffer)) != 0)
        DeployingAnim = Retrieve_Theater_Shape(buffer, theater);
    if (art.Get_String(ImageFile, "RoofDeployingAnim", "", buffer, sizeof(buffer)) != 0)
        RoofDeployingAnim = Retrieve_Theater_Shape(buffer, theater);
    if (art.Get_String(ImageFile, "DoorAnim", "", buffer, sizeof(buffer)) != 0)
        DoorAnim = Retrieve_Theater_Shape(buffer, theater);
    if (art.Get_String(ImageFile, "UnderDoorAnim", "", buffer, sizeof(buffer)) != 0)
        UnderDoorAnim = Retrieve_Theater_Shape(buffer, theater);
    if (art.Get_String(ImageFile, "UnderRoofDoorAnim", "", buffer, sizeof(buffer)) != 0)
        UnderRoofDoorAnim = Retrieve_Theater_Shape(buffer, theater);
    if (art.Get_String(ImageFile, "SpecialZOverlay", "", buffer, sizeof(buffer)) != 0)
        SpecialZOverlay = Retrieve_Theater_Shape(buffer, theater);
    if (art.Get_String(ImageFile, "BibShape", "", buffer, sizeof(buffer)) != 0)
        BibShape = Retrieve_Theater_Shape(buffer, theater);

    // 0x004591xx: the building's own shape, art Image= (else ImageFile),
    // the theater's extension for Theater=yes, the theater letter for all.
    art.Get_String(ImageFile, "Image", "", buffer, sizeof(buffer));
    char const *base = buffer[0] != 0 ? buffer : ImageFile;
    char name[0x104];
    if (Theater && theater != THEATER_NONE)
        snprintf(name, sizeof(name), "%s.%s", base, Theaters[theater].Suffix);
    else
        snprintf(name, sizeof(name), "%s.SHP", base);
    Theater_Name(name, theater);
    Copy_Type_Name(ImageName, name, sizeof(ImageName));
    if (!DemandLoad) {
        if (ImageAllocated && Image != 0)
            delete[] (char *)Image;
        ImageAllocated = false;
        Image = (SHPStruct const *)MixFileClass::Retrieve(name);
        if (Image == 0) {
            Generic_Name(name);
            Copy_Type_Name(ImageName, name, sizeof(ImageName));
            Image = (SHPStruct const *)MixFileClass::Retrieve(name);
        }
    }
}

// game.exe 0x00458600 (BUILDNGZ.SHP, the two other shared shapes and
// the cloak surface of 0x00458510 follow with the drawing).
void BuildingTypeClass::Init(TheaterType theater)
{
    if (theater == THEATER_NONE)
        return;
    for (int i = 0; i < Array.Count(); i++) {
        BuildingTypeClass *type = Array[i];
        if (!type->Theater) {
            if (type->NewTheater) {
                if (type->DemandLoad) {
                    if (type->ImageAllocated && type->Image != 0)
                        delete[] (char *)type->Image;
                    type->Image = 0;
                    type->ImageAllocated = false;
                }
                if (type->DemandLoadBuildup) {
                    if (type->BuildupAllocated && type->Buildup != 0)
                        delete[] (char *)type->Buildup;
                    type->Buildup = 0;
                    type->BuildupAllocated = false;
                }
                type->Load_Building_Images(theater);
            }
            continue;
        }
        if (!type->DemandLoad)
            type->Image = Retrieve_Shape(type->ImageFile, Theaters[theater].Suffix);
        else
            type->Image = 0;
        if (!type->DemandLoadBuildup)
            type->Buildup = Retrieve_Shape(type->BuildupFile, Theaters[theater].Suffix);
        else
            type->Buildup = 0;
        if (type->Buildup != 0) {
            int frames = SHP_Get_Frame_Count(type->Buildup);
            type->BuildupStart = 0;
            type->BuildupFrames = frames;
            type->BuildupRate = frames != 0 ? 75 / frames : 1;
        }
    }
}

// ---------------------------------------------------------------------
// m5.4 production (Production.h): the buildup loaded on demand.

#include "Production.h"
#include "Scenario.h"

// game.exe 0x0045E790 (BuildingTypeClass vf30, Get_Buildup_Data,
// inferred name): with DemandLoadBuildup the buildup shape is read when a
// building first needs it (NAME + the theater letter, else 'G'), and the
// buildup's anim control set as 0x00458EA0 does. The exe reads the file
// whole (BuildupAllocated), as the port does.
SHPStruct const *Building_Type_Buildup(BuildingTypeClass *type)
{
    if (type == 0)
        return 0;
    if (type->Buildup != 0 || !type->DemandLoadBuildup || type->BuildupFile[0] == 0)
        return type->Buildup;
    // "%s.SHP" (0x007CED14), the theater letter (0x005D7BD0), read whole
    // (0x00495230); else the generic 'G' name (0x005D7C20).
    char name[0x104];
    snprintf(name, sizeof(name), "%s.SHP", type->BuildupFile);
    Theater_Name(name, (TheaterType)Scen.Theater);
    SHPStruct const *shape;
    {
        CCFileClass file(name);
        shape = (SHPStruct const *)Load_Alloc_Data(file);
    }
    if (shape == 0) {
        Generic_Name(name);
        CCFileClass generic(name);
        shape = (SHPStruct const *)Load_Alloc_Data(generic);
    }
    type->Buildup = shape;
    if (shape != 0) {
        type->BuildupAllocated = true;
        int frames = SHP_Get_Frame_Count(shape) / 2;
        if (type->Gate)
            frames = type->GateStages + 1;
        int rate = 1;
        if (frames > 0)
            rate = (int)(Rule.BuildupTime * 900.0 / frames);
        type->BuildupStart = 0;
        type->BuildupFrames = frames;
        type->BuildupRate = rate;
    }
    return shape;
}

// Port only (perf, Phase 5): starts reading, in the background, the
// buildup shape Building_Type_Buildup will load when the building is
// placed (the same file: the theater's name first, then the generic one;
// RA2PrefetchFile). On the G3 that read took 40-430 ms in the frame of
// the placement. No game state changes; the load itself is unchanged.
void Building_Type_Prefetch_Buildup(BuildingTypeClass const *type)
{
    if (type == 0 || type->Buildup != 0 || !type->DemandLoadBuildup || type->BuildupFile[0] == 0)
        return;
    char name[0x104];
    snprintf(name, sizeof(name), "%s.SHP", type->BuildupFile);
    Theater_Name(name, (TheaterType)Scen.Theater);
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1)
            Generic_Name(name);
        CCFileClass file(name);
        if (!file.Is_Available())
            continue;
        long size = file.Size();
        if (size > 0 && file.Open(READ)) {
            if (!file.Is_Resident())
                RA2PrefetchFile(file.Get_File_Handle(), (unsigned long)size);
            file.Close();
        }
        return;
    }
}
