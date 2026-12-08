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
#include "Super.h"  // m5.9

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

// ---- m5.3 finishing (combat) ----
// game.exe 0x00713300 (the ability index of a name, -1 for none; the
// names at 0x007F9978): every name of the comma list sets its byte.
static void Read_Abilities(CCINIClass &ini, char const *section, char const *entry, bool *abilities)
{
    static char const *const names[TechnoTypeClass::ABILITY_COUNT] = {
        "FASTER", "STRONGER", "FIREPOWER", "SCATTER", "ROF", "SIGHT", "CLOAK", "TIBERIUM_PROOF",
        "VEIN_PROOF", "SELF_HEAL", "EXPLODES", "RADAR_INVISIBLE", "SENSORS", "FEARLESS", "C4",
        "TIBERIUM_HEAL", "GUARD_AREA", "CRUSHER"};
    char buffer[512];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return;
    for (char *token = strtok(buffer, ","); token != 0; token = strtok(0, ",")) {
        while (*token == ' ' || *token == '\t')
            token++;
        for (int a = 0; a < TechnoTypeClass::ABILITY_COUNT; a++)
            if (strcasecmp(names[a], token) == 0)
                abilities[a] = true;
    }
}

// A comma list of numbers (DebrisMaximums=).
static void Read_Int_List(CCINIClass &ini, char const *section, char const *entry, TypeList<int> &list)
{
    char buffer[256];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return;
    list.Clear();
    for (char *token = strtok(buffer, ","); token != 0; token = strtok(0, ","))
        list.Add(atoi(token));
}
// ---- end ----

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
    DeaccelerationFactor(0.002),  // m5.2-D
    AccelerationFactor(0.03),     // m5.2-D
    Accelerates(true),            // m5.2-D
    HoverAttack(false),
    BuildLimit(0x7FFFFFFF),  // m5.4: the exe default (0x006D9D46)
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
    LeadershipRating(5),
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
    OpportunityFire(false),  // Phase 7 m7.4 (0x006D9B40)
    CanPassiveAquire(true),
    NoAutoFire(false),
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
    // ---- m5.7-rocket ----
    SpawnRegenRate(0),
    SpawnReloadRate(0),
    MissileSpawn(false),
    // ---- end ----
#if RA2_YURI
    Enslaves(0),  // Phase 9 m9.3
    SlavesNumber(0),
    SlaveRegenRate(0),
    SlaveReloadRate(0),
    Slaved(false),
    ResourceGatherer(false),
    ResourceDestination(false),
#endif
    Explodes(false),
    Turret(false),
    TurretSpins(false),
    Cloakable(false),
    ImmuneToPsionics(false),  // Phase 7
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
    Trainable(true),  // Phase 5 finishing (skirmish-start): 0x006D9B40 sets +0xA9A to 1
    IsTrain(false),
    IsDropship(false),
    Nominal(false),
    CanDisguise(false),
    DetectDisguise(false),
    IsSelectableCombatant(false),
    ZFudgeCliff(10),
    ZFudgeColumn(5),
    ZFudgeTunnel(10),
    ZFudgeBridge(0),
    JumpjetHeight(500),  // m5.7-jumpjet: 500 as in 0x006D9B40 (was 0)
    RollAngle(0.5235987755982988),  // m5.7
    PitchSpeed(0.25),
    PitchAngle(0.3490658503988659),
    // ---- m5.7-jumpjet ----
    JumpjetTurnRate(4),
    JumpjetSpeed(14),
    JumpjetClimb(5.0f),
    JumpjetCrash(5.0f),
    JumpjetAccel(2.0f),
    JumpjetWobbles(0.15f),
    JumpjetNoWobbles(false),
    JumpjetDeviation(40),
    // ---- end ----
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
    VoxelScaleY(0.0),
    Storage(0),        // m5.8
    Teleporter(false)
{
    RequiredHouses = 0xFFFFFFFFu;   // m5.4: -1 (0x006DA4FD), "every house"
    ForbiddenHouses = 0xFFFFFFFFu;  // m5.4: -1, "none"
    Locomotor[0] = 0;
    PaletteFile[0] = 0;
    // ---- m5.7-transport ----
    Size = 1.0;
    SizeLimit = 0.0;
    // ---- end ----
    CameoFile[0] = 0;
    AltCameoFile[0] = 0;
    memset(Weapons, 0, sizeof(Weapons));
    memset(EliteWeapons, 0, sizeof(EliteWeapons));
    // 0x006DA0B0..: the ObjectTypeClass flag at +0x204 is set for technos.
    IsLogic = true;
    // m5.3 finishing (combat): no abilities by default.
    memset(VeteranAbilities, 0, sizeof(VeteranAbilities));
    memset(EliteAbilities, 0, sizeof(EliteAbilities));
    // m6.3: the single sounds start at -1 (0x006D9EE9..0x006D9F5B).
    AuxSound1 = AuxSound2 = CreateSound = DamageSound = -1;
    ImpactWaterSound = ImpactLandSound = CrashingSound = SinkingSound = -1;
    VoiceFalling = VoiceCrashing = VoiceSinking = VoiceEnter = VoiceCapture = -1;
    TurretRotateSound = EnterTransportSound = LeaveTransportSound = -1;
    DeploySound = UndeploySound = ChronoInSound = ChronoOutSound = -1;
#if RA2_YURI
    // m9.3: gamemd.exe 0x00710B00 (+0xCD5.. 0, +0x5B0 -1, +0x5EF 0).
    IsGattling = false;
    WeaponStages = RateUp = RateDown = 0;
    memset(WeaponStage, 0, sizeof(WeaponStage));
    memset(EliteStage, 0, sizeof(EliteStage));
    MindClearedSound = -1;
    Drainable = false;
    MindControlRingOffset = 0x8C;
#endif
    All().Add(this);  // campaign pass 2: 0x006DA673 (0x00A40AB8)
}

TechnoTypeClass::~TechnoTypeClass(void)
{
    All().Remove(this);  // campaign pass 2: 0x006DA9E9
}

// ---- campaign pass 2 ----
TypeList<TechnoTypeClass *> &TechnoTypeClass::All(void)
{
    static TypeList<TechnoTypeClass *> *list = new TypeList<TechnoTypeClass *>;
    return *list;
}
// ---- end ----

// ---- Phase 7 (agent D): TechnoTypeClass's part of the save games ----
#include "PersistList.h"

// Load 0x006DE260 / Save 0x006DEC10: after the image (ObjectTypeClass's
// Load 0x005D7C30 / Save 0x005D7E60 add nothing) 18 vectors, each a u32
// count and 4-byte items, in this order: Dock (+0x3AC), DebrisTypes
// (+0x2E4), DebrisAnims (+0x510), VoiceSelect (+0x3D0), VoiceMove,
// VoiceAttack, VoiceSpecialAttack, VoiceDie, VoiceFeedback, MoveSound,
// DieSound (+0x3EC .. +0x494), Explosion (+0x644), DestroyAnim (+0x660),
// DebrisMaximums (+0x300), Prerequisite (+0x560), PrerequisiteOverride
// (+0x57C), DamageParticleSystems (+0x68C), DestroyParticleSystems
// (+0x6A8). Rules data the port reads from the INI files: dropped on load,
// the port's lists on save.
bool TechnoTypeClass::Persist_Extra(PersistStream &stream)
{
    Persist_Type_Ptr_List(stream, Dock);
    Persist_Type_Ptr_List(stream, DebrisTypes);
    Persist_Type_Ptr_List(stream, DebrisAnims);
    Persist_Type_Int_List(stream, VoiceSelect);
    Persist_Type_Int_List(stream, VoiceMove);
    Persist_Type_Int_List(stream, VoiceAttack);
    Persist_Type_Int_List(stream, VoiceSpecialAttack);
    Persist_Type_Int_List(stream, VoiceDie);
    Persist_Type_Int_List(stream, VoiceFeedback);
    Persist_Type_Int_List(stream, MoveSound);
    Persist_Type_Int_List(stream, DieSound);
#if RA2_YURI
    // gamemd.exe 0x00716DC0: two more lists here (+0x4F4, +0x510; not
    // kept by the port), then the rest at gamemd.exe's offsets.
    Persist_Unkept_List(stream, 4);
    Persist_Unkept_List(stream, 4);
#endif
    Persist_Type_Ptr_List(stream, Explosion);
    Persist_Type_Ptr_List(stream, DestroyAnim);
    Persist_Type_Int_List(stream, DebrisMaximums);
    Persist_Type_Int_List(stream, Prerequisite);
    Persist_Type_Int_List(stream, PrerequisiteOverride);
    Persist_Type_Ptr_List(stream, DamageParticleSystems);
    Persist_Type_Ptr_List(stream, DestroyParticleSystems);
    return !stream.Failed;
}
// ---- end Phase 7 (agent D) ----

// game.exe 0x006DAF60 (2574 lines in the decompiler). Read here, in the
// exe's order: every field that refers to another type (so the heaps get
// the exe's order), what placing and drawing a techno at rest needs, the
// production basics (cost, tech level, owners, prerequisites, build limit)
// and the weapon slots, the voices and sounds (m6.3). Skipped (logged once
// by RulesClass): the locomotor physics (acceleration,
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
    LeadershipRating = ini.Get_Int(ID, "LeadershipRating", LeadershipRating);
    NavalTargeting = ini.Get_Int(ID, "NavalTargeting", NavalTargeting);
    SpeedType = ini.Get_SpeedType(ID, "SpeedType", SpeedType);
    WalkRate = ini.Get_Int(ID, "WalkRate", WalkRate);
    IdleRate = ini.Get_Int(ID, "IdleRate", IdleRate);
    IsTrain = ini.Get_Bool(ID, "IsTrain", IsTrain);
    GuardRange = ini.Get_Lepton(ID, "GuardRange", GuardRange);
    // Phase 7 m7.4: the auto-targeting flags (0x006DAF60).
    OpportunityFire = ini.Get_Bool(ID, "OpportunityFire", OpportunityFire);
    CanPassiveAquire = ini.Get_Bool(ID, "CanPassiveAquire", CanPassiveAquire);
    NoAutoFire = ini.Get_Bool(ID, "NoAutoFire", NoAutoFire);
    Explodes = ini.Get_Bool(ID, "Explodes", Explodes);
    Read_Weapon(ini, ID, "DeathWeapon", DeathWeapon);
    FlightLevel = ini.Get_Int(ID, "FlightLevel", FlightLevel);
    IsDropship = ini.Get_Bool(ID, "IsDropship", IsDropship);
    // Locomotor= is a CLSID ("{4A582741-9839-11d1-B709-00A024DDAFD1}");
    // the exe parses it into a GUID (0x0050DA00).
    ini.Get_String(ID, "Locomotor", Locomotor, Locomotor, sizeof(Locomotor));
    CloakingSpeed = ini.Get_Int(ID, "CloakingSpeed", CloakingSpeed);
    SlowdownDistance = ini.Get_Int(ID, "SlowdownDistance", SlowdownDistance);
    // m5.2-D: the acceleration (0x006DAF60 reads them after SlowdownDistance).
    DeaccelerationFactor = ini.Get_Double(ID, "DeaccelerationFactor", DeaccelerationFactor);
    AccelerationFactor = ini.Get_Double(ID, "AccelerationFactor", AccelerationFactor);
    Accelerates = ini.Get_Bool(ID, "Accelerates", Accelerates);
    // m5.2-D end
    HoverAttack = ini.Get_Bool(ID, "HoverAttack", HoverAttack);
    MaxDebris = ini.Get_Int(ID, "MaxDebris", MaxDebris);
    MinDebris = ini.Get_Int(ID, "MinDebris", MinDebris);
    Read_Type_List(ini, ID, "DebrisTypes", DebrisTypes);
    // m6.3: the voices and sounds, in the exe's order (0x006DB8E7..
    // 0x006DC2D4; they make no heap objects, so their place among the
    // other keys does not matter).
    Read_Sound_List(ini, ID, "VoiceMove", VoiceMove);
    Read_Sound_List(ini, ID, "VoiceSelect", VoiceSelect);
    Read_Sound_List(ini, ID, "VoiceAttack", VoiceAttack);
    Read_Sound_List(ini, ID, "VoiceSpecialAttack", VoiceSpecialAttack);
    Read_Sound_List(ini, ID, "VoiceDie", VoiceDie);
    Read_Sound_List(ini, ID, "VoiceFeedback", VoiceFeedback);
    AuxSound1 = Read_Sound(ini, ID, "AuxSound1", AuxSound1);
    AuxSound2 = Read_Sound(ini, ID, "AuxSound2", AuxSound2);
    CreateSound = Read_Sound(ini, ID, "CreateSound", CreateSound);
    DamageSound = Read_Sound(ini, ID, "DamageSound", DamageSound);
    ImpactWaterSound = Read_Sound(ini, ID, "ImpactWaterSound", ImpactWaterSound);
    ImpactLandSound = Read_Sound(ini, ID, "ImpactLandSound", ImpactLandSound);
    CrashingSound = Read_Sound(ini, ID, "CrashingSound", CrashingSound);
    SinkingSound = Read_Sound(ini, ID, "SinkingSound", SinkingSound);
    VoiceFalling = Read_Sound(ini, ID, "VoiceFalling", VoiceFalling);
    VoiceCrashing = Read_Sound(ini, ID, "VoiceCrashing", VoiceCrashing);
    VoiceSinking = Read_Sound(ini, ID, "VoiceSinking", VoiceSinking);
    VoiceEnter = Read_Sound(ini, ID, "VoiceEnter", VoiceEnter);
    VoiceCapture = Read_Sound(ini, ID, "VoiceCapture", VoiceCapture);
    TurretRotateSound = Read_Sound(ini, ID, "TurretRotateSound", TurretRotateSound);
    EnterTransportSound = Read_Sound(ini, ID, "EnterTransportSound", EnterTransportSound);
    LeaveTransportSound = Read_Sound(ini, ID, "LeaveTransportSound", LeaveTransportSound);
    Read_Sound_List(ini, ID, "MoveSound", MoveSound);
    Read_Sound_List(ini, ID, "DieSound", DieSound);
    DeploySound = Read_Sound(ini, ID, "DeploySound", DeploySound);
    UndeploySound = Read_Sound(ini, ID, "UndeploySound", UndeploySound);
    ChronoInSound = Read_Sound(ini, ID, "ChronoInSound", ChronoInSound);
    ChronoOutSound = Read_Sound(ini, ID, "ChronoOutSound", ChronoOutSound);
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
    // m5.8 (0x006DAF60: +0x6FC, +0xAE0)
    Storage = ini.Get_Int(ID, "Storage", Storage);
    Teleporter = ini.Get_Bool(ID, "Teleporter", Teleporter);
#if RA2_YURI
    Read_YR_INI(ini);  // m9.3 (TechnoYR.cpp)
#endif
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
    ImmuneToPsionics = ini.Get_Bool(ID, "ImmuneToPsionics", ImmuneToPsionics);  // Phase 7 (+0xAFD)
    Sensors = ini.Get_Bool(ID, "Sensors", Sensors);
    PipWrap = ini.Get_Int(ID, "PipWrap", PipWrap);
    Read_Prerequisites(ini, ID, "Prerequisite", Prerequisite);
    Read_Prerequisites(ini, ID, "PrerequisiteOverride", PrerequisiteOverride);
    Sight = ini.Get_Int(ID, "Sight", Sight);
    SensorsSight = ini.Get_Int(ID, "SensorsSight", SensorsSight);
    CanDisguise = ini.Get_Bool(ID, "CanDisguise", CanDisguise);
    DetectDisguise = ini.Get_Bool(ID, "DetectDisguise", DetectDisguise);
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
    // ---- m5.3 finishing (combat) ----
    Read_Abilities(ini, ID, "VeteranAbilities", VeteranAbilities);
    Read_Abilities(ini, ID, "EliteAbilities", EliteAbilities);
    Read_Int_List(ini, ID, "DebrisMaximums", DebrisMaximums);
    // ---- end ----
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
    // ---- m5.7-rocket ----
    SpawnRegenRate = ini.Get_Int(ID, "SpawnRegenRate", SpawnRegenRate);
    SpawnReloadRate = ini.Get_Int(ID, "SpawnReloadRate", SpawnReloadRate);
    MissileSpawn = ini.Get_Bool(ID, "MissileSpawn", MissileSpawn);
    // ---- end ----
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x00712170 (0x007143CA ResourceGatherer /
    // ResourceDestination; 0x00714DC2 on Slaved, Enslaves, SlaveRegenRate,
    // SlavesNumber, SlaveReloadRate).
    ResourceGatherer = ini.Get_Bool(ID, "ResourceGatherer", ResourceGatherer);
    ResourceDestination = ini.Get_Bool(ID, "ResourceDestination", ResourceDestination);
    Slaved = ini.Get_Bool(ID, "Slaved", Slaved);
    if (ini.Get_String(ID, "Enslaves", "", buffer, sizeof(buffer)) != 0)
        Enslaves = InfantryTypeClass::Find_Or_Make(buffer);
    SlaveRegenRate = ini.Get_Int(ID, "SlaveRegenRate", SlaveRegenRate);
    SlavesNumber = ini.Get_Int(ID, "SlavesNumber", SlavesNumber);
    SlaveReloadRate = ini.Get_Int(ID, "SlaveReloadRate", SlaveReloadRate);
#endif
    ConsideredAircraft = ini.Get_Bool(ID, "ConsideredAircraft", ConsideredAircraft);
    Organic = ini.Get_Bool(ID, "Organic", Organic);
    NoShadow = ini.Get_Bool(ID, "NoShadow", NoShadow);
    JumpjetHeight = ini.Get_Int(ID, "JumpjetHeight", JumpjetHeight);
    // m5.7: 0x006DAF60 (after IsDropship); -1.0 keeps the default.
    {
        double v = ini.Get_Double(ID, "PitchAngle", -1.0);
        if (v != -1.0)
            PitchAngle = v * 0.017453292519943295;
        v = ini.Get_Double(ID, "RollAngle", -1.0);
        if (v != -1.0)
            RollAngle = v * 0.017453292519943295;
        PitchSpeed = ini.Get_Double(ID, "PitchSpeed", PitchSpeed);
    }
    JumpJet = ini.Get_Bool(ID, "JumpJet", JumpJet);
    // ---- m5.7-jumpjet ----
    JumpjetTurnRate = ini.Get_Int(ID, "JumpjetTurnRate", JumpjetTurnRate);
    JumpjetSpeed = ini.Get_Int(ID, "JumpjetSpeed", JumpjetSpeed);
    JumpjetClimb = (float)ini.Get_Double(ID, "JumpjetClimb", JumpjetClimb);
    JumpjetCrash = (float)ini.Get_Double(ID, "JumpjetCrash", JumpjetCrash);
    JumpjetAccel = (float)ini.Get_Double(ID, "JumpjetAccel", JumpjetAccel);
    JumpjetWobbles = (float)ini.Get_Double(ID, "JumpjetWobbles", JumpjetWobbles);
    JumpjetNoWobbles = ini.Get_Bool(ID, "JumpjetNoWobbles", JumpjetNoWobbles);
    JumpjetDeviation = ini.Get_Int(ID, "JumpjetDeviation", JumpjetDeviation);
    // ---- end ----
    // ---- m5.7-transport ----
    // 0x006DAF60 reads Size and SizeLimit after PhysicalSize (Get_Double);
    // Teleporter is read with m5.8's keys above.
    Size = ini.Get_Double(ID, "Size", Size);
    SizeLimit = ini.Get_Double(ID, "SizeLimit", SizeLimit);
    // ---- end ----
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
#include "Foot.h"  // m5.7 (passengers)
// m5.1
#include "Event.h"
#include "Logic.h"
#include "Queue.h"
#include "TEvent.h"  // m5.6 (the select event)
#include "Tag.h"
#include "Target.h"
#include "SpawnManager.h"  // m5.7-rocket
#if RA2_YURI
#include "SlaveManager.h"  // Phase 9 m9.3
#endif
#include "CaptureManager.h"  // Phase 7 (mind control)
#include "HouseAI.h"  // finishing pass (skirmish-ai)
#include "Team.h"     // finishing pass (skirmish-ai)
#include "Audio.h"     // m6.3
#include "Vocclass.h"  // m6.3
#include "Economy.h"  // m6.3 (EVA_Speak)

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
    IsDisguised(false),  // Phase 7 m7.4
    DisguiseFrame(0),
    Disguise(0),
    DisguisedAsHouse(0),
    House(house),
    Group(-1),
    LastSightRange(0),
    RandomValue(0),
    IsWithinUsableArea(false),
    Veterancy(0),
    LastRank(-1),  // m6.3
    // m5.3 combat (TarCom: the m5.1 block above)
    ROFTimerStart(0),
    ROFTimerLeft(0),
    LastROF(0),
    Ammo(-1),
    BurstIndex(0),
    ArmorBias(1.0),
    FirepowerBias(1.0),
    // ---- m5.7-rocket ----
    SpawnManager(0),
    SpawnOwner(0),
#if RA2_YURI
    SlaveManager(0),  // Phase 9 m9.3
    SlaveOwner(0),
#endif
    CaptureManager(0),  // Phase 7 (mind control)
    MindControlledBy(0),
    // ---- m5.7-teleport ----
    BeingWarpedOut(false),
    WarpingOut(false),
    IsImmobilized(false),
    ChronoState(0),
    ChronoLockRemaining(0),
    ChronoDestCoords(Make_Coord(0, 0, 0)),
    // ---- end ----
    HarvStage(0),        // m5.8
    HarvStageStart(-1),
    HarvStageLength(0),
    HarvStageRate(0)
{
    // m5.3 finishing (combat)
    FireParticleSystem = 0;
    SparkParticleSystem = 0;
    DamageParticleSystem = 0;
    // m5.7
    Passengers.NumPassengers = 0;
    Passengers.First = 0;
    AngleRotatedForwards = 0.0f;
    SpawnedInAir = false;
    for (int i = 0; i < 4; i++)  // m5.8
        Storage[i] = 0.0f;
    // Phase 7 m7.4: the targeting timer (+0x148: 45 frames from now) and
    // +0x3F4 (0x006C0CD0).
    TargetingStart = Frame;
    TargetingLeft = 0x2D;
    LastTargetFrame = Frame;
    IsTargetAutoAcquired = false;
#if RA2_YURI
    Init_YR();  // m9.3 (TechnoYR.cpp)
#endif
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
#if RA2_YURI
    // ---- Phase 9 m9.3: the slave miner (SlaveManager.cpp) ----
    // gamemd.exe 0x006F4500: a master's slaves go free (the Civilian
    // side's house) and its manager goes; 0x00517D90 (the infantry's
    // destructor): a slave's node waits for a new one. Not while a
    // scenario is cleared (the vectors delete everything).
    if (SlaveManager != 0) {
        SlaveManagerClass *manager = SlaveManager;
        if (ScenarioLoading == 0)
            manager->Free_Slaves(0, 0);
        SlaveManager = 0;
        delete manager;
    }
    // (The node is emptied always: the master and its slaves clear each
    // other in their destructors, so neither keeps a deleted pointer.)
    if (SlaveOwner != 0 && SlaveOwner->SlaveManager != 0)
        SlaveOwner->SlaveManager->Lost_Slave(this);
    SlaveOwner = 0;
    // ---- end ----
#endif
    // ---- m5.7-rocket ----
    // The spawn manager goes with its owner (its nodes are removed, the
    // missiles in flight keep flying; SpawnManager.cpp).
    if (SpawnManager != 0) {
        SpawnManagerClass *manager = SpawnManager;
        SpawnManager = 0;
        delete manager;
    }
    // ---- end ----
    // ---- Phase 7: mind control ----
    // 0x006C20B0: the capture manager goes with its owner (vtable +0x20;
    // the victim was freed by the owner's UnInit, Combat_Remove).
    if (CaptureManager != 0) {
        CaptureManagerClass *manager = CaptureManager;
        CaptureManager = 0;
        delete manager;
    }
    // ---- end ----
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
// ---- finishing pass (skirmish-ai) ----
// game.exe 0x006D31E0 (vtable +0x2F0). Mode 0 answers GuardRange= (0
// without one; the exe also 0 when vtable +0x304 is true, not ported);
// the others twice GuardRange= or twice the longer weapon range, clamped
// to 0 .. 0x1000 (mode 2: 0x700 .. 0x1000).
int TechnoClass::Guard_Range(int mode)
{
    if (mode == -1)
        return -1;
    TechnoTypeClass const *type = Techno_Type_Class();
    int guard = type != 0 ? type->GuardRange : 0;
    if (mode == 0)
        return guard;
    int range = guard;
    if (range == 0) {
        int r1 = Weapon_Range(1);
        int r0 = Weapon_Range(0);
        range = r1 < r0 ? r0 : r1;
    }
    range *= 2;
    if (mode == 2)
        return range < 0x700 ? 0x700 : (range > 0x1000 ? 0x1000 : range);
    return range < 0 ? 0 : (range > 0x1000 ? 0x1000 : range);
}
// ---- end ----

void TechnoClass::Enter_Idle_Mode(bool initial)
{
    // finishing pass (skirmish-ai): game.exe 0x006FD630 (UnitClass, the
    // non-harvester part; infantry alike): an armed unit already guarding
    // keeps its mission; else it guards the area when its house's IQ
    // (+0x194) reaches [IQ] GuardArea and it is in no team, else Guard.
    // The unarmed branches (mission 0x10 for the +0x52C types) are not
    // ported. Missions 0x19, 0xB and 0x10 are never replaced.
    RTTIType rtti = What_Am_I();
    // ---- Phase 7 (mind control, SOV09): InfantryClass vtable +0x414
    // (game.exe 0x00503C00): an infantry with a target (+0x228) attacks
    // it (missions 0x11 Sabotage and 8 keep theirs); the queue is not
    // changed in missions 0x19 and 0xB. A finished move of a soldier the
    // player sent to attack (MEGAMISSION queued Attack) would otherwise
    // queue Guard over it. The NavCom branch (Move) and the rest of the
    // infantry's own idle are not ported (the unit's below serves). ----
    if (rtti == RTTI_INFANTRY && TarCom != 0) {
        MissionType now = Get_Mission();
        MissionType mission = MISSION_ATTACK;
        if ((int)now == 0x11 || (int)now == 8)
            mission = now;
        if ((int)Mission != 0x19 && (int)Mission != 0xB)
            Queue_Mission(mission, false);
        return;
    }
    // ---- end ----
    if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY) {
        if (Mission == MISSION_AREA_GUARD || (int)Mission == 0x19 || (int)Mission == 0x10)
            return;
        WeaponStruct const *weapon = Get_Weapon(0);
        if (weapon != 0 && weapon->WeaponType != 0) {
            MissionType now = Get_Mission();
            if (now == MISSION_GUARD || now == MISSION_AREA_GUARD)
                return;
            MissionType mission = MISSION_GUARD;
            if (House != 0 && House->IQLevel2 >= AIRule.IQGuardArea
                && Team_Of(static_cast<FootClass const *>(this)) == 0)
                mission = MISSION_AREA_GUARD;
            Queue_Mission(mission, false);
            return;
        }
    }
    // ---- end ----
    Queue_Mission(MISSION_GUARD, false);
}

// ---------------------------------------------------------------------
// Phase 5 m5.1: the techno's logic, orders and targets.

// game.exe 0x006C74C0 (partial, see Techno.h)
void TechnoClass::AI(void)
{
#if RA2_YURI
    // m9.3: gamemd.exe 0x006F9E73, the gattling's sound follows it.
    if (Techno_Type_Class() != 0 && Techno_Type_Class()->IsGattling)
        VocClass::Update_At(Coord, &GattlingAudio);
#endif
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
    // m6.3: 0x006C75C6, the promotion: a new rank (0x00713440) of the
    // player's techno plays UpgradeEliteSound= / UpgradeVeteranSound= at
    // it and EVA_UnitPromoted; elite also starts the flash (+0xD8, Rules
    // +0xAA8; not ported). Crate promotions come through here too.
    int rank = Veterancy >= 2.0 ? 0 : (Veterancy >= 1.0 ? 1 : 2);
    if (rank != LastRank) {
        if (LastRank != -1 && rank < 2 && Techno_Is_Players(House)) {
            VocClass::Play_At(Rules_Sound(rank == 0 ? 0x224 : 0x220), Coord);
            EVA_Speak("EVA_UnitPromoted");
        }
        LastRank = rank;
    }
    // Phase 7 m7.4 (0x006C7A3A): an auto-acquired target (+0x404) is
    // dropped in the missions that do not fight (Sleep, Enter, Stop,
    // Ambush, Unload, Construction, Selling, Repair, Missile, Harmless,
    // Open, Wait).
    if (TarCom != 0 && IsTargetAutoAcquired) {
        switch ((int)Mission) {
        case MISSION_SLEEP: case MISSION_ENTER: case MISSION_STOP: case MISSION_AMBUSH:
        case MISSION_UNLOAD: case MISSION_CONSTRUCTION: case MISSION_SELLING: case MISSION_REPAIR:
        case MISSION_MISSILE: case MISSION_HARMLESS: case MISSION_OPEN: case MISSION_WAIT:
            Assign_Target(0);
            break;
        default:
            break;
        }
    }
    MissionClass::AI();
    // m5.8: the stage clock of non-buildings (0x006C7E40, after the
    // missions; the exe steps it later in the same function).
    if (IsActive && What_Am_I() != RTTI_BUILDING)
        Harv_Stage_AI();
    // The targeting timer (+0x148; 0x006C7AC0): m5.3.
    AI_Targeting();
    if (!IsActive)
        return;
    // ---- m5.7-rocket ----
    // The spawn manager's AI (0x00689C90, SpawnManager.cpp).
    if (SpawnManager != 0)
        SpawnManager->AI();
#if RA2_YURI
    // Phase 9 m9.3: gamemd.exe 0x006FA2B5 (TechnoClass::AI 0x006F9E50):
    // the slave manager's AI (vtable +0x5C).
    if (SlaveManager != 0)
        SlaveManager->AI();
#endif
    if (!IsActive)
        return;
#if RA2_YURI
    // m9.3: gamemd.exe 0x006FA2C8, the Mastermind's overload.
    if (CaptureManager != 0)
        CaptureManager->Handle_Overload();
    if (!IsActive)
        return;
#endif
    // ---- end ----
    // m5.3: the combat part (the range check and the class's firing:
    // Unit 0x006FBC90, Infantry 0x00507530, the building's Mission_Attack
    // part), run from the techno's AI as the exe's class AIs do.
    // m5.2: units and infantry fire after FootClass::AI's movement (their
    // class AIs' order), so FootClass::AI calls it.
    RTTIType rtti = What_Am_I();
    if (rtti != RTTI_UNIT && rtti != RTTI_INFANTRY && rtti != RTTI_AIRCRAFT)
        Combat_AI();
}

// vtable +0x28
void TechnoClass::Detach(AbstractClass *target, bool all)
{
    if (TarCom == target && target != 0) {
        // Phase 7 m7.4 (0x006D2D10): the target is gone; a targeting timer
        // with more than 10 frames left restarts with Random_Ranged(4, 8)
        // (not while a scenario is read), so the next target comes soon.
        // The exe's exceptions (a target cell the techno cannot reach, a
        // target of its own house when not `all`) are not ported.
        int left = TargetingLeft;
        if (TargetingStart != -1) {
            int e = Frame - TargetingStart;
            left = e >= TargetingLeft ? 0 : TargetingLeft - e;
        }
        if (left > 10 && ScenarioLoading == 0) {
            TargetingLeft = Scen.Random.Random_Ranged(4, 8);
            TargetingStart = Frame;
        }
        IsTargetAutoAcquired = false;
    }
    if (TarCom == target)
        TarCom = 0;
    if (SuspendedTarCom == target)
        SuspendedTarCom = 0;
    if (ArchiveTarget == target)
        ArchiveTarget = 0;
    if (Destination == target)
        Destination = 0;
    // ---- m5.7-rocket ----
    // 0x006D2D10: the spawn manager lets go of `target`; the launcher of
    // a spawn is forgotten.
    if (SpawnManager != 0)
        SpawnManager->Detach(target);
    if (SpawnOwner == target)
        SpawnOwner = 0;
    // ---- end ----
    // ---- Phase 7: mind control ----
    // 0x006D2D10 (with `all`): the capture manager forgets a victim that
    // is gone (0x00468120). Port: a controller that is gone is forgotten
    // too (the exe's +0x234 is cleared by the controller's Free_All first).
    if (all && CaptureManager != 0)
        CaptureManager->Detach_Unit(target);
    if (MindControlledBy == target && all)
        MindControlledBy = 0;
#if RA2_YURI
    if (Anim_Is(MindControlRingAnim, target))  // m9.3: the ring anim ended
        MindControlRingAnim = 0;
#endif
    // ---- end ----
    RadioClass::Detach(target, all);
}

// game.exe 0x006C91C0
bool TechnoClass::Select(void)
{
    if (!IsDiscoveredByPlayer && (House == 0 || House != PlayerPtr))
        return false;
    if (!ObjectClass::Select())
        return false;
    // The tag's "selected by player" event (0x006B3DF0 with 0x21, no
    // cell; m5.6's TagClass::Spring).
    if (AttachedTag != 0)
        AttachedTag->Spring(TEVENT_SELECTED_BY_PLAYER, this, No_Cell(), false, 0);
    // m6.3: 0x006C9262, the select voice for the player's own objects.
    if (Techno_Is_Players(House) && AllowVoice)
        Response_Select();
    return true;
}

// ---- m6.3: the response voices ----
// game.exe 0x004F52B0 (HouseClass::IsControlledByCurrentPlayer): outside
// a network game a human or player-controlled house (+0x134 / +0x135);
// in one (0x00A3D298 set, not ported) the house is PlayerPtr.
bool Techno_Is_Players(HouseClass const *house)
{
    return house != 0 && (house->IsHuman || house->IsPlayerControl);
}

namespace {

void Response_Voice(TypeList<int> const &list)
{
    if (!AllowVoice || list.Count() <= 0)
        return;
    VocClass::Play_Global(list[Audio_Random() % (unsigned)list.Count()], 0x2000, 1.0f);
}

} // namespace

// game.exe 0x006D3FA0
void TechnoClass::Response_Select(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type != 0)
        Response_Voice(type->VoiceSelect);
}

// game.exe 0x006D4000
void TechnoClass::Response_Move(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type != 0)
        Response_Voice(type->VoiceMove);
}

// game.exe 0x006D4060
void TechnoClass::Response_Attack(void)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type != 0)
        Response_Voice(type->VoiceAttack);
}
// ---- m6.3 end ----

// ---- campaign pass: the tag events of a death ----
// game.exe 0x006CED90 (TechnoClass, vtable +0xDC) with UnitClass's
// 0x00707ED0 in front of it: ObjectClass::Take_Damage calls it when the
// strength reaches 0. A unit springs "destroyed by anybody" (7, only with
// a killer), "destroyed by anything" (48) and its fake (29) first (the
// unit's +0x290 ShouldReplace test is not ported), then every techno
// "attacked by anybody" (6) and 4 with a killer, and a non-unit 7, 48,
// 29. Each spring may remove the tag or the object (IsActive), so both
// are tested again before the next. The kill score and the veterancy
// (the rest of 0x006CED90) are Score_Record_Kill's / not ported.
void TechnoClass::Record_The_Kill(TechnoClass *source)
{
    bool unit = What_Am_I() == RTTI_UNIT;
    if (unit && AttachedTag != 0) {
        if (source != 0)
            AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYBODY, this, No_Cell(), false, 0);
        if (AttachedTag != 0)
            AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYTHING, this, No_Cell(), false, 0);
        if (AttachedTag != 0)
            AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYTHING_FAKE, this, No_Cell(), false, 0);
    }
    if (IsActive && AttachedTag != 0 && source != 0)
        AttachedTag->Spring(TEVENT_ATTACKED_BY_ANYBODY, this, No_Cell(), false, 0);
    if (!IsActive)
        return;
    if (AttachedTag != 0 && source != 0)
        AttachedTag->Spring(TEVENT_DISCOVERED_BY_PLAYER, this, No_Cell(), false, 0);
    if (!IsActive || unit)
        return;
    if (AttachedTag != 0 && source != 0)
        AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYBODY, this, No_Cell(), false, 0);
    if (!IsActive)
        return;
    if (AttachedTag != 0)
        AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYTHING, this, No_Cell(), false, 0);
    if (IsActive && AttachedTag != 0)
        AttachedTag->Spring(TEVENT_DESTROYED_BY_ANYTHING_FAKE, this, No_Cell(), false, 0);
}
// ---- end ----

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

// TechnoClass 0x006CC5D0 (partial): the object itself, when it is the
// only one selected and the player's, is ACTION_SELF (0x006CC7D4; the
// subclasses decide what that does: UnitClass deploys or unloads); an
// enemy object is attacked when the type has a weapon; an own selectable
// one is selected.
int TechnoClass::What_Action(ObjectClass *object)
{
    if (object == 0)
        return ACTION_NONE;
    // Port: only units take it so far; the infantry deployers (0x00505390)
    // and the buildings' own cases (0x004438A0) are not ported.
    if (object == this && CurrentObjects.Count() == 1 && House != 0 && House == PlayerPtr
        && What_Am_I() == RTTI_UNIT)
        return ACTION_SELF;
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
    case ACTION_SELF:  // 0x004C6560: the unload (deploy) mission
        Player_Assign_Mission(MISSION_UNLOAD, 0, 0, 0);
        return true;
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
// mode are not ported). The event goes in through 0x006233A0.
void TechnoClass::Player_Assign_Mission(MissionType mission, AbstractClass *target,
                                        AbstractClass *destination, AbstractClass *follow)
{
    if (PlayerPtr == 0)
        return;
    // m6.3: 0x006CC37B, the acknowledgement voice: attack, move; enter
    // (VoiceEnter=, else move); capture (VoiceCapture=, else VoiceEnter=,
    // else move); any other mission VoiceSpecialAttack= when it has one.
    TechnoTypeClass const *type = Techno_Type_Class();
    if (AllowVoice && type != 0) {
        int voice = -1;
        if (mission == MISSION_ATTACK) {
            Response_Attack();
        } else if (mission == MISSION_MOVE) {
            Response_Move();
        } else if (mission == MISSION_ENTER) {
            if (type->VoiceEnter != -1)
                voice = type->VoiceEnter;
            else
                Response_Move();
        } else if (mission == MISSION_CAPTURE) {
            if (type->VoiceCapture != -1)
                voice = type->VoiceCapture;
            else if (type->VoiceEnter != -1)
                voice = type->VoiceEnter;
            else
                Response_Move();
        } else if (type->VoiceSpecialAttack.Count() > 0) {
            voice = type->VoiceSpecialAttack[Audio_Random() % (unsigned)type->VoiceSpecialAttack.Count()];
        }
        if (voice != -1)
            VocClass::Play_Global(voice, 0x2000, 1.0f);
    }
    EventClass event(PlayerPtr->ArrayIndex, TargetClass(this), mission, TargetClass(target),
                     TargetClass(destination), TargetClass(follow));
    Queue_Out_Event(event);
}

// Phase 7 m7.4: game.exe 0x006D8680 (vtable +0x3FC; see Techno.h).
void TechnoClass::Disguise_As(AbstractClass *target)
{
    if (target != 0) {
        IsDisguised = true;
        DisguiseFrame = Frame;
    }
    // vtable +0x428 (not analysed) is not ported.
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
    IsTargetAutoAcquired = false;  // Phase 7 m7.4: +0x404 first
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
    // ---- m5.7-rocket ----
    // 0x006C9AF0: no target any more stops the spawns' attack.
    if (SpawnManager != 0 && result == 0)
        SpawnManager->Set_Target(0);
    // ---- end ----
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

// ---------------------------------------------------------------------
// m5.3 combat: weapons, firing, damage (Techno.h "m5.3 combat"; Combat.h;
// docs/findings.md "Combat ... (m5.3)").
//
// Not ported here: the house multipliers (HouseClass +0xD0 firepower,
// the armor and ROF ones: 1.0 for every 1.006 country), the per-type
// VeteranAbilities/EliteAbilities lists (veteran and elite get
// FIREPOWER, STRONGER and ROF), occupants, spawners, lasers/EBolts/
// Waves (the weapon's damage still goes through a bullet), charge
// turrets, line-of-fire (0x004BBAA0), the reachability of arcing shots
// (0x0047FBA0), the damage particle systems (one Scen.Random_Ranged each
// in the exe: a sync difference while they are missing), the
// retaliation and scatter of the damaged object (m5.1 missions).

#include <math.h>

#include "Anim.h"
#include "Building.h"
#include "Bullet.h"
#include "Combat.h"
#include "Matrix3d.h"
#include "Vocclass.h"
#include "Rules.h"  // m5.7
#include "House.h"  // m5.3 finishing
#include "Hdata.h"  // m5.3 finishing
#include "Production.h"  // m5.3 finishing: Type_Cost_Of
#include "Particle.h"  // m5.3 finishing
#include "Ebolt.h"  // m5.3 finishing

// vtable +0x288: the turret facing for a type with Turret=, else the body.
short TechnoClass::Weapon_Facing(void) const
{
    TechnoTypeClass const *type = Techno_Type_Class();
    return type != 0 && type->Turret ? TurretFacing.Current() : PrimaryFacing.Current();
}

int TechnoClass::ROF_Left(void) const
{
    if (ROFTimerStart == -1)
        return ROFTimerLeft;
    int e = Combat_Frame() - ROFTimerStart;
    return e >= ROFTimerLeft ? 0 : ROFTimerLeft - e;
}

// game.exe 0x006D8540
WeaponStruct const *TechnoClass::Get_Weapon(int which) const
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0 || which < 0 || which >= TechnoTypeClass::MAX_WEAPONS)
        return 0;
    if (Is_Elite() && type->EliteWeapons[which].WeaponType != 0)
        return &type->EliteWeapons[which];
    return &type->Weapons[which];
}

// game.exe 0x005D5410 / 0x005D53E0 (ObjectClass vtable +0x54 IsInAir /
// +0x50 IsOnFloor; FootClass +0x54 is 0x004CCE70, a jump to 0x005D5410):
// on the map (+0x74) and at least / below two height levels (twice
// 0x00A72F40, CELL_HEIGHT) above the ground. AbstractClass's and
// CellClass's IsInAir answer false; CellClass's IsOnFloor (0x0047B9F0) is
// not needed here. AircraftClass's (0x0041B050 / 0x0041B0B0) test the
// type against two Rules entries (+0x434, +0x464) first: not ported.
static bool Target_In_Air(AbstractClass const *target)
{
    if (target == 0 || !Is_Object_RTTI(target->What_Am_I()))
        return false;
    ObjectClass const *object = (ObjectClass const *)target;
    return object->IsDown && object->Height() >= 2 * CELL_HEIGHT;
}

static bool Target_On_Floor(AbstractClass const *target)
{
    if (target == 0 || !Is_Object_RTTI(target->What_Am_I()))
        return false;
    ObjectClass const *object = (ObjectClass const *)target;
    return object->IsDown && object->Height() < 2 * CELL_HEIGHT;
}

// game.exe 0x006C1380 (the ground parts and the anti-air case; the naval
// case and the first tests (0x006DF680, +0x112, +0x126, the building
// cases) are not ported)
int TechnoClass::Select_Weapon(AbstractClass *target) const
{
    WeaponStruct const *p = Get_Weapon(0);
    WeaponStruct const *s = Get_Weapon(1);
    if (p == 0 || p->WeaponType == 0)
        return s != 0 && s->WeaponType != 0 ? 1 : 0;
    if (s == 0 || s->WeaponType == 0 || target == 0)
        return 0;
#if RA2_YURI
    // m9.3: gamemd.exe 0x006F3410 (TechnoClass vtable +0x2E4): a gattling
    // takes its stage's pair, the AA one (stage*2+1) when the secondary's
    // projectile is AA (+0x2A4) and the target is in the air (vtable
    // +0x54), else the ground one (stage*2).
    TechnoTypeClass const *own = Techno_Type_Class();
    if (own != 0 && own->IsGattling) {
        bool air = s->WeaponType->Projectile != 0 && s->WeaponType->Projectile->AA && Target_In_Air(target);
        return CurrentGattlingStage * 2 + (air ? 1 : 0);
    }
#endif
    ObjectClass *object = Is_Object_RTTI(target->What_Am_I()) ? (ObjectClass *)target : 0;  // m5.7: cells
    ObjectTypeClass const *tt = object != 0 ? object->Class_Of() : 0;
    if (tt == 0)
        return 0;
    int armor = tt->Armor;
    if (armor < 0 || armor >= WarheadTypeClass::ARMOR_COUNT)
        return 0;
    WarheadTypeClass const *pw = p->WeaponType->Warhead;
    WarheadTypeClass const *sw = s->WeaponType->Warhead;
    double pv = pw != 0 ? pw->Verses[armor] : 0.0;
    double sv = sw != 0 ? sw->Verses[armor] : 0.0;
    if (pv == 0.0 && sv != 0.0)
        return 1;
    // 0x006C14E4: a secondary weapon with an AA projectile (+0x274) for a
    // target in the air (the Flak Track's and the Apocalypse's AA guns).
    if (sv != 0.0 && s->WeaponType->Projectile != 0 && s->WeaponType->Projectile->AA
        && Target_In_Air(target))
        return 1;
    if (sv != 0.0 && sv > pv && pv < 0.5)
        return 1;
    return 0;
}

// game.exe 0x006CD810
int TechnoClass::Weapon_Range(int which) const
{
    WeaponStruct const *w = Get_Weapon(which);
    if (w == 0 || w->WeaponType == 0)
        return 0;
    return w->WeaponType->Range;
}

// game.exe 0x005D2730
short TechnoClass::Direction_To(AbstractClass *target) const
{
    if (target == 0)
        return 0;
    CoordStruct a = Center_Coord();
    CoordStruct b = ((ObjectClass *)target)->Center_Coord();
    return Dir_From_Rad(Fast_Atan2((double)(a.Y - b.Y), (double)(b.X - a.X)));
}

// game.exe 0x006C50A0 -> 0x006C4BB0 (IsCloseEnough)
bool TechnoClass::In_Range(AbstractClass *target, int which) const
{
    WeaponStruct const *w = Get_Weapon(which);
    if (target == 0 || w == 0 || w->WeaponType == 0)
        return false;
    WeaponTypeClass const *wt = w->WeaponType;
    // Phase 7 m7.4: Range=-2 (-512 leptons) reaches everywhere (the
    // spy's MakeupKit).
    if (wt->Range == -512)
        return true;
    ObjectClass *object = (ObjectClass *)target;
    CoordStruct me = Center_Coord();
    CoordStruct it = object->Center_Coord();
    int range = wt->Range;
    if (wt->MinimumRange > 0 && Distance_3D(me, it) < wt->MinimumRange)
        return false;
    // The elevation bonus (the target lower than the firer).
    int dz = me.Z - it.Z;
    int bonus = dz > 0 ? (dz / 104) * 64 : 0;  // port approximation of 0x006C4BB0's height bonus
    if (wt->Projectile != 0 && wt->Projectile->Arcing)
        return Coord_Length(me.X - it.X, me.Y - it.Y, 0) <= range + bonus;
    if (object->What_Am_I() == RTTI_BUILDING) {
        BuildingClass const *b = (BuildingClass const *)object;
        int fw = 1, fh = 1;
        if (b->Type != 0)
            Foundation_Size(b->Type->Foundation, fw, fh);
        range += 64 * (fw + fh);
    }
    return Distance_3D(me, it) <= range + bonus;
}

// game.exe 0x006C9260 (GetFireError) with check_range; 0x006C9C80
// (without) is check_range false.
int TechnoClass::Can_Fire(AbstractClass *target, int which, bool check_range) const
{
    if (target == 0)
        return FIRE_ILLEGAL;
    // ---- m5.7-teleport ----
    // 0x006C9260: no firing while warping out (a teleport's frozen time)
    // or held by a chrono weapon.
    if (WarpingOut)
        return FIRE_REARM;
    if (BeingWarpedOut)
        return FIRE_ILLEGAL;
    // ---- end ----
    WeaponStruct const *w = Get_Weapon(which);
    if (w == 0 || w->WeaponType == 0 || w->WeaponType->Projectile == 0)
        return FIRE_CANT;
    // m5.7: a cell target (a paradrop plane's, AbstractClass +0x14 bit 0
    // clear in the exe) has none of the object tests.
    ObjectClass *object = Is_Object_RTTI(target->What_Am_I()) ? (ObjectClass *)target : 0;
    if (object != 0 && (object->Strength <= 0 || object->IsInLimbo || !object->IsActive))
        return FIRE_ILLEGAL;
    // ---- m5.7-rocket ----
    // 0x006C9430: a Spawner= weapon (WeaponType +0x10D) waits while no
    // spawn is alive (0x0068A630). The tests 0x006CF670 and vtable +0x328
    // before it (FIRE_CANT) are not analysed.
    if (w->WeaponType->Spawner && (SpawnManager == 0 || SpawnManager->Count_Alive() == 0))
        return FIRE_REARM;
    // ---- end ----
    // 0x006C94F5..0x006C961E: the projectile against the target's place.
    // A target in the air needs AA= (BulletType +0x274); a cell target on
    // the ground needs AG= (+0x275); a target on the ground (not on water
    // or beach, LandType 2 / 6, unless on a bridge) is illegal for a type
    // with LandTargeting=1 (TechnoType +0x54C: the flak cannon, the SAM
    // site, ships). The naval weapon pick (vtable +0x2BC, -1 -> illegal)
    // for a target on water is not ported.
    {
        BulletTypeClass const *proj = w->WeaponType->Projectile;
        bool in_air = Target_In_Air(target);
        if (in_air && !proj->AA)
            return FIRE_ILLEGAL;
        bool land = false;
        if (object != 0) {
            int lt = Map[object->Get_Cell()]->LandType;
            bool water = (lt == LAND_WATER || lt == LAND_BEACH) && !in_air && !object->OnBridge;
            land = Target_On_Floor(object) && !water;
        } else {
            if (!proj->AG)
                return FIRE_ILLEGAL;
            if (target->What_Am_I() == RTTI_CELL) {
                int lt = ((CellClass *)target)->LandType;
                land = lt != LAND_WATER && lt != LAND_BEACH;
            }
        }
        TechnoTypeClass const *mine = Techno_Type_Class();
        if (land && mine != 0 && mine->LandTargeting == 1)
            return FIRE_ILLEGAL;
    }
    if (ROF_Left() != 0)
        return FIRE_REARM;
    if (Ammo == 0)
        return FIRE_AMMO;
    ObjectTypeClass const *tt = object != 0 ? object->Class_Of() : 0;
    WarheadTypeClass const *wh = w->WeaponType->Warhead;
    // ---- Phase 7: mind control ----
    // 0x006C9873: a MindControl= warhead (+0x153) fires only at a techno
    // the capture manager (+0x230) may take (0x00467F80). The exe calls it
    // without a null test; every such weapon's owner has a manager.
    if (wh != 0 && wh->MindControl && object != 0 && Is_Techno_RTTI(object->What_Am_I())
        && (CaptureManager == 0 || !CaptureManager->Can_Capture(static_cast<TechnoClass *>(object)))) {
        return FIRE_ILLEGAL;
    }
    // ---- end ----
    if (tt != 0 && wh != 0 && tt->Armor >= 0 && tt->Armor < WarheadTypeClass::ARMOR_COUNT &&
        wh->Verses[tt->Armor] == 0.0)
        return FIRE_ILLEGAL;
    if (check_range && !In_Range(target, which))
        return FIRE_RANGE;
    return FIRE_OK;
}

// game.exe 0x006C9C00
int TechnoClass::Get_ROF(int which)
{
    WeaponStruct const *w = Get_Weapon(which);
    if (w == 0 || w->WeaponType == 0)
        return 0;
    WeaponTypeClass const *wt = w->WeaponType;
    if (What_Am_I() == RTTI_BUILDING && Ammo > 1)
        return 1;
    if (BurstIndex < wt->Burst)
        return Scen.Random.Random_Ranged(3, 5);
    int r = Scen.Random.Random_Ranged(0, 2);
    // 0x006C9D15: ROF x the house's handicap ROF (+0xF0) + the draw; a
    // ROF veteran x VeteranROF (m5.3 finishing).
    double house = House != 0 ? House->Handicap.ROF : 1.0;
    int rof = Ftol_Int((double)wt->ROF * house + (double)r);
    if (Has_Ability(TechnoTypeClass::ABILITY_ROF))
        rof = Ftol_Int((double)rof * CombatRules.VeteranROF);
    return rof;
}

// game.exe 0x006C1830 (vtable +0xAC). Feet turn the FLH by the body
// first (the locomotor's matrix, here a Z rotation by the body facing),
// then by the turret relative to it.
CoordStruct TechnoClass::Fire_Coord(int which) const
{
    WeaponStruct const *w = Get_Weapon(which);
    CoordStruct base = Render_Coord();
    if (w == 0)
        return base;
    TechnoTypeClass const *type = Techno_Type_Class();
    float const step = (float)(-3.141592653589793 / 16.0);
    int wdir = ((((unsigned short)Weapon_Facing() >> 10) + 1) >> 1) & 31;
    float ang = (float)(wdir - 8) * step;
    Matrix3D m;
    m.Make_Identity();
    RTTIType rtti = What_Am_I();
    if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT) {
        int bdir = ((((unsigned short)PrimaryFacing.Current() >> 10) + 1) >> 1) & 31;
        float body = (float)(bdir - 8) * step;
        m.Rotate_Z(body);
        ang -= body;
    }
    // Translate(TurretOffset, 0, 0)
    Vector3 t = {type != 0 ? (float)type->TurretOffset : 0.0f, 0.0f, 0.0f};
    Vector3 tr = Matrix3D::Rotate_Vector(m, t);
    m.Row[0][3] += tr.X;
    m.Row[1][3] += tr.Y;
    m.Row[2][3] += tr.Z;
    m.Rotate_Z(ang);
    Vector3 flh = {(float)w->FLH[0], (float)((BurstIndex & 1) ? -w->FLH[1] : w->FLH[1]),
                   (float)w->FLH[2]};
    Vector3 v = Matrix3D::Transform(m, flh);
    return Make_Coord(base.X + Ftol_Int(v.X), base.Y + Ftol_Int(-v.Y), base.Z + Ftol_Int(v.Z));
}

// game.exe 0x006CA890 (Fire)
BulletClass *TechnoClass::Fire_At(AbstractClass *target, int which)
{
    WeaponStruct const *w = Get_Weapon(which);
    if (target == 0 || w == 0 || w->WeaponType == 0)
        return 0;
    WeaponTypeClass *wt = w->WeaponType;
    BulletTypeClass *p = wt->Projectile;
    if (p == 0)
        return 0;
    // ---- m5.7-rocket ----
    // 0x006CA890: a Spawner= weapon fires no bullet and starts no ROF; it
    // gives the spawn manager the target (the shroud and radar parts of
    // the exe's branch are not ported).
    if (wt->Spawner) {
        if (SpawnManager != 0)
            SpawnManager->Set_Target(target);
        return 0;
    }
    // ---- end ----
    // finishing pass (skirmish-ai): a cell target (a team's attack on a
    // cell, a force-fire) has no Target_Coord (ObjectClass vtable +0xA0);
    // the call through the cell's shorter vtable crashed (phase5-economy,
    // host, frame 5074). Port: the cell's centre.
    ObjectClass *object = (ObjectClass *)target;
    bool is_object = Is_Object_RTTI(target->What_Am_I());
    CoordStruct tc = is_object ? object->Target_Coord() : target->Center_Coord();
    CoordStruct fire = Fire_Coord(which);

    int damage = wt->Damage;
    if (damage > 0) {
        // 0x006CABB6: house +0xD0 (the handicap) x FirepowerBias x damage;
        // a FIREPOWER veteran x VeteranCombat (m5.3 finishing).
        double house = House != 0 ? House->Handicap.Firepower : 1.0;
        damage = Ftol_Int(house * FirepowerBias * (double)damage);
        if (Has_Ability(TechnoTypeClass::ABILITY_FIREPOWER))
            damage = Ftol_Int((double)damage * CombatRules.VeteranCombat);
    }
    int dx = tc.X - fire.X;
    int dy = tc.Y - fire.Y;
    int dist = Ftol_Int(Fast_Sqrt((double)(dx * dx + dy * dy)));
    // 0x00733F70 (WeaponTypeClass speed): ROT shots fly at Speed=, the
    // others get the ballistic speed of the distance.
    int speed = p->ROT != 0 ? wt->Speed : Ballistic_Speed(dist, (double)CombatRules.Gravity *
                                                                    (p->Floater ? 0.5 : 1.0));
    BulletClass *bullet = Create_Bullet(p, target, this, damage, wt->Warhead, speed, wt->Bright);
    if (bullet == 0)
        return 0;
    bullet->Weapon = wt;

    // The aim point.
    CoordStruct aim = tc;
    double ddx = (double)(aim.X - fire.X);
    double ddy = (double)(aim.Y - fire.Y);
    double ddz = (double)(aim.Z - fire.Z);
    if (p->Inaccurate && p->Arcing) {
        // BallisticScatter: one Scen.Random_Ranged for the distance, one
        // Scen.Random for the angle (Coord_Scatter).
        int scatter = Scen.Random.Random_Ranged(0, CombatRules.BallisticScatter);
        aim = Coord_Scatter(aim, scatter, false);
        ddx = (double)(aim.X - fire.X);
        ddy = (double)(aim.Y - fire.Y);
        ddz = (double)(aim.Z - fire.Z);
    }
    short dir = p->ROT == 0 ? Dir_From_Rad(Fast_Atan2(-ddy, ddx)) : Firing_Facing();
    int d3 = Ftol_Int(Fast_Sqrt(ddy * ddy + ddz * ddz + ddx * ddx));
    int vs = speed;
    if (vs > d3 / 2)
        vs = d3 / 2;
    if (p->ROT > 0 || p->Vertical) {
        vs = 1;
        bullet->Speed = wt->Speed;
    }
    double vel[3];
    double scale = (double)vs / (double)Fast_Sqrt(10000.0);
    double len = 100.0 * scale;
    double r = Rad_From_Dir(dir);
    vel[0] = (double)Fast_Cos(r) * len;
    vel[1] = -(double)Fast_Sin(r) * len;
    vel[2] = 0.0;
    short pitch = 0x3FFF;
    (void)pitch;
    if (p->Arcing) {
        int hd = Ftol_Int(Fast_Sqrt(ddy * ddy + ddx * ddx));
        bool lob = wt->Lobber || ddz > 0.0;
        short bp = 0;
        if (!Ballistic_Pitch(lob, vs, hd, (int)ddz, (double)CombatRules.Gravity, bp)) {
            delete bullet;
            return 0;
        }
        double pr = Rad_From_Dir(bp);
        double c = (double)Fast_Cos(pr);
        vel[0] *= c;
        vel[1] *= c;
        vel[2] = (double)Fast_Sin(pr) * len;
    } else if (ddz > 200.0 || ddz < -200.0) {
        double h = Fast_Sqrt(ddx * ddx + ddy * ddy);
        double pr = Fast_Atan2(ddz, h);
        double c = (double)Fast_Cos(pr);
        vel[0] *= c;
        vel[1] *= c;
        vel[2] = (double)Fast_Sin(pr) * len;
    }
    if (!bullet->Move_To(fire, vel)) {
        delete bullet;
        return 0;
    }
    BurstIndex++;
    int rof = Get_ROF(which);
    LastROF = rof;
    ROFTimerStart = Combat_Frame();
    ROFTimerLeft = rof;
    if (wt->Burst > 0)
        BurstIndex %= wt->Burst;
    else
        BurstIndex = 0;

    // m5.3 finishing: 0x006CB841 the UseFireParticles/UseSparkParticles
    // systems (AttachedParticleSystem=) at the fire coordinate.
    if (wt->UseFireParticles || wt->UseSparkParticles)
        Particle_Weapon_Fire(this, wt->UseFireParticles, wt->UseSparkParticles,
                             wt->AttachedParticleSystem, fire, object);
    // m5.3 finishing: the Tesla bolt and the Prism laser (Ebolt.h).
    if (wt->IsLaser || wt->IsElectricBolt)
        Beam_Fire(wt, House, fire, tc);

    // The muzzle flash: eight anims by the firing facing, else the first.
    int n = wt->Anim.Count();
    if (n > 0) {
        int i = 0;
        if (n == 8) {
            int f = (unsigned short)Firing_Facing();
            i = (((((f >> 12) + 1) >> 1) & 7) + 1) & 7;
        }
        AnimClass *anim = new AnimClass(wt->Anim[i], fire, 0, 1, 0x600, 0);
        if (What_Am_I() == RTTI_BUILDING) {
            int z = -((fire.Y - Render_Coord().Y) / 4);
            anim->ZAdjust = z < 0 ? z : 0;
        }
        anim->Set_Owner_Object(this);
    }
    // m6.3: 0x006CBA1A, the report at the fire coordinate (the exe plays it
    // just before the muzzle anim; RandomValue +0x320 picks, no draw).
#if RA2_YURI
    // m9.3: gamemd.exe 0x006FDD50 sets +0x120 (the frame of the last
    // shot); a gattling's Report= is the looping stage sound
    // (Gattling_Rate_Up), not one per shot (0x006FE6C0).
    LastFireFrame = Frame;
    if (wt->Report.Count() > 0 && !(Techno_Type_Class() != 0 && Techno_Type_Class()->IsGattling))
#else
    if (wt->Report.Count() > 0)
#endif
        VocClass::Play_At(wt->Report[(unsigned short)RandomValue % wt->Report.Count()], fire);
    if (Ammo > 0)
        Ammo--;
    if (Combat_Test_Active())
        RA2Log("Combat: frame %d %s fires %s at %s (damage %d, speed %d, next in %d)",
               Combat_Frame(), Name(), wt->ID, is_object ? object->Name() : "a cell", damage, speed, rof);
    // Phase 7 m7.4 (the end of 0x006CA890): FireOnce= (weapon +0x111)
    // drops the target after the shot (the spy's MakeupKit). Not ported:
    // a team member's team first clears its mission target
    // (TeamClass::AssignMissionTarget 0x006B79E0) and sets team +0x80.
    if (wt->FireOnce)
        Assign_Target(0);
    return bullet;
}

// TechnoClass::AI 0x006C74C0, the combat part.
void TechnoClass::Combat_AI(void)
{
    if (!IsActive || IsInLimbo || Strength <= 0)
        return;
    if (TarCom != 0) {
        int which = Select_Weapon(TarCom);
        if ((Combat_Frame() & 0xF) == 0) {
            int e = Can_Fire(TarCom, which, false);
            if (e == FIRE_ILLEGAL || e == FIRE_CANT) {
                Assign_Target(0);
                return;
            }
        }
    }
    Firing_AI();
}

// ---- m5.3 finishing (combat): veterancy and the house's armor ----

bool TechnoClass::Has_Ability(int ability) const
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0 || ability < 0 || ability >= TechnoTypeClass::ABILITY_COUNT)
        return false;
    if (Is_Veteran())
        return type->VeteranAbilities[ability];
    if (Is_Elite())
        return type->VeteranAbilities[ability] || type->EliteAbilities[ability];
    return false;
}

// game.exe 0x00713360
void TechnoClass::Add_Experience(int own_cost, int victim_cost)
{
    bool veteran = Is_Veteran(), elite = Is_Elite();
    double v = (double)victim_cost / ((double)own_cost * CombatRules2.VeteranRatio) + Veterancy;
    Veterancy = v >= CombatRules2.VeteranCap ? CombatRules2.VeteranCap : v;
    // The promotion's sound and EVA line come from TechnoClass::AI (m6.3).
    if (Is_Elite() != elite || Is_Veteran() != veteran)
        RA2Log("Veterancy: frame %d %s promoted to %s (%.3f)", Frame, Name(), Is_Elite() ? "elite" : "veteran",
               Veterancy);
}

// game.exe 0x004F58A0 (HouseClass, the country's armor multiplier of a
// kind): ArmorInfantryMult, ArmorUnitsMult, ArmorAircraftMult,
// ArmorBuildingsMult or ArmorDefensesMult (BuildCat 5); 1.0 otherwise.
float Armor_Multiplier(HouseClass const *house, TechnoTypeClass const *type)
{
    if (house == 0 || house->Type == 0 || type == 0)
        return 1.0f;
    switch (type->What_Am_I()) {
    case RTTI_INFANTRYTYPE:
        return house->Type->Mult[0];
    case RTTI_UNITTYPE:
        return house->Type->Mult[1];
    case RTTI_AIRCRAFTTYPE:
        return house->Type->Mult[2];
    case RTTI_BUILDINGTYPE:
        return ((BuildingTypeClass const *)type)->BuildCat == 5 ? house->Type->Mult[4] : house->Type->Mult[3];
    default:
        return 1.0f;
    }
}

// game.exe 0x006CED90 (TechnoClass vtable +0x94, the kill's record; the
// experience part): the victim's Cost_Of (its house), x2 for a veteran,
// x3 for an elite, 0 for an ally; a Trainable killer gains it against its
// own cost (the transport it sits in, +0x23C, gains it too: not
// ported). The trackers and the kill counts are Score_Record_Kill's.
void Record_Experience(TechnoClass *victim, TechnoClass *killer)
{
    if (victim == 0 || killer == 0)
        return;
    TechnoTypeClass const *vt = victim->Techno_Type_Class();
    TechnoTypeClass const *kt = killer->Techno_Type_Class();
    if (vt == 0 || kt == 0)
        return;
    int value = Type_Cost_Of(vt, victim->House);
    if (killer->House != 0 && killer->House->Is_Ally(victim->House))
        value = 0;
    else if (victim->Is_Veteran())
        value *= 2;
    else if (victim->Is_Elite())
        value *= 3;
    if (kt->Trainable) {
        int own = Type_Cost_Of(kt, victim->House);
        if (own > 0)
            killer->Add_Experience(own, value);
    }
}
// ---- end ----

// game.exe 0x006CDC40 (TechnoClass::ReceiveDamage). The death sounds,
// the voice, debris and death weapons are the class's Destroyed; the
// damage smoke is Particle_Damage_Smoke (m5.3 finishing).
int TechnoClass::Take_Damage(int &damage, int distance, WarheadTypeClass *warhead,
                             TechnoClass *source, bool forced, bool no_escape)
{
    if (Strength <= 0 || damage == 0)
        return RESULT_NONE;
    // m5.9: 0x006CDCD3 the iron curtain takes all but forced damage (the
    // flash 0x0047F600 is not ported).
    if (!forced && Techno_Is_Iron_Curtained(this)) {
        damage = 0;
        return RESULT_NONE;
    }
    if (damage > 0 && !forced) {
        // 0x006CDC79: damage / (the country's armor multiplier of the
        // kind (0x004F58A0, a float) x ArmorBias); a STRONGER veteran
        // / VeteranArmor (m5.3 finishing).
        double armor = (double)Armor_Multiplier(House, Techno_Type_Class());
        damage = Ftol_Int((double)damage / (armor * ArmorBias));
        if (Has_Ability(TechnoTypeClass::ABILITY_STRONGER))
            damage = Ftol_Int((double)damage / CombatRules.VeteranArmor);
        if (damage < 1)
            damage = 1;
    }
    int before = Strength;
    int result = ObjectClass::Take_Damage(damage, distance, warhead, source, forced, no_escape);
    if (Combat_Test_Active() && result != RESULT_NONE)
        RA2Log("Combat: frame %d %s hit by %s (%s, distance %d): strength %d -> %d", Combat_Frame(),
               Name(), source != 0 ? source->Name() : "-", warhead != 0 ? warhead->ID : "-", distance,
               before, Strength);
    // m5.3 finishing: the damage smoke (below ConditionYellow) or its end.
    if (result != RESULT_DESTROYED && result != RESULT_GONE && Strength > 0)
        Particle_Damage_Smoke(this, result);
    // m6.3: the sounds of 0x006CDC40 (jump table 0x006CED7C), all picks
    // from the audio generator: a plain hit plays DamageSound= as a kept
    // sound at the location, twice as in the exe (0x006CE7BC, 0x006CE805);
    // crossing half strength one of the player's VoiceFeedback= at 30 %
    // (0x006CE6F1); the death the player's VoiceDie= and DieSound= at the
    // location (0x006CE17D, before the debris).
    TechnoTypeClass const *sound_type = Techno_Type_Class();
    if (sound_type != 0) {
        if (result == RESULT_LIGHT) {
            if (sound_type->DamageSound != -1)
                VocClass::Play_At_Pos(sound_type->DamageSound, Coord, 0);
            if (sound_type->DamageSound != -1)
                VocClass::Play_At_Pos(sound_type->DamageSound, Coord, 0);
        } else if (result == RESULT_HALF) {
            int n = sound_type->VoiceFeedback.Count();
            if (n > 0 && Audio_Random_Ranged(0, 99) < 30 && Techno_Is_Players(House))
                VocClass::Play_At(sound_type->VoiceFeedback[Audio_Random() % (unsigned)n], Center_Coord());
        }
        // 0x0043F36E (BuildingClass 0x0043EE70): a building crossing half
        // or ConditionRed without DamageSound= plays Rules
        // BuildingDamageSound= as a kept sound.
        if ((result == RESULT_HALF || result == RESULT_MAJOR) && What_Am_I() == RTTI_BUILDING &&
            sound_type->DamageSound == -1)
            VocClass::Play_At_Pos(Rules_Sound(0x634), Coord, 0);
        if (result == RESULT_DESTROYED) {
            int n = sound_type->VoiceDie.Count();
            if (n > 0 && Techno_Is_Players(House))
                VocClass::Play_At(sound_type->VoiceDie[Audio_Random() % (unsigned)n], Coord);
            n = sound_type->DieSound.Count();
            if (n > 0)
                VocClass::Play_At(sound_type->DieSound[Audio_Random() % (unsigned)n], Coord);
        }
    }
    if (result == RESULT_DESTROYED) {
        Record_Experience(this, source);  // m5.3 finishing
        Score_Record_Kill(this, source);  // m5.9
#if RA2_YURI
        // Phase 9 m9.3: gamemd.exe 0x00701900's death (the default case,
        // 0x007021F5): a master's slaves go to the killer's house;
        // InfantryClass 0x00517FA0: a dead slave empties its node.
        if (SlaveManager != 0)
            SlaveManager->Free_Slaves(source, 0);
        if (SlaveOwner != 0 && SlaveOwner->SlaveManager != 0)
            SlaveOwner->SlaveManager->Lost_Slave(this);
        SlaveOwner = 0;
#endif
        Destroyed(source);
    }
    return result;
}

// The debris and the explosion anims of a dying techno (0x006CDC40's
// case 4 and Unit 0x006FD3A0). m5.3 finishing: the debris of 0x006CE2DD
// (not over water): RandomRanged(MinDebris, MaxDebris - 1) pieces, first
// DebrisTypes= in turns of abs(Random) % (DebrisMaximums= + 1) (the
// VoxelAnims themselves are not ported: the draws are taken), the rest
// DebrisAnims= or, without either list, Rules MetallicDebris= (20
// leptons up, one RandomRanged each).
void Techno_Death_Anims(TechnoClass *techno)
{
    TechnoTypeClass const *type = techno->Techno_Type_Class();
    if (type == 0)
        return;
    CoordStruct c = techno->Center_Coord();
    int n = type->Explosion.Count();
    if (n > 0) {
        AnimTypeClass *a = type->Explosion[(unsigned)Scen.Random.Random() % (unsigned)n];
        if (a != 0)
            new AnimClass(a, c, 0, 1, 0x600, 0);
    }
    n = type->DestroyAnim.Count();
    if (n > 0) {
        AnimTypeClass *a = type->DestroyAnim[(unsigned)Scen.Random.Random() % (unsigned)n];
        if (a != 0)
            new AnimClass(a, c, 0, 1, 0x600, 0);
    }
    // ---- m5.3 finishing (combat): the debris ----
    CellClass *cell = Map[Coord_Cell(c)];
    if (cell == 0 || cell->LandType == LAND_WATER || type->MaxDebris <= 0)
        return;
    int pieces = Scen.Random.Random_Ranged(type->MinDebris, type->MaxDebris - 1);
    int kinds = type->DebrisTypes.Count();
    if (kinds > 0) {
        int i = 0;
        // Port: a pass of maximums of 0 would loop for ever in the exe.
        for (int guard = 0; pieces > 0 && guard < 64; guard++) {
            int max = i < type->DebrisMaximums.Count() ? type->DebrisMaximums[i] : 0;
            int k = abs(Scen.Random.Random()) % (max + 1);
            if (k >= pieces)
                k = pieces;
            pieces -= k;
            if (++i >= kinds)
                i = 0;
        }
    }
    CoordStruct up = Make_Coord(c.X, c.Y, c.Z + 20);
    int anims = type->DebrisAnims.Count();
    TypeList<AnimTypeClass *> const &metal = Rule.AnimLists[RulesClass::AV_METALLIC_DEBRIS];
    for (; pieces > 0; pieces--) {
        AnimTypeClass *a = 0;
        if (anims > 0)
            a = type->DebrisAnims[Scen.Random.Random_Ranged(0, anims - 1)];
        else if (kinds == 0 && metal.Count() > 0)
            a = metal[Scen.Random.Random_Ranged(0, metal.Count() - 1)];
        else
            break;
        if (a != 0)
            new AnimClass(a, up, 0, 1, 0x600, 0);
    }
    // ---- end ----
}
// --- end m5.3 ---

// m5.7: game.exe 0x006DF600 (TechnoTypeClass vtable +0xBC)
int TechnoTypeClass::Flight_Level(void) const
{
    return FlightLevel != -1 ? FlightLevel : Rule.FlightLevel;
}

// ---- m5.7 transports ----

// game.exe 0x00468960
void TechnoClass::PassengersClass::Add(FootClass *foot)
{
    if (foot == 0)
        return;
    foot->Limbo();
    ObjectClass *tail = foot;
    while (tail->Next != 0 && tail->Next->Is_Techno())
        tail = tail->Next;
    tail->Next = First;
    First = foot;
    NumPassengers = 0;
    for (ObjectClass *o = First; o != 0; o = o->Next) {
        NumPassengers++;
        if (o->Next != 0 && !o->Next->Is_Techno())
            break;
    }
}

// game.exe 0x004689F0
FootClass *TechnoClass::PassengersClass::Remove_First(void)
{
    FootClass *first = First;
    if (first == 0)
        return 0;
    First = static_cast<FootClass *>(first->Next);
    first->Next = 0;
    NumPassengers--;
    return first;
}

// ---- Phase 7: mind control ----
// game.exe 0x006C1C50, the capture part of TechnoClass::Init (after the
// spawn manager): weapon 0 (vtable +0x39C) with a MindControl= warhead
// (WeaponType +0xAC, Warhead +0x153) gets a capture manager (+0x230).
void TechnoClass::Init_Capture_Manager(void)
{
    if (Techno_Type_Class() == 0)
        return;
    WeaponStruct const *w = Get_Weapon(0);
    if (w == 0 || w->WeaponType == 0 || w->WeaponType->Warhead == 0 || !w->WeaponType->Warhead->MindControl)
        return;
#if RA2_YURI
    // m9.3: gamemd.exe 0x006F40A2: the weapon's Damage= is the node count
    // (the Mastermind's 3), InfiniteMindControl= (+0x140) lets it overload.
    CaptureManager = new CaptureManagerClass(this, w->WeaponType->Damage, w->WeaponType->InfiniteMindControl);
#else
    CaptureManager = new CaptureManagerClass(this);
#endif
}
// ---- end ----

// ---- campaign pass 2: the change of owner ----
// game.exe 0x006CD940 (TechnoClass vtable +0x378, inferred name
// Set_Owner), partial. Ported: the target and destination dropped, the
// tag's death events (vtable +0xDC with no killer), the houses' tracking
// counts, the cell marks around the change, the owner, and an object on
// the map without a dock link gives up its orders and idles (vtable
// +0x414). Not ported: 0x006155E0 and 0x004ED440 / 0x004ED610 (the old
// and new house's object lists), the captured value (+0x5418) and kind
// counts (+0x5310 / +0x5364), the house's last capture (+0x53B8), the
// sight (0x00476B20 with +0x400), +0x372 (owned by the player: the port
// compares House with PlayerPtr), the factory/helipad exemption of the
// idle (BuildingType +0x1357) and vtable +0x424 / +0x420.
bool TechnoClass::Set_Owner(HouseClass *house, bool announce)
{
    (void)announce;
    if (house == House)
        return false;
    Assign_Target(0);
    Assign_Destination(0, true);
    Record_The_Kill(0);
    if (!IsActive)
        return false;
    if (House != 0)
        House->Remove_Tracking(this);
    if (house != 0)
        house->Add_Tracking(this);
    bool down = IsDown && !IsInLimbo;
    if (down)
        Mark(MARK_UP);
    HouseClass *old = House;
    House = house;
    if (down)
        Mark(MARK_DOWN);
    if (!IsInLimbo) {
        Assign_Destination(0, true);
        Assign_Target(0);
        Enter_Idle_Mode(false);
    }
    RA2Log("Set_Owner: %s %ld from %s to %s frame %d", Name(), UniqueID, old != 0 ? old->Type->ID : "-",
           house != 0 ? house->Type->ID : "-", Frame);
    return true;
}
// ---- end ----

// ---------------------------------------------------------------------
// Phase 7 m7.4: auto-targeting (Techno.h "auto-targeting"). The exe's
// way for every techno to pick a target of its own: TechnoClass::AI's
// targeting timer (0x006C7AC0), Area Guard's scan (FootClass 0x004C5900)
// and the shortened timer after a lost target (Detach 0x006D2D10).

#include "Aircraft.h"
#include "Infantry.h"
#include "Session.h"
#include "Unit.h"

namespace {

// game.exe 0x004F52F0 (HouseClass::IsControlledByHuman): the human in a
// network game; in the campaign also the houses with PlayerControl=.
bool Controlled_By_Human(HouseClass const *house)
{
    if (house == 0)
        return false;
    if (SessionType != 0)
        return house->IsHuman;
    return house->IsHuman || house->IsPlayerControl;
}

bool Is_Foot_RTTI(RTTIType rtti)
{
    return rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
}

// A target this object may pick: an active enemy techno outside a
// passive house (the civilians), not in limbo.
bool Threat_Candidate(TechnoClass const *self, TechnoClass const *t)
{
    if (t == self || !t->IsActive || t->IsInLimbo || t->Strength <= 0 || t->House == 0 || self->House == 0)
        return false;
    if (t->House->Is_Ally(self->House))
        return false;
    if (t->House->Type != 0 && t->House->Type->MultiplayPassive)
        return false;
    // Evaluate_Object 0x006C5CB2: a target disguised to this house's
    // eyes (vtable +0xC4) is passed over unless the type has
    // DetectDisguise= (+0xAF9). The exe still lets an AI house's object
    // take it while the target's timer at +0x184 runs, by chance (Rules
    // +0xC08 per difficulty); that timer is not kept (always run out).
    if (t->Is_Disguised_To(self->House)) {
        TechnoTypeClass const *type = self->Techno_Type_Class();
        if (type == 0 || !type->DetectDisguise)
            return false;
    }
    return true;
}

struct ThreatSearch {
    TechnoClass *Self;
    CoordStruct From;
    int Range;
    TechnoClass *Best;
    int BestScore;
};

void Threat_Test(TechnoClass *t, ThreatSearch &s)
{
    if (!Threat_Candidate(s.Self, t))
        return;
    CoordStruct c = t->Center_Coord();
    double dx = (double)(c.X - s.From.X);
    double dy = (double)(c.Y - s.From.Y);
    int d = (int)sqrt(dx * dx + dy * dy);
    if (s.Range >= 0 && d > s.Range)
        return;
    WeaponStruct const *w = t->Get_Weapon(0);
    int score = w != 0 && w->WeaponType != 0 ? d / 2 : d;
    if (s.Best != 0 && score >= s.BestScore)
        return;
    int which = s.Self->Select_Weapon(t);
    int e = s.Self->Can_Fire(t, which, false);
    if (e == FIRE_ILLEGAL || e == FIRE_CANT)
        return;
    s.Best = t;
    s.BestScore = score;
}

}  // namespace

TechnoClass *TechnoClass::Threat_Scan(int range, bool buildings)
{
    return Threat_Scan(Center_Coord(), range, buildings);
}

TechnoClass *TechnoClass::Threat_Scan(CoordStruct const &from, int range, bool buildings)
{
    WeaponStruct const *w = Get_Weapon(0);
    if (w == 0 || w->WeaponType == 0)
        return 0;
    ThreatSearch s;
    s.Self = this;
    s.From = from;
    s.Range = range;
    s.Best = 0;
    s.BestScore = 0;
    for (int i = 0; i < Units.Count(); i++)
        Threat_Test(Units[i], s);
    for (int i = 0; i < Infantry.Count(); i++)
        Threat_Test(Infantry[i], s);
    for (int i = 0; i < Aircraft.Count(); i++)
        Threat_Test(Aircraft[i], s);
    if (buildings || s.Best == 0) {
        for (int i = 0; i < Buildings.Count(); i++) {
            BuildingClass *b = Buildings[i];
            // The guard scan takes armed buildings only.
            if (!buildings && (b->Get_Weapon(0) == 0 || b->Get_Weapon(0)->WeaponType == 0))
                continue;
            Threat_Test(b, s);
        }
    }
    return s.Best;
}

// game.exe 0x006D9710 (the targeting timer at +0x148 has run out).
bool TechnoClass::Targeting_Timer_Expired(void) const
{
    if (TargetingStart == -1)
        return TargetingLeft == 0;
    return Frame - TargetingStart >= TargetingLeft;
}

// game.exe 0x006D40C0
bool TechnoClass::Can_Passive_Acquire(void)
{
    // (Frame - +0x3F4) against 0x00AC01CC: that global is 0 (.bss, never
    // written), the test always passes. vtable +0x1C4 (+0x208, a
    // temporal weapon holding the object): no temporal weapons.
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0 || !type->CanPassiveAquire)
        return false;
    // A garrisonable building (+0x121E) without occupants (0x004532F0,
    // +0x564): the port has no occupants.
    if (What_Am_I() == RTTI_BUILDING && static_cast<BuildingTypeClass const *>(type)->CanBeOccupied)
        return false;
    // A controller holding a victim (+0x230, the capture manager's +0x24)
    // does not look for another one (Yuri keeps his thrall). vtable
    // +0x304 (InfantryClass 0x00509090: the type's +0xC11, Engineer=) of
    // a human's object: no.
#if RA2_YURI
    // m9.3: gamemd.exe 0x007087C0: only a controller that cannot take
    // more (0x004722A0: not infinite and full) stops looking.
    if (CaptureManager != 0 && CaptureManager->Cannot_Control_Any_More())
        return false;
#else
    if (CaptureManager != 0 && CaptureManager->Has_Victim())
        return false;
#endif
    if (What_Am_I() == RTTI_INFANTRY && Controlled_By_Human(House)) {
        InfantryClass const *inf = static_cast<InfantryClass const *>(this);
        if (inf->Type != 0 && inf->Type->Engineer)
            return false;
    }
    // vtable +0x28C (0x006CD670): armed.
    WeaponStruct const *w = Get_Weapon(0);
    return w != 0 && w->WeaponType != 0;
}

// game.exe 0x006D4180
bool TechnoClass::Should_Auto_Target(void)
{
    if (TarCom == 0 && !Controlled_By_Human(House) && Is_Foot_RTTI(What_Am_I())) {
        TeamClass const *team = Team_Of(static_cast<FootClass const *>(this));
        if (team != 0 && team->Type != 0 && !team->Type->Suicide && team->Type->Aggressive
            && Mission == MISSION_MOVE)
            return true;
    }
    if (!Can_Passive_Acquire())
        return false;
    // The BalloonHover= move case (+0xB1A; vtable +0x1A4, +0x494, the
    // locomotor's 0x00613B60) is not ported.
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type != 0 && !type->OpportunityFire) {
        if (Mission != MISSION_GUARD)
            return false;
        // The weapon test (vtable +0x388/+0x39C, WeaponType +0x126 against
        // the target's weapon) is not ported.
    }
    return true;
}

// game.exe 0x006D46D0 (vtable +0x344)
bool TechnoClass::Target_And_Estimate(CoordStruct const &coord, int method)
{
    LastTargetFrame = Frame;
    int delay = Scen.Random.Random_Ranged(0, 2);
    delay += Mission == MISSION_AREA_GUARD ? Rule.GuardAreaTargetingDelay : Rule.NormalTargetingDelay;
    TargetingStart = Frame;
    TargetingLeft = delay;
    if (TarCom != 0 && IsTargetAutoAcquired) {
        int which = Select_Weapon(TarCom);
        int e = Can_Fire(TarCom, which, true);
        // FIRE_CANT with a spawn manager (0x0068A4B0) keeps the target:
        // the spawns are on their way.
        if (e == FIRE_ILLEGAL || e == FIRE_RANGE || (e == FIRE_CANT && SpawnManager == 0))
            Assign_Target(0);
    }
    if (TarCom == 0) {
        TechnoClass *threat = Greatest_Threat(method & 3, coord);
        // DistributedFire= (+0x5CF) and the damage estimate on the target
        // (0x006CA6C0 into +0x70) are not ported.
        if (threat != 0)
            Assign_Target(threat);
    }
    return TarCom != 0;
}

// vtable +0x36C, simplified (Techno.h).
TechnoClass *TechnoClass::Greatest_Threat(int method, CoordStruct const &coord)
{
    TechnoTypeClass const *type = Techno_Type_Class();
    if (type == 0)
        return 0;
    // 0x006C6530: NoAutoFire= of a human's object; UnitClass 0x00706A10
    // tests its +0xBAA the same way (not read).
    if (type->NoAutoFire && Controlled_By_Human(House))
        return 0;
    int range;
    if (method & 1) {
        range = Guard_Range(0);
    } else if (method & 2) {
        range = Guard_Range(Mission == MISSION_PATROL ? 2 : 1);
    } else {
        return Threat_Scan(coord, -1, true);
    }
    if (range == 0) {
        // In cells: the longer weapon range + 1 + AirRangeBonus= (+0x5B4,
        // 0 in the 1.006 rules; not read).
        int r1 = Weapon_Range(1);
        int r0 = Weapon_Range(0);
        int r = r1 < r0 ? r0 : r1;
        range = (r / 256 + 1) * 256;
    }
    return Threat_Scan(coord, range, false);
}

// game.exe 0x006C7AC0, the targeting timer's part of TechnoClass::AI.
void TechnoClass::AI_Targeting(void)
{
    if (!IsActive || IsInLimbo || !Targeting_Timer_Expired())
        return;
    // vtable +0x450 (TechnoClass 0x006D8F90: false; FootClass 0x004CDBD0:
    // +0x4B4 == 0x1D, not kept by the port) and its +0x458: not ported.
    if (Mission != MISSION_MOVE && Mission != MISSION_HARVEST && Mission != MISSION_GUARD)
        return;
    if (!Should_Auto_Target())
        return;
    LastTargetFrame = Frame;
    AbstractClass *old = TarCom;
    if (Target_And_Estimate(Coord, 1) && TarCom != old)
        IsTargetAutoAcquired = true;
}
// ---- end ----

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. TechnoClass::Load (game.exe 0x006D6850) /
// Save (0x006D6A80, RadioClass's only): no extras of its own. Load
// requests fix-ups for +0x1B4 (House), +0x25C..+0x278 (the particle
// systems), +0x1B0, +0x3F8, +0x228, +0x22C, +0x230, +0x384, +0x238,
// +0x234, +0x23C, +0x40C, +0x410, +0x208, +0x20C, +0xFC, +0x27C and
// +0x108 (an object with +0x108 set goes into the vector 0x00AC0BF8;
// neither is ported), clears +0x408 and sets +0x3EC = 1, +0x3F0 = 0.
// The unique ID table entry is the derived classes' Load
// (Persist_Loaded). Verified against four Windows saves (ALL01T,
// SOV01T, SAVE0029, SAVE4823; docs/findings.md "Save games: techno
// family").

#include "TechnoPersist.h"

TechnoClass::TechnoClass(NoInitClass const &x) :
    RadioClass(x)
{
#if RA2_YURI
    SlaveManager = 0;  // Phase 9 m9.3: not in the RA2 save format
    SlaveOwner = 0;
#endif
    TarCom = 0;
    SuspendedTarCom = 0;
    ArchiveTarget = 0;
    Destination = 0;
    IsTethered = false;
    IsDiscoveredByPlayer = false;
    IsDisguised = false;  // Phase 7 m7.4
    DisguiseFrame = 0;
    Disguise = 0;
    DisguisedAsHouse = 0;
    House = 0;
    Group = -1;
    LastSightRange = 0;
    RandomValue = 0;
    IsWithinUsableArea = false;
    Passengers.NumPassengers = 0;
    Passengers.First = 0;
    AngleRotatedForwards = 0.0f;
    SpawnedInAir = false;
    Veterancy = 0.0;
    LastRank = -1;
    FireParticleSystem = 0;
    SparkParticleSystem = 0;
    DamageParticleSystem = 0;
    ROFTimerStart = 0;
    ROFTimerLeft = 0;
    LastROF = 0;
    Ammo = -1;
    BurstIndex = 0;
    ArmorBias = 1.0;
    FirepowerBias = 1.0;
    SpawnManager = 0;
    SpawnOwner = 0;
    CaptureManager = 0;  // Phase 7 (mind control)
    MindControlledBy = 0;
    BeingWarpedOut = false;
    WarpingOut = false;
    IsImmobilized = false;
    ChronoState = 0;
    ChronoLockRemaining = 0;
    ChronoDestCoords = Make_Coord(0, 0, 0);
    for (int i = 0; i < 4; i++)
        Storage[i] = 0.0f;
    HarvStage = 0;
    HarvStageStart = -1;
    HarvStageLength = 0;
    HarvStageRate = 0;
    TargetingStart = -1;  // Phase 7 m7.4
    TargetingLeft = 0;
    LastTargetFrame = 0;
    IsTargetAutoAcquired = false;
#if RA2_YURI
    Init_YR();  // m9.3 (TechnoYR.cpp)
#endif
}

void TechnoClass::Persist(PersistImage &image)
{
    RadioClass::Persist(image);
    // ObjectClass's StageClass (+0xE0 stage, +0xE4 timer, +0xF0 rate);
    // infantry and buildings map their own names for it after this.
    image.I32(0xE0, HarvStage);
    image.I32(0xE4, HarvStageStart);
    image.I32(0xEC, HarvStageLength);
    image.I32(0xF0, HarvStageRate);
    // PassengersClass (+0xF8 the count, +0xFC the first).
    image.I32(0xF8, Passengers.NumPassengers);
    image.Ptr(0xFC, Passengers.First);
    image.I32(0x110, LastRank);
#if RA2_YURI
    // gamemd.exe's VeterancyStruct is a float (+0x150; 0x0074FF90 compares
    // it as one), 4 bytes of padding after it (m9.4).
    {
        float veterancy = (float)Veterancy;
        image.Raw().Float(0x150, veterancy);
        if (image.Loading)
            Veterancy = veterancy;
    }
#else
    image.Double(0x118, Veterancy);
#endif
    image.Double(0x120, ArmorBias);
    image.Double(0x128, FirepowerBias);
    // Phase 7 m7.4: the targeting timer (+0x148 start, +0x150 duration).
    image.I32(0x148, TargetingStart);
    image.I32(0x150, TargetingLeft);
    // The iron curtain timer (+0x154); the port's State (Techno.h says
    // +0x16C) is not saved: +0x16C is the unused word of the timer at
    // +0x160 (heap garbage in the Windows saves).
    image.I32(0x154, IronCurtain.Start);
    image.I32(0x15C, IronCurtain.Left);
    image.Bool(0x170, IsDisguised);  // Phase 7 m7.4: the disguise
    image.I32(0x174, DisguiseFrame);
    image.I32(0x1AC, Group);
    image.Ptr(0x1B0, ArchiveTarget);
    image.Ptr(0x1B4, House);
    image.I32(0x1F4, LastSightRange);
    image.Bool(0x204, BeingWarpedOut);
    image.Bool(0x205, WarpingOut);
    image.Bool(0x210, IsImmobilized);
    image.I32(0x214, ChronoState);
    image.I32(0x218, ChronoLockRemaining);
    image.Coord(0x21C, ChronoDestCoords);
    image.Ptr(0x228, TarCom);
    image.Ptr(0x22C, SuspendedTarCom);
    image.Ptr(0x230, CaptureManager);    // Phase 7: mind control
    image.Ptr(0x234, MindControlledBy);
    image.Ptr(0x238, SpawnManager);
    image.Ptr(0x23C, SpawnOwner);
    image.Float(0x240, AngleRotatedForwards);
    image.I32(0x244, ROFTimerStart);
    image.I32(0x24C, ROFTimerLeft);
    image.I32(0x250, LastROF);
    image.I32(0x254, Ammo);
    image.Ptr(0x25C, FireParticleSystem);
    image.Ptr(0x260, SparkParticleSystem);
    image.Ptr(0x268, DamageParticleSystem);
    for (int i = 0; i < 4; i++)
        image.Float(0x294 + 4 * i, Storage[i]);
    // +0x2C8 is the barrel facing (not kept), +0x2E0 the body, +0x2F8
    // the turret.
    Persist_Facing(image, 0x2E0, PrimaryFacing);
    Persist_Facing(image, 0x2F8, TurretFacing);
    image.I32(0x310, BurstIndex);
    image.U16(0x320, RandomValue);
    image.Bool(0x32C, SpawnedInAir);
    image.Bool(0x32D, IsWithinUsableArea);
    image.Bool(0x370, IsTethered);
    image.Bool(0x373, IsDiscoveredByPlayer);
    image.Ptr(0x40C, Disguise);  // Phase 7 m7.4 (InfantryClass::Load fixes both up)
    image.Ptr(0x410, DisguisedAsHouse);
    image.I32(0x3F4, LastTargetFrame);  // Phase 7 m7.4
    image.U8(0x404, IsTargetAutoAcquired);  // raw byte, see Techno.h
    // Destination (port-only: the exe's TechnoClass keeps none; feet use
    // NavCom) stays 0.
#if RA2_YURI
    // m9.4: the fields only gamemd.exe's TechnoClass has, at its own
    // offsets (Load 0x0070BF50 swizzles +0x2C8, +0x2D8, +0x2DC).
    PersistImage yr = image.Raw();
    yr.I32(0x120, LastFireFrame);
    yr.I32(0x140, CurrentGattlingStage);
    yr.I32(0x144, GattlingValue);
    yr.Ptr(0x2C8, MindControlRingAnim);
    yr.Ptr(0x2D8, SlaveManager);
    yr.Ptr(0x2DC, SlaveOwner);
#endif
}

// The derived classes' Load (Unit 0x00707C20, Infantry 0x00508570,
// Building 0x0044EF90, Aircraft 0x0041AB80): the object leaves the
// unique ID table and goes back in with its saved ID.
void TechnoClass::Persist_Loaded(void)
{
    Unique_ID_Unregister(this);
    Unique_ID_Register(this);
}
