// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The type classes of game.exe 1.006 that RULES.INI and ART.INI describe
// (TYPE.H in the Westwood code base): ObjectTypeClass (Object.cpp),
// TechnoTypeClass (Techno.CPP), BuildingTypeClass (Bdata.cpp),
// UnitTypeClass (Udata.cpp), InfantryTypeClass (Idata.cpp),
// AircraftTypeClass (Aadata.cpp), AnimTypeClass (Adata.cpp),
// OverlayTypeClass (Odata.cpp), TerrainTypeClass (Tdata.cpp),
// SmudgeTypeClass (Sdata.cpp), WeaponTypeClass (Weapon.cpp),
// WarheadTypeClass (Warhead.cpp), BulletTypeClass (Bbdata.cpp) and the
// types they only refer to so far (ParticleTypeClass, ParticleSystemType-
// Class, VoxelAnimTypeClass, SuperWeaponTypeClass).
//
// Each class keeps its heap (the exe's DynamicVectorClass; the order is
// the type's index, which the simulation and the save games use) as
// `Array`. A type adds itself in its constructor, as in the exe, and
// leaves it in its destructor. Find_Or_Make (one per class in the exe,
// e.g. BuildingTypeClass 0x0045E0E0) returns 0 for "<none>" and "none",
// the existing type (case-insensitive ID), or a new one.
//
// The fields are the ones drawing an object at rest, placing it and the
// start of a game need, named as in YRpp / the Westwood code base, with
// the exe's offsets in comments. What each Read_INI skips is listed at the
// function (Object.cpp, Techno.cpp, ...). Field layout is the port's own
// (never laid over data).

#ifndef RA2_TYPE_H
#define RA2_TYPE_H

#include <string.h>

#include <windows.h>

#include "Abstract.h"
#include "Cell.h"
#include "Surface.h"
#include "Typelist.h"
#include "Theater.h"
#include "Voxel.h"

class CCINIClass;
struct SHPStruct;
class BuildingTypeClass;
class UnitTypeClass;
class InfantryTypeClass;
class AircraftTypeClass;
class AnimTypeClass;
class OverlayTypeClass;
class WeaponTypeClass;
class WarheadTypeClass;
class BulletTypeClass;
class ParticleTypeClass;
class ParticleSystemTypeClass;
class VoxelAnimTypeClass;

// The INI readers' helpers (Object.cpp).
// A sound name as a VocClass index; `defvalue` when empty or unknown
// (the exe's ReadString + VocClass::Find_Index pattern).
int Read_Sound(CCINIClass &ini, char const *section, char const *entry, int defvalue);
// m6.3: a comma list of sound names (0x0050B0E0 + 0x0050B610): a present
// entry replaces the list with the names that are sounds.
void Read_Sound_List(CCINIClass &ini, char const *section, char const *entry, TypeList<int> &list);
// The image of NAME.SHP from the cached archives (MixFileClass::Retrieve,
// 0x005956C0); 0 when it is not there.
SHPStruct const *Retrieve_Shape(char const *name, char const *extension = ".SHP");
// game.exe 0x005D7BD0 (__fastcall name, theater): the NewTheater rule. A
// name whose first letter is G, N or C and second letter A or T
// (case-insensitive) gets the theater's letter as its second letter;
// nothing happens for THEATER_NONE.
void Theater_Name(char *name, TheaterType theater);
// game.exe 0x005D7C20: the generic fallback, second letter 'G'.
inline void Generic_Name(char *name) { name[1] = 'G'; }
// strncpy with the terminator (the exe's fixed-size name fields).
inline void Copy_Type_Name(char *dest, char const *source, int size)
{
    strncpy(dest, source, (size_t)(size - 1));
    dest[size - 1] = 0;
}
// game.exe 0x0046C520: Prerequisite= as building heap indices, the
// generic POWER, FACTORY, BARRACKS, RADAR, TECH, PROC as -1..-6 (Techno.cpp).
void Read_Prerequisites(CCINIClass &ini, char const *section, char const *entry, TypeList<int> &list);

// The heap helpers every type class uses (the exe has one copy per class).
template<class T>
T *Type_Find(TypeList<T *> const &array, char const *name)
{
    if (name == 0)
        return 0;
    for (int i = 0; i < array.Count(); i++)
        if (_stricmp(array[i]->ID, name) == 0)
            return array[i];
    return 0;
}

template<class T>
int Type_Find_Index(TypeList<T *> const &array, char const *name)
{
    if (name == 0)
        return -1;
    for (int i = 0; i < array.Count(); i++)
        if (_stricmp(array[i]->ID, name) == 0)
            return i;
    return -1;
}

template<class T>
T *Type_Find_Or_Make(TypeList<T *> &array, char const *name)
{
    if (name == 0 || _stricmp("<none>", name) == 0 || _stricmp("none", name) == 0)
        return 0;
    T *type = Type_Find(array, name);
    if (type != 0)
        return type;
    return new T(name);
}

// A comma list of type names (strtok ","), each through Find_Or_Make;
// unknown "<none>"/"none" entries are left out. The list keeps its old
// contents when the entry is missing or empty (the exe builds a new list
// only when ReadString gives something).
template<class T>
void Read_Type_List(CCINIClass &ini, char const *section, char const *entry, TypeList<T *> &list);

#define RA2_TYPE_HEAP(T)                                                             \
public:                                                                              \
    static TypeList<T *> Array;                                                      \
    static T *Find(char const *name) { return Type_Find(Array, name); }              \
    static int Find_Index(char const *name) { return Type_Find_Index(Array, name); } \
    static T *Find_Or_Make(char const *name) { return Type_Find_Or_Make(Array, name); } \
    static void Clear_All(void)                                                      \
    {                                                                                \
        while (Array.Count() > 0)                                                    \
            delete Array[Array.Count() - 1];                                         \
    }

/*
 * ObjectTypeClass (Object.cpp; RTTI ObjectTypeClass, vtable 0x007A76F8).
 */
class ObjectTypeClass : public AbstractTypeClass
{
public:
    // game.exe 0x005D57F0
    explicit ObjectTypeClass(char const *name);
    virtual ~ObjectTypeClass(void);
    // Phase 7: the load constructor (a type of a save the port has no
    // match for is read into one and deleted): nothing the destructor
    // frees.
    explicit ObjectTypeClass(NoInitClass const &x) : AbstractTypeClass(x), Image(0), ImageAllocated(false), AlphaImage(0)
    {
        VoxelStruct none = {0, 0};
        MainVoxel = TurretVoxel = BarrelVoxel = none;
        for (int i = 0; i < 15; i++)
            ChargerTurrets[i] = ChargerBarrels[i] = none;
    }

    // game.exe 0x005D7810 (vtable +0x64)
    virtual bool Read_INI(CCINIClass &ini);
    // vtable +0x9C (game.exe 0x005D5FC0 for most types): the shape.
    virtual SHPStruct const *Get_Image(void) const { return Image; }

    // game.exe 0x005D7630 (inferred name Load_Image): the shape of
    // ImageFile for the scenario's theater: Theater=yes uses the
    // theater's extension (NAME.TEM), NewTheater=yes the theater letter
    // (Theater_Name); AlternateArcticArt appends 'A' to the image name in
    // snow (once). Sets MaxDimension from the shape (at least 8).
    void Load_Image(void);
    // game.exe 0x005D6730 (YRpp LoadVoxel): MainVoxel from ImageFile.VXL/
    // .HVA and the turret/barrel voxels (IMAGETUR, IMAGEBARL; for units
    // without a turret IMAGEW (APC only) and IMAGEWO (NoSpawnAlt)); all
    // freed when one fails. MaxDimension from the VXL's sections.
    void Load_Voxel(void);
    // Frees the voxels (MainVoxel, TurretVoxel, BarrelVoxel, the charge
    // turrets/barrels).
    void Free_Voxels(void);

    unsigned char RadialColor[3];   // +0x98
    int Armor;                      // +0x9C ArmorType
    int Strength;                   // +0xA0
    SHPStruct const *Image;         // +0xA4
    bool ImageAllocated;            // +0xA8 (Image was read into memory, not retrieved)
    SHPStruct const *AlphaImage;    // +0xAC
    VoxelStruct MainVoxel;          // +0xB0
    VoxelStruct TurretVoxel;        // +0xB8
    VoxelStruct BarrelVoxel;        // +0xC0
    VoxelStruct ChargerTurrets[15]; // +0xC8
    VoxelStruct ChargerBarrels[15]; // +0x140
    bool NoSpawnAlt;                // +0x1B8
    int MaxDimension;               // +0x1BC
    int CrushSound;                 // +0x1C0 VocClass index
    int AmbientSound;               // +0x1C4
    char ImageFile[0x19];           // +0x1C8 the art.ini section (Image=, default the ID)
    bool AlternateArcticArt;        // +0x1E1
    bool ArcticArtInUse;            // +0x1E2
    char AlphaImageFile[0x19];      // +0x1E3
    bool Theater;                   // +0x1FC
    bool Crushable;                 // +0x1FD
    bool Bombable;                  // +0x1FE
    bool RadarInvisible;            // +0x1FF
    bool Selectable;                // +0x200
    bool LegalTarget;               // +0x201
    bool Insignificant;             // +0x202
    bool Immune;                    // +0x203
    bool IsLogic;                   // +0x204
    bool AllowCellContent;          // +0x205
    bool Voxel;                     // +0x206
    bool NewTheater;                // +0x207
    bool HasRadialIndicator;        // +0x208
    bool IgnoresFirestorm;          // +0x209
    bool UseLineTrail;              // +0x20A
    unsigned char LineTrailColor[3];// +0x20B
    int LineTrailColorDecrement;    // +0x210
};

// One weapon slot of a techno type (0x1C bytes: the weapon, its fire
// coordinate and barrel, TurretLocked).
struct WeaponStruct {
    WeaponTypeClass *WeaponType;  // +0x00
    int FLH[3];                   // +0x04 (forward, lateral, height in leptons)
    int BarrelLength;             // +0x10
    int BarrelThickness;          // +0x14
    bool TurretLocked;            // +0x18
};

/*
 * TechnoTypeClass (Techno.CPP; vtable 0x007AD080).
 */
class TechnoTypeClass : public ObjectTypeClass
{
public:
    // game.exe 0x006D9B40 (the second argument, 0 everywhere, is not kept)
    explicit TechnoTypeClass(char const *name);
    virtual ~TechnoTypeClass(void);
    // Phase 7 (Techno.cpp): the load constructor; Persist_Extra = the 18
    // vectors of Load 0x006DE260 / Save 0x006DEC10 after the image.
    explicit TechnoTypeClass(NoInitClass const &x) : ObjectTypeClass(x) {}
    virtual bool Persist_Extra(PersistStream &stream);
    // ---- campaign pass 2: 0x00A40AB8 (inferred name TechnoTypes): every
    // techno type in creation order (the constructor adds, the destructor
    // removes); trigger action 115 indexes it. Allocated once, never
    // freed, so types deleted at exit find it alive. ----
    static TypeList<TechnoTypeClass *> &All(void);
    // ---- end ----

    // game.exe 0x006DAF60 (vtable +0x64)
    virtual bool Read_INI(CCINIClass &ini);

    enum { MAX_WEAPONS = 15 };

    // Rules (the type's section).
    int WalkRate;                 // +0x264
    int IdleRate;                 // +0x268
    int CloakingSpeed;            // +0x2E0
    int SlowdownDistance;         // +0x2C8
    // m5.2-D: the acceleration of DriveLocomotion (exe ctor 0x006D9B40,
    // Read_INI 0x006DAF60).
    double DeaccelerationFactor;  // +0x2D0 (0.002)
    double AccelerationFactor;    // +0x2D8 (0.03)
    bool Accelerates;             // +0xB59 (true)
    // m5.2-D end
    char Locomotor[0x40];         // +0x31C the CLSID text "{...}" (a GUID in the exe)
    bool HoverAttack;             // +0x360
    int BuildLimit;               // +0x388
    int FireAngle;                // +0x3A0
    int PipWrap;                  // +0x3A8
    TypeList<BuildingTypeClass *> Dock;  // +0x3AC
    BuildingTypeClass *DeploysInto;      // +0x3C8
    UnitTypeClass *UndeploysInto;        // +0x3CC
    TypeList<int> Prerequisite;          // +0x560
    TypeList<int> PrerequisiteOverride;  // +0x57C
    unsigned RequiredHouses;             // +0xB50 house type bit field
    unsigned ForbiddenHouses;            // +0xB54
    TypeList<AnimTypeClass *> Explosion;
    TypeList<AnimTypeClass *> DestroyAnim;
    TypeList<VoxelAnimTypeClass *> DebrisTypes;
    TypeList<AnimTypeClass *> DebrisAnims;
    ParticleSystemTypeClass *NaturalParticleSystem;
    TypeList<ParticleSystemTypeClass *> DamageParticleSystems;
    TypeList<ParticleSystemTypeClass *> DestroyParticleSystems;
    int MovementZone;             // +0x500 (art reader's neighbour: read from the rules)
    int GuardRange;               // +0x504 leptons
    int MinDebris;                // +0x50C
    int MaxDebris;                // +0x508
    int Passengers;               // +0x52C
    int Sight;                    // +0x530
    int SensorsSight;             // +0x538
    int LeadershipRating;         // +0x544 (5; the team leader, AI attack pass)
    int NavalTargeting;           // +0x548
    int LandTargeting;            // +0x54C
    int Cost;                     // +0x550
    int Soylent;                  // +0x554
    int FlightLevel;              // +0x558
    int TechLevel;                // +0x55C
    int Speed;                    // (raw Speed= value; the exe converts it)
    int ThreatPosed;              // +0x598
    int SpeedType;                // +0x5A4
    int InitialAmmo;              // +0x5A8
    int Ammo;                     // +0x5AC
    int Reload;                   // +0x5B8
    // Phase 7 m7.4 (auto-targeting, TechnoClass::AI 0x006C7AC0; read by
    // 0x006DAF60): OpportunityFire= (no), CanPassiveAquire= (yes; the
    // exe's spelling), NoAutoFire= (no).
    bool OpportunityFire;         // +0x5CE
    bool CanPassiveAquire;        // +0xB49
    bool NoAutoFire;              // +0xAEC
    UnitTypeClass *UnloadingClass;// +0x5D8
    unsigned Owner;               // +0x5E8 house type bit field
    int AIBasePlanningSide;       // +0x5EC
    bool StupidHunt;              // +0x5F0
    bool AllowedToStartInMultiplayer;  // +0x5F1
    int Points;                   // +0x640
    int ROT;                      // +0x638
    int DeathWeaponIndex;         // (the exe keeps the pointer at +0xAE4)
    WeaponTypeClass *DeathWeapon; // +0xAE4
    int TurretCount;              // +0x704
    int WeaponCount;              // +0x708
    bool IsChargeTurret;          // +0x70C
    bool ClearAllWeapons;         // +0x8F0
    bool HasTurretTooltips;       // +0x702
    bool Gunner;                  // +0x701
    WeaponStruct Weapons[MAX_WEAPONS];       // +0x74C (Primary = [0], Secondary = [1])
    WeaponStruct EliteWeapons[MAX_WEAPONS];  // +0x8F4
    AircraftTypeClass *Spawns;    // +0xB08
    int SpawnsNumber;             // +0xB0C
    bool Spawned;                 // +0xB04
    // ---- m5.7-rocket ----
    int SpawnRegenRate;           // +0xB10 frames until a lost spawn is rebuilt
    int SpawnReloadRate;          // +0xB14 frames a returned spawn reloads
    bool MissileSpawn;            // +0xB18 the spawn is a missile (kamikaze)
    // ---- end ----
#if RA2_YURI
    // ---- Phase 9 m9.3: the slave miner (gamemd.exe 0x00712170;
    // SlaveManager.cpp) ----
    InfantryTypeClass *Enslaves;  // +0xD40 the slave type
    int SlavesNumber;             // +0xD44
    int SlaveRegenRate;           // +0xD48 frames until a lost slave is rebuilt
    int SlaveReloadRate;          // +0xD4C frames a slave waits in the master after an unload
    bool Slaved;                  // +0xD3E
    bool ResourceGatherer;        // +0x5EC (the house counter +0x158)
    bool ResourceDestination;     // +0x5ED (the house counter +0x15C)
    // ---- end ----
#endif
    bool Explodes;                // +0xAE2
    bool Turret;                  // +0xAAB
    bool TurretSpins;             // +0xAED
    bool Cloakable;               // +0xADC
    bool ImmuneToPsionics;        // +0xAFD (Phase 7: no mind control, CaptureManager.cpp)
    bool Sensors;                 // +0xAA9
    bool Crewed;                  // +0xAD9
    bool Naval;                   // +0xADA
    bool Repairable;              // +0xAD8
    bool Invisible;               // +0xAA6
    bool RadarVisible;            // +0xAA7
    bool SelfHealing;             // +0xAE1
    bool Crusher;                 // +0xAF3
    bool JumpJet;                 // +0xB44
    bool BalloonHover;            // +0xB1A
    bool Underwater;              // +0xB19
    bool NoShadow;                // +0xB48
    bool Organic;                 // +0xB47
    bool Parasiteable;            // +0xAFF
    bool ConsideredAircraft;      // +0xB46
    bool Trainable;               // +0xA9A
    // ---- m5.3 finishing (combat): VeteranAbilities= (+0x26C) and
    // EliteAbilities= (+0x27E), one byte per ability of the name table
    // 0x007F9978 (FASTER .. CRUSHER); DebrisMaximums= (+0x304).
    enum {
        ABILITY_FASTER, ABILITY_STRONGER, ABILITY_FIREPOWER, ABILITY_SCATTER, ABILITY_ROF,
        ABILITY_SIGHT, ABILITY_CLOAK, ABILITY_TIBERIUM_PROOF, ABILITY_VEIN_PROOF,
        ABILITY_SELF_HEAL, ABILITY_EXPLODES, ABILITY_RADAR_INVISIBLE, ABILITY_SENSORS,
        ABILITY_FEARLESS, ABILITY_C4, ABILITY_TIBERIUM_HEAL, ABILITY_GUARD_AREA,
        ABILITY_CRUSHER, ABILITY_COUNT
    };
    bool VeteranAbilities[ABILITY_COUNT];
    bool EliteAbilities[ABILITY_COUNT];
    TypeList<int> DebrisMaximums;
    // ---- end ----
    // ---- m6.3 sounds: the voice and sound lists (sound indices; a pick
    // is list[audio random % count]) and the single sounds (-1: none),
    // read by 0x006DAF60 with 0x0050B0E0/0x0050B610 and Read_Sound.
    TypeList<int> VoiceSelect;         // +0x3D0
    TypeList<int> VoiceMove;           // +0x3EC
    TypeList<int> VoiceAttack;         // +0x408
    TypeList<int> VoiceSpecialAttack;  // +0x424
    TypeList<int> VoiceDie;            // +0x440
    TypeList<int> VoiceFeedback;       // +0x45C
    TypeList<int> MoveSound;           // +0x478
    TypeList<int> DieSound;            // +0x494
    int AuxSound1;                     // +0x4B0
    int AuxSound2;                     // +0x4B4
    int CreateSound;                   // +0x4B8
    int DamageSound;                   // +0x4BC
    int ImpactWaterSound;              // +0x4C0
    int ImpactLandSound;               // +0x4C4
    int CrashingSound;                 // +0x4C8
    int SinkingSound;                  // +0x4CC
    int VoiceFalling;                  // +0x4D0
    int VoiceCrashing;                 // +0x4D4
    int VoiceSinking;                  // +0x4D8
    int VoiceEnter;                    // +0x4DC
    int VoiceCapture;                  // +0x4E0
    int TurretRotateSound;             // +0x4E4
    int EnterTransportSound;           // +0x4E8
    int LeaveTransportSound;           // +0x4EC
    int DeploySound;                   // +0x4F0
    int UndeploySound;                 // +0x4F4
    int ChronoInSound;                 // +0x4F8
    int ChronoOutSound;                // +0x4FC
    // ---- m6.3 end ----
    bool IsTrain;                 // +0xAA0
    bool IsDropship;              // +0xAA1
    bool Nominal;                 // +0xAAA
    bool CanDisguise;             // +0xAF7
    bool DetectDisguise;          // +0xAF9 DetectDisguise= (0x006DCAE8)
    bool IsSelectableCombatant;   // +0xB58
    int ZFudgeCliff;              // +0xB5C
    int ZFudgeColumn;             // +0xB60
    int ZFudgeTunnel;             // +0xB64
    int ZFudgeBridge;             // +0xB68
    int JumpjetHeight;            // +0xB30
    // --- m5.7 aircraft (FlyLocomotion.cpp) ---
    double RollAngle;             // +0x370 RollAngle= degrees * pi/180 (0.5236)
    double PitchSpeed;            // +0x378 PitchSpeed= (0.25)
    double PitchAngle;            // +0x380 PitchAngle= degrees * pi/180 (0.3491)
    // vtable +0xBC (game.exe 0x006DF600): FlightLevel=, else the rules'.
    int Flight_Level(void) const;
    // --- m5.7 end ---
    // ---- m5.7-jumpjet ----
    // The other jumpjet keys TechnoTypeClass::Read_INI (0x006DAF60) reads
    // (defaults from the constructor 0x006D9B40); the floats are read as
    // doubles and stored as floats.
    int JumpjetTurnRate;          // +0xB20 (4)
    int JumpjetSpeed;             // +0xB24 (14)
    float JumpjetClimb;           // +0xB28 (5.0)
    float JumpjetCrash;           // +0xB2C (5.0)
    float JumpjetAccel;           // +0xB34 (2.0)
    float JumpjetWobbles;         // +0xB38 (0.15)
    bool JumpjetNoWobbles;        // +0xB3C (false)
    int JumpjetDeviation;         // +0xB40 (40)
    // ---- end ----
    // ---- m5.7-transport ----
    // TechnoTypeClass::Read_INI (0x006DAF60) keys of the transports and
    // passengers (defaults from the constructor 0x006D9B40, set in its
    // body here).
    double Size;                  // +0x350 Size= (1.0): the room a passenger takes
    double SizeLimit;             // +0x358 SizeLimit= (0.0): the largest passenger Size
    // Teleporter= (+0xAE0, Mission_Enter re-sends the destination): m5.8's below.
    // ---- end ----

    // Art (the ImageFile section of ART.INI).
    char PaletteFile[0x20];       // +0xB6C Palette= (a custom palette; 0xB8C its ConvertClass)
    int TurretOffset;             // +0x63C
    int RotCount;                 // +0x634 (Turret ? 32 : 1 by default for buildings)
    bool Remapable;               // +0xADB
    bool Normalized;              // +0xAEE
    bool VisibleLoad;             // +0xAF0
    int ShadowIndex;              // +0x6F8
    bool DisableVoxelCache;       // +0xB5A
    bool DisableShadowCache;      // +0xB5B
    char CameoFile[0x19];         // +0x5F2
    SHPStruct const *Cameo;       // +0x60C (CameoFile.SHP, else XXICON.SHP)
    char AltCameoFile[0x19];      // +0x611
    SHPStruct const *AltCameo;    // +0x62C
    bool TurretNotExportedOnGround;  // +0x700
    double VoxelScaleX;           // +0x330 from the VXL's first section (y size)
    double VoxelScaleY;           // +0x338 (x size)
    // --- m5.8 economy ---
    int Storage;                  // +0x6FC Storage= (bales a harvester holds)
    bool Teleporter;              // +0xAE0 Teleporter= (Chrono Miner)
    // --- end m5.8 ---
#if RA2_YURI
    // ---- Phase 9 m9.3: the YR combat keys of gamemd.exe's
    // TechnoTypeClass (constructor 0x00710B00, Read_INI 0x00712170;
    // offsets are gamemd.exe's). TechnoYR.cpp. ----
    enum { MAX_GATTLING_STAGES = 6 };
    bool IsGattling;              // +0xCD5 IsGattling=
    int WeaponStages;             // +0xCD8 WeaponStages=
    int WeaponStage[MAX_GATTLING_STAGES];  // +0xCDC Stage1..
    int EliteStage[MAX_GATTLING_STAGES];   // +0xCF4 EliteStage1..
    int RateUp;                   // +0xD0C RateUp=
    int RateDown;                 // +0xD10 RateDown=
    int MindClearedSound;         // +0x5B0 MindClearedSound= (-1: Rules')
    bool Drainable;               // +0x5EF Drainable= (the Floating Disc's drain)
    int MindControlRingOffset;    // +0x60C MindControlRingOffset= (0x8C: the ring's height)
    // Read_YR_INI: the keys above, called from Read_INI.
    void Read_YR_INI(CCINIClass &ini);
    // ---- end m9.3 ----
#endif
};

/*
 * BuildingTypeClass (Bdata.cpp; vtable 0x0079D1F8, 0x1418 bytes).
 */

// One of a building's art.ini animations (ActiveAnim, SuperAnim, ...;
// 0x44 bytes in the exe).
struct BuildingAnimStruct {
    char Anim[0x10];         // +0x00 the anim's name
    char Damaged[0x10];      // +0x10 (default Anim)
    char Garrisoned[0x10];   // +0x20 (default Damaged)
    int Position[3];         // +0x30 X, Y (pixels), ZAdjust
    int YSort;               // +0x3C
    bool Powered;            // +0x40
    bool PoweredLight;       // +0x41
};

class BuildingTypeClass : public TechnoTypeClass
{
    RA2_TYPE_HEAP(BuildingTypeClass)
public:
    // game.exe 0x00457AC0
    explicit BuildingTypeClass(char const *name);
    virtual ~BuildingTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h) and the
    // vectors after the image (Persist_Extra).
    explicit BuildingTypeClass(NoInitClass const &x);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual RTTIType What_Am_I(void) const { return RTTI_BUILDINGTYPE; }  // 0x0045ED00
    // game.exe 0x00458CE0: the shape, read from ImageName (else its 'G'
    // name) on the first call for DemandLoad=yes types.
    virtual SHPStruct const *Get_Image(void) const;
    virtual int Size_Of(void) const { return 0x1418; }                     // 0x0045ED10
    // game.exe 0x00459A00
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x00458EA0 (inferred name Load_Building_Images): the
    // buildup (Buildup=, ...MK), the deploying/door anims, with the
    // NewTheater rule and the 'G' fallback.
    void Load_Building_Images(TheaterType theater);
    // game.exe 0x00458600 (inferred name Init): every building's images
    // for `theater` (Theater= ones from NAME.TEM etc., NewTheater ones
    // through Load_Building_Images). BUILDNGZ.SHP and the shared
    // surfaces of the exe's version are not ported yet.
    static void Init(TheaterType theater);

    // The anim slots in the exe's memory order (+0xDA0, 0x44 each).
    enum {
        ANIM_ACTIVE, ANIM_ACTIVE_TWO, ANIM_ACTIVE_THREE, ANIM_ACTIVE_FOUR,
        ANIM_PREPRODUCTION, ANIM_PRODUCTION, ANIM_TURRET,
        ANIM_SPECIAL, ANIM_SPECIAL_TWO, ANIM_SPECIAL_THREE,
        ANIM_SUPER, ANIM_SUPER_TWO, ANIM_SUPER_THREE, ANIM_SUPER_FOUR,
        ANIM_IDLE,
        ANIM_COUNT
    };
    enum { MAX_DOCKS = 8 };

    int ArrayIndex;               // +0xB90
    SHPStruct const *Buildup;     // +0xB98
    bool BuildupAllocated;        // +0xB9C
    int BuildCat;                 // +0xBA0 BuildCat= (0x007CFC40 values)
    int PrimaryFirePixelOffset[2];    // +0xBDC
    int SecondaryFirePixelOffset[2];  // +0xBE4
    OverlayTypeClass *ToOverlay;  // +0xBEC (art)
    char BuildupFile[0x10];       // +0xBF4 Buildup= (art)
    UnitTypeClass *FreeUnit;      // +0xC38
    int BuildupSound;             // +0xC04 m6.3 (-1: Rules Construction=)
    int PackupSound;              // +0xC08 m6.3 (the sell's undeploy sound)
    int Adjacent;                 // +0xC40
    int FactoryType;              // +0xC44 Factory= as an RTTIType
    int Power;                    // +0xC68 positive Power=
    int Drain;                    // +0xC6C negative Power=
    int ExtraPower;               // +0xC70
    int ExtraDrain;               // +0xC74
    int Foundation;               // +0xC78 BSizeType (art: the image's section, then the ID's)
    int Height;                   // +0xC7C (art)
    int OccupyHeight;             // +0xC80 (default Height)
    int MidPoint;                 // +0xC84
    int DoorStages;               // +0xC88
    int BuildupStart;             // +0xC8C the buildup's anim control: first frame,
    int BuildupFrames;            // +0xC90 frame count,
    int BuildupRate;              // +0xC94 rate (Rules BuildupTime*900/frames)
    int AnimIdle[3];              // +0xC98 AnimIdle= "start,count,rate"
    int AnimActive[3];            // +0xCA4
    int AnimAux1[3];              // +0xCBC
    int AnimAux2[3];              // +0xCC8
    BuildingAnimStruct Anims[ANIM_COUNT];  // +0xDA0
    SHPStruct const *DeployingAnim;      // +0x11A0
    SHPStruct const *UnderDoorAnim;      // +0x11A8
    SHPStruct const *RoofDeployingAnim;  // +0x11B0
    SHPStruct const *UnderRoofDoorAnim;  // +0x11B8
    SHPStruct const *DoorAnim;           // +0x11C0
    SHPStruct const *SpecialZOverlay;    // +0x11C4
    int SpecialZOverlayZAdjust;   // +0x11C8
    SHPStruct const *BibShape;    // +0x11CC
    int NormalZAdjust;            // +0x11D4
    int ZShapePointMove[2];       // +0x11E4
    int ExtraLight;               // +0x11FC (a short in the exe)
    bool BaseNormal;              // +0x1203
    bool Bib;                     // +0x1214
    bool Wall;                    // +0x1215
    bool Capturable;              // +0x1216
    bool Powered;                 // +0x1217
    bool TogglePower;             // +0x11FE TogglePower= (default yes)
    bool CanBeOccupied;           // +0x121E
    int MaxNumberOccupants;       // +0x1220
    int Upgrades;                 // +0x119C
    int QueueingCell[2];          // +0x12B8
    int NumberImpassableRows;     // +0x12C0
    bool Radar;                   // +0x1344
    bool Flat;                    // +0x134C
    bool Recoilless;              // +0x134E
    bool BridgeRepairHut;         // +0x1350
    bool Gate;                    // +0x1351
    bool ConstructionYard;        // +0x1353
    bool Refinery;                // +0x1355
    bool WeaponsFactory;          // +0x1357
    bool LaserFencePost;          // +0x1358
    bool LaserFence;              // +0x1359
    bool Helipad;                 // +0x1365
    int SuperWeapon;              // +0x1374 superweapon heap index, -1
    int SuperWeapon2;             // +0x1378
    int GateStages;               // +0x137C
    int PowersUpToLevel;          // +0x1380
    bool DamagedDoor;             // +0x1384
    bool InvisibleInGame;         // +0x1385
    bool TerrainPalette;          // +0x1386
    bool PlaceAnywhere;           // +0x1387
    bool DemandLoad;              // +0x13E0
    bool DemandLoadBuildup;       // +0x13E1
    bool FreeBuildup;             // +0x13E2
    bool CanHideThings;           // +0x13E6 (rules)
    bool CanBeHidden;             // +0x13E7 (rules)
    bool LeaveRubble;             // +0x13E9
#if RA2_YURI
    // Phase 9 m9.3 (gamemd.exe BuildingTypeClass::Read_INI 0x0045FE50,
    // TechnoYR.cpp): Grinding= (the grinder).
    bool Grinding;                // +0x16AD
#endif
    char ImageName[0x14];         // +0x13EB the shape's file name (0x13 chars)
    int NumberOfDocks;            // +0x1400
    int DockingOffsets[MAX_DOCKS][3];  // DockingOffset%d (art)
    char PowersUpBuilding[0x18];  // PowersUpBuilding= (a name; resolved by the game)
    bool WaterBound;              // WaterBound= (the exe keeps only SpeedType: Float or -1)
    // --- m5.5 skirmish AI ---
    bool AIBuildThis;             // +0x1389 AIBuildThis= (the AI's base planner takes it)
    // finishing pass (skirmish-ai)
    bool IsBaseDefense;           // +0x138A IsBaseDefense= (the AI's defense chooser 0x004F1190)
    // AI base pass: the AI placement search 0x004F03C0 (one more cell of
    // spacing for either).
    bool WantsExtraSpace;         // +0x121B WantsExtraSpace=
    bool ProtectWithWall;         // +0x13E5 ProtectWithWall=
    bool CloakGenerator;          // +0x1361 CloakGenerator= (0x004F03C0 orders by distance to the start)
    // --- end m5.5 ---
    // --- m5.8 economy and factories ---
    bool UnitRepair;              // +0x1349
    bool DockUnload;              // +0x134D (the refinery's dock)
    bool Cloning;                 // +0x134B
    bool WeederBuilding;          // +0x1356 Weeder= (none in RA2)
    bool Hospital;                // +0x135B
    bool Armory;                  // +0x135C
    bool OrePurifier;             // +0x1366
    bool GDIBarracks;             // +0x1367
    bool NODBarracks;             // +0x1368
    int ExitCoord[3];             // +0xC54 ExitCoord= (leptons from the foundation's corner)
    // --- end m5.8 ---
};

/*
 * UnitTypeClass (Udata.cpp; vtable 0x007AE328, 0xC10 bytes).
 */
class UnitTypeClass : public TechnoTypeClass
{
    RA2_TYPE_HEAP(UnitTypeClass)
public:
    // game.exe 0x0070A600
    explicit UnitTypeClass(char const *name);
    virtual ~UnitTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit UnitTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_UNITTYPE; }  // 0x0070B5E0
    virtual int Size_Of(void) const { return 0xC10; }
    // game.exe 0x0070AB40
    virtual bool Read_INI(CCINIClass &ini);

    int ArrayIndex;               // +0xB90
    int MovementRestrictedTo;     // +0xB94 LandType, -1
    bool Passive;                 // +0xBA4
    bool CrateGoodie;             // +0xBA5
    bool Harvester;               // +0xBA6
    bool Weeder;                  // +0xBA7
    bool DeployToFire;            // +0xBAA
    bool IsSimpleDeployer;        // +0xBAB
    bool IsTilter;                // +0xBAC
    bool UseTurretShadow;         // +0xBAD (art)
    bool TooBigToFitUnderBridge;  // +0xBAE
    bool CanBeach;                // +0xBAF
    bool SmallVisceroid;          // +0xBB0
    bool LargeVisceroid;          // +0xBB1
    bool CarriesCrate;            // +0xBB2
    bool NonVehicle;              // +0xBB3
    // Art: the SHP frame layout.
    int StandingFrames;           // +0xBB4
    int DeathFrames;              // +0xBB8
    int DeathFrameRate;           // +0xBBC
    int StartStandFrame;          // +0xBC0
    int StartWalkFrame;           // +0xBC4
    int StartFiringFrame;         // +0xBC8
    int StartDeathFrame;          // +0xBCC
    int MaxDeathCounter;          // +0xBD0
    int Facings;                  // +0xBD4
    int FiringSyncFrame[2];       // +0xBD8
    int BurstDelay[4];            // +0xBE0 (rules)
    SHPStruct const *AltImage;    // +0xBF0
    int WalkFrames;               // +0xBF4 (a char in the exe)
    int FiringFrames;             // +0xBF5 (a char)
    char AltImageFile[0x19];      // +0xBF6 AltImage= (rules)
};

/*
 * InfantryTypeClass (Idata.cpp; vtable 0x007A3A78, 0xC18 bytes).
 */

// The 38 infantry sequences of an art.ini [Sequence] section, in the
// exe's order (names 0x007DAF60).
enum DoType {
    DO_READY, DO_GUARD, DO_PRONE, DO_WALK, DO_FIRE_UP, DO_DOWN, DO_CRAWL, DO_UP,
    DO_FIRE_PRONE, DO_IDLE1, DO_IDLE2, DO_DIE1, DO_DIE2, DO_DIE3, DO_DIE4, DO_DIE5,
    DO_TREAD, DO_SWIM, DO_WET_IDLE1, DO_WET_IDLE2, DO_WET_DIE1, DO_WET_DIE2,
    DO_WET_ATTACK, DO_HOVER, DO_FLY, DO_TUMBLE, DO_FIRE_FLY, DO_DEPLOY, DO_DEPLOYED,
    DO_DEPLOYED_FIRE, DO_DEPLOYED_IDLE, DO_UNDEPLOY, DO_CHEER, DO_PARADROP,
    DO_AIR_DEATH_START, DO_AIR_DEATH_FALLING, DO_AIR_DEATH_FINISH, DO_PANIC,
    DO_COUNT
};

// One sequence: "start,count,facing multiplier,direction" (16 bytes).
struct DoInfoStruct {
    int StartFrame;
    int CountFrames;
    int FacingMultiplier;
    int Facing;       // N=0, NE=1, E=2, SE=3, S=4, SW=5, W=6, NW=7
};

class InfantryTypeClass : public TechnoTypeClass
{
    RA2_TYPE_HEAP(InfantryTypeClass)
public:
    // game.exe 0x00509B20
    explicit InfantryTypeClass(char const *name);
    virtual ~InfantryTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h) and the
    // vectors after the image (Persist_Extra).
    explicit InfantryTypeClass(NoInitClass const &x);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual RTTIType What_Am_I(void) const { return RTTI_INFANTRYTYPE; }  // 0x0050AF60
    virtual int Size_Of(void) const { return 0xC18; }
    // game.exe 0x0050A3C0
    virtual bool Read_INI(CCINIClass &ini);
    // game.exe 0x0050A0E0 (inferred name Read_Sequence): the Sequence= section.
    void Read_Sequence(CCINIClass &art);

    int ArrayIndex;
    int Pip;                      // +0xB94
    DoInfoStruct Sequence[DO_COUNT];  // +0xB98 (a pointer to them in the exe)
    TypeList<AnimTypeClass *> DeadBodies;  // +0xBAC
    TypeList<AnimTypeClass *> DeathAnims;  // +0xBC8
    bool Cyborg;                  // +0xC00
    bool NotHuman;                // +0xC01
    bool Fearless;
    bool Fraidycat;
    bool Infiltrate;
    bool Ivan;
    bool Occupier;
    bool Assaulter;
    bool C4;
    bool Civilian;
    bool Engineer;
    bool Agent;
    bool Thief;
    bool VehicleThief;
    bool Doggie;
    bool Deployer;
    int DetectionDistance;
    // Art.
    bool Crawls;
    int FireUp;                   // +0xB9C
    int FireProne;                // +0xBA0
#if RA2_YURI
    int HarvestRate;              // +0xEB8 Phase 9 m9.3: a slave's frames per bale (0x0052451C; 1)
#endif
};

/*
 * AircraftTypeClass (Aadata.cpp; vtable 0x0079B678, 0xBA8 bytes).
 */
class AircraftTypeClass : public TechnoTypeClass
{
    RA2_TYPE_HEAP(AircraftTypeClass)
public:
    explicit AircraftTypeClass(char const *name);   // game.exe 0x0041BC90
    virtual ~AircraftTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit AircraftTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_AIRCRAFTTYPE; }  // 0x0041C310
    virtual int Size_Of(void) const { return 0xBA8; }
    // game.exe 0x0041BFD0
    virtual bool Read_INI(CCINIClass &ini);

    int ArrayIndex;       // +0xB90
    int SpawnDelay;       // +0xB9C (art)
    bool Rotors;          // +0xBA0 (art)
    bool CustomRotor;     // +0xBA1 (art)
    bool Landable;        // +0xBA2
    bool AirportBound;    // +0xBA3
    bool Fighter;         // +0xBA4
    bool Carryall;        // +0xB94
    AnimTypeClass *Trailer;  // (art)
};

/*
 * AnimTypeClass (Adata.cpp; vtable 0x0079C318, 0x330 bytes). The anims'
 * sections are in ART.INI (RulesClass passes ArtINI to their Read_INI).
 */
class AnimTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(AnimTypeClass)
public:
    // game.exe 0x00424E30
    explicit AnimTypeClass(char const *name);
    virtual ~AnimTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit AnimTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_ANIMTYPE; }  // 0x00426770
    virtual int Size_Of(void) const { return 0x330; }
    // game.exe 0x00425690
    virtual bool Read_INI(CCINIClass &ini);
    // game.exe 0x00425490 (vtable +0xA0): the shape for `theater`
    // (THEATER_NONE from Read_INI), End/LoopEnd from its frames, the
    // biggest frame.
    virtual void Load_Image(TheaterType theater);
    // game.exe 0x00425230 (inferred name Init): every anim's shape for
    // `theater`.
    static void Init(TheaterType theater);

    int ArrayIndex;           // +0x264
    int Biggest;              // +0x268 the frame with the largest area
    double Damage;            // +0x270
    int Rate;                 // +0x278 900 / Rate=, -1 when absent
    int Start;                // +0x27C
    int LoopStart;            // +0x280
    int LoopEnd;              // +0x284
    int End;                  // +0x288
    int LoopCount;            // +0x28C
    AnimTypeClass *Next;      // +0x290
    int DetailLevel;          // +0x294
    int TranslucencyDetailLevel;  // +0x298
    int RandomLoopDelay[2];   // +0x29C
    int RandomRate[2];        // +0x2A4 min, max frame delay
    int Translucency;         // +0x2AC
    AnimTypeClass *Spawns;    // +0x2B0
    int SpawnCount;           // +0x2B4
    int StartSound;           // +0x2B8
    int StopSound;            // +0x2BC
    AnimTypeClass *BounceAnim;    // +0x2C0
    AnimTypeClass *ExpireAnim;    // +0x2C4
    AnimTypeClass *TrailerAnim;   // +0x2C8
    int TrailerSeperation;    // +0x2CC
    double Elasticity;        // +0x2D0
    double MinZVel;           // +0x2D8
    double MaxXYVel;          // +0x2E8
    WarheadTypeClass *Warhead;// +0x2F0
    int DamageRadius;         // +0x2F4
    OverlayTypeClass *TiberiumSpawnType;  // +0x2F8
    int TiberiumSpreadRadius; // +0x2FC
    int YSortAdjust;          // +0x300
    int YDrawOffset;          // +0x304
    int ZAdjust;              // +0x308
    int RunningFrames;        // +0x30C
    int Layer;                // +0x320 LayerType
    bool IsFlamingGuy;        // +0x310
    bool IsVeins;             // +0x311
    bool IsMeteor;            // +0x312
    bool TiberiumChainReaction;   // +0x313
    bool IsTiberium;          // +0x314
    bool HideIfNoOre;         // +0x315
    bool Bouncer;             // +0x316
    bool Tiled;               // +0x317
    bool ShouldUseCellDrawer; // +0x318
    bool UseNormalLight;      // +0x319
    bool DemandLoad;          // +0x31A
    bool FreeAfterPlaying;    // +0x31B
    bool IsAnimatedTiberium;  // +0x31C
    bool AltPalette;          // +0x31D
    bool Normalized;          // +0x31E
    bool Flat;                // +0x324
    bool Translucent;         // +0x325
    bool Scorch;              // +0x326
    bool Flamer;              // +0x327
    bool Crater;              // +0x328
    bool ForceBigCraters;     // +0x329
    bool Sticky;              // +0x32A
    bool PingPong;            // +0x32B
    bool Reverse;             // +0x32C
    bool Shadow;              // +0x32D
    bool PsiWarning;          // +0x32E
    bool ShouldFogRemove;     // +0x32F
};

/*
 * OverlayTypeClass (Odata.cpp; vtable 0x007A7A08, 0x288 bytes).
 */
class OverlayTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(OverlayTypeClass)
public:
    explicit OverlayTypeClass(char const *name);   // game.exe 0x005DC5A0
    virtual ~OverlayTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit OverlayTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_OVERLAYTYPE; }  // 0x005DD260
    virtual int Size_Of(void) const { return 0x288; }
    // game.exe 0x005DCAA0
    virtual bool Read_INI(CCINIClass &ini);
    // game.exe 0x005DC960 (inferred name Init)
    static void Init(TheaterType theater);

    int ArrayIndex;           // +0x264
    int Land;                 // +0x268 LandType
    AnimTypeClass *CellAnim;  // +0x26C
    int DamageLevels;         // +0x270 (art)
    int OverlayStrength;      // +0x274 Strength= (the overlay's own field, default 1)
    bool Wall;                // +0x278
    bool Tiberium;            // +0x279
    bool Crate;               // +0x27A
    bool CrateTrigger;        // +0x27B
    bool NoUseTileLandType;   // +0x27C
    bool IsVeinholeMonster;   // +0x27D
    bool IsVeins;             // +0x27E
    bool DemandLoad;          // +0x27F (art)
    bool Explodes;            // +0x280
    bool ChainReaction;       // +0x281
    bool Overrides;           // +0x282
    bool DrawFlat;            // +0x283
    bool IsRubble;            // +0x284
    bool IsARock;             // +0x285
};

/*
 * TerrainTypeClass (Tdata.cpp; vtable 0x007AD5E0, 0x28C bytes).
 */
class TerrainTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(TerrainTypeClass)
public:
    explicit TerrainTypeClass(char const *name);   // game.exe 0x006E5260
    virtual ~TerrainTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit TerrainTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_TERRAINTYPE; }  // 0x006E5AB0
    virtual int Size_Of(void) const { return 0x28C; }
    // game.exe 0x006E5630
    virtual bool Read_INI(CCINIClass &ini);
    // game.exe 0x006E5460 (inferred name Init): Theater=yes terrain from
    // ID.TEM etc.
    static void Init(TheaterType theater);

    int ArrayIndex;           // +0x264
    int Foundation;           // +0x268 BSizeType (art)
    unsigned char RadarColor[3];  // +0x26C frame 0's colour (SHP frame header +0x0C)
    int AnimationRate;        // +0x270
    float AnimationProbability;   // +0x274
    int TemperateOccupationBits;  // +0x278
    int SnowOccupationBits;   // +0x27C
    bool WaterBound;          // +0x280
    bool SpawnsTiberium;      // +0x281
    bool IsFlammable;         // +0x282
    bool IsAnimated;          // +0x283
    bool IsVeinhole;          // +0x284
};

/*
 * SmudgeTypeClass (Sdata.cpp; vtable 0x007AB7A0, 0x274 bytes).
 */
class SmudgeTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(SmudgeTypeClass)
public:
    explicit SmudgeTypeClass(char const *name);    // game.exe 0x00687DA0
    virtual ~SmudgeTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit SmudgeTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_SMUDGETYPE; }  // 0x00688BF0
    virtual int Size_Of(void) const { return 0x274; }
    // game.exe 0x006881B0
    virtual bool Read_INI(CCINIClass &ini);
    // game.exe 0x00687FB0 (inferred name Init)
    static void Init(TheaterType theater);
    // game.exe 0x006880D0 (vtable +0xA0, inferred name Draw_It): the
    // smudge's piece `data` (index in Width x Height cells) of the cell at
    // `point` (relative to `clip`, the cell's top centre) on the logic page
    // through the cell's light convert; `height` in leptons for the Z
    // adjust.
    void Draw_It(Point2D const &point, Rect const &clip, int data, int height,
                 CellStruct const &cell) const;

    int ArrayIndex;           // +0x264
    int Width;                // +0x268
    int Height;               // +0x26C
    bool Crater;              // +0x270
    bool Burn;                // +0x271
};

/*
 * WeaponTypeClass (Weapon.cpp; vtable 0x007AF470, 0x130 bytes).
 */
class WeaponTypeClass : public AbstractTypeClass
{
    RA2_TYPE_HEAP(WeaponTypeClass)
public:
    explicit WeaponTypeClass(char const *name);    // game.exe 0x00732EA0
    virtual ~WeaponTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h) and the
    // vectors after the image (Persist_Extra).
    explicit WeaponTypeClass(NoInitClass const &x);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual RTTIType What_Am_I(void) const { return RTTI_WEAPONTYPE; }  // 0x00733FE0
    virtual int Size_Of(void) const { return 0x130; }
    // game.exe 0x00733220 (partial)
    virtual bool Read_INI(CCINIClass &ini);

    int ArrayIndex;
    int AmbientDamage;
    int Burst;
    BulletTypeClass *Projectile;
    int Damage;
    int Speed;
    WarheadTypeClass *Warhead;
    int ROF;
    int Range;                // leptons
    int MinimumRange;         // leptons
    TypeList<int> Report;     // sound indices
    TypeList<AnimTypeClass *> Anim;
    AnimTypeClass *AssaultAnim;
    bool IsLaser;
    bool IsSonic;
    bool IsRailgun;
    bool IsElectricBolt;
    bool IsRadBeam;
    bool UseFireParticles;
    bool UseSparkParticles;
    bool OmniFire;
    bool Lobber;
    bool Bright;
    bool Spawner;
    ParticleSystemTypeClass *AttachedParticleSystem;
    // ---- m5.3 finishing (combat): the laser's look (0x00733220; Ebolt.h)
    bool IsHouseColor;
    unsigned char LaserInnerColor[3];
    unsigned char LaserOuterColor[3];
    unsigned char LaserOuterSpread[3];
    int LaserDuration;              // +0x118
    // ---- end ----
    // Phase 7 m7.4 (ALL05, the spy's MakeupKit): FireOnce= (+0x111): Fire
    // (0x006CA890) clears the firer's target after the shot.
    bool FireOnce;
#if RA2_YURI
    // Phase 9 m9.3 (gamemd.exe WeaponTypeClass::Read_INI 0x00772080,
    // TechnoYR.cpp).
    bool InfiniteMindControl;     // +0x140 (the Mastermind; overload)
    bool DrainWeapon;             // +0x142 (the Floating Disc's drain)
    bool DiskLaser;               // +0x14A (the Floating Disc's laser ring)
    bool IsMagBeam;               // +0x15C (the Magnetron's beam)
    void Read_YR_INI(CCINIClass &ini);
#endif
};

/*
 * WarheadTypeClass (Warhead.cpp; vtable 0x007AEC08, 0x178 bytes).
 */
class WarheadTypeClass : public AbstractTypeClass
{
    RA2_TYPE_HEAP(WarheadTypeClass)
public:
    explicit WarheadTypeClass(char const *name);   // game.exe 0x00720100
    virtual ~WarheadTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h) and the
    // vectors after the image (Persist_Extra).
    explicit WarheadTypeClass(NoInitClass const &x);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual RTTIType What_Am_I(void) const { return RTTI_WARHEADTYPE; }  // 0x00721080
    virtual int Size_Of(void) const { return 0x178; }
    // game.exe 0x007204E0 (partial)
    virtual bool Read_INI(CCINIClass &ini);

    enum { ARMOR_COUNT = 11 };

    int ArrayIndex;
    double CellSpread;
    double PercentAtMax;
    double Verses[ARMOR_COUNT];   // Verses= per ArmorType (default 100%)
    TypeList<AnimTypeClass *> AnimList;
    int InfDeath;
    bool Wall;
    bool WallAbsoluteDestroyer;
    bool Wood;
    bool Tiberium;
    bool Sparky;
    bool Rocker;
    bool Fire;
    bool Conventional;
    bool Bright;
    bool Radiation;
    bool PsychicDamage;
    bool Bullets;
    bool MindControl;
    bool Temporal;
    bool Parasite;
    bool IvanBomb;
    bool EMEffect;
    bool InfantryOnly;        // +0x148 (inferred name: Verses gives medium and wood 0%)
    ParticleSystemTypeClass *Particle;
    // --- m5.3 combat ---
    double ProneDamage;       // ProneDamage= (the damage factor on prone infantry, 1.0)
    // --- end m5.3 ---
    bool NukeMaker;           // m5.9: +0x162 NukeMaker= (the nuke's carrier: the payload falls)
    // Phase 7 m7.4 (ALL05): +0x161 MakesDisguise= (the spy's Snapshot): the
    // bullet's detonation (0x00462110) disguises its owner as the target
    // (vtable +0x3FC) instead of the damage.
    bool MakesDisguise;
#if RA2_YURI
    // Phase 9 m9.3 (gamemd.exe WarheadTypeClass::Read_INI 0x0075D3A0):
    // IsLocomotor= and Locomotor= (the Magnetron's LocomotorBeam).
    bool IsLocomotor;             // +0x15B
    char Locomotor[0x40];         // +0x15C the CLSID text (a GUID in the exe)
    void Read_YR_INI(CCINIClass &ini);
#endif
};

/*
 * BulletTypeClass (Bbdata.cpp; vtable 0x0079D5C0, 0x2C8 bytes).
 */
class BulletTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(BulletTypeClass)
public:
    explicit BulletTypeClass(char const *name);    // game.exe 0x004644E0
    virtual ~BulletTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit BulletTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_BULLETTYPE; }  // 0x00465160
    virtual int Size_Of(void) const { return 0x2C8; }
    // game.exe 0x00464800 (partial)
    virtual bool Read_INI(CCINIClass &ini);

    int ArrayIndex;
    int ROT;
    int Arm;
    int Acceleration;
    double Elasticity;
    unsigned char Color[3];
    bool Arcing;
    bool Floater;
    bool High;                // VeryHigh=
    bool Shadow;
    bool Inviso;
    bool Proximity;
    bool Ranged;
    bool Inaccurate;
    bool FlakScatter;
    bool AA;
    bool AG;
    bool Degenerates;
    bool Bouncy;
    bool Airburst;
    int Cluster;              // +0x27C
    bool Scalable;
    bool Vertical;
    bool FirersPalette;
    bool Rotates;             // (art)
    bool Flat;                // (art)
    WeaponTypeClass *AirburstWeapon;
    WeaponTypeClass *ShrapnelWeapon;
    int ShrapnelCount;
    int DetonationAltitude;
    AnimTypeClass *Trailer;   // +0x2A8 (art)
    int SpawnDelay;           // (art)
    int AnimLow;              // (art)
    int AnimHigh;             // (art)
    int AnimRate;             // (art)
    bool AnimPalette;         // (art)
};

/*
 * The types the type classes refer to whose own readers are ported only
 * as far as the heaps need: the ObjectTypeClass/AbstractTypeClass part
 * and every key that names another type, in the exe's order, so every
 * heap gets the exe's order.
 */
class ParticleTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(ParticleTypeClass)
public:
    explicit ParticleTypeClass(char const *name);  // game.exe 0x00621120
    virtual ~ParticleTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h) and the
    // vectors after the image (Persist_Extra).
    explicit ParticleTypeClass(NoInitClass const &x);
    virtual bool Persist_Extra(PersistStream &stream);
    virtual RTTIType What_Am_I(void) const { return RTTI_PARTICLETYPE; }  // 0x00621E50
    virtual int Size_Of(void) const { return 0x2E8; }
    virtual bool Read_INI(CCINIClass &ini);  // part of game.exe 0x00621490
    int ArrayIndex;
    WarheadTypeClass *Warhead;
    ParticleTypeClass *NextParticle;
    // ---- m5.3 finishing (combat): the behaviour keys of 0x00621490
    // (Particle.h uses them). BehavesLike= names (0x007EC1B4): Gas,
    // Smoke, Fire, Spark, Railgun.
    enum { BEHAVES_GAS, BEHAVES_SMOKE, BEHAVES_FIRE, BEHAVES_SPARK, BEHAVES_RAILGUN };
    enum { MAX_COLORS = 8 };
    int NextParticleOffset[3];      // +0x264
    int XVelocity;                  // +0x270 (1)
    int YVelocity;                  // +0x274 (1)
    int MinZVelocity;               // +0x278
    int ZVelocityRange;             // +0x27C (1)
    double ColorSpeed;              // +0x280
    unsigned char ColorList[MAX_COLORS][3];  // +0x288 (a TypeList of RGB)
    int ColorCount;
    unsigned char StartColor1[3];   // +0x2A4
    unsigned char StartColor2[3];   // +0x2A7
    int MaxDC;                      // +0x2AC
    int MaxEC;                      // +0x2B0 (1)
    int Damage;                     // +0x2B8
    int StartFrame;                 // +0x2BC
    int NumLoopFrames;              // +0x2C0 (1)
    int Translucency;               // +0x2C4
    int WindEffect;                 // +0x2C8
    float Velocity;                 // +0x2CC
    float Deacc;                    // +0x2D0
    int Radius;                     // +0x2D4
    bool DeleteOnStateLimit;        // +0x2D8
    unsigned char EndStateAI;       // +0x2D9
    unsigned char StartStateAI;     // +0x2DA
    unsigned char StateAIAdvance;   // +0x2DB (4)
    unsigned char FinalDamageState; // +0x2DC
    unsigned char Translucent25State;  // +0x2DD (0xFF)
    unsigned char Translucent50State;  // +0x2DE (0xFF)
    bool Normalized;                // +0x2DF
    int BehavesLike;                // +0x2E4 (BEHAVES_GAS)
    bool ImageLoaded;               // port: Load_Image tried (Particle.cpp)
    // ---- end ----
};

class ParticleSystemTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(ParticleSystemTypeClass)
public:
    explicit ParticleSystemTypeClass(char const *name);  // game.exe 0x00620600
    virtual ~ParticleSystemTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit ParticleSystemTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_PARTICLESYSTEMTYPE; }  // 0x00620E90
    virtual int Size_Of(void) const { return 0x2E0; }
    virtual bool Read_INI(CCINIClass &ini);  // part of game.exe 0x00620830
    int ArrayIndex;
    ParticleTypeClass *HoldsWhat;
    // ---- m5.3 finishing (combat): the behaviour keys of 0x00620830.
    // BehavesLike= names (0x007EBFD8): Smoke, Gas, Fire, Spark, Railgun.
    enum { BEHAVES_SMOKE, BEHAVES_GAS, BEHAVES_FIRE, BEHAVES_SPARK, BEHAVES_RAILGUN };
    bool Spawns;                    // +0x268
    int SpawnFrames;                // +0x26C (1)
    float Slowdown;                 // +0x270
    int ParticleCap;                // +0x274 (50)
    int SpawnRadius;                // +0x278
    float SpawnCutoff;              // +0x27C
    float SpawnTranslucencyCutoff;  // +0x280
    int BehavesLike;                // +0x284 (-1)
    int Lifetime;                   // +0x288 (-1)
    float SpawnDirection[3];        // +0x28C
    double SpawnSparkPercentage;    // +0x2C8
    int SparkSpawnFrames;           // +0x2D0
    int LightSize;                  // +0x2D4
    bool OneFrameLight;             // +0x2DC
    // ---- end ----
};

class VoxelAnimTypeClass : public ObjectTypeClass
{
    RA2_TYPE_HEAP(VoxelAnimTypeClass)
public:
    explicit VoxelAnimTypeClass(char const *name);  // game.exe 0x0070E1A0
    virtual ~VoxelAnimTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit VoxelAnimTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_VOXELANIMTYPE; }  // 0x0070EE10
    virtual int Size_Of(void) const { return 0x2D8; }
    virtual bool Read_INI(CCINIClass &ini);  // part of game.exe 0x0070E470
    int ArrayIndex;
    VoxelAnimTypeClass *Spawns;
    AnimTypeClass *BounceAnim;
    AnimTypeClass *ExpireAnim;
    AnimTypeClass *TrailerAnim;
    WarheadTypeClass *Warhead;
    ParticleSystemTypeClass *AttachedSystem;
};

class SuperWeaponTypeClass : public AbstractTypeClass
{
    RA2_TYPE_HEAP(SuperWeaponTypeClass)
public:
    explicit SuperWeaponTypeClass(char const *name);  // game.exe 0x0069F000
    virtual ~SuperWeaponTypeClass(void);
    // Phase 7: the load constructor (save games, Persist.h).
    explicit SuperWeaponTypeClass(NoInitClass const &x);
    virtual RTTIType What_Am_I(void) const { return RTTI_SUPERWEAPONTYPE; }  // 0x0069F320
    virtual int Size_Of(void) const { return 0xEC; }
    // game.exe 0x0069F450 (all but Action=, 0x0046A3A0)
    virtual bool Read_INI(CCINIClass &ini);

    int ArrayIndex;               // +0x98
    WeaponTypeClass *WeaponType;  // +0x9C
    int RechargeTime;             // +0xB0 frames (RechargeTime= minutes * 900)
    int Type;                     // +0xB4 MultiMissile=0 .. AmerParaDrop=6, -1
    SHPStruct const *SidebarImage;  // +0xB8 (else XXICON.SHP)
    BuildingTypeClass *AuxBuilding; // +0xC0
    char SidebarImageFile[0x19];  // +0xC4
    bool UseChargeDrain;          // +0xDD
    bool IsPowered;               // +0xDE
    bool DisableableFromShell;    // +0xDF
    bool PreClick;                // +0xE0
    bool PostClick;               // +0xE1
    int PreDependent;             // +0xE4 a Type value, -1
    bool ShowTimer;               // +0xE8
    bool ManualControl;           // +0xE9
    // m5.9: +0xBC Action= (0x0046A3A0, the ActionType names); the port
    // keeps 0 for none and 1 for any action (a targeting cursor).
    int Action;
#if RA2_YURI
    // m9.3 (gamemd.exe 0x006CEA20, Yuri's Revenge's Read_INI; offsets of
    // gamemd.exe): Type= 7 PsychicDominator .. 11 PsychicReveal.
    int SpecialSound;             // +0xC0 SpecialSound= (-1): the Force Shield's fade
    int StartSound;               // +0xC4 StartSound= (-1): played when fired
    bool AIDefendAgainst;         // +0xEC the AI answers it with a Force Shield
    int FlashSidebarTabFrames;    // +0xE8 (-1: always; not drawn by the port)
    float Range;                  // +0xF8 the targeting circle (not drawn by the port)
    int LineMultiplier;           // +0xFC
#endif
};

#endif
