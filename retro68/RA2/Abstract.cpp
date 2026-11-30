// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AbstractClass of game.exe 1.006 (Abstract.cpp; see Abstract.h). The COM
// side (IPersistStream, notices) is not ported.

#include "Abstract.h"

#include <stdlib.h>
#include <windows.h>

#include "Scenario.h"
#include "Typelist.h"

// game.exe 0x0040FFD0 (vtable +0x14 of the COM side in the exe: the
// unique ID is Scenario's next one, 0x00663170 (++Scen +0x214), when a
// Scenario exists). Init_Game makes the exe's Scenario object first
// (0x005116A0), so every object made after that takes an ID; the port's
// Scen is a static object that always exists (m5.1: the IDs name the
// objects in events).
AbstractClass::AbstractClass(void) :
    UniqueID(0)
{
    UniqueID = ++Scen.UniqueID;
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

/*
 * Phase 5 m5.1: the unique ID table (0x00ABFF58).
 */

namespace {

struct IDEntry {
    long ID;
    AbstractClass *Object;
};

TypeList<IDEntry> IDTable;
bool IDTableSorted = true;  // 0x00ABFF64

int Compare_ID(void const *a, void const *b)
{
    long x = ((IDEntry const *)a)->ID;
    long y = ((IDEntry const *)b)->ID;
    return x < y ? -1 : x > y ? 1 : 0;
}

}  // namespace

void Unique_ID_Register(AbstractClass *object)
{
    if (object == 0)
        return;
    IDEntry entry;
    entry.ID = object->UniqueID;
    entry.Object = object;
    IDTable.Add(entry);
    IDTableSorted = false;
}

void Unique_ID_Unregister(AbstractClass *object)
{
    for (int i = 0; i < IDTable.Count(); i++) {
        if (IDTable[i].Object == object) {
            // The later entries move down: the order stays sorted.
            IDTable.Delete(i);
            return;
        }
    }
}

// The binary search of TargetClass::As_Abstract (0x006B5810): qsort when
// an entry was added since the last search.
AbstractClass *Unique_ID_Find(long id)
{
    int count = IDTable.Count();
    if (count == 0)
        return 0;
    if (!IDTableSorted) {
        qsort(&IDTable[0], (size_t)count, sizeof(IDEntry), Compare_ID);
        IDTableSorted = true;
    }
    int low = 0;
    int high = count - 1;
    while (low <= high) {
        int mid = (low + high) / 2;
        long value = IDTable[mid].ID;
        if (value == id)
            return IDTable[mid].Object;
        if (value < id)
            low = mid + 1;
        else
            high = mid - 1;
    }
    return 0;
}
