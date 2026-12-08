// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AbstractClass and AbstractTypeClass of game.exe 1.006 (Abstract.cpp,
// AbsType.cpp; RTTI AbstractClass vtable 0x0079ADD8, AbstractTypeClass
// 0x0079AE88) and the RTTI kinds.
//
// In the exe AbstractClass is a COM object (IPersistStream, IRTTITypeInfo,
// INoticeSink, INoticeSource; 0x24 bytes). The port keeps what the game
// logic uses: the kind (What_Am_I, vtable +0x2C), the size (Size_Of,
// +0x30) and the unique ID. Saving through IPersistStream follows with the
// save games (Phase 7).

#ifndef RA2_ABSTRACT_H
#define RA2_ABSTRACT_H

class CCINIClass;
class TechnoClass;
class PersistImage;    // Phase 7 (Persist.h)
class PersistStream;
struct NoInitClass;

#include "CoordTypes.h"

// What_Am_I (vtable +0x2C) of every class with a vtable in game.exe
// (verified: each class's +0x2C function returns its value). 31 (Special),
// 52 (Abstract), 58 (AITrigger) and 64 (NavyType) have no class with that value in
// RA2 1.006; the names are YRpp's (Yuri's Revenge), the same numbering.
enum RTTIType {
    RTTI_NONE = 0,
    RTTI_UNIT = 1,
    RTTI_AIRCRAFT = 2,
    RTTI_AIRCRAFTTYPE = 3,
    RTTI_ANIM = 4,
    RTTI_ANIMTYPE = 5,
    RTTI_BUILDING = 6,
    RTTI_BUILDINGTYPE = 7,
    RTTI_BULLET = 8,
    RTTI_BULLETTYPE = 9,
    RTTI_CAMPAIGN = 10,
    RTTI_CELL = 11,
    RTTI_FACTORY = 12,
    RTTI_HOUSE = 13,
    RTTI_HOUSETYPE = 14,
    RTTI_INFANTRY = 15,
    RTTI_INFANTRYTYPE = 16,
    RTTI_ISOTILE = 17,
    RTTI_ISOTILETYPE = 18,
    RTTI_BUILDINGLIGHT = 19,
    RTTI_OVERLAY = 20,
    RTTI_OVERLAYTYPE = 21,
    RTTI_PARTICLE = 22,
    RTTI_PARTICLETYPE = 23,
    RTTI_PARTICLESYSTEM = 24,
    RTTI_PARTICLESYSTEMTYPE = 25,
    RTTI_SCRIPT = 26,
    RTTI_SCRIPTTYPE = 27,
    RTTI_SIDE = 28,
    RTTI_SMUDGE = 29,
    RTTI_SMUDGETYPE = 30,
    RTTI_SPECIAL = 31,
    RTTI_SUPERWEAPONTYPE = 32,
    RTTI_TASKFORCE = 33,
    RTTI_TEAM = 34,
    RTTI_TEAMTYPE = 35,
    RTTI_TERRAIN = 36,
    RTTI_TERRAINTYPE = 37,
    RTTI_TRIGGER = 38,
    RTTI_TRIGGERTYPE = 39,
    RTTI_UNITTYPE = 40,
    RTTI_VOXELANIM = 41,
    RTTI_VOXELANIMTYPE = 42,
    RTTI_WAVE = 43,
    RTTI_TAG = 44,
    RTTI_TAGTYPE = 45,
    RTTI_TIBERIUM = 46,
    RTTI_ACTION = 47,
    RTTI_EVENT = 48,
    RTTI_WEAPONTYPE = 49,
    RTTI_WARHEADTYPE = 50,
    RTTI_WAYPOINT = 51,
    RTTI_ABSTRACT = 52,
    RTTI_TUBE = 53,
    RTTI_LIGHTSOURCE = 54,
    RTTI_EMPULSE = 55,
    RTTI_TACTICALMAP = 56,
    RTTI_SUPER = 57,
    RTTI_AITRIGGER = 58,
    RTTI_AITRIGGERTYPE = 59,
    RTTI_NEURON = 60,
    RTTI_FOGGEDOBJECT = 61,
    RTTI_ALPHASHAPE = 62,
    RTTI_VEINHOLEMONSTER = 63,
    RTTI_NAVYTYPE = 64,
    RTTI_SPAWNMANAGER = 65,
    RTTI_CAPTUREMANAGER = 66,
    RTTI_PARASITE = 67,
    RTTI_BOMB = 68,
    RTTI_RADSITE = 69,
    RTTI_TEMPORAL = 70,
#if RA2_YURI
    RTTI_SLAVEMANAGER = 0x48,  // Phase 9 m9.3 (gamemd.exe 0x006B1380)
#endif
};

class AbstractClass
{
public:
    // game.exe 0x0040FFD0 (the ID from Scenario's unique ID counter,
    // 0x00663170; 0 while there is no Scenario object, as at rules time).
    AbstractClass(void);
    virtual ~AbstractClass(void);

    virtual RTTIType What_Am_I(void) const = 0;  // vtable +0x2C
    virtual int Size_Of(void) const = 0;         // vtable +0x30 (the exe's object size)
    // m5.2: vtable +0x48 Center_Coord (cells: the centre on the floor;
    // objects: ObjectClass's) and +0x4C (inferred name Destination_Coord; YRpp GetDestination): the
    // point a techno heads for when this is its NavCom or target (the
    // centre by default; docks override it).
    virtual CoordStruct Center_Coord(void) const;
    virtual CoordStruct Destination_Coord(TechnoClass const *techno) const { return Center_Coord(); }

    // ---- Phase 5 m5.1: pointer detach ----
    // vtable +0x28 (Detach; ObjectClass 0x005D3BD0, RadioClass
    // 0x00636BA0, TechnoClass, ...): `target` is going away (or, with
    // `all` false, only leaving the map): every pointer to it is cleared.
    // Detach_All (Logic.cpp) calls it on everything that can hold one.
    virtual void Detach(AbstractClass *target, bool all) {}
    // ---- end m5.1 ----

    // ---- Phase 7: save games (Persist.h) ----
    // The load constructor (the exe's NoInitClass constructors): an empty
    // object for Load to fill; no unique ID, no registration.
    explicit AbstractClass(NoInitClass const &);
    // The fields of this class in the exe's x86 image (both directions);
    // each override calls its base class first. AbstractClass: +0x10.
    virtual void Persist(PersistImage &image);
    // What the class's IPersistStream::Load/Save reads/writes after the
    // image (both directions; stream.Loading). False on a stream error.
    virtual bool Persist_Extra(PersistStream &stream) { return true; }
    // After every object is loaded and every pointer swizzled (the exe's
    // per-class fix-ups after Get_All: occupiers, lists, caches).
    virtual void Persist_Loaded(void) {}
    // ---- end Phase 7 ----

    long UniqueID;  // +0x10 (AbstractClass at +0 of the object; YRpp UniqueID)
};

class AbstractTypeClass : public AbstractClass
{
public:
    // game.exe 0x00410580: ID from `name` (at most 24 characters; the
    // exe formats the object's address when `name` is 0), Name = ID,
    // UIName empty.
    explicit AbstractTypeClass(char const *name);
    virtual ~AbstractTypeClass(void);
    // Phase 7: types are re-created from the INI files; a save's types
    // are matched by ID (+0x24). Persist moves only the ID.
    explicit AbstractTypeClass(NoInitClass const &x) : AbstractClass(x) { ID[0] = 0; UIName[0] = 0; UINameText = 0; Name[0] = 0; }
    virtual void Persist(PersistImage &image);

    // game.exe 0x004107E0 (vtable +0x64): false when the INI has no
    // section ID; Name (default the current Name, 48 characters) and
    // UIName (31) with its CSF string (AbsType.cpp line 0xCD).
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x004107C0 (inferred name): ID equals `name`, ignoring case.
    bool Is_Named(char const *name) const;

    char ID[0x19];                // +0x24
    char UIName[0x20];            // +0x3D the CSF label
    wchar_t const *UINameText;    // +0x60 its string (an empty string without a label)
    char Name[0x31];              // +0x64
};

// game.exe 0x0040DB90 (inferred name): the RTTI kind of a name of the
// exe's RTTI name table (0x007CD978: "<none>", "Unit", "Aircraft",
// "AircraftType", ..., the enum's names without RTTI_), ignoring case;
// RTTI_NONE for an unknown name.
RTTIType RTTI_From_Name(char const *name);

// ---- Phase 5 m5.1: the unique ID table ----
// The exe keeps (UniqueID, pointer) pairs of the objects an event can
// name (0x00ABFF58, count 0x00ABFF5C, sorted on demand: flag 0x00ABFF64)
// so that TargetClass::As_Abstract (0x006B5810) finds an object from the
// ID in a packet by a binary search. The techno constructors add
// themselves (0x004FF640 and the others), the destructors take
// themselves out.
void Unique_ID_Register(AbstractClass *object);
void Unique_ID_Unregister(AbstractClass *object);
AbstractClass *Unique_ID_Find(long id);
// ---- end m5.1 ----

#endif
