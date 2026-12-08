// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RulesClass of game.exe 1.006 (Rules.cpp; the object 0x00839848 points
// at, 0x1180+ bytes): reads RULES.INI into the type heaps (Type.h,
// Hdata.h, Side.h) and keeps the global settings the type classes need.
//
// Ported so far: Process (0x006437F0) in the exe's order with every
// reader that makes or names a type (so every heap has the exe's order
// and indices), Read_INI of each type (LoadTypesFromINI 0x00652270), the
// [Colors] names, [General] BuildupTime and TreeStrength, the type
// references of [General], [AI], [CrateRules], [CombatDamage],
// [Radiation], [AudioVisual] and [SpecialWeapons]. The other settings of
// those sections, [JumpjetControls], [Powerups], [LandCharacteristics],
// [IQ], [Difficulty], [ElevationModel], [WallModel], [Tiberiums] and the
// AdvancedCommandBar follow with the code that uses them (logged once by
// Process).

#ifndef RA2_RULES_H
#define RA2_RULES_H

#include "Typelist.h"

class CCINIClass;
class BuildingTypeClass;
class UnitTypeClass;
class InfantryTypeClass;
class AircraftTypeClass;
class AnimTypeClass;
class OverlayTypeClass;
class TerrainTypeClass;
class SmudgeTypeClass;
class WeaponTypeClass;
class WarheadTypeClass;
class BulletTypeClass;
class ParticleSystemTypeClass;
class VoxelAnimTypeClass;

class RulesClass
{
public:
    RulesClass(void);

    // game.exe 0x006433A0 (inferred name Initialize; Read_Scenario calls
    // it before a map is read): every type heap is emptied, [Maximums]
    // Players read, then Process(rules) and Process(LANGRULE.INI) when
    // that file exists. The exe then processes the multiplayer mode's
    // rules (0x005B7840) for a multiplayer session; the caller does that
    // with Process.
    void Initialize(CCINIClass &rules);

    // game.exe 0x006437F0
    void Process(CCINIClass &ini);

    // game.exe 0x00647E60: the [Colors] entries (name = H,S,V), in order.
    // The exe makes two colour schemes from each; the port keeps the
    // names and values until the colour schemes are ported.
    bool Read_Colors(CCINIClass &ini);
    // game.exe 0x0064DD90: [AdvancedCommandBar] (or, for a multiplayer
    // session, [MultiplayerAdvancedCommandBar]) ButtonList= into the
    // command bar's slots (TabClass).
    bool Read_AdvancedCommandBar(CCINIClass &ini, bool multiplayer);

    // game.exe 0x00469F50: a colour by [Colors] name (the default is the
    // name of `defvalue`); the index into the [Colors] list, `defvalue`
    // when the name is unknown.
    int Get_Color(CCINIClass &ini, char const *section, char const *entry, int defvalue) const;

    // The type references of game.exe 0x00643E10 (RulesClass::AudioVisual)
    // in its order; the sounds are read by Rules_Read_Audio_Visual
    // (Vocclass.cpp).
    void Audio_Visual(CCINIClass &ini);

    struct ColorStruct {
        char Name[0x20];
        unsigned char HSV[3];
    };
    TypeList<ColorStruct> Colors;

    // [Maximums]
    int MaxPlayers;                         // +0x1138 Players=

    // [AI]
    double AttackDelay;                     // +0xD80 (scales the houses' first AI timer)

    // game.exe 0x0064D610 (Read_LandCharacteristics, inferred name):
    // [Clear] .. [Weeds] (the LandType names), per SpeedType the speed
    // fraction (percent, at most 1.0; default 1.0, Winged always 1.0) and
    // Buildable. In the exe a float table at 0x00850EA0 (land * 9 +
    // speed type; the ninth float of a land is unused here).
    void Land_Characteristics(CCINIClass &ini);
    enum { LAND_TYPES = 12, SPEED_TYPES = 8 };
    float LandSpeed[LAND_TYPES][SPEED_TYPES];
    bool LandBuildable[LAND_TYPES];
    // The speed fraction of a land and speed type (0 for an unknown one).
    float Land_Speed(int land, int speed) const;

    // [General]
    double BuildupTime;                     // +0x1178 minutes
    int TreeStrength;                       // +0xE1C
    UnitTypeClass *LargeVisceroid;
    UnitTypeClass *SmallVisceroid;
    WeaponTypeClass *DropPodWeapon;
    TypeList<VoxelAnimTypeClass *> ExplosiveVoxelDebris;
    VoxelAnimTypeClass *TireVoxelDebris;
    VoxelAnimTypeClass *ScrapVoxelDebris;
    BuildingTypeClass *RepairBay;
    BuildingTypeClass *GDIGateOne;
    BuildingTypeClass *GDIGateTwo;
    BuildingTypeClass *NodGateOne;
    BuildingTypeClass *NodGateTwo;
    BuildingTypeClass *WallTower;
    TypeList<BuildingTypeClass *> Shipyard;
    BuildingTypeClass *GDIPowerPlant;
    BuildingTypeClass *GDIPowerTurbine;
    BuildingTypeClass *NodRegularPower;
    BuildingTypeClass *NodAdvancedPower;
#if RA2_YURI
    BuildingTypeClass *ThirdPowerPlant;  // gamemd.exe Rules +0x8A8 (m9.3)
#endif
    BuildingTypeClass *GDIFirestormGenerator;
    UnitTypeClass *GDIHunterSeeker;
    UnitTypeClass *NodHunterSeeker;
    TypeList<UnitTypeClass *> BaseUnit;
    TypeList<UnitTypeClass *> HarvesterUnit;
    TypeList<AircraftTypeClass *> PadAircraft;
    InfantryTypeClass *Paratrooper;
    InfantryTypeClass *AlliedDisguise;
    InfantryTypeClass *SovietDisguise;
    InfantryTypeClass *Engineer;
    InfantryTypeClass *Technician;
    InfantryTypeClass *Pilot;
    InfantryTypeClass *AlliedCrew;
    InfantryTypeClass *SovietCrew;
    TypeList<InfantryTypeClass *> AmerParaDropInf;
    TypeList<InfantryTypeClass *> AllyParaDropInf;
    TypeList<InfantryTypeClass *> SovParaDropInf;
    WarheadTypeClass *LightningWarhead;
    BuildingTypeClass *PrismType;
    AircraftTypeClass *V3RocketType;
    AircraftTypeClass *DMislType;
    TerrainTypeClass *VeinholeTypeClass;
    TypeList<TerrainTypeClass *> DefaultMirageDisguises;

    // [AI] (0x0064C2B0): the building lists.
    enum {
        AI_BUILD_CONST, AI_BUILD_POWER, AI_BUILD_REFINERY, AI_BUILD_BARRACKS, AI_BUILD_TECH,
        AI_BUILD_WEAPONS, AI_BUILD_DEFENSE, AI_BUILD_PDEFENSE, AI_BUILD_AA, AI_BUILD_HELIPAD,
        AI_BUILD_RADAR, AI_CONCRETE_WALLS, AI_NS_GATES, AI_EW_GATES, AI_BUILD_NAVAL_YARD,
        AI_BUILD_DUMMY, AI_NEUTRAL_TECH, AI_LIST_COUNT
    };
    TypeList<BuildingTypeClass *> AIBuildings[AI_LIST_COUNT];

    // [CrateRules]
    OverlayTypeClass *WoodCrateImg;
    OverlayTypeClass *CrateImg;
    OverlayTypeClass *WaterCrateImg;
    UnitTypeClass *UnitCrateType;

    // [CombatDamage]
    enum { SCORCH_LISTS = 5 };
    TypeList<SmudgeTypeClass *> Scorches[SCORCH_LISTS];  // Scorches, Scorches1..4
    TypeList<AnimTypeClass *> SplashList;
    WarheadTypeClass *FlameDamage;
    WarheadTypeClass *FlameDamage2;
    WarheadTypeClass *C4Warhead;
    WarheadTypeClass *V3Warhead;
    WarheadTypeClass *DMislWarhead;
    WarheadTypeClass *V3EliteWarhead;
    WarheadTypeClass *DMislEliteWarhead;
    WarheadTypeClass *IvanWarhead;
    WeaponTypeClass *DeathWeapon;
    WarheadTypeClass *IonCannonWarhead;
    WarheadTypeClass *FirestormWarhead;
    WarheadTypeClass *VeinholeWarhead;
    enum { DEFAULT_SYSTEMS = 10 };
    ParticleSystemTypeClass *DefaultSystems[DEFAULT_SYSTEMS];  // DefaultFirestormExplosionSystem ..

    // [Radiation]
    WarheadTypeClass *RadSiteWarhead;

    // [AudioVisual] (the anims and the other types; see Audio_Visual).
    UnitTypeClass *UnloadingHarvester;
    TypeList<VoxelAnimTypeClass *> BarrelDebris;
    ParticleSystemTypeClass *BarrelParticle;
    TypeList<AnimTypeClass *> DropPod;
    enum {
        AV_DROP_POD_PUFF, AV_BARREL_EXPLODE, AV_WAKE, AV_FLAMING_INFANTRY, AV_NUKE_TAKE_OFF,
        AV_INFANTRY_HEAD_POP, AV_INFANTRY_NUKED, AV_BEHIND, AV_VEIN_ATTACK, AV_DIG, AV_ION_BLAST,
        AV_ION_BEAM, AV_CHRONO_BEAM, AV_CHRONO_BLAST, AV_CHRONO_BLAST_DEST, AV_CHRONO_PLACEMENT,
        AV_WARP_IN, AV_WARP_OUT, AV_WARP_AWAY, AV_CHRONO_SPARKLE1, AV_IRON_CURTAIN_INVOKE_ANIM,
        AV_WEAPON_NULLIFY_ANIM, AV_INFANTRY_EXPLODE, AV_ATMOSPHERE_ENTRY,
        AV_WEATHER_CON_BOLT_EXPLOSION, AV_SMOKE, AV_SMOKE2, AV_FIRESTORM_ACTIVE_ANIM,
        AV_FIRESTORM_IDLE_ANIM, AV_FIRESTORM_AIR_ANIM, AV_FIRESTORM_GROUND_ANIM, AV_MOVE_FLASH,
        AV_PARACHUTE, AV_BOMB_PARACHUTE, AV_SMALL_FIRE, AV_LARGE_FIRE, AV_DROP_ZONE_ANIM,
        AV_EM_PULSE_SPARKLES, AV_ORE_TWINKLE, AV_ANIM_COUNT
    };
    AnimTypeClass *Anims[AV_ANIM_COUNT];
    enum {
        AV_TREE_FIRE, AV_DEAD_BODIES, AV_METALLIC_DEBRIS, AV_BRIDGE_EXPLOSIONS,
        AV_DAMAGE_FIRE_TYPES, AV_WEATHER_CON_CLOUDS, AV_WEATHER_CON_BOLTS, AV_ON_FIRE,
        AV_ANIM_LIST_COUNT
    };
    TypeList<AnimTypeClass *> AnimLists[AV_ANIM_LIST_COUNT];

    // [SpecialWeapons]
    TypeList<BuildingTypeClass *> HSBuilding;
    WarheadTypeClass *NukeWarhead;
    BulletTypeClass *NukeProjectile;
    BulletTypeClass *NukeDown;
    WarheadTypeClass *EMPulseWarhead;
    BulletTypeClass *EMPulseProjectile;

private:
    void General(CCINIClass &ini);          // 0x00647F40 (type references, BuildupTime, TreeStrength)
    void AI(CCINIClass &ini);               // 0x0064C2B0 (the building lists)
    void Load_Types(CCINIClass &ini);       // 0x00652270 LoadTypesFromINI
    void Crate_Rules(CCINIClass &ini);      // 0x006469B0 (type references)
    void Combat_Damage(CCINIClass &ini);    // 0x00646C60 (type references)
    void Radiation(CCINIClass &ini);        // 0x00647B60 (RadSiteWarhead)
    void Special_Weapons(CCINIClass &ini);  // 0x00643B80

    // m5.2 (movement): the numbers the locomotors and the path finder read.
    // The exe reads them in its section readers ([General] 0x00647F40,
    // [AI] 0x0064C2B0, [AudioVisual] 0x00643E10); the port reads them
    // together (Movement_Rules), the order does not matter for numbers.
    void Movement_Rules(CCINIClass &ini);
public:
    double VeteranSpeed;        // +0x598 [General]
    double TrackedUphill;       // +0x690 [General]
    double TrackedDownhill;     // +0x698
    double WheeledUphill;       // +0x6A0
    double WheeledDownhill;     // +0x6A8
    double ConditionGreen;      // +0x1360 [AudioVisual] (I: the green/yellow split)
    double ConditionYellow;     // +0x1368 [AudioVisual]
    double ConditionRed;        // +0x1370 [AudioVisual]
    int CloseEnough;            // +0x1380 [General] leptons (Get_Lepton)
    double PathDelay;           // +0x13C8 [AI] minutes (* 900 = frames)
    int BlockagePathDelay;      // +0x13D0 [AI] frames
    // --- m5.7 aircraft and paradrops ---
    int FlightLevel;            // +0x6DC [General] (1500)
    int SpyPowerBlackout;       // +0xB74 [General] frames (0x00649486)
    int ParachuteMaxFallRate;   // +0x6E0 [General] (-3)
    int NoParachuteMaxFallRate; // +0x6E4 [General] (-100)
    int ParadropRadius;         // +0x468 [General] leptons (1024)
    int PoseDir;                // +0x50 [General] aircraft landing facing (0..7)
    int ChuteSound;             // +0x63C [AudioVisual] the VocClass index (-1)
    bool CurleyShuffle;         // +0x1425 [General] (no): an aircraft repositions between shots
    // --- m5.7 end ---

    // ---- m5.7-hover/teleport ----
    // [General] (read in 0x00647F40; the port reads them in
    // Movement_Rules). HoverHeight is an integer (leptons), the others
    // Get_Double (a '%' value is a fraction).
    int HoverHeight;            // +0x4EC (120)
    double HoverBob;            // +0x4F0 minutes per bob cycle (30.0)
    double HoverBoost;          // +0x4F8 speed factor on a straight path (1.3)
    double HoverAcceleration;   // +0x500 minutes from 0 to full speed (0.03)
    double HoverBrake;          // +0x508 minutes from full speed to 0 (0.03)
    double HoverDampen;         // +0x510 vertical velocity factor per frame (0.8)
    // [General] Chrono* (teleport locomotor and the chronosphere).
    int ChronoDelay;            // +0xAAC frames (60)
    int ChronoReinfDelay;       // +0xAB0 frames (60)
    int ChronoDistanceFactor;   // +0xAB4 leptons per frame of delay (32)
    bool ChronoTrigger;         // +0xAB8 the delay grows with the distance (yes)
    int ChronoMinimumDelay;     // +0xABC frames (0)
    int ChronoRangeMinimum;     // +0xAC0 leptons (0)
    // ---- end ----
    // ---- Phase 7 m7.4 auto-targeting ----
    // [General] (0x00647F40; constructor 0x00640B80): the targeting
    // timer's period (TechnoClass 0x006D46D0) in Area Guard and otherwise.
    int GuardAreaTargetingDelay;  // +0xBF8 frames (36)
    int NormalTargetingDelay;     // +0xBFC frames (27)
    // ---- end ----
    // ---- m5.7-transport ----
    // [CombatDamage] PlayerScatter= (read by 0x00646C60; default no): the
    // player's infantry scatter of their own accord (InfantryClass::Scatter).
    bool PlayerScatter;         // +0x1431
    // ---- end ----
    // ---- Phase 7 m7.4 C4 ----
    // [CombatDamage] C4Delay= (0x00646C60): minutes until planted C4
    // goes off (Building.h "C4").
    double C4Delay;             // +0x13B8
    // ---- end ----
};

// The rules object (0x00839848 points at it in the exe).
extern RulesClass Rule;

// The port's own check (RA2_RULES_CHECK set; Init_Rules calls it): caches
// CONQUER.MIX and CAMEO.MIX as Init_Bulk_Data does, runs Initialize for
// the temperate theater, logs the time, the count of every heap, the
// images and voxels found and a few fields to compare with RULES.INI and
// ART.INI.
void Rules_Check(void);

#endif
