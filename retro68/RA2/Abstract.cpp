// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AbstractClass of game.exe 1.006 (Abstract.cpp; see Abstract.h). The COM
// side (IPersistStream, notices) is not ported.

#include "Abstract.h"

#include <windows.h>

// game.exe 0x0040FFD0 (vtable +0x14 of the COM side in the exe: the
// unique ID is Scenario's next one, 0x00663170, when a Scenario exists).
// There is no ScenarioClass in the port yet: types made while reading the
// rules have ID 0 in the exe as well when no scenario object exists.
AbstractClass::AbstractClass(void) :
    UniqueID(0)
{
}

AbstractClass::~AbstractClass(void)
{
}

namespace {

// The exe's RTTI names (0x007CD978), in its order; Temporal and RadSite
// swap places there.
struct RTTINameStruct {
    char const *Name;
    RTTIType Type;
};

RTTINameStruct const RTTINames[] = {
    {"<none>", RTTI_NONE}, {"Unit", RTTI_UNIT}, {"Aircraft", RTTI_AIRCRAFT},
    {"AircraftType", RTTI_AIRCRAFTTYPE}, {"Anim", RTTI_ANIM}, {"AnimType", RTTI_ANIMTYPE},
    {"Building", RTTI_BUILDING}, {"BuildingType", RTTI_BUILDINGTYPE}, {"Bullet", RTTI_BULLET},
    {"BulletType", RTTI_BULLETTYPE}, {"Campaign", RTTI_CAMPAIGN}, {"Cell", RTTI_CELL},
    {"Factory", RTTI_FACTORY}, {"House", RTTI_HOUSE}, {"HouseType", RTTI_HOUSETYPE},
    {"Infantry", RTTI_INFANTRY}, {"InfantryType", RTTI_INFANTRYTYPE}, {"Isotile", RTTI_ISOTILE},
    {"IsotileType", RTTI_ISOTILETYPE}, {"Light", RTTI_BUILDINGLIGHT}, {"Overlay", RTTI_OVERLAY},
    {"OverlayType", RTTI_OVERLAYTYPE}, {"Particle", RTTI_PARTICLE},
    {"ParticleType", RTTI_PARTICLETYPE}, {"ParticleSystem", RTTI_PARTICLESYSTEM},
    {"ParticleSystemType", RTTI_PARTICLESYSTEMTYPE}, {"Script", RTTI_SCRIPT},
    {"ScriptType", RTTI_SCRIPTTYPE}, {"Side", RTTI_SIDE}, {"Smudge", RTTI_SMUDGE},
    {"SmudgeType", RTTI_SMUDGETYPE}, {"Special", RTTI_SPECIAL},
    {"SuperWeaponType", RTTI_SUPERWEAPONTYPE}, {"TaskForce", RTTI_TASKFORCE},
    {"Team", RTTI_TEAM}, {"TeamType", RTTI_TEAMTYPE}, {"Terrain", RTTI_TERRAIN},
    {"TerrainType", RTTI_TERRAINTYPE}, {"Trigger", RTTI_TRIGGER},
    {"TriggerType", RTTI_TRIGGERTYPE}, {"UnitType", RTTI_UNITTYPE},
    {"VoxelAnim", RTTI_VOXELANIM}, {"VoxelAnimType", RTTI_VOXELANIMTYPE}, {"Wave", RTTI_WAVE},
    {"Tag", RTTI_TAG}, {"TagType", RTTI_TAGTYPE}, {"Tiberium", RTTI_TIBERIUM},
    {"Action", RTTI_ACTION}, {"Event", RTTI_EVENT}, {"WeaponType", RTTI_WEAPONTYPE},
    {"WarheadType", RTTI_WARHEADTYPE}, {"Waypoint", RTTI_WAYPOINT}, {"Abstract", RTTI_ABSTRACT},
    {"Tube", RTTI_TUBE}, {"LightSource", RTTI_LIGHTSOURCE}, {"EMPulse", RTTI_EMPULSE},
    {"TacticalMap", RTTI_TACTICALMAP}, {"SuperWeapon", RTTI_SUPER},
    {"AITrigger", RTTI_AITRIGGER}, {"AITriggerType", RTTI_AITRIGGERTYPE},
    {"Neuron", RTTI_NEURON}, {"FoggedObject", RTTI_FOGGEDOBJECT},
    {"AlphaShape", RTTI_ALPHASHAPE}, {"VeinholeMonster", RTTI_VEINHOLEMONSTER},
    {"NavyType", RTTI_NAVYTYPE}, {"SpawnManager", RTTI_SPAWNMANAGER},
    {"CaptureManager", RTTI_CAPTUREMANAGER}, {"Parasite", RTTI_PARASITE}, {"Bomb", RTTI_BOMB},
    {"Temporal", RTTI_TEMPORAL}, {"RadSite", RTTI_RADSITE},
};

} // namespace

// game.exe 0x0040DB90
RTTIType RTTI_From_Name(char const *name)
{
    if (name == 0)
        return RTTI_NONE;
    for (unsigned i = 0; i < sizeof(RTTINames) / sizeof(RTTINames[0]); i++)
        if (_stricmp(RTTINames[i].Name, name) == 0)
            return RTTINames[i].Type;
    return RTTI_NONE;
}

// m5.2: vtable +0x48 (an abstract object has no place).
CoordStruct AbstractClass::Center_Coord(void) const
{
    CoordStruct c = {0, 0, 0};
    return c;
}
