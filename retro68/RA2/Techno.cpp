// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TechnoTypeClass of game.exe 1.006 (Techno.CPP; see Type.h). The techno
// instances (TechnoClass) follow with the game logic.

#include "Type.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "Externs.h"
#include "Hdata.h"
#include "Mixfile.h"
#include "ra2_platform.h"

namespace {

// The generic prerequisites of 0x0046C520 (the building heap index of a
// named building otherwise, BuildingTypeClass::Find_Index 0x004583D0).
struct GenericPrerequisite {
    char const *Name;
    int Value;
};
GenericPrerequisite const GenericPrerequisites[] = {
    {"POWER", -1}, {"FACTORY", -2}, {"BARRACKS", -3}, {"RADAR", -4}, {"TECH", -5}, {"PROC", -6},
};

void Read_Weapon(CCINIClass &ini, char const *section, char const *entry, WeaponTypeClass *&weapon)
{
    char buffer[0x80];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) != 0)
        weapon = WeaponTypeClass::Find_Or_Make(buffer);
}

// The art.ini part of one weapon slot: "<name>FLH" etc.
void Read_Weapon_Art(CCINIClass &art, char const *section, char const *flh, char const *length,
                     char const *thickness, char const *locked, WeaponStruct &weapon)
{
    art.Get_Point3D(section, flh, weapon.FLH, weapon.FLH);
    weapon.BarrelLength = art.Get_Int(section, length, weapon.BarrelLength);
    weapon.BarrelThickness = art.Get_Int(section, thickness, weapon.BarrelThickness);
    if (locked != 0)
        weapon.TurretLocked = art.Get_Bool(section, locked, weapon.TurretLocked);
}

} // namespace

// game.exe 0x0046C520 (inferred name CCINIClass::Get_Prerequisites).
void Read_Prerequisites(CCINIClass &ini, char const *section, char const *entry, TypeList<int> &list)
{
    char buffer[0x80];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return;
    list.Clear();
    for (char *name = strtok(buffer, ","); name != 0 && name[0] != 0; name = strtok(0, ",")) {
        int value = 0;
        bool generic = false;
        for (unsigned i = 0; i < sizeof(GenericPrerequisites) / sizeof(GenericPrerequisites[0]); i++) {
            if (_stricmp(name, GenericPrerequisites[i].Name) == 0) {
                value = GenericPrerequisites[i].Value;
                generic = true;
            }
        }
        if (!generic)
            value = BuildingTypeClass::Find_Index(name);
        if (generic || value != -1)
            list.Add(value);
    }
}

// game.exe 0x006D9B40 (the defaults of the fields the port keeps).
TechnoTypeClass::TechnoTypeClass(char const *name) :
    ObjectTypeClass(name),
    WalkRate(1),
    IdleRate(0),
    CloakingSpeed(0),
    SlowdownDistance(500),
    HoverAttack(false),
    BuildLimit(0),
    FireAngle(0),
    PipWrap(0),
    DeploysInto(0),
    UndeploysInto(0),
    NaturalParticleSystem(0),
    MovementZone(0),
    GuardRange(0),
    MinDebris(0),
    MaxDebris(0),
    Passengers(0),
    Sight(0),
    SensorsSight(0),
    NavalTargeting(0),
    LandTargeting(0),
    Cost(0),
    Soylent(0),
    FlightLevel(-1),
    TechLevel(0xFF),
    Speed(0),
    ThreatPosed(0),
    SpeedType(0),
    InitialAmmo(-1),
    Ammo(-1),
    Reload(0),
    UnloadingClass(0),
    Owner(0),
    AIBasePlanningSide(-1),
    StupidHunt(false),
    AllowedToStartInMultiplayer(true),  // 0x006D9B40 sets +0x5F1 = 1
    Points(0),
    ROT(0),
    DeathWeaponIndex(-1),
    DeathWeapon(0),
    TurretCount(0),
    WeaponCount(0),
    IsChargeTurret(false),
    ClearAllWeapons(false),
    HasTurretTooltips(false),
    Gunner(false),
    Spawns(0),
    SpawnsNumber(0),
    Spawned(false),
    Explodes(false),
    Turret(false),
    TurretSpins(false),
    Cloakable(false),
    Sensors(false),
    Crewed(false),
    Naval(false),
    Repairable(true),
    Invisible(false),
    RadarVisible(false),
    SelfHealing(false),
    Crusher(false),
    JumpJet(false),
    BalloonHover(false),
    Underwater(false),
    NoShadow(false),
    Organic(false),
    ConsideredAircraft(false),
    Trainable(false),
    IsTrain(false),
    IsDropship(false),
    Nominal(false),
    CanDisguise(false),
    IsSelectableCombatant(false),
    ZFudgeCliff(10),
    ZFudgeColumn(5),
    ZFudgeTunnel(10),
    ZFudgeBridge(0),
    JumpjetHeight(0),
    TurretOffset(0),
    RotCount(0),
    Remapable(false),
    Normalized(false),
    VisibleLoad(false),
    ShadowIndex(0),
    DisableVoxelCache(false),
    DisableShadowCache(false),
    Cameo(0),
    AltCameo(0),
    TurretNotExportedOnGround(false),
    VoxelScaleX(0.0),
    VoxelScaleY(0.0)
{
    RequiredHouses = 0;
    ForbiddenHouses = 0;
    Locomotor[0] = 0;
    PaletteFile[0] = 0;
    CameoFile[0] = 0;
    AltCameoFile[0] = 0;
    memset(Weapons, 0, sizeof(Weapons));
    memset(EliteWeapons, 0, sizeof(EliteWeapons));
    // 0x006DA0B0..: the ObjectTypeClass flag at +0x204 is set for technos.
    IsLogic = true;
}

TechnoTypeClass::~TechnoTypeClass(void)
{
}

// game.exe 0x006DAF60 (2574 lines in the decompiler). Read here, in the
// exe's order: every field that refers to another type (so the heaps get
// the exe's order), what placing and drawing a techno at rest needs, the
// production basics (cost, tech level, owners, prerequisites, build limit)
// and the weapon slots. Skipped (logged once by RulesClass): the voices
// and sounds but the first few, the locomotor physics (acceleration,
// weight, sizes), the VHP scan, debris maximums, the smoke offsets, the
// veteran/elite abilities, the AI coefficients, Category, the
// FiringSyncFrame/BurstDelay tables and the custom palette's ConvertClass
// (Palette= is kept by name).
bool TechnoTypeClass::Read_INI(CCINIClass &ini)
{
    if (!ObjectTypeClass::Read_INI(ini))
        return false;

    char buffer[0x80];
    LandTargeting = ini.Get_Int(ID, "LandTargeting", LandTargeting);
    NavalTargeting = ini.Get_Int(ID, "NavalTargeting", NavalTargeting);
    SpeedType = ini.Get_SpeedType(ID, "SpeedType", SpeedType);
    WalkRate = ini.Get_Int(ID, "WalkRate", WalkRate);
    IdleRate = ini.Get_Int(ID, "IdleRate", IdleRate);
    IsTrain = ini.Get_Bool(ID, "IsTrain", IsTrain);
    GuardRange = ini.Get_Lepton(ID, "GuardRange", GuardRange);
    Explodes = ini.Get_Bool(ID, "Explodes", Explodes);
    Read_Weapon(ini, ID, "DeathWeapon", DeathWeapon);
    FlightLevel = ini.Get_Int(ID, "FlightLevel", FlightLevel);
    IsDropship = ini.Get_Bool(ID, "IsDropship", IsDropship);
    // Locomotor= is a CLSID ("{4A582741-9839-11d1-B709-00A024DDAFD1}");
    // the exe parses it into a GUID (0x0050DA00).
    ini.Get_String(ID, "Locomotor", Locomotor, Locomotor, sizeof(Locomotor));
    CloakingSpeed = ini.Get_Int(ID, "CloakingSpeed", CloakingSpeed);
    SlowdownDistance = ini.Get_Int(ID, "SlowdownDistance", SlowdownDistance);
    HoverAttack = ini.Get_Bool(ID, "HoverAttack", HoverAttack);
    MaxDebris = ini.Get_Int(ID, "MaxDebris", MaxDebris);
    MinDebris = ini.Get_Int(ID, "MinDebris", MinDebris);
    Read_Type_List(ini, ID, "DebrisTypes", DebrisTypes);
    Read_Type_List(ini, ID, "DebrisAnims", DebrisAnims);
    HasTurretTooltips = ini.Get_Bool(ID, "HasTurretTooltips", HasTurretTooltips);
    TurretCount = ini.Get_Int(ID, "TurretCount", TurretCount);
    WeaponCount = ini.Get_Int(ID, "WeaponCount", WeaponCount);
    IsChargeTurret = ini.Get_Bool(ID, "IsChargeTurret", IsChargeTurret);
    ClearAllWeapons = ini.Get_Bool(ID, "ClearAllWeapons", ClearAllWeapons);
    if (TurretCount < 1) {
        if (!ClearAllWeapons) {
            Read_Weapon(ini, ID, "Primary", Weapons[0].WeaponType);
            Read_Weapon(ini, ID, "Secondary", Weapons[1].WeaponType);
            Read_Weapon(ini, ID, "ElitePrimary", EliteWeapons[0].WeaponType);
            Read_Weapon(ini, ID, "EliteSecondary", EliteWeapons[1].WeaponType);
        }
    } else {
        for (int i = 1; i <= WeaponCount && i <= MAX_WEAPONS; i++) {
            char entry[0x20];
            sprintf(entry, "Weapon%d", i);
            Read_Weapon(ini, ID, entry, Weapons[i - 1].WeaponType);
            sprintf(entry, "EliteWeapon%d", i);
            Read_Weapon(ini, ID, entry, EliteWeapons[i - 1].WeaponType);
        }
    }
    if (ClearAllWeapons) {
        Weapons[0].WeaponType = 0;
        Weapons[1].WeaponType = 0;
        EliteWeapons[0].WeaponType = 0;
        EliteWeapons[1].WeaponType = 0;
    }
    BuildLimit = ini.Get_Int(ID, "BuildLimit", BuildLimit);
    Read_Type_List(ini, ID, "Dock", Dock);
    if (ini.Get_String(ID, "DeploysInto", "", buffer, sizeof(buffer)) != 0)
        DeploysInto = BuildingTypeClass::Find_Or_Make(buffer);
    if (ini.Get_String(ID, "UndeploysInto", "", buffer, sizeof(buffer)) != 0)
        UndeploysInto = UnitTypeClass::Find_Or_Make(buffer);
    TurretSpins = ini.Get_Bool(ID, "TurretSpins", TurretSpins);
    Turret = ini.Get_Bool(ID, "Turret", Turret);
    Read_Type_List(ini, ID, "Explosion", Explosion);
    Read_Type_List(ini, ID, "DestroyAnim", DestroyAnim);
    if (ini.Get_String(ID, "NaturalParticleSystem", "", buffer, sizeof(buffer)) != 0)
        NaturalParticleSystem = ParticleSystemTypeClass::Find_Or_Make(buffer);
    Read_Type_List(ini, ID, "DamageParticleSystems", DamageParticleSystems);
    Read_Type_List(ini, ID, "DestroyParticleSystems", DestroyParticleSystems);
    Nominal = ini.Get_Bool(ID, "Nominal", Nominal);
    Cloakable = ini.Get_Bool(ID, "Cloakable", Cloakable);
    Sensors = ini.Get_Bool(ID, "Sensors", Sensors);
    PipWrap = ini.Get_Int(ID, "PipWrap", PipWrap);
    Read_Prerequisites(ini, ID, "Prerequisite", Prerequisite);
    Read_Prerequisites(ini, ID, "PrerequisiteOverride", PrerequisiteOverride);
    Sight = ini.Get_Int(ID, "Sight", Sight);
    SensorsSight = ini.Get_Int(ID, "SensorsSight", SensorsSight);
    CanDisguise = ini.Get_Bool(ID, "CanDisguise", CanDisguise);
    RequiredHouses = ini.Get_Owners(ID, "RequiredHouses", RequiredHouses);
    ForbiddenHouses = ini.Get_Owners(ID, "ForbiddenHouses", ForbiddenHouses);
    TechLevel = ini.Get_Int(ID, "TechLevel", TechLevel);
    // 0x006DCBF0: Speed= 0..100 as 0..255 (only when given).
    int speed = ini.Get_Int(ID, "Speed", -1);
    if (speed != -1) {
        if (speed > 99)
            speed = 100;
        if (speed < 1)
            speed = 0;
        speed = (speed << 8) / 100;
        Speed = speed > 0xFE ? 0xFF : speed;
    }
    Cost = ini.Get_Int(ID, "Cost", Cost);
    Soylent = ini.Get_Int(ID, "Soylent", Soylent);
    if (ini.Get_String(ID, "UnloadingClass", "", buffer, sizeof(buffer)) != 0)
        UnloadingClass = UnitTypeClass::Find_Or_Make(buffer);
    InitialAmmo = ini.Get_Int(ID, "InitialAmmo", InitialAmmo);
    Ammo = ini.Get_Int(ID, "Ammo", Ammo);
    Reload = ini.Get_Int(ID, "Reload", Reload);
    Points = ini.Get_Int(ID, "Points", Points);
    ThreatPosed = ini.Get_Int(ID, "ThreatPosed", ThreatPosed);
    Owner = ini.Get_Owners(ID, "Owner", Owner);
    AIBasePlanningSide = ini.Get_Int(ID, "AIBasePlanningSide", AIBasePlanningSide);
    Trainable = ini.Get_Bool(ID, "Trainable", Trainable);
    Crewed = ini.Get_Bool(ID, "Crewed", Crewed);
    Gunner = ini.Get_Bool(ID, "Gunner", Gunner);
    Naval = ini.Get_Bool(ID, "Naval", Naval);
    Repairable = ini.Get_Bool(ID, "Repairable", Repairable);
    Invisible = ini.Get_Bool(ID, "Invisible", Invisible);
    RadarVisible = ini.Get_Bool(ID, "RadarVisible", RadarVisible);
    SelfHealing = ini.Get_Bool(ID, "SelfHealing", SelfHealing);
    ROT = ini.Get_Int(ID, "ROT", ROT);
    Passengers = ini.Get_Int(ID, "Passengers", Passengers);
    FireAngle = ini.Get_Int(ID, "FireAngle", FireAngle);
    AllowedToStartInMultiplayer =
        ini.Get_Bool(ID, "AllowedToStartInMultiplayer", AllowedToStartInMultiplayer);
    StupidHunt = ini.Get_Bool(ID, "StupidHunt", StupidHunt);
    Crusher = ini.Get_Bool(ID, "Crusher", Crusher);
    Spawned = ini.Get_Bool(ID, "Spawned", Spawned);
    Underwater = ini.Get_Bool(ID, "Underwater", Underwater);
    BalloonHover = ini.Get_Bool(ID, "BalloonHover", BalloonHover);
    if (ini.Get_String(ID, "Spawns", "", buffer, sizeof(buffer)) != 0)
        Spawns = AircraftTypeClass::Find_Or_Make(buffer);
    SpawnsNumber = ini.Get_Int(ID, "SpawnsNumber", SpawnsNumber);
    ConsideredAircraft = ini.Get_Bool(ID, "ConsideredAircraft", ConsideredAircraft);
    Organic = ini.Get_Bool(ID, "Organic", Organic);
    NoShadow = ini.Get_Bool(ID, "NoShadow", NoShadow);
    JumpjetHeight = ini.Get_Int(ID, "JumpjetHeight", JumpjetHeight);
    JumpJet = ini.Get_Bool(ID, "JumpJet", JumpJet);
    ZFudgeCliff = ini.Get_Int(ID, "ZFudgeCliff", ZFudgeCliff);
    ZFudgeColumn = ini.Get_Int(ID, "ZFudgeColumn", ZFudgeColumn);
    ZFudgeTunnel = ini.Get_Int(ID, "ZFudgeTunnel", ZFudgeTunnel);
    ZFudgeBridge = ini.Get_Int(ID, "ZFudgeBridge", ZFudgeBridge);
    IsSelectableCombatant = ini.Get_Bool(ID, "IsSelectableCombatant", IsSelectableCombatant);

    // The art part. 0x006DD8F8: the shape again, plainly ImageFile.SHP
    // (no theater rule: the theater ones come from Init(theater)).
    CCINIClass &art = *ArtINI;
    if (ImageAllocated && Image != 0)
        delete[] (char *)Image;
    Image = 0;
    ImageAllocated = false;
    Image = Retrieve_Shape(ImageFile);
    art.Get_String(ImageFile, "Palette", "", PaletteFile, sizeof(PaletteFile));
    TurretOffset = art.Get_Int(ImageFile, "TurretOffset", TurretOffset);
    RotCount = art.Get_Int(ImageFile, "RotCount", RotCount);
    Remapable = art.Get_Bool(ImageFile, "Remapable", Remapable);
    Normalized = art.Get_Bool(ImageFile, "Normalized", Normalized);
    VisibleLoad = art.Get_Bool(ImageFile, "VisibleLoad", VisibleLoad);
    ShadowIndex = art.Get_Int(ImageFile, "ShadowIndex", ShadowIndex);
    DisableVoxelCache = art.Get_Bool(ImageFile, "DisableVoxelCache", DisableVoxelCache);
    DisableShadowCache = art.Get_Bool(ImageFile, "DisableShadowCache", DisableShadowCache);
    // 0x006DDA9C: the cameo, else XXICON.SHP (both only when not yet set).
    if (art.Get_String(ImageFile, "Cameo", "", buffer, 0x19) != 0) {
        Copy_Type_Name(CameoFile, buffer, sizeof(CameoFile));
        if (Cameo == 0)
            Cameo = Retrieve_Shape(CameoFile);
    }
    if (Cameo == 0)
        Cameo = (SHPStruct const *)MixFileClass::Retrieve("XXICON.SHP");
    if (art.Get_String(ImageFile, "AltCameo", "", buffer, 0x19) != 0) {
        Copy_Type_Name(AltCameoFile, buffer, sizeof(AltCameoFile));
        if (AltCameo == 0)
            AltCameo = Retrieve_Shape(AltCameoFile);
    }
    if (TurretCount < 1) {
        Read_Weapon_Art(art, ImageFile, "PrimaryFireFLH", "PBarrelLength", "PBarrelThickness", 0, Weapons[0]);
        Read_Weapon_Art(art, ImageFile, "SecondaryFireFLH", "SBarrelLength", "SBarrelThickness", 0, Weapons[1]);
        Read_Weapon_Art(art, ImageFile, "ElitePrimaryFireFLH", "ElitePBarrelLength", "ElitePBarrelThickness", 0,
                        EliteWeapons[0]);
        Read_Weapon_Art(art, ImageFile, "EliteSecondaryFireFLH", "EliteSBarrelLength", "EliteSBarrelThickness", 0,
                        EliteWeapons[1]);
    } else {
        for (int i = 1; i <= WeaponCount && i <= MAX_WEAPONS; i++) {
            char prefix[0x20], flh[0x30], length[0x30], thickness[0x30], locked[0x30];
            sprintf(prefix, "Weapon%d", i);
            sprintf(flh, "%sFLH", prefix);
            sprintf(length, "%sBarrelLength", prefix);
            sprintf(thickness, "%sBarrelThickness", prefix);
            sprintf(locked, "%sTurretLocked", prefix);
            Read_Weapon_Art(art, ImageFile, flh, length, thickness, locked, Weapons[i - 1]);
            sprintf(prefix, "EliteWeapon%d", i);
            sprintf(flh, "%sFLH", prefix);
            sprintf(length, "%sBarrelLength", prefix);
            sprintf(thickness, "%sBarrelThickness", prefix);
            sprintf(locked, "%sTurretLocked", prefix);
            Read_Weapon_Art(art, ImageFile, flh, length, thickness, locked, EliteWeapons[i - 1]);
        }
    }
    TurretNotExportedOnGround = art.Get_Bool(ImageFile, "TurretNotExportedOnGround", TurretNotExportedOnGround);
    // MovementZone comes from the rules section again (0x0046A300).
    MovementZone = ini.Get_MovementZone(ID, "MovementZone", MovementZone);

    if (Voxel) {
        Load_Voxel();
    } else if (Turret && What_Am_I() == RTTI_UNITTYPE) {
        // game.exe 0x005D72B0: an SHP unit's voxel turret (IMAGETUR).
        char name[0x40];
        snprintf(name, sizeof(name), "%sTUR", ImageFile);
        Voxel_Load(TurretVoxel, name);
    }
    // 0x006DDF..: the first section's sizes as the voxel scale.
    int size[3];
    if (Voxel_Section_Size(MainVoxel, 0, size)) {
        VoxelScaleX = size[1];
        VoxelScaleY = size[0];
    }
    return true;
}

// ---------------------------------------------------------------------
// TechnoClass (m4.4: see Techno.h).

#include "Hdata.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Scenario.h"
#include "Techno.h"
// m5.1
#include "Event.h"
#include "Logic.h"
#include "Queue.h"
#include "Target.h"

int Random_Draws(void)
{
    return (int)Scen.Random.Draws;
}

// game.exe 0x006C0CD0
TechnoClass::TechnoClass(HouseClass *house) :
    TarCom(0),
    SuspendedTarCom(0),
    ArchiveTarget(0),
    Destination(0),
    IsTethered(false),
    IsDiscoveredByPlayer(false),
    House(house),
    Group(-1),
    LastSightRange(0),
    RandomValue(0),
    IsWithinUsableArea(false),
    Veterancy(0)
{
    // m5.1: into the unique ID table (the derived constructors do it in
    // the exe, 0x004FF640 and the others).
    Unique_ID_Register(this);
    // 0x006C12AA: the last thing the constructor does.
    RandomValue = (unsigned short)Scen.Random.Random();
    RandomDraw = Random_Draws() - 1;
}

TechnoClass::~TechnoClass(void)
{
    // m5.1: out of the ID table; the pointers to it are announced
    // expired (AnnounceExpiredPointer, Logic.cpp).
    Unique_ID_Unregister(this);
    Detach_All(this, true);
}

ObjectTypeClass const *TechnoClass::Class_Of(void) const
{
    return Techno_Type_Class();
}

// game.exe 0x006C4610
bool TechnoClass::Unlimbo(CoordStruct const &coord, int dir)
{
    IsWithinUsableArea = Map.Is_Within_Usable_Area(Coord_Cell(coord), false);
    if (!ObjectClass::Unlimbo(coord, dir))
        return false;
    if (!IsActive)
        return true;
    Look();
    Map.Reveal_Area3(Coord, 0, LastSightRange + 3);
    // The sensors (BombListClass::AddDetector) and 0x004ED610 follow with
    // the game loop.
    short facing = (short)((dir & 0xFF) << 8);
    PrimaryFacing.Set(facing);
    TurretFacing.Set(facing);
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type != 0)
        TurretFacing.Set_ROT(type->ROT);
    Enter_Idle_Mode(true);
    return true;
}

// vtable +0x418 (the sight part; the exe's function is not analysed
// yet). The reference keeps +0x1F4 = 0 for the objects of the passive
// map houses (Neutral, Special) and the type's Sight for the players'
// ones; the port does the same.
void TechnoClass::Look(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    int sight = type != 0 ? type->Sight : 0;
    if (House != 0 && House->Type != 0 && House->Type->MultiplayPassive)
        return;
    LastSightRange = sight;
    if (sight > 0)
        Map.Sight_From(Coord, sight, House);
}

// vtable +0x414 (m5.1: queued, as the exe's overrides end with
// QueueMission; Commence starts it on the object's next AI)
void TechnoClass::Enter_Idle_Mode(bool initial)
{
    Queue_Mission(MISSION_GUARD, false);
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the techno's logic, orders and targets.

// game.exe 0x006C74C0 (partial, see Techno.h)
void TechnoClass::AI(void)
{
    // Every 16 frames (Frame & 0x8000000F == 0), unless capturing or
    // sabotaging: a target that is no longer valid (in limbo, not
    // active, no strength) is dropped (the exe's test 0x006CF130 and the
    // cloak test are partly ported).
    if ((Frame & 0xF) == 0 && Mission != MISSION_CAPTURE && Mission != MISSION_SABOTAGE
        && TarCom != 0 && Is_Object_RTTI(TarCom->What_Am_I())) {
        ObjectClass *object = static_cast<ObjectClass *>(TarCom);
        if (object->IsInLimbo || !object->IsActive || object->Strength <= 0)
            Assign_Target(0);
    }
    MissionClass::AI();
    // The targeting timer (+0x148; 0x006C7AC0): m5.3.
    AI_Targeting();
    if (!IsActive)
        return;
}

// vtable +0x28
void TechnoClass::Detach(AbstractClass *target, bool all)
{
    if (TarCom == target)
        TarCom = 0;
    if (SuspendedTarCom == target)
        SuspendedTarCom = 0;
    if (ArchiveTarget == target)
        ArchiveTarget = 0;
    if (Destination == target)
        Destination = 0;
    RadioClass::Detach(target, all);
}

// game.exe 0x006C91C0
bool TechnoClass::Select(void)
{
    if (!IsDiscoveredByPlayer && (House == 0 || House != PlayerPtr))
        return false;
    return ObjectClass::Select();
}

// TechnoClass 0x006CCCE0 / FootClass 0x004CC650 (partial): an own foot
// object moves to a cell on the map.
int TechnoClass::What_Action(CellStruct const &cell)
{
    if (House == 0 || House != PlayerPtr)
        return ACTION_NONE;
    RTTIType rtti = What_Am_I();
    if (rtti != RTTI_UNIT && rtti != RTTI_INFANTRY && rtti != RTTI_AIRCRAFT)
        return ACTION_NONE;
    if (!Map.Coordinates_Legal(cell))
        return ACTION_NOMOVE;
    return ACTION_MOVE;
}

// TechnoClass 0x006CC5D0 (partial): an enemy object is attacked when the
// type has a weapon; an own selectable one is selected.
int TechnoClass::What_Action(ObjectClass *object)
{
    if (object == 0)
        return ACTION_NONE;
    HouseClass *owner = object->Owner();
    if (owner != 0 && House != 0 && !House->Is_Ally(owner) && House == PlayerPtr) {
        TechnoTypeClass const *type = Techno_Type_Class();
        if (type != 0 && type->Weapons[0].WeaponType != 0)
            return ACTION_ATTACK;
    }
    if (object->Is_Selectable())
        return ACTION_SELECT;
    return ACTION_NONE;
}

// FootClass 0x004C69F0 (Move: the move flash anim and the nearby cell
// 0x004CCA40 are not ported) for a cell.
bool TechnoClass::Active_Click_With(int action, CellStruct const &cell)
{
    if (What_Action(cell) != action && action != ACTION_MOVE)
        return false;
    CellClass *target = Map[cell];
    if (target == 0)
        return false;
    switch (action) {
    case ACTION_MOVE:
    case ACTION_NOMOVE:
        Player_Assign_Mission(MISSION_MOVE, 0, target, 0);
        return true;
    case ACTION_ATTACK:
        Player_Assign_Mission(MISSION_ATTACK, target, 0, 0);
        return true;
    default:
        return false;
    }
}

// FootClass 0x004C61A0 (Attack and Select) for an object.
bool TechnoClass::Active_Click_With(int action, ObjectClass *object)
{
    if (object == 0)
        return false;
    switch (action) {
    case ACTION_ATTACK:
        Player_Assign_Mission(MISSION_ATTACK, object, 0, 0);
        return true;
    case ACTION_MOVE:
    case ACTION_NOMOVE:
        Player_Assign_Mission(MISSION_MOVE, 0, Map[object->Get_Cell()], 0);
        return true;
    default:
        return false;
    }
}

// game.exe 0x006CC2A0 (the attack-move switch 0x006F6670 and the planning
// mode are not ported; the voice not either). The event goes in through
// 0x006233A0.
void TechnoClass::Player_Assign_Mission(MissionType mission, AbstractClass *target,
                                        AbstractClass *destination, AbstractClass *follow)
{
    if (PlayerPtr == 0)
        return;
    EventClass event(PlayerPtr->ArrayIndex, TargetClass(this), mission, TargetClass(target),
                     TargetClass(destination), TargetClass(follow));
    Queue_Out_Event(event);
}

// game.exe 0x006CC510
bool TechnoClass::Queue_Event(int type)
{
    if (PlayerPtr == 0)
        return false;
    EventClass event(PlayerPtr->ArrayIndex, (EventType)type, TargetClass(this));
    Queue_Out_Event(event);
    return true;
}

// game.exe 0x006C9AF0 (partial)
void TechnoClass::Assign_Target(AbstractClass *target)
{
    if (target == TarCom)
        return;
    AbstractClass *result = target;
    if (target == this) {
        result = Map[Get_Cell()];
    } else if (target != 0 && Is_Object_RTTI(target->What_Am_I())) {
        ObjectClass *object = static_cast<ObjectClass *>(target);
        if (!object->IsActive || object->Strength == 0)
            result = 0;
    }
    TarCom = result;
}

// vtable +0x410 (see Techno.h: the port's default stores it).
void TechnoClass::Assign_Destination(AbstractClass *target, bool)
{
    Destination = target;
}

// game.exe 0x006D8EB0
MissionType TechnoClass::Mission_From_Event(EventClass const &event)
{
    return (MissionType)(signed char)event.Data[EventClass::OFS_MISSION];
}
