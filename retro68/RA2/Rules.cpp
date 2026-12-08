// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RulesClass of game.exe 1.006 (see Rules.h). The readers keep the exe's
// order of every lookup that makes a type (Find_Or_Make): weapons and
// bullets have no [*Types] list, so their heap order is the order of
// those lookups, and the other heaps get the types the lists leave out
// at the exe's place.

#include "Rules.h"
#include "Crate.h"  // Phase 5 finishing (skirmish-start)
#include "HouseAI.h"  // m5.5

#include "Mouse.h"
#include "Scenario.h"

#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Ccini.h"
#include "Externs.h"
#include "Hdata.h"
#include "Mission.h"
#include "Multiplayer.h"  // Phase 7 (m7.4)
#include "Mixfile.h"
#include "Session.h"
#include "Side.h"
#include "Tiberium.h"
#include "Trigger.h"  // m5.6
#include "Type.h"
#include "Vocclass.h"
#include "RocketLocomotion.h"  // m5.7-rocket
#include "ra2_platform.h"

RulesClass Rule;

namespace {

// A type name of `section`/`entry` through T::Find_Or_Make; `value` when
// the entry is missing or empty (the exe's ReadString + Find_Or_Make).
template<class T>
T *Read_Ref(CCINIClass &ini, char const *section, char const *entry, T *value)
{
    char buffer[0x80];
    if (ini.Get_String(section, entry, "", buffer, sizeof(buffer)) == 0)
        return value;
    return T::Find_Or_Make(buffer);
}

// A [*Types] list (Process and its readers 0x0064BA50, 0x0064BBA0,
// 0x0064C080 ...): each value through Find_Or_Make, in the section's
// order (32-character buffer).
template<class T>
void Read_Heap_List(CCINIClass &ini, char const *section)
{
    int count = ini.Entry_Count(section);
    for (int i = 0; i < count; i++) {
        char buffer[0x20];
        if (ini.Get_String(section, ini.Get_Entry(section, i), "", buffer, sizeof(buffer)) != 0)
            T::Find_Or_Make(buffer);
    }
}

// LoadTypesFromINI's loops: every type of the heap reads its section;
// the count is read again each time, so types made by an earlier type's
// Read_INI read theirs as well.
template<class T>
void Read_All(TypeList<T *> &array, CCINIClass &ini)
{
    for (int i = 0; i < array.Count(); i++)
        array[i]->Read_INI(ini);
}

char const *const AISections[RulesClass::AI_LIST_COUNT] = {
    "BuildConst", "BuildPower", "BuildRefinery", "BuildBarracks", "BuildTech", "BuildWeapons",
    "BuildDefense", "BuildPDefense", "BuildAA", "BuildHelipad", "BuildRadar", "ConcreteWalls",
    "NSGates", "EWGates", "BuildNavalYard", "BuildDummy", "NeutralTechBuildings",
};

char const *const ScorchNames[RulesClass::SCORCH_LISTS] = {
    "Scorches", "Scorches1", "Scorches2", "Scorches3", "Scorches4",
};

char const *const DefaultSystemNames[RulesClass::DEFAULT_SYSTEMS] = {
    "DefaultFirestormExplosionSystem", "DefaultLargeGreySmokeSystem",
    "DefaultSmallGreySmokeSystem", "DefaultSparkSystem", "DefaultLargeRedSmokeSystem",
    "DefaultSmallRedSmokeSystem", "DefaultDebrisSmokeSystem", "DefaultFireStreamSystem",
    "DefaultTestParticleSystem", "DefaultRepairParticleSystem",
};

void Clear_Houses_And_Sides(void)
{
    while (HouseTypeClass::Array.Count() > 0)
        delete HouseTypeClass::Array[HouseTypeClass::Array.Count() - 1];
    while (SideClass::Array.Count() > 0)
        delete SideClass::Array[SideClass::Array.Count() - 1];
}

} // namespace

RulesClass::RulesClass(void) :
    MaxPlayers(8),
    AttackDelay(0.0),
    BuildupTime(0.0),
    TreeStrength(0),
    LargeVisceroid(0),
    SmallVisceroid(0),
    DropPodWeapon(0),
    TireVoxelDebris(0),
    ScrapVoxelDebris(0),
    RepairBay(0),
    GDIGateOne(0),
    GDIGateTwo(0),
    NodGateOne(0),
    NodGateTwo(0),
    WallTower(0),
    GDIPowerPlant(0),
    GDIPowerTurbine(0),
    NodRegularPower(0),
    NodAdvancedPower(0),
#if RA2_YURI
    ThirdPowerPlant(0),
#endif
    GDIFirestormGenerator(0),
    GDIHunterSeeker(0),
    NodHunterSeeker(0),
    Paratrooper(0),
    AlliedDisguise(0),
    SovietDisguise(0),
    Engineer(0),
    Technician(0),
    Pilot(0),
    AlliedCrew(0),
    SovietCrew(0),
    LightningWarhead(0),
    PrismType(0),
    V3RocketType(0),
    DMislType(0),
    VeinholeTypeClass(0),
    WoodCrateImg(0),
    CrateImg(0),
    WaterCrateImg(0),
    UnitCrateType(0),
    FlameDamage(0),
    FlameDamage2(0),
    C4Warhead(0),
    V3Warhead(0),
    DMislWarhead(0),
    V3EliteWarhead(0),
    DMislEliteWarhead(0),
    IvanWarhead(0),
    DeathWeapon(0),
    IonCannonWarhead(0),
    FirestormWarhead(0),
    VeinholeWarhead(0),
    RadSiteWarhead(0),
    UnloadingHarvester(0),
    BarrelParticle(0),
    NukeWarhead(0),
    NukeProjectile(0),
    NukeDown(0),
    EMPulseWarhead(0),
    EMPulseProjectile(0),
    VeteranSpeed(1.0),
    TrackedUphill(1.0),
    TrackedDownhill(1.0),
    WheeledUphill(1.0),
    WheeledDownhill(1.0),
    ConditionGreen(1.0),
    ConditionYellow(0.5),
    ConditionRed(0.25),
    CloseEnough(0),
    PathDelay(0.0),
    BlockagePathDelay(0),
    FlightLevel(1500),
    SpyPowerBlackout(0),
    ParachuteMaxFallRate(-3),
    NoParachuteMaxFallRate(-100),
    ParadropRadius(1024),
    PoseDir(0),
    ChuteSound(-1),
    CurleyShuffle(false),
    // ---- m5.7-hover/teleport ----
    HoverHeight(120),
    HoverBob(30.0),
    HoverBoost(1.3),
    HoverAcceleration(0.03),
    HoverBrake(0.03),
    HoverDampen(0.8),
    ChronoDelay(60),
    ChronoReinfDelay(60),
    ChronoDistanceFactor(32),
    ChronoTrigger(true),
    ChronoMinimumDelay(0),
    ChronoRangeMinimum(0),
    // ---- end ----
    GuardAreaTargetingDelay(36),  // Phase 7 m7.4
    NormalTargetingDelay(27)
{
    PlayerScatter = false;  // m5.7-transport
    C4Delay = 0.0;          // Phase 7 m7.4
    for (int i = 0; i < DEFAULT_SYSTEMS; i++)
        DefaultSystems[i] = 0;
    for (int land = 0; land < LAND_TYPES; land++) {
        for (int speed = 0; speed < SPEED_TYPES; speed++)
            LandSpeed[land][speed] = 1.0f;
        LandBuildable[land] = false;
    }
    for (int i = 0; i < AV_ANIM_COUNT; i++)
        Anims[i] = 0;
}

int RulesGeneration = 0;  // campaign pass 2 (Externs.h)

// game.exe 0x006433A0
void RulesClass::Initialize(CCINIClass &rules)
{
    RulesGeneration++;  // campaign pass 2: the rules caches (Externs.h)
    // The exe also deletes the colour schemes, the tiberiums and the
    // other heaps of objects the rules describe (not ported).
    Colors.Clear();
    SuperWeaponTypeClass::Clear_All();
    OverlayTypeClass::Clear_All();
    SmudgeTypeClass::Clear_All();
    TerrainTypeClass::Clear_All();
    InfantryTypeClass::Clear_All();
    UnitTypeClass::Clear_All();
    AircraftTypeClass::Clear_All();
    BulletTypeClass::Clear_All();
    BuildingTypeClass::Clear_All();
    AnimTypeClass::Clear_All();
    WeaponTypeClass::Clear_All();
    WarheadTypeClass::Clear_All();
    VoxelAnimTypeClass::Clear_All();
    ParticleTypeClass::Clear_All();
    ParticleSystemTypeClass::Clear_All();
    Clear_Houses_And_Sides();

    if (rules.Is_Present("Maximums"))
        MaxPlayers = rules.Get_Int("Maximums", "Players", MaxPlayers);
    Process(rules);

    CCFileClass file("LANGRULE.INI");
    if (file.Is_Available()) {
        CCINIClass langrule;
        // ReadCCFile(file, with digest): more than 1 (a wrong digest)
        // ends here in the exe.
        if (langrule.Load(file, true) > 1)
            return;
        Process(langrule);
    }
    // ---- Phase 7 (m7.4): 0x00643798, the game mode's rules override
    // (MPMODES.INI's third field, e.g. MPBattle.ini; read once per mode,
    // 0x005B7840) in a multiplayer game ----
    if (SessionType != 0 && SessionGameMode != 0) {
        CCINIClass *mode = SessionGameMode->Rules_INI();
        RA2Log("Rules: the game mode's override %s", SessionGameMode->RulesFile);
        Process(*mode);
    }
    // ---- end ----
}

// game.exe 0x006437F0
void RulesClass::Process(CCINIClass &ini)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: RulesClass::Process [JumpjetControls], [MultiplayerDialogSettings] (Init_Rules "
               "reads it), [IQ], [Difficulty], [ElevationModel], "
               "[WallModel], [Tiberiums] but Image=, AdvancedCommandBar, the numbers of [General], [AI], "
               "[CombatDamage], [Radiation], [SpecialWeapons], [AudioVisual] but its "
               "sounds; WeaponTypeClass::CalculateSpeed, 0x0045EAA0, MissionControl");
    }
    Read_Colors(ini);
    Rules_Read_Countries(ini);
    Rules_Read_Sides(ini);
    Read_Heap_List<OverlayTypeClass>(ini, "OverlayTypes");
    Read_Heap_List<SuperWeaponTypeClass>(ini, "SuperWeaponTypes");
    Read_Heap_List<WarheadTypeClass>(ini, "Warheads");
    Read_Heap_List<SmudgeTypeClass>(ini, "SmudgeTypes");
    Read_Heap_List<TerrainTypeClass>(ini, "TerrainTypes");
    Read_Heap_List<BuildingTypeClass>(ini, "BuildingTypes");
    Read_Heap_List<UnitTypeClass>(ini, "VehicleTypes");
    Read_Heap_List<AircraftTypeClass>(ini, "AircraftTypes");      // 0x0064BBA0
    Read_Heap_List<InfantryTypeClass>(ini, "InfantryTypes");      // 0x0064BA50
    Read_Heap_List<AnimTypeClass>(ini, "Animations");             // 0x0064C080
    Read_Heap_List<VoxelAnimTypeClass>(ini, "VoxelAnims");        // 0x0064C0F0
    Read_Heap_List<ParticleTypeClass>(ini, "Particles");          // 0x0064C1D0
    Read_Heap_List<ParticleSystemTypeClass>(ini, "ParticleSystems");  // 0x0064C240
    // 0x0064D9E0 [JumpjetControls] (numbers only).
    Rules_Read_Multiplayer_Dialog_Settings(ini);                  // 0x0064B690
    AI(ini);
    // ---- Phase 5 finishing (skirmish-start): 0x0064D490 [Powerups] (Crate.cpp) ----
    Read_Powerups(ini);
    // ---- end ----
    // 0x0064D850 [IQ]: numbers only.
    Land_Characteristics(ini);
    General(ini);
    // m5.6: the trigger and team numbers of [General] (CloseEnough, the
    // reveal radius and the rest; TriggerRules).
    Read_Trigger_Rules(ini);
    // m5.5: the AI's numbers of [IQ], [AI] and [General] (HouseAI.cpp).
    Read_AI_Rules(ini);
    // ---- Phase 5 finishing (skirmish-start): MultiplayerAICM (Crate.cpp) ----
    Read_Start_Rules(ini);
    // ---- end ----
    Load_Types(ini);
    // 0x0064DB10 [Easy]/[Normal]/[Difficult]: numbers only.
    Crate_Rules(ini);
    Combat_Damage(ini);
    // ---- m5.7-rocket ----
    // 0x00647F40 (General) V3Rocket*/DMisl* and 0x00646C60 (Combat_Damage)
    // the rocket warheads (RocketLocomotion.cpp), after the types.
    Read_Rocket_Rules(ini);
    // ---- end ----
    // ---- m5.7-transport ----
    PlayerScatter = ini.Get_Bool("CombatDamage", "PlayerScatter", PlayerScatter);
    // ---- end ----
    C4Delay = ini.Get_Double("CombatDamage", "C4Delay", C4Delay);  // Phase 7 m7.4
    Radiation(ini);
    // 0x00647D40 [ElevationModel], 0x00647DE0 [WallModel]: numbers only.
    Audio_Visual(ini);
    Rules_Read_Audio_Visual(ini);
    Movement_Rules(ini);
    Special_Weapons(ini);
    // 0x006E8FF0 [Tiberiums] (TiberiumClass, the images only).
    TiberiumClass::Read_All(ini);
    // 0x0064DD90: RULES.INI has no command bar section (UI.INI has,
    // Init_Side_Art).
    Read_AdvancedCommandBar(ini, false);
}

// game.exe 0x0064DD90: every type's slot cleared, then the listed names'
// types get the slots in list order (an unknown name, "x", keeps its slot
// empty); the count places the slots.
bool RulesClass::Read_AdvancedCommandBar(CCINIClass &ini, bool multiplayer)
{
    char const *section = multiplayer ? "MultiplayerAdvancedCommandBar" : "AdvancedCommandBar";
    if (ini.Find_Section(section) == 0)
        return false;
    for (int i = 0; i < TabClass::COMMAND_BUTTON_COUNT; i++)
        TabClass::Set_Button_Slot(i, -1);
    char buffer[0x200];
    if (ini.Get_String(section, "ButtonList", "", buffer, sizeof(buffer)) != 0) {
        int slot = 0;
        for (char *token = strtok(buffer, ","); token != 0; token = strtok(0, ",")) {
            int type = TabClass::Find_Button_Type(token);
            if (type != -1)
                TabClass::Set_Button_Slot(type, slot);
            slot++;
        }
        TabClass::Set_Button_Count(slot);
    }
    return true;
}

// game.exe 0x00647E60
bool RulesClass::Read_Colors(CCINIClass &ini)
{
    if (!ini.Is_Present("Colors"))
        return false;
    int count = ini.Entry_Count("Colors");
    for (int i = 0; i < count; i++) {
        char const *name = ini.Get_Entry("Colors", i);
        ColorStruct color;
        memset(&color, 0, sizeof(color));
        Copy_Type_Name(color.Name, name, sizeof(color.Name));
        unsigned char const zero[3] = {0, 0, 0};
        ini.Get_RGB("Colors", name, color.HSV, zero);
        // The exe's ColorScheme::Find_Or_Make keeps one scheme per name.
        int index = -1;
        for (int k = 0; k < Colors.Count(); k++)
            if (_stricmp(Colors[k].Name, color.Name) == 0)
                index = k;
        if (index >= 0)
            Colors[index] = color;
        else
            Colors.Add(color);
    }
    return true;
}

// game.exe 0x00469F50
int RulesClass::Get_Color(CCINIClass &ini, char const *section, char const *entry, int defvalue) const
{
    char buffer[0x20];
    char const *def = defvalue >= 0 && defvalue < Colors.Count() ? Colors[defvalue].Name : "";
    ini.Get_String(section, entry, def, buffer, sizeof(buffer));
    for (int i = 0; i < Colors.Count(); i++)
        if (_stricmp(Colors[i].Name, buffer) == 0)
            return i;
    return defvalue;
}

// game.exe 0x00647F40: the type references and the two numbers the type
// readers use, in the section's order.
void RulesClass::General(CCINIClass &ini)
{
    char const *const s = "General";
    LargeVisceroid = Read_Ref(ini, s, "LargeVisceroid", LargeVisceroid);
    SmallVisceroid = Read_Ref(ini, s, "SmallVisceroid", SmallVisceroid);
    DropPodWeapon = Read_Ref(ini, s, "DropPodWeapon", DropPodWeapon);
    Read_Type_List(ini, s, "ExplosiveVoxelDebris", ExplosiveVoxelDebris);
    TireVoxelDebris = Read_Ref(ini, s, "TireVoxelDebris", TireVoxelDebris);
    ScrapVoxelDebris = Read_Ref(ini, s, "ScrapVoxelDebris", ScrapVoxelDebris);
    RepairBay = Read_Ref(ini, s, "RepairBay", RepairBay);
    GDIGateOne = Read_Ref(ini, s, "GDIGateOne", GDIGateOne);
    GDIGateTwo = Read_Ref(ini, s, "GDIGateTwo", GDIGateTwo);
    NodGateOne = Read_Ref(ini, s, "NodGateOne", NodGateOne);
    NodGateTwo = Read_Ref(ini, s, "NodGateTwo", NodGateTwo);
    WallTower = Read_Ref(ini, s, "WallTower", WallTower);
    Read_Type_List(ini, s, "Shipyard", Shipyard);
    GDIPowerPlant = Read_Ref(ini, s, "GDIPowerPlant", GDIPowerPlant);
    GDIPowerTurbine = Read_Ref(ini, s, "GDIPowerTurbine", GDIPowerTurbine);
    NodRegularPower = Read_Ref(ini, s, "NodRegularPower", NodRegularPower);
    NodAdvancedPower = Read_Ref(ini, s, "NodAdvancedPower", NodAdvancedPower);
#if RA2_YURI
    // gamemd.exe 0x0066D530 (0x0066E2xx): Yuri's power plant for the AI.
    ThirdPowerPlant = Read_Ref(ini, s, "ThirdPowerPlant", ThirdPowerPlant);
#endif
    GDIFirestormGenerator = Read_Ref(ini, s, "GDIFirestormGenerator", GDIFirestormGenerator);
    GDIHunterSeeker = Read_Ref(ini, s, "GDIHunterSeeker", GDIHunterSeeker);
    NodHunterSeeker = Read_Ref(ini, s, "NodHunterSeeker", NodHunterSeeker);
    Read_Type_List(ini, s, "BaseUnit", BaseUnit);
    Read_Type_List(ini, s, "HarvesterUnit", HarvesterUnit);
    Read_Type_List(ini, s, "PadAircraft", PadAircraft);
    Paratrooper = Read_Ref(ini, s, "Paratrooper", Paratrooper);
    AlliedDisguise = Read_Ref(ini, s, "AlliedDisguise", AlliedDisguise);
    SovietDisguise = Read_Ref(ini, s, "SovietDisguise", SovietDisguise);
    Engineer = Read_Ref(ini, s, "Engineer", Engineer);
    Technician = Read_Ref(ini, s, "Technician", Technician);
    Pilot = Read_Ref(ini, s, "Pilot", Pilot);
    AlliedCrew = Read_Ref(ini, s, "AlliedCrew", AlliedCrew);
    SovietCrew = Read_Ref(ini, s, "SovietCrew", SovietCrew);
    Read_Type_List(ini, s, "AmerParaDropInf", AmerParaDropInf);
    Read_Type_List(ini, s, "AllyParaDropInf", AllyParaDropInf);
    Read_Type_List(ini, s, "SovParaDropInf", SovParaDropInf);
    BuildupTime = ini.Get_Double(s, "BuildupTime", BuildupTime);
    LightningWarhead = Read_Ref(ini, s, "LightningWarhead", LightningWarhead);
    PrismType = Read_Ref(ini, s, "PrismType", PrismType);
    V3RocketType = Read_Ref(ini, s, "V3RocketType", V3RocketType);
    DMislType = Read_Ref(ini, s, "DMislType", DMislType);
    VeinholeTypeClass = Read_Ref(ini, s, "VeinholeTypeClass", VeinholeTypeClass);
    Read_Type_List(ini, s, "DefaultMirageDisguises", DefaultMirageDisguises);
    TreeStrength = ini.Get_Int(s, "TreeStrength", TreeStrength);
}

// game.exe 0x0064C2B0: the building lists (BuildingTypeClass::
// Find_Or_Make each); the numbers are not ported.
void RulesClass::AI(CCINIClass &ini)
{
    if (!ini.Is_Present("AI"))
        return;
    for (int i = 0; i < AI_LIST_COUNT; i++)
        Read_Type_List(ini, "AI", AISections[i], AIBuildings[i]);
    AttackDelay = ini.Get_Double("AI", "AttackDelay", AttackDelay);
}

// game.exe 0x0064D610
void RulesClass::Land_Characteristics(CCINIClass &ini)
{
    // 0x007EEBBC: the sections, in LandType order.
    static char const *const lands[LAND_TYPES] = {"Clear", "Road", "Water", "Rock", "Wall", "Tiberium",
                                                   "Beach", "Rough", "Ice", "Railroad", "Tunnel", "Weeds"};
    static char const *const speeds[SPEED_TYPES] = {"Foot", "Track", "Wheel", "Hover", "Winged", "Float",
                                                     "Amphibious", "FloatBeach"};
    for (int land = 0; land < LAND_TYPES; land++) {
        if (ini.Find_Section(lands[land]) == 0)
            continue;
        for (int speed = 0; speed < SPEED_TYPES; speed++) {
            if (speed == 4) {
                LandSpeed[land][speed] = 1.0f;  // Winged
                continue;
            }
            double value = ini.Get_Double(lands[land], speeds[speed], 1.0);
            LandSpeed[land][speed] = (float)(value >= 1.0 ? 1.0 : value);
        }
        LandBuildable[land] = ini.Get_Bool(lands[land], "Buildable", false);
    }
}

float RulesClass::Land_Speed(int land, int speed) const
{
    if (land < 0 || land >= LAND_TYPES || speed < 0 || speed >= SPEED_TYPES)
        return 0.0f;
    return LandSpeed[land][speed];
}

// game.exe 0x00652270
void RulesClass::Load_Types(CCINIClass &ini)
{
    Read_All(HouseTypeClass::Array, ini);
    Read_All(SuperWeaponTypeClass::Array, ini);
    Read_All(AnimTypeClass::Array, *ArtINI);
    Read_All(BuildingTypeClass::Array, ini);
    Read_All(AircraftTypeClass::Array, ini);
    Read_All(UnitTypeClass::Array, ini);
    Read_All(InfantryTypeClass::Array, ini);
    Read_All(WeaponTypeClass::Array, ini);
    Read_All(BulletTypeClass::Array, ini);
    Read_All(WarheadTypeClass::Array, ini);
    // WeaponTypeClass::CalculateSpeed (each weapon) and 0x0045EAA0 (each
    // building: the laser fence / electric bolt values of its first
    // weapon) are not ported.
    Read_All(TerrainTypeClass::Array, ini);
    Read_All(SmudgeTypeClass::Array, ini);
    Read_All(OverlayTypeClass::Array, ini);
    Read_All(ParticleTypeClass::Array, ini);
    Read_All(ParticleSystemTypeClass::Array, ini);
    Read_All(VoxelAnimTypeClass::Array, ini);
    // MissionControlClass::LoadFromINI (each mission; m5.1, Mission.cpp).
    Mission_Control_Read_INI(ini);
}

// game.exe 0x006469B0
void RulesClass::Crate_Rules(CCINIClass &ini)
{
    char const *const s = "CrateRules";
    WoodCrateImg = Read_Ref(ini, s, "WoodCrateImg", WoodCrateImg);
    CrateImg = Read_Ref(ini, s, "CrateImg", CrateImg);
    WaterCrateImg = Read_Ref(ini, s, "WaterCrateImg", WaterCrateImg);
    UnitCrateType = Read_Ref(ini, s, "UnitCrateType", UnitCrateType);
    // ---- Phase 5 finishing (skirmish-start): the numbers (Crate.cpp) ----
    Read_Crate_Rules(ini);
    // ---- end ----
}

// game.exe 0x00646C60
void RulesClass::Combat_Damage(CCINIClass &ini)
{
    char const *const s = "CombatDamage";
    for (int i = 0; i < SCORCH_LISTS; i++)
        Read_Type_List(ini, s, ScorchNames[i], Scorches[i]);
    Read_Type_List(ini, s, "SplashList", SplashList);
    FlameDamage = Read_Ref(ini, s, "FlameDamage", FlameDamage);
    FlameDamage2 = Read_Ref(ini, s, "FlameDamage2", FlameDamage2);
    C4Warhead = Read_Ref(ini, s, "C4Warhead", C4Warhead);
    V3Warhead = Read_Ref(ini, s, "V3Warhead", V3Warhead);
    DMislWarhead = Read_Ref(ini, s, "DMislWarhead", DMislWarhead);
    V3EliteWarhead = Read_Ref(ini, s, "V3EliteWarhead", V3EliteWarhead);
    DMislEliteWarhead = Read_Ref(ini, s, "DMislEliteWarhead", DMislEliteWarhead);
    IvanWarhead = Read_Ref(ini, s, "IvanWarhead", IvanWarhead);
    DeathWeapon = Read_Ref(ini, s, "DeathWeapon", DeathWeapon);
    IonCannonWarhead = Read_Ref(ini, s, "IonCannonWarhead", IonCannonWarhead);
    FirestormWarhead = Read_Ref(ini, s, "FirestormWarhead", FirestormWarhead);
    VeinholeWarhead = Read_Ref(ini, s, "VeinholeWarhead", VeinholeWarhead);
    for (int i = 0; i < DEFAULT_SYSTEMS; i++)
        DefaultSystems[i] = Read_Ref(ini, s, DefaultSystemNames[i], DefaultSystems[i]);
}

// game.exe 0x00647B60
void RulesClass::Radiation(CCINIClass &ini)
{
    RadSiteWarhead = Read_Ref(ini, "Radiation", "RadSiteWarhead", RadSiteWarhead);
}

// game.exe 0x00643E10: the type references in the section's order (the
// anims of the AV_ enum and the lists between them).
void RulesClass::Audio_Visual(CCINIClass &ini)
{
    char const *const s = "AudioVisual";
    UnloadingHarvester = Read_Ref(ini, s, "UnloadingHarvester", UnloadingHarvester);
    Anims[AV_DROP_POD_PUFF] = Read_Ref(ini, s, "DropPodPuff", Anims[AV_DROP_POD_PUFF]);
    Anims[AV_BARREL_EXPLODE] = Read_Ref(ini, s, "BarrelExplode", Anims[AV_BARREL_EXPLODE]);
    Read_Type_List(ini, s, "BarrelDebris", BarrelDebris);
    BarrelParticle = Read_Ref(ini, s, "BarrelParticle", BarrelParticle);
    static char const *const first[] = {
        "Wake", "FlamingInfantry", "NukeTakeOff", "InfantryHeadPop", "InfantryNuked", "Behind",
        "VeinAttack",
    };
    for (int i = 0; i < 7; i++)
        Anims[AV_WAKE + i] = Read_Ref(ini, s, first[i], Anims[AV_WAKE + i]);
    Read_Type_List(ini, s, "DropPod", DropPod);
    // (the sounds; Rules_Read_Audio_Visual)
    static char const *const second[] = {
        "Dig", "IonBlast", "IonBeam", "ChronoBeam", "ChronoBlast", "ChronoBlastDest",
        "ChronoPlacement", "WarpIn", "WarpOut", "WarpAway", "ChronoSparkle1",
        "IronCurtainInvokeAnim", "WeaponNullifyAnim", "InfantryExplode", "AtmosphereEntry",
    };
    for (int i = 0; i < 15; i++)
        Anims[AV_DIG + i] = Read_Ref(ini, s, second[i], Anims[AV_DIG + i]);
    static char const *const lists[] = {
        "TreeFire", "DeadBodies", "MetallicDebris", "BridgeExplosions", "DamageFireTypes",
        "WeatherConClouds", "WeatherConBolts",
    };
    for (int i = 0; i < 7; i++)
        Read_Type_List(ini, s, lists[i], AnimLists[AV_TREE_FIRE + i]);
    Anims[AV_WEATHER_CON_BOLT_EXPLOSION] =
        Read_Ref(ini, s, "WeatherConBoltExplosion", Anims[AV_WEATHER_CON_BOLT_EXPLOSION]);
    Read_Type_List(ini, s, "OnFire", AnimLists[AV_ON_FIRE]);
    // The exe reads Smoke= into two fields.
    Anims[AV_SMOKE] = Read_Ref(ini, s, "Smoke", Anims[AV_SMOKE]);
    Anims[AV_SMOKE2] = Read_Ref(ini, s, "Smoke", Anims[AV_SMOKE2]);
    static char const *const third[] = {
        "FirestormActiveAnim", "FirestormIdleAnim", "FirestormAirAnim", "FirestormGroundAnim",
        "MoveFlash", "Parachute", "BombParachute", "SmallFire", "LargeFire", "DropZoneAnim",
        "EMPulseSparkles", "OreTwinkle",
    };
    for (int i = 0; i < 12; i++)
        Anims[AV_FIRESTORM_ACTIVE_ANIM + i] =
            Read_Ref(ini, s, third[i], Anims[AV_FIRESTORM_ACTIVE_ANIM + i]);
}

// game.exe 0x00643B80
void RulesClass::Special_Weapons(CCINIClass &ini)
{
    char const *const s = "SpecialWeapons";
    Read_Type_List(ini, s, "HSBuilding", HSBuilding);
    NukeWarhead = Read_Ref(ini, s, "NukeWarhead", NukeWarhead);
    NukeProjectile = Read_Ref(ini, s, "NukeProjectile", NukeProjectile);
    NukeDown = Read_Ref(ini, s, "NukeDown", NukeDown);
    EMPulseWarhead = Read_Ref(ini, s, "EMPulseWarhead", EMPulseWarhead);
    EMPulseProjectile = Read_Ref(ini, s, "EMPulseProjectile", EMPulseProjectile);
}

namespace {

template<class T>
void Log_Heap(char const *name, TypeList<T *> const &array)
{
    int images = 0;
    int voxels = 0;
    for (int i = 0; i < array.Count(); i++) {
        if (array[i]->Image != 0)
            images++;
        if (array[i]->MainVoxel.VXL != 0)
            voxels++;
    }
    RA2Log("rules check: %-16s %4d (images %d, voxels %d)", name, array.Count(), images, voxels);
}

template<class T>
void Log_Count(char const *name, TypeList<T *> const &array)
{
    RA2Log("rules check: %-16s %4d", name, array.Count());
}

template<class T>
void Log_Techno(T const *type)
{
    if (type == 0)
        return;
    RA2Log("rules check: %s Name=%s Strength=%d Armor=%d Cost=%d TechLevel=%d Speed=%d Sight=%d "
           "Owner=0x%X Prereq=%d Image=%s(%s) Voxel=%d Cameo=%s(%s) Weapon0=%s",
           type->ID, type->Name, type->Strength, type->Armor, type->Cost, type->TechLevel,
           type->Speed, type->Sight, type->Owner, type->Prerequisite.Count(), type->ImageFile,
           type->Image != 0 ? "found" : "missing", type->MainVoxel.VXL != 0, type->CameoFile,
           type->Cameo != 0 ? "found" : "missing",
           type->Weapons[0].WeaponType != 0 ? type->Weapons[0].WeaponType->ID : "-");
}

template<class T>
void Log_Ends(char const *name, TypeList<T *> const &array)
{
    int last = array.Count() - 1;
    if (last >= 0)
        RA2Log("rules check: %s first %s last %s", name, array[0]->ID, array[last]->ID);
}

} // namespace

void Rules_Check(void)
{
    if (ConquerMix != 0)
        ConquerMix->Cache();
    if (CameoMix != 0)
        CameoMix->Cache();
    Scen.Theater = THEATER_TEMPERATE;
    DWORD start = GetTickCount();
    Rule.Initialize(*RuleINI);
    DWORD time = GetTickCount() - start;
    RA2Log("rules check: Initialize took %lu ms", (unsigned long)time);
    RA2Log("rules check: %-16s %4d", "Colors", Rule.Colors.Count());
    Log_Count("HouseTypes", HouseTypeClass::Array);
    Log_Count("Sides", SideClass::Array);
    Log_Count("SuperWeaponTypes", SuperWeaponTypeClass::Array);
    Log_Heap("OverlayTypes", OverlayTypeClass::Array);
    Log_Heap("SmudgeTypes", SmudgeTypeClass::Array);
    Log_Heap("TerrainTypes", TerrainTypeClass::Array);
    Log_Heap("BuildingTypes", BuildingTypeClass::Array);
    Log_Heap("UnitTypes", UnitTypeClass::Array);
    Log_Heap("AircraftTypes", AircraftTypeClass::Array);
    Log_Heap("InfantryTypes", InfantryTypeClass::Array);
    Log_Heap("AnimTypes", AnimTypeClass::Array);
    Log_Heap("VoxelAnimTypes", VoxelAnimTypeClass::Array);
    Log_Heap("ParticleTypes", ParticleTypeClass::Array);
    Log_Heap("ParticleSystems", ParticleSystemTypeClass::Array);
    Log_Count("WeaponTypes", WeaponTypeClass::Array);
    Log_Count("WarheadTypes", WarheadTypeClass::Array);
    Log_Heap("BulletTypes", BulletTypeClass::Array);
    RA2Log("rules check: BuildupTime=%g TreeStrength=%d MaxPlayers=%d", Rule.BuildupTime,
           Rule.TreeStrength, Rule.MaxPlayers);

    static char const *const buildings[] = {"GAPOWR", "NAPOWR", "GACNST", "GAPILE", "NAWEAP", "GTGCAN"};
    for (unsigned i = 0; i < sizeof(buildings) / sizeof(buildings[0]); i++) {
        BuildingTypeClass const *b = BuildingTypeClass::Find(buildings[i]);
        if (b == 0) {
            RA2Log("rules check: building %s missing", buildings[i]);
            continue;
        }
        Log_Techno(b);
        RA2Log("rules check: %s index=%d Power=%d Drain=%d Foundation=%d Factory=%d Buildup=%s(%s) "
               "frames=%d rate=%d ImageName=%s",
               b->ID, b->ArrayIndex, b->Power, b->Drain, b->Foundation, b->FactoryType,
               b->BuildupFile, b->Buildup != 0 ? "found" : "missing", b->BuildupFrames,
               b->BuildupRate, b->ImageName);
    }
    static char const *const units[] = {"AMCV", "MTNK", "HTNK", "HARV", "SHAD"};
    for (unsigned i = 0; i < sizeof(units) / sizeof(units[0]); i++)
        Log_Techno(UnitTypeClass::Find(units[i]));
    static char const *const infantry[] = {"E1", "E2", "ENGINEER", "DOG"};
    for (unsigned i = 0; i < sizeof(infantry) / sizeof(infantry[0]); i++)
        Log_Techno(InfantryTypeClass::Find(infantry[i]));
    static char const *const aircraft[] = {"ORCA", "ZEP", "V3ROCKET"};
    for (unsigned i = 0; i < sizeof(aircraft) / sizeof(aircraft[0]); i++)
        Log_Techno(AircraftTypeClass::Find(aircraft[i]));
    for (int i = 0; i < HouseTypeClass::Count() && i < 12; i++) {
        HouseTypeClass const *house = HouseTypeClass::Get(i);
        RA2Log("rules check: house %d %s Side=%d Color=%d (%s) Multiplay=%d", i, house->ID,
               house->Side, house->Color,
               house->Color >= 0 && house->Color < Rule.Colors.Count() ? Rule.Colors[house->Color].Name
                                                                       : "-",
               house->Multiplay);
    }
    Log_Ends("weapons", WeaponTypeClass::Array);
    Log_Ends("bullets", BulletTypeClass::Array);
    Log_Ends("warheads", WarheadTypeClass::Array);
    Log_Ends("anims", AnimTypeClass::Array);
    Log_Ends("buildings", BuildingTypeClass::Array);
    Log_Ends("units", UnitTypeClass::Array);
    Log_Ends("infantry", InfantryTypeClass::Array);
}

// m5.2: the movement numbers (see Rules.h).
void RulesClass::Movement_Rules(CCINIClass &ini)
{
    VeteranSpeed = ini.Get_Double("General", "VeteranSpeed", VeteranSpeed);
    TrackedUphill = ini.Get_Double("General", "TrackedUphill", TrackedUphill);
    TrackedDownhill = ini.Get_Double("General", "TrackedDownhill", TrackedDownhill);
    WheeledUphill = ini.Get_Double("General", "WheeledUphill", WheeledUphill);
    WheeledDownhill = ini.Get_Double("General", "WheeledDownhill", WheeledDownhill);
    CloseEnough = ini.Get_Lepton("General", "CloseEnough", CloseEnough);
    ConditionRed = ini.Get_Double("AudioVisual", "ConditionRed", ConditionRed);
    ConditionYellow = ini.Get_Double("AudioVisual", "ConditionYellow", ConditionYellow);
    PathDelay = ini.Get_Double("AI", "PathDelay", PathDelay);
    BlockagePathDelay = ini.Get_Int("AI", "BlockagePathDelay", BlockagePathDelay);
    // m5.7 (the exe reads them in [General] 0x00647F40 / [AudioVisual]).
    FlightLevel = ini.Get_Int("General", "FlightLevel", FlightLevel);
    SpyPowerBlackout = ini.Get_Int("General", "SpyPowerBlackout", SpyPowerBlackout);
    ParachuteMaxFallRate = ini.Get_Int("General", "ParachuteMaxFallRate", ParachuteMaxFallRate);
    NoParachuteMaxFallRate = ini.Get_Int("General", "NoParachuteMaxFallRate", NoParachuteMaxFallRate);
    ParadropRadius = ini.Get_Int("General", "ParadropRadius", ParadropRadius);
    PoseDir = ini.Get_Int("General", "PoseDir", PoseDir);
    CurleyShuffle = ini.Get_Bool("General", "CurleyShuffle", CurleyShuffle);
    {
        char name[64];
        if (ini.Get_String("AudioVisual", "ChuteSound", "", name, sizeof(name)) > 0)
            ChuteSound = VocClass::Find_Index(name);
    }
    RA2Log("Movement rules: VeteranSpeed=%g Tracked %g/%g Wheeled %g/%g CloseEnough=%d "
           "ConditionYellow=%g PathDelay=%g BlockagePathDelay=%d",
           VeteranSpeed, TrackedUphill, TrackedDownhill, WheeledUphill, WheeledDownhill,
           CloseEnough, ConditionYellow, PathDelay, BlockagePathDelay);
    // ---- m5.7-hover/teleport ----
    HoverHeight = ini.Get_Int("General", "HoverHeight", HoverHeight);
    HoverBob = ini.Get_Double("General", "HoverBob", HoverBob);
    HoverBoost = ini.Get_Double("General", "HoverBoost", HoverBoost);
    HoverAcceleration = ini.Get_Double("General", "HoverAcceleration", HoverAcceleration);
    HoverBrake = ini.Get_Double("General", "HoverBrake", HoverBrake);
    HoverDampen = ini.Get_Double("General", "HoverDampen", HoverDampen);
    ChronoDelay = ini.Get_Int("General", "ChronoDelay", ChronoDelay);
    ChronoReinfDelay = ini.Get_Int("General", "ChronoReinfDelay", ChronoReinfDelay);
    ChronoDistanceFactor = ini.Get_Int("General", "ChronoDistanceFactor", ChronoDistanceFactor);
    ChronoTrigger = ini.Get_Bool("General", "ChronoTrigger", ChronoTrigger);
    ChronoMinimumDelay = ini.Get_Int("General", "ChronoMinimumDelay", ChronoMinimumDelay);
    ChronoRangeMinimum = ini.Get_Int("General", "ChronoRangeMinimum", ChronoRangeMinimum);
    // Phase 7 m7.4: the targeting timer (0x00647F40).
    GuardAreaTargetingDelay = ini.Get_Int("General", "GuardAreaTargetingDelay", GuardAreaTargetingDelay);
    NormalTargetingDelay = ini.Get_Int("General", "NormalTargetingDelay", NormalTargetingDelay);
    RA2Log("Hover rules: HoverHeight=%d HoverBob=%g HoverBoost=%g HoverAcceleration=%g "
           "HoverBrake=%g HoverDampen=%g; Chrono: Delay=%d ReinfDelay=%d DistanceFactor=%d "
           "Trigger=%d MinimumDelay=%d RangeMinimum=%d",
           HoverHeight, HoverBob, HoverBoost, HoverAcceleration, HoverBrake, HoverDampen,
           ChronoDelay, ChronoReinfDelay, ChronoDistanceFactor, (int)ChronoTrigger,
           ChronoMinimumDelay, ChronoRangeMinimum);
    // ---- end ----
}
