// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Saving and loading games (Phase 7): ScenarioClass::SaveGame 0x006554A0,
// LoadGame 0x00656890, Put_All 0x006558B0, Get_All 0x00656B80 (all in
// Scenario.CPP in game.exe; Westwood's Tiberian Sun had them in
// SAVELOAD.CPP), the scenario's own part 0x00660F60 / 0x006610C0 and the
// non-object blocks of the game state. Format: re/formats/save.md; the
// format oracle is tools/save_walk.py, which consumes Windows saves to the
// last byte and must parse the port's saves too.
//
// Objects go through Persist_Save_Object / Persist_Load_Object (Persist.h);
// each class maps its own image and extras. This file owns the order and
// every block between the objects.
//
// The port's deviations (port saves load in the port; Windows saves load
// in the port as far as the classes are ported):
// - Types (rules, art, the scenario's team/trigger types) are not created
//   from the save: Load_Game loads the scenario as at its start, the save's
//   types are matched by ID (the classes' match factories). The Rules
//   block (0x0064DE70) is skipped on load and written as a zeroed image
//   with empty lists.
// - Blocks of state the port does not keep are written zeroed or empty
//   (their lengths stay consistent, so save_walk.py parses port saves) and
//   skipped on load with a log line when they are not empty: the 0x44-byte
//   block 0x00855A90, the radar's lists, the map's cell pointer and short
//   arrays, the land speed table, the crate and mission tables (rules
//   data), the aircraft tracker, the kamikaze, bomb and radar event lists,
//   the static sounds, the session options and the veinhole monsters.
// - A vector whose class the port does not persist yet (no AbstractClass
//   base, no factory) is written empty; Get_All stops at its first object
//   with "Persist: <class> at <position>: class not ported".

#include "Saveload.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "AITriggerType.h"
#include "Aircraft.h"
#include "Anim.h"
#include "Building.h"
#include "Bullet.h"
#include "Cell.h"
#include "Combat.h"
#include "Externs.h"
#include "Factory.h"
#include "Foot.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Layer.h"
#include "LightSource.h"
#include "Logic.h"
#include "Lzo.h"
#include "Map.h"
#include "MapZones.h"
#include "Mouse.h"
#include "Movie.h"
#include "Object.h"
#include "Parasite.h"
#include "Particle.h"
#include "Persist.h"
#include "Queue.h"
#include "Scenario.h"
#include "Script.h"
#include "Session.h"
#include "Side.h"
#include "SlaveManager.h"
#include "SpawnManager.h"
#include "CaptureManager.h"  // Phase 7 (mind control)
#include "Super.h"
#include "TAction.h"
#include "TEvent.h"
#include "Tactical.h"
#include "Tag.h"
#include "Team.h"
#include "WaypointPath.h"
#include "Terrain.h"
#include "Theme.h"
#include "Tiberium.h"
#include "Stringtable.h"
#include "Trigger.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"

// Defined in other files (no header of theirs declares them).
bool Ion_Storm_Persist(PersistStream &stream);    // 0x0051F3F0 (Ion.cpp)

// The sizes of the non-object blocks: game.exe 1.006's, or in the Yuri's
// Revenge build gamemd.exe 1.001's (Phase 9 m9.4; Put_All 0x0067D300,
// re/formats/save.md "Yuri's Revenge").
#if RA2_YURI
enum {
    SCENARIO_IMAGE = 0x3740,  // 0x00689310
    RULES_IMAGE = 0x18C0,     // 0x00674730
    RULES_LISTS = 28 + 78,    // inline and through the helpers 0x0067A3C0..
    RULES_TAIL = 16 * 3,      // 0x006614F0 sixteen times
    RULES_VEINHOLE = 0xDC,    // the image's veinhole count (0x0074ED60)
    MAP_IMAGE = 0x556C,       // MouseClass 0x005BE6D0
    MAP_ARRAYS = 13,          // the short arrays from +0x18
    MAP_ARRAY_COUNT = 0x4C,   // their length
    MAP_POINTERS = 0x6C,      // the cell pointer array's length
    CRATE_TABLES = 0x4C + 0x4C + 0x98 + 0x13 + 0x400 + 4,  // 0x0067F7E0
    VEINHOLE_IMAGE = 0x108,   // VeinholeMonsterClass
    SESSION_SIZE = 0x12C      // 0x0069B560
};
#else
enum {
    SCENARIO_IMAGE = 0x2460,
    RULES_IMAGE = 0x14C0,
    RULES_LISTS = 83,
    RULES_TAIL = 0,
    RULES_VEINHOLE = 0xD4,
    MAP_IMAGE = 0x4F3C,
    MAP_ARRAYS = 12,
    MAP_ARRAY_COUNT = 0x48,
    MAP_POINTERS = 0x68,
    CRATE_TABLES = 0x4C + 0x4C + 0x98 + 0x13 + 0x3C0 + 4,
    VEINHOLE_IMAGE = 0xF0,
    SESSION_SIZE = 0xEC
};
#endif

// The scenario image's offset of game.exe's field `ra` (Load_Game peeks
// at the scenario's file name and index before Get_All).
int Scenario_Image_Offset(int ra)
{
    PersistLayout const *layout = Persist_Layout("ScenarioClass");
    if (layout == 0)
        return ra;
    for (int i = 0; i < layout->Count; i++)
        if (layout->Fields[i].Ra <= ra && ra < layout->Fields[i].Ra + layout->Fields[i].Size)
            return layout->Fields[i].Yr + (ra - layout->Fields[i].Ra);
    return ra;
}

// CONTENTS: blocks of u32 compressed size, u32 uncompressed size, LZO1X
// data; 65,536 bytes of state per block (re/formats/save.md).
bool Saveload_Unpack_Contents(unsigned char const *data, unsigned size, PersistStream &stream)
{
    unsigned offset = 0;
    unsigned char *block = (unsigned char *)malloc(0x10000);
    if (block == 0)
        return false;
    while (offset + 8 <= size) {
        unsigned csize = data[offset] | (data[offset + 1] << 8) | (data[offset + 2] << 16) | ((unsigned)data[offset + 3] << 24);
        offset += 8;
        if (csize > size - offset) {
            Persist_Log("CONTENTS block of %u bytes past the end", csize);
            free(block);
            return false;
        }
        unsigned got = 0;
        LZO1X_Decompress(data + offset, csize, block, &got, 0x10000);
        if (!stream.Write(block, got)) {
            free(block);
            return false;
        }
        offset += csize;
    }
    free(block);
    stream.Position = 0;
    return true;
}

bool Saveload_Pack_Contents(PersistStream const &stream, unsigned char **data, unsigned *size)
{
    unsigned blocks = (stream.Size + 0xFFFF) / 0x10000;
    unsigned max = blocks * (8 + 0x10000 + 0x10000 / 16 + 67) + 8;
    unsigned char *out = (unsigned char *)malloc(max);
    if (out == 0)
        return false;
    unsigned pos = 0;
    for (unsigned at = 0; at < stream.Size; at += 0x10000) {
        unsigned len = stream.Size - at < 0x10000 ? stream.Size - at : 0x10000;
        unsigned clen = LZO1X_Compress(stream.Data + at, len, out + pos + 8);
        unsigned char *h = out + pos;
        h[0] = (unsigned char)clen;
        h[1] = (unsigned char)(clen >> 8);
        h[2] = (unsigned char)(clen >> 16);
        h[3] = (unsigned char)(clen >> 24);
        h[4] = (unsigned char)len;
        h[5] = (unsigned char)(len >> 8);
        h[6] = (unsigned char)(len >> 16);
        h[7] = (unsigned char)(len >> 24);
        pos += 8 + clen;
    }
    *data = out;
    *size = pos;
    return true;
}

// ---------------------------------------------------------------------------
// Helpers for lists of any port class. Some of the port's classes do not
// derive from AbstractClass yet (the class agents of m7.2 change that); the
// overloads below pick the AbstractClass path only for those that do, so
// this file follows them without changes.

namespace {

// Derived-to-base beats the conversion to void * (C++98 [over.ics.rank]).
inline AbstractClass *As_Abstract(AbstractClass *object) { return object; }
inline AbstractClass *As_Abstract(void *) { return 0; }

template<class T>
struct IsAbstract {
    static char Test(AbstractClass const *);
    static long Test(...);
    enum { Value = sizeof(Test((T *)0)) == 1 };
};

template<class T, bool abstract>
struct Caster {
    static T *From(AbstractClass *) { return 0; }
};
template<class T>
struct Caster<T, true> {
    static T *From(AbstractClass *object) { return static_cast<T *>(object); }
};

template<class T>
T *From_Abstract(AbstractClass *object)
{
    return Caster<T, IsAbstract<T>::Value>::From(object);
}

// A Windows save holds the buildings' art.ini animations (ActiveAnim,
// IdleAnim, ...) as AnimClass objects of their own, not attached through
// OwnerObject; the building points at them from its anim slots. The port
// draws these animations with the building (its convert, Building.cpp)
// and keeps no such objects, so loaded they would be drawn a second time
// through ANIM.PAL (seen on SAVE4823: NAPOWR_A, NACNST_A, ...). Anims
// whose type is one of a building type's animations leave quietly (no
// stop sound) once everything is swizzled.
static bool Is_Building_Anim(AnimClass const *anim)
{
    if (anim->OwnerObject != 0 || anim->Type == 0)
        return false;
    char const *id = anim->Type->ID;
    for (int t = 0; t < BuildingTypeClass::Array.Count(); t++) {
        BuildingTypeClass const *type = BuildingTypeClass::Array[t];
        for (int i = 0; i < BuildingTypeClass::ANIM_COUNT; i++) {
            BuildingAnimStruct const &a = type->Anims[i];
            if ((a.Anim[0] != 0 && _stricmp(a.Anim, id) == 0) || (a.Damaged[0] != 0 && _stricmp(a.Damaged, id) == 0)
                || (a.Garrisoned[0] != 0 && _stricmp(a.Garrisoned, id) == 0))
                return true;
        }
    }
    return false;
}

static void Drop_Building_Anims(void)
{
    int dropped = 0;
    for (int i = AnimClass::Array.Count() - 1; i >= 0; i--) {
        AnimClass *anim = AnimClass::Array[i];
        if (!Is_Building_Anim(anim))
            continue;
        anim->IsInert = true;  // no stop sound
        Combat_Remove(anim);
        dropped++;
    }
    if (dropped > 0)
        Persist_Log("Get_All: %d building anims dropped (drawn with their buildings)", dropped);
}

// Every object Get_All loaded (new or matched): Persist_Loaded runs on
// them after the pointers are swizzled.
TypeList<AbstractClass *> Loaded;

// Pointer lists (u32 count + swizzle IDs) are read into slot blocks that
// stay put until Swizzle_Process; then each non-zero slot (an announced
// AbstractClass *) is added to its port list.
struct PendingList {
    void **Slots;
    int Count;
    void *List;
    void (*Add)(void *list, void *object);
};
TypeList<PendingList> Pendings;

template<class T>
void Pending_Add(void *list, void *object)
{
    T *t = From_Abstract<T>((AbstractClass *)object);
    if (t != 0)
        ((TypeList<T *> *)list)->Add(t);
}

void Pendings_Resolve(void)
{
    for (int i = 0; i < Pendings.Count(); i++) {
        PendingList &p = Pendings[i];
        for (int j = 0; j < p.Count; j++)
            if (p.Slots[j] != 0 && p.List != 0)
                p.Add(p.List, p.Slots[j]);
        free(p.Slots);
    }
    Pendings.Clear();
}

void Pendings_Free(void)
{
    for (int i = 0; i < Pendings.Count(); i++)
        free(Pendings[i].Slots);
    Pendings.Clear();
}

// The block names for the logs.
char const *Block = "";

bool Fail(PersistStream &stream, char const *what)
{
    RA2LogAlways("Get_All: %s failed in block %s at stream position %u", what, Block, stream.Position);
    stream.Failed = true;
    return false;
}

// A vector of objects (the exe's inline loops and the helpers 0x006580C0..):
// u32 count, then each object (OleSaveToStream). Load: new objects are
// added to `list` (matched ones are in it already). A record of a class
// the port does not persist yet but whose extras are known is skipped
// (Skip_Unported_Record; pointers to it become 0).
bool Skip_Unported_Record(PersistStream &stream, unsigned start);

template<class T>
bool Objects(PersistStream &stream, char const *name, TypeList<T *> &list)
{
    Block = name;
    if (!stream.Loading) {
        if (!IsAbstract<T>::Value) {
            int zero = 0;
            if (list.Count() > 0)
                Persist_Log("Put_All: %s (%d) written empty: the class does not persist yet", name, list.Count());
            return stream.I32(zero);
        }
        int count = list.Count();
        if (!stream.I32(count))
            return false;
        for (int i = 0; i < count; i++)
            if (!Persist_Save_Object(stream, As_Abstract(list[i])))
                return false;
        return true;
    }
    int count = 0;
    if (!stream.I32(count) || count < 0)
        return Fail(stream, "count");
    int skipped = 0;
    for (int i = 0; i < count; i++) {
        unsigned at = stream.Position;
        AbstractClass *object = Persist_Load_Object(stream);
        if (stream.Failed) {
            if (Skip_Unported_Record(stream, at)) {
                skipped++;
                continue;
            }
            RA2LogAlways("Get_All: %s: object %d of %d at stream position %u not loaded", name, i, count, at);
            return false;
        }
        if (object == 0)
            continue;  // a scratch object (a type the port does not have)
        Loaded.Add(object);
        T *t = From_Abstract<T>(object);
        if (t != 0 && list.Index_Of(t) < 0)
            list.Add(t);
    }
    if (skipped > 0)
        RA2LogAlways("Get_All: %s: %d of %d objects skipped (their class does not persist yet)", name, skipped, count);
    return true;
}

// A vector the port has no list for: written empty; loaded objects stay
// with whoever points at them (their classes' Persist_Loaded).
bool Objects_Unlisted(PersistStream &stream, char const *name)
{
    TypeList<AbstractClass *> none;
    return Objects(stream, name, none);
}

// u32 count + swizzle IDs of objects (layers, selection, trigger lists).
template<class T>
bool Pointers(PersistStream &stream, char const *name, TypeList<T *> *list)
{
    Block = name;
    if (!stream.Loading) {
        int count = list != 0 ? list->Count() : 0;
        if (!stream.I32(count))
            return false;
        for (int i = 0; i < count; i++) {
            unsigned id = Swizzle_Id(As_Abstract((*list)[i]));
            if (!stream.U32(id))
                return false;
        }
        return true;
    }
    int count = 0;
    if (!stream.I32(count) || count < 0)
        return Fail(stream, "count");
    if (count == 0)
        return true;
    PendingList p;
    p.Slots = (void **)calloc((size_t)count, sizeof(void *));
    if (p.Slots == 0)
        return Fail(stream, "allocation");
    p.Count = count;
    p.List = list;
    p.Add = Pending_Add<T>;
    for (int i = 0; i < count; i++) {
        unsigned id = 0;
        stream.U32(id);
        p.Slots[i] = (void *)(size_t)id;
        Swizzle_Request(&p.Slots[i]);
    }
    Pendings.Add(p);
    return !stream.Failed;
}

// Bytes the port does not keep: zeros on save, skipped on load.
bool Unkept(PersistStream &stream, char const *name, unsigned size)
{
    Block = name;
    return stream.Skip(size);
}

// u32 count + count items of `size` bytes the port does not keep: empty
// on save; skipped on load (logged when not empty).
bool Unkept_Vector(PersistStream &stream, char const *name, unsigned size, int *total = 0)
{
    Block = name;
    int count = 0;
    if (!stream.I32(count) || count < 0)
        return Fail(stream, "count");
    if (stream.Loading && count > 0) {
        if (total != 0)
            *total += count;  // the caller logs the sum
        else
            Persist_Log("Get_All: %s: %d entries not kept by the port", name, count);
        return stream.Skip((unsigned)count * size);
    }
    return true;
}

// The records Get_All may skip: the classes the port does not persist
// yet whose extras are known (re/formats/save.md, the class extras;
// tools/save_walk.py): each vector's element size. Exercised by the
// sample saves: TAction, TEvent, WaypointPath (Terrain, Anim, Bullet,
// Particle, ParticleSystem, LightSource and Parasite persist since agent
// J's m7.2 part); the others from the exe's Save only.
struct SkipClass {
    char const *Name;
    int Vectors;
    unsigned Size[2];
};
SkipClass const SkipClasses[] = {
    {"VoxelAnimClass", 0, {0, 0}},
    {"TActionClass", 0, {0, 0}},       {"TEventClass", 0, {0, 0}},
    {"WaypointPathClass", 1, {12, 0}}, {"WaveClass", 1, {4, 0}},
    {"FoggedObjectClass", 1, {16, 0}}, {"EMPulseClass", 0, {0, 0}},
    {"BuildingLightClass", 0, {0, 0}}, {"TemporalClass", 0, {0, 0}},
    {"TubeClass", 0, {0, 0}},          {"AlphaShapeClass", 0, {0, 0}},
    {"RadSiteClass", 0, {0, 0}},       {"BombClass", 0, {0, 0}},
#if RA2_YURI
    // gamemd.exe 0x0041D780 / 0x004A7C10: nothing after the image.
    {"AirstrikeClass", 0, {0, 0}},     {"DiskLaserClass", 0, {0, 0}},
#endif
};

bool Skip_Unported_Record(PersistStream &stream, unsigned start)
{
    if (start + 16 > stream.Size)
        return false;
    PersistCLSID clsid;
    if (!stream.Peek(start, clsid.Bytes, 16))
        return false;
    PersistClassEntry const *entry = Persist_Class_By_CLSID(clsid);
    if (entry == 0)
        return false;
    SkipClass const *skip = 0;
    for (unsigned i = 0; i < sizeof(SkipClasses) / sizeof(SkipClasses[0]); i++)
        if (strcmp(SkipClasses[i].Name, entry->Name) == 0)
            skip = &SkipClasses[i];
    if (skip == 0)
        return false;
    stream.Failed = false;
    stream.Position = start + 16;
    stream.Skip(4 + (unsigned)entry->Size);
    for (int v = 0; v < skip->Vectors; v++) {
        int count = 0;
        if (!stream.I32(count) || count < 0 || count > 0x100000)
            return false;
        stream.Skip((unsigned)count * skip->Size[v]);
    }
    return !stream.Failed;
}

// ---------------------------------------------------------------------------
// The scenario (ScenarioClass, 0x2460 bytes): the fields the port keeps, at
// the exe's offsets (Scenario.h).

void Scenario_Persist(PersistImage &image)
{
    image.U32(0x000, Scen.Special);
    image.Bytes(0x004, Scen.NextScenario, 0x104);
    image.Bytes(0x108, Scen.AltNextScenario, 0x104);
    image.I32(0x20C, Scen.HomeCell);
    image.I32(0x210, Scen.AltHomeCell);
    image.I32(0x214, Scen.UniqueID);
    // RandomClass (0x3F4 bytes): the generator's whole state.
    image.Bool(0x218, Scen.Random.Disabled);
    image.I32(0x21C, Scen.Random.Next1);
    image.I32(0x220, Scen.Random.Next2);
    for (int i = 0; i < RandomClass::TABLE_SIZE; i++)
        image.I32(0x224 + 4 * i, Scen.Random.Table[i]);
    image.I32(0x60C, Scen.Difficulty);
    image.I32(0x610, Scen.CDifficulty);
    image.I32(0x614, Scen.ElapsedTimeStart);
    image.I32(0x61C, Scen.ElapsedTimeTotal);
    // game.exe's 101 waypoints; a YR save (PersistYR.cpp) has 702 here,
    // 101..701 are not written yet (docs/todo.md m9.4).
    for (int i = 0; i < WAYPOINT_SAVE_COUNT; i++)
        image.Cell(0x632 + 4 * i, Scen.Waypoints[i]);
    // The mission timer (CDTimerClass +0x7C8) and its caption: the label
    // +0x7D8; the load (0x0066124D) makes +0x7D4 its CSF string again.
    image.I32(0x7C8, TriggerScen.MissionTimer.Start);
    image.I32(0x7CC, TriggerScen.MissionTimer.Unused);
    image.I32(0x7D0, TriggerScen.MissionTimer.Left);
    image.Bytes(0x7D8, TriggerScen.MissionTimerLabel, 0x20);
    if (image.Loading) {
        TriggerScen.MissionTimerLabel[0x1F] = 0;
        TriggerScen.MissionTimerText = TriggerScen.MissionTimerLabel[0] != 0
                                           ? StringTable::LoadString(TriggerScen.MissionTimerLabel)
                                           : L"";
    }
    image.I32(0x834, Scen.MissionNumber);
    image.I32(0x838, Scen.Theater);
    image.Bytes(0x83C, Scen.FileName, 0x104);
    image.WString(0x940, Scen.UINameText, 0x2D);
    image.Bytes(0x99A, Scen.UIName, 0x20);
    image.I32(0x9BC, Scen.IntroMovie);
    image.I32(0x9C0, Scen.BriefMovie);
    image.I32(0x9C4, Scen.WinMovie);
    image.I32(0x9C8, Scen.LoseMovie);
    image.I32(0x9CC, Scen.ActionMovie);
    image.I32(0x9D0, Scen.PostScoreMovie);
    image.I32(0x9D4, Scen.PreMapSelectMovie);
    image.WString(0x9D8, Scen.Briefing, 0x400);
    image.Bytes(0x11D8, Scen.BriefingLabel, 0x20);
    image.I32(0x11F8, Scen.Theme);
    image.Double(0x1200, Scen.CarryOverMoney);
    image.I32(0x1208, Scen.CarryOverCap);
    image.I32(0x120C, Scen.Percent);
    for (int i = 0; i < VARIABLE_COUNT; i++) {
        image.Bytes(0x1210 + 0x29 * i, Scen.Variables[i].Name, 0x28);
        image.Bool(0x1210 + 0x29 * i + 0x28, Scen.Variables[i].Value);
    }
    image.Cell(0x2214, Scen.ViewCell);
    image.Bool(0x2228, Scen.FreeRadar);
    image.Bool(0x2229, Scen.TrainCrate);
    image.Bool(0x222A, Scen.TiberiumGrowthEnabled);
    image.Bool(0x222B, Scen.VeinGrowthEnabled);
    image.Bool(0x222C, Scen.IceGrowthEnabled);
    image.Bool(0x2230, Scen.EndOfGame);
    image.Bool(0x2231, Scen.TimerInherit);
    image.Bool(0x2232, Scen.SkipScore);
    image.Bool(0x2233, Scen.OneTimeOnly);
    image.Bool(0x2234, Scen.SkipMapSelect);
    image.Bool(0x2235, Scen.TruckCrate);
    image.Bool(0x2236, Scen.FillSilos);
    image.Bool(0x2237, Scen.TiberiumDeathToVisceroid);
    image.Bool(0x2238, Scen.IgnoreGlobalAITriggers);
    image.Bool(0x2239, Scen.IsAllied);
    image.Bool(0x223A, Scen.MultiplayerOnly);
    image.Bool(0x223B, Scen.IsRandom);
#if RA2_YURI
    // gamemd.exe keeps the player's side index (+0x34B8: 0 Allied, 1
    // Soviet, 2 Yuri) where game.exe had its "allied" flag (m9.4).
    {
        PersistImage yr = image.Raw();
        int side = Scen.IsAllied ? 0 : 1;
        yr.I32(0x34B8, side);
        if (image.Loading)
            Scen.IsAllied = side == 0;
    }
#endif
    image.I32(0x224C, Scen.ScenarioIndex);
    image.I32(0x2250, Scen.StartingDropships);
    int *lighting[] = {&Scen.AmbientOriginal, &Scen.AmbientCurrent, &Scen.AmbientTarget, &Scen.Red,
                       &Scen.Green, &Scen.Blue, &Scen.Ground, &Scen.Level, &Scen.IonAmbient, &Scen.IonRed,
                       &Scen.IonGreen, &Scen.IonBlue, &Scen.IonGround, &Scen.IonLevel, &Scen.Unknown22E0[0],
                       &Scen.Unknown22E0[1], &Scen.Unknown22E0[2], &Scen.Unknown22E0[3], &Scen.Unknown22F0[0],
                       &Scen.Unknown22F0[1], &Scen.NukeAmbientChangeRate};
    for (int i = 0; i < (int)(sizeof(lighting) / sizeof(lighting[0])); i++)
        image.I32(0x22A8 + 4 * i, *lighting[i]);
    image.I32(0x2300, Scen.InitTime);
    image.I16(0x2304, Scen.Stage);
    for (int i = 0; i < 3; i++)
        image.I32(0x2308 + 4 * i, Scen.ParTime[i]);
    image.Bytes(0x2314, Scen.UnderParTitle, 0x1F);
    image.Bytes(0x2333, Scen.UnderParMessage, 0x1F);
    image.Bytes(0x2352, Scen.OverParTitle, 0x1F);
    image.Bytes(0x2371, Scen.OverParMessage, 0x1F);
    image.Bytes(0x2390, Scen.LoadMessage, 0x1F);
    image.Bytes(0x23AF, Scen.LoadBriefing, 0x20);
    image.I32(0x23D0, Scen.BriefLoc640[0]);
    image.I32(0x23D4, Scen.BriefLoc640[1]);
    image.I32(0x23D8, Scen.BriefLoc800[0]);
    image.I32(0x23DC, Scen.BriefLoc800[1]);
    image.Bytes(0x23E0, Scen.LoadScreen640, 0x40);
    image.Bytes(0x2420, Scen.LoadScreen800, 0x40);
}

// game.exe 0x00660F60 (save) / 0x006610C0 (load): the elapsed timer
// stopped (its time added to the total), the image, then three type lists
// of the scenario (+0x2264/+0x2258, +0x2280/+0x2274, +0x229C/+0x2290;
// rules data the port re-reads: written empty, skipped on load), the
// timer started again.
bool Scenario_Block(PersistStream &stream)
{
    Block = "Scenario";
    PersistLayout const *layout = Persist_Layout("ScenarioClass");
    unsigned now = (unsigned)(GetTickCount() >> 4);  // SystemTimer (timeGetTime >> 4)
    if (Scen.ElapsedTimeStart != -1) {
        Scen.ElapsedTimeTotal += (int)(now - (unsigned)Scen.ElapsedTimeStart);
        Scen.ElapsedTimeStart = -1;
    }
    unsigned char *data = (unsigned char *)calloc(1, SCENARIO_IMAGE);
    if (data == 0)
        return false;
    PersistImage image(data, SCENARIO_IMAGE, stream.Loading);
    image.Class = "ScenarioClass";
    image.Layout = layout;
    if (stream.Loading) {
        stream.Read(data, SCENARIO_IMAGE);
        if (!stream.Failed)
            Scenario_Persist(image);
    } else {
        Scenario_Persist(image);
        stream.Write(data, SCENARIO_IMAGE);
    }
    free(data);
    for (int i = 0; i < 3; i++)
        Unkept_Vector(stream, "Scenario type lists", 4);
    if (Scen.ElapsedTimeStart == -1)
        Scen.ElapsedTimeStart = (int)now;
    return !stream.Failed;
}

// game.exe 0x0064DE70 / 0x0064E6B0: RulesClass, a 0x14C0-byte image and 83
// type lists. The port's rules come from RULES.INI.
int RuleVeinholeBytes = 0;  // the image's +0xD4 (0x00712150's per-monster array)

bool Rules_Block(PersistStream &stream)
{
    Block = "Rules";
    if (stream.Loading) {
        if (stream.Position + RULES_IMAGE > stream.Size)
            return Fail(stream, "image");
        unsigned char p[4] = {0, 0, 0, 0};
        stream.Peek(stream.Position + RULES_VEINHOLE, p, 4);
        RuleVeinholeBytes = (int)(p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24));
        Persist_Log("Get_All: the rules image skipped (the port keeps RULES.INI's)");
    }
    stream.Skip(RULES_IMAGE);
    int entries = 0;
    for (int i = 0; i < RULES_LISTS; i++)
        Unkept_Vector(stream, "Rules type lists", 4, &entries);
    if (stream.Loading && entries > 0)
        Persist_Log("Get_All: the rules' %d type lists (%d entries) skipped", (int)RULES_LISTS, entries);
    // gamemd.exe: sixteen 3-byte values after the lists (0x006614F0).
    if (RULES_TAIL > 0)
        Unkept(stream, "Rules 0x006614F0", RULES_TAIL);
    return !stream.Failed;
}

// The map (MouseClass::vf1f 0x0059FC80 and its chain; load vf1e
// 0x0059F530): DisplayClass 0x0049E840's five layers, RadarClass
// 0x00632E10's lists and values, Scen +0x838, the 0x4F3C-byte map image,
// its arrays, the cells, two pointer lists.
int MapWidth = 0;    // the map image's +0xF0/+0xF4 (0x00712150's surface data)
int MapHeight = 0;

bool Map_Block(PersistStream &stream)
{
    for (int i = 0; i < LAYER_COUNT; i++) {
        if (stream.Loading)
            Layers[i].Clear();
        if (!Pointers(stream, "Map layers", &Layers[i].Objects))
            return false;
    }
    Unkept_Vector(stream, "Radar +0x125C", 8);
    Unkept_Vector(stream, "Radar +0x1224", 4);
    Unkept(stream, "Radar +0x14A8..", 16);
    Block = "Map";
    int theater = Scen.Theater;
    stream.I32(theater);
    if (stream.Loading && theater != Scen.Theater)
        Persist_Log("Get_All: the save's theater %d, the scenario's %d", theater, Scen.Theater);
    // The image: the port's map header fields (Map.h) at their offsets;
    // the counts of the arrays after it (+0x48, +0x68) and of the list
    // +0x5C are kept zero by the port.
    unsigned char *data = (unsigned char *)calloc(1, MAP_IMAGE);
    if (data == 0)
        return false;
    PersistImage image(data, MAP_IMAGE, stream.Loading);
    image.Class = "MouseClass";
    image.Layout = Persist_Layout("MouseClass");
    if (stream.Loading) {
        stream.Read(data, MAP_IMAGE);
        Map.Persist_Strips(image);  // the sidebar's cameos
        if (image.Get32(0xF0) != (unsigned)Map.MapSize.Width || image.Get32(0xF4) != (unsigned)Map.MapSize.Height)
            Persist_Log("Get_All: the save's map size %ux%u, the scenario's %dx%d", image.Get32(0xF0),
                        image.Get32(0xF4), Map.MapSize.Width, Map.MapSize.Height);
    } else {
        image.I32(0xE8, Map.MapSize.X);
        image.I32(0xEC, Map.MapSize.Y);
        image.I32(0xF0, Map.MapSize.Width);
        image.I32(0xF4, Map.MapSize.Height);
        image.I32(0xF8, Map.LocalSize.X);
        image.I32(0xFC, Map.LocalSize.Y);
        image.I32(0x100, Map.LocalSize.Width);
        image.I32(0x104, Map.LocalSize.Height);
        image.I32(0x120, Map.ArrayX);
        image.I32(0x124, Map.ArrayY);
        image.I32(0x128, Map.ArrayWidth);
        image.I32(0x12C, Map.ArrayHeight);
        image.I32(0x13C, Map.CellArraySize);
        Map.Persist_Strips(image);
        stream.Write(data, MAP_IMAGE);
    }
    MapWidth = (int)image.Get32(0xF0);
    MapHeight = (int)image.Get32(0xF4);
    unsigned pointers = image.Raw().Get32(MAP_POINTERS);
    unsigned shorts = image.Raw().Get32(MAP_ARRAY_COUNT);
    free(data);
    if (stream.Failed)
        return Fail(stream, "image");
    Unkept(stream, "Map cell pointer array", pointers * 4);
    for (int i = 0; i < MAP_ARRAYS; i++)
        Unkept(stream, "Map +0x18 arrays", shorts * 2);
    Unkept_Vector(stream, "Map +0x50", 16);
    // The cells (the map iterator 0x0055A550/0x0055A490; each one whose
    // array slot is set, 0x005480B0).
    Block = "Map cells";
    if (!stream.Loading) {
        int count = 0;
        Map.Iterator_Reset();
        for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next())
            count++;
        stream.I32(count);
        Map.Iterator_Reset();
        for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next())
            if (!Persist_Save_Object(stream, cell))
                return false;
    } else {
        int count = 0;
        if (!stream.I32(count) || count < 0)
            return Fail(stream, "count");
        for (int i = 0; i < count; i++) {
            unsigned at = stream.Position;
            AbstractClass *cell = Persist_Load_Object(stream);
            if (stream.Failed) {
                RA2LogAlways("Get_All: cell %d of %d at stream position %u not loaded", i, count, at);
                return false;
            }
            if (cell != 0)
                Loaded.Add(cell);
        }
    }
    // The tagged cells (+0x1158; Tag.cpp's list).
    Block = "Map +0x1158 tagged cells";
    if (!Tagged_Cells_Persist(stream))
        return Fail(stream, "the tagged cells");
    Unkept_Vector(stream, "Map +0xD4", 4);
    return !stream.Failed;
}

// game.exe 0x00657A60 / 0x00657C40: the globals.
bool Globals_Block(PersistStream &stream)
{
    Block = "globals";
    // 0x00A40D20 GasSystem (Particle.cpp): the scenario's gas system,
    // swizzled to the loaded ParticleSystemClass.
    stream.Ptr(Particle_Gas_System());
    stream.Ptr(PlayerPtr);       // 0x00A35DB4
    stream.I32(Frame);           // 0x00A40D2C
    if (stream.Loading)
        Unselect_All();
    if (!Pointers(stream, "selection 0x00A40C60", &CurrentObjects))
        return false;
    Unkept(stream, "land speed table 0x00850EA0", 0x1B0);
    Block = "storm 0x0051F3F0";
    if (!Ion_Storm_Persist(stream))
        return Fail(stream, "storm");
    if (stream.Loading) {
        LogicTriggers.Clear();
        MapTriggers.Clear();
    }
    if (!Pointers(stream, "LogicTriggers 0x00866160", &LogicTriggers) ||
        !Pointers(stream, "MapTriggers 0x00866238", &MapTriggers))
        return false;
    // The crate tables 0x007D38DC/0x007D3928/0x00851080/0x00851118 and
    // MissionControl 0x00A403B0 (rules data), 0x00AB9174.
    Unkept(stream, "crate and mission tables", CRATE_TABLES);
    return !stream.Failed;
}

// The Tactical (OleSaveToStream(TacticalMap)): the port's TacticalClass
// persists through Persist.h once it derives from AbstractClass; until
// then its record is written zeroed and skipped on load.
bool Tactical_Block(PersistStream &stream)
{
    Block = "Tactical";
    AbstractClass *tactical = As_Abstract(TacticalMap);
    if (tactical != 0) {
        if (!stream.Loading)
            return Persist_Save_Object(stream, tactical);
        if (!Persist_Load_Into(stream, tactical))
            return Fail(stream, "the Tactical");
        Loaded.Add(tactical);
        return true;
    }
    PersistClassEntry const *entry = Persist_Class_By_RTTI(RTTI_TACTICALMAP);
    if (entry == 0)
        return Fail(stream, "the Tactical's class entry");
    PersistCLSID clsid = entry->CLSID;
    stream.CLSID(clsid);
    if (stream.Loading && !(clsid == entry->CLSID))
        return Fail(stream, "the Tactical's CLSID");
    unsigned id = Swizzle_Id(TacticalMap);
    stream.U32(id);
    stream.Skip((unsigned)entry->Size);
    if (stream.Loading)
        Persist_Log("Get_All: the Tactical's image skipped (TacticalClass does not persist yet)");
    return !stream.Failed;
}

// game.exe 0x00712150 (VeinholeMonsterClass, Yuri's Revenge's in 1.006 an
// empty list): u32 count, the map's surface data ((height + 4) * width *
// 2 bytes, 0x00428AC0), then per monster its address, 0xF0-byte image, a
// surface copy, Rules +0xD4 * 8 bytes and a vector.
bool Veinhole_Block(PersistStream &stream)
{
    Block = "veinholes 0x00712150";
    int count = 0;
    if (!stream.I32(count) || count < 0)
        return Fail(stream, "count");
    unsigned surface = (unsigned)((MapHeight + 4) * MapWidth * 2);
    stream.Skip(surface);
    for (int i = 0; i < count && stream.Loading; i++) {
        stream.Skip(4 + VEINHOLE_IMAGE + surface + (unsigned)RuleVeinholeBytes * 8 + 4);
        Unkept_Vector(stream, "veinhole", 4);
    }
    if (stream.Loading && count > 0)
        Persist_Log("Get_All: %d veinhole monsters not kept by the port", count);
    return !stream.Failed;
}

// game.exe 0x006E8310 / 0x006E8340: ThemeClass +4 (the theme asked for)
// and +8 (the next); the load plays the first (partial: the exe's checks
// of 0x00A40B51/0x00A40C18 are MusicAllowed here).
bool Theme_Block(PersistStream &stream)
{
    Block = "Theme 0x00A35D78";
    int score = Theme.Score;
    int pending = Theme.Pending;
    stream.I32(score);
    stream.I32(pending);
    if (stream.Loading && !stream.Failed) {
        Theme.Pending = pending;
        if (score >= 0 && MusicAllowed)
            Theme.Play(score);
    }
    return !stream.Failed;
}

// VoxClass::Save 0x00716790 / Load 0x007167D0: the markers "SxoV" "ExoV"
// (the EVA queue between them is empty in 1.006).
bool Vox_Block(PersistStream &stream)
{
    Block = "VoxClass 0x00716790";
    unsigned start = 0x566F7853;
    unsigned end = 0x566F7845;
    stream.U32(start);
    stream.U32(end);
    if (stream.Loading && (start != 0x566F7853 || end != 0x566F7845))
        return Fail(stream, "the VoxClass markers");
    return !stream.Failed;
}

// The port's dynamic objects the scenario load made: removed before
// Get_All fills the state (Clear_Scenario 0x0065D370 in the exe's Get_All;
// the types stay, the save's types match them).
void Remove_Dynamic_Objects(void)
{
    Scen.Random.Disabled = true;
    // The particle systems first (each one clears its owner's pointer to
    // it and removes its particles; GasSystem goes with its system).
    while (ParticleSystemClass::Array.Count() > 0)
        delete ParticleSystemClass::Array[ParticleSystemClass::Array.Count() - 1];
    while (ParticleClass::Array.Count() > 0)
        ParticleClass::Array[ParticleClass::Array.Count() - 1]->Remove();
    while (Units.Count() > 0)
        delete Units[Units.Count() - 1];
    while (Infantry.Count() > 0)
        delete Infantry[Infantry.Count() - 1];
    while (Buildings.Count() > 0)
        delete Buildings[Buildings.Count() - 1];
    while (Aircraft.Count() > 0)
        delete Aircraft[Aircraft.Count() - 1];
    // The scenario's terrain objects go too: the save holds every
    // terrain object of the map (the cells' occupier lists, occupation
    // bits and TerrainAround counts come with the save's cells).
    while (Terrains.Count() > 0)
        delete Terrains[Terrains.Count() - 1];
    while (AnimClass::Array.Count() > 0)
        delete AnimClass::Array[AnimClass::Array.Count() - 1];
    while (BulletClass::Array.Count() > 0)
        delete BulletClass::Array[BulletClass::Array.Count() - 1];
    LightSourceClass::Clear_All();
    ParasiteClass::Clear_All();
    for (int i = 0; i < LAYER_COUNT; i++)
        Layers[i].Clear();
    Logic.Clear();
    Unselect_All();
    Queue_Clear();
    Ion_Storm_Clear();
    // The houses go with the teams, triggers and tags they own
    // (Free_Houses; the trigger instances are cleared with them by the
    // scenario clear's order: Clear_Scenario_Triggers would delete the
    // scenario's types too, which the save matches by ID).
    Free_Houses();
    Scen.Random.Disabled = false;
    Persist_Log("Load_Game: the scenario's dynamic objects removed");
}

} // namespace

// ---------------------------------------------------------------------------
// game.exe 0x006558B0 (Put_All) and 0x00656B80 (Get_All): one function for
// both directions, in the exe's order (re/formats/save.md, the block list).

static bool All(PersistStream &stream)
{
    bool ok = Scenario_Block(stream);
    ok = ok && Unkept(stream, "0x00855A90 (0x004B5C70)", 0x44);
    ok = ok && Rules_Block(stream);
    ok = ok && Objects(stream, "AnimTypes", AnimTypeClass::Array);
    ok = ok && Map_Block(stream);
    ok = ok && Objects_Unlisted(stream, "Tubes 0x008661C8");
    ok = ok && Globals_Block(stream);
    if (ok && stream.Loading)
        Logic.Clear();
    ok = ok && Pointers(stream, "Logic 0x00832470", &Logic.Objects);
    ok = ok && Tactical_Block(stream);
    ok = ok && Objects(stream, "HouseTypes", HouseTypeClass::Array);
    ok = ok && Objects(stream, "Houses", Houses);
    ok = ok && Objects(stream, "Units", Units);
    ok = ok && Objects(stream, "UnitTypes", UnitTypeClass::Array);
    ok = ok && Objects(stream, "InfantryTypes", InfantryTypeClass::Array);
    ok = ok && Objects(stream, "Infantry", Infantry);
    ok = ok && Objects(stream, "BuildingTypes", BuildingTypeClass::Array);
    ok = ok && Objects(stream, "Buildings", Buildings);
    ok = ok && Objects(stream, "AircraftTypes", AircraftTypeClass::Array);
    ok = ok && Objects(stream, "Aircraft", Aircraft);
    ok = ok && Objects(stream, "Anims", AnimClass::Array);
    ok = ok && Objects(stream, "TaskForces", TaskForces);
    ok = ok && Objects(stream, "TeamTypes", TeamTypes);
    ok = ok && Objects(stream, "Teams", Teams);
    ok = ok && Objects(stream, "ScriptTypes", ScriptTypes);
    ok = ok && Objects(stream, "Scripts", Scripts);
    ok = ok && Objects(stream, "TagTypes", TagTypes);
    ok = ok && Objects(stream, "Tags", Tags);
    ok = ok && Objects(stream, "TriggerTypes", TriggerTypes);
    ok = ok && Objects(stream, "Triggers", Triggers);
    ok = ok && Objects(stream, "AITriggerTypes", AITriggerTypes);
#if RA2_YURI
    // gamemd.exe 0x0067D300: the trigger actions and events in the inline
    // part, two more pointer lists and three more object vectors.
    ok = ok && Objects(stream, "TActions 0x00B0E65C", TActions);  // matched by index (TAction.cpp)
    ok = ok && Objects(stream, "TEvents 0x00B0F1A4", TEvents);
    ok = ok && Objects(stream, "Factories", Factories);
    ok = ok && Objects(stream, "VoxelAnimTypes", VoxelAnimTypeClass::Array);
    ok = ok && Objects_Unlisted(stream, "VoxelAnims 0x00887388");
    ok = ok && Objects(stream, "WarheadTypes", WarheadTypeClass::Array);
    ok = ok && Objects(stream, "WeaponTypes", WeaponTypeClass::Array);
    ok = ok && Objects(stream, "ParticleTypes", ParticleTypeClass::Array);
    ok = ok && Objects(stream, "Particles", ParticleClass::Array);
    ok = ok && Objects(stream, "ParticleSystemTypes", ParticleSystemTypeClass::Array);
    ok = ok && Objects(stream, "ParticleSystems", ParticleSystemClass::Array);
    ok = ok && Objects(stream, "BulletTypes", BulletTypeClass::Array);
    ok = ok && Objects(stream, "Bullets", BulletClass::Array);
    ok = ok && Objects(stream, "WaypointPaths 0x00B72608", WaypointPaths);
    ok = ok && Objects(stream, "SmudgeTypes", SmudgeTypeClass::Array);
    ok = ok && Objects(stream, "OverlayTypes", OverlayTypeClass::Array);
    ok = ok && Objects(stream, "LightSources 0x00ABCA10", LightSourceClass::Array);
    ok = ok && Objects_Unlisted(stream, "BuildingLights 0x008B4190");
    ok = ok && Objects(stream, "Sides", SideClass::Array);
    ok = ok && Objects(stream, "Tiberiums", TiberiumClass::Array);
    ok = ok && Objects_Unlisted(stream, "EMPulses 0x008A3870");
    ok = ok && Objects(stream, "SuperWeaponTypes", SuperWeaponTypeClass::Array);
    ok = ok && Objects(stream, "Supers", Supers);
    if (ok && stream.Loading)
        ShowTimers.Clear();
    ok = ok && Pointers(stream, "super timers 0x00A83D54", &ShowTimers);
    ok = ok && Unkept_Vector(stream, "0x008B41E4", 4);
    ok = ok && Objects(stream, "TerrainTypes", TerrainTypeClass::Array);
    ok = ok && Objects(stream, "Terrains", Terrains);
    ok = ok && Objects_Unlisted(stream, "FoggedObjects 0x008B3D10");
    ok = ok && Objects_Unlisted(stream, "AlphaShapes 0x0088A0F0");
    ok = ok && Objects_Unlisted(stream, "Waves 0x00A8EC38");
    ok = ok && Veinhole_Block(stream);
    ok = ok && Unkept_Vector(stream, "radar events 0x006607D0", 0x40);
    ok = ok && Unkept(stream, "radar events count", 4);
    ok = ok && Objects(stream, "CaptureManagers 0x0089E0F0", CaptureManagerClass::Array);
    ok = ok && Objects_Unlisted(stream, "DiskLasers 0x008A0208");
    ok = ok && Objects(stream, "Parasites 0x00AC4910", ParasiteClass::Array);
    ok = ok && Objects_Unlisted(stream, "Temporals 0x00B0EC60");
    ok = ok && Objects_Unlisted(stream, "Airstrikes 0x00889FB8");
    ok = ok && Objects_Unlisted(stream, "SpawnManagers 0x00B0B880");
    ok = ok && Objects(stream, "SlaveManagers 0x00B0B5F0", SlaveManagerClass::Array);
#else
    ok = ok && Objects(stream, "TActions 0x00ABFD88", TActions);  // matched by index (TAction.cpp)
    ok = ok && Objects(stream, "TEvents 0x00AC0808", TEvents);
    ok = ok && Objects(stream, "Factories", Factories);
    ok = ok && Objects(stream, "VoxelAnimTypes", VoxelAnimTypeClass::Array);
    ok = ok && Objects_Unlisted(stream, "VoxelAnims 0x008399D0");
    ok = ok && Objects(stream, "WarheadTypes", WarheadTypeClass::Array);
    ok = ok && Objects(stream, "WeaponTypes", WeaponTypeClass::Array);
    ok = ok && Objects(stream, "ParticleTypes", ParticleTypeClass::Array);
    ok = ok && Objects(stream, "Particles", ParticleClass::Array);
    ok = ok && Objects(stream, "ParticleSystemTypes", ParticleSystemTypeClass::Array);
    ok = ok && Objects(stream, "ParticleSystems", ParticleSystemClass::Array);
    ok = ok && Objects(stream, "BulletTypes", BulletTypeClass::Array);
    ok = ok && Objects(stream, "Bullets", BulletClass::Array);
    ok = ok && Objects(stream, "WaypointPaths 0x00B25590", WaypointPaths);
    ok = ok && Objects(stream, "SmudgeTypes", SmudgeTypeClass::Array);
    ok = ok && Objects(stream, "OverlayTypes", OverlayTypeClass::Array);
    ok = ok && Objects(stream, "LightSources 0x00A6E818", LightSourceClass::Array);
    ok = ok && Objects_Unlisted(stream, "BuildingLights 0x00866220");
    ok = ok && Objects(stream, "Sides", SideClass::Array);
    ok = ok && Objects(stream, "Tiberiums", TiberiumClass::Array);
    ok = ok && Objects_Unlisted(stream, "EMPulses 0x00855A28");
    ok = ok && Objects(stream, "SuperWeaponTypes", SuperWeaponTypeClass::Array);
    ok = ok && Objects(stream, "Supers", Supers);
    // 0x006577AD / 0x0065661E: the countdowns (u32 count + the supers'
    // swizzle IDs); the load empties the list first.
    if (ok && stream.Loading)
        ShowTimers.Clear();
    ok = ok && Pointers(stream, "super timers 0x00A35DB8", &ShowTimers);
    ok = ok && Objects(stream, "TerrainTypes", TerrainTypeClass::Array);
    ok = ok && Objects(stream, "Terrains", Terrains);
    ok = ok && Objects_Unlisted(stream, "FoggedObjects 0x00865E90");
    ok = ok && Objects_Unlisted(stream, "AlphaShapes 0x0083C648");
    ok = ok && Objects_Unlisted(stream, "Waves 0x00A40BE8");
    ok = ok && Veinhole_Block(stream);
    ok = ok && Unkept_Vector(stream, "radar events 0x0063C310", 0x40);
    ok = ok && Unkept(stream, "radar events 0x00AB67B8", 4);
    ok = ok && Objects(stream, "CaptureManagers 0x008505A0", CaptureManagerClass::Array);  // Phase 7 (mind control)
    ok = ok && Objects(stream, "Parasites 0x00A76430", ParasiteClass::Array);
    ok = ok && Objects_Unlisted(stream, "Temporals 0x00AC02E0");
    ok = ok && Objects_Unlisted(stream, "SpawnManagers 0x00ABD028");
#endif
    for (int i = 0; ok && i < 400; i++)  // AircraftTrackerClass 0x00839EA0 (0x00413590)
        ok = Unkept_Vector(stream, "aircraft tracker 0x00839EA0", 4);
    ok = ok && Unkept_Vector(stream, "kamikaze 0x00A6E428", 8);
    ok = ok && Unkept_Vector(stream, "bomb list 0x008322E0", 4);
    ok = ok && Unkept_Vector(stream, "bomb list 0x008322E0 +0x1C", 4);
    ok = ok && Objects_Unlisted(stream, "Bombs 0x0084EB78");
    ok = ok && Objects_Unlisted(stream, "RadSites 0x00AB6620");
    if (ok && SessionType == 5) {
        // 0x00672830 / 0x00672880: the skirmish's session options (u32 0xEC
        // and 0xEC bytes; the port's session comes from its own settings;
        // gamemd.exe 0x0069B560: 0x12C).
        Block = "session 0x00672830";
        unsigned size = SESSION_SIZE;
        stream.U32(size);
        if (stream.Loading && size != SESSION_SIZE)
            ok = Fail(stream, "the session size");
        else
            ok = Unkept(stream, "session 0x00672830", size);
    }
    ok = ok && Unkept_Vector(stream, "static sounds 0x00714A90", 16);
    ok = ok && Vox_Block(stream);
    ok = ok && Theme_Block(stream);
    return ok && !stream.Failed;
}

// game.exe 0x006558B0
bool Put_All(PersistStream &stream)
{
    if (stream.Loading)
        return false;
    bool ok = All(stream);
    if (!ok)
        RA2LogAlways("Put_All: failed in block %s", Block);
    return ok;
}

// game.exe 0x00656B80
bool Get_All(PersistStream &stream)
{
    if (!stream.Loading)
        return false;
    Loaded.Clear();
    Pendings_Free();
    bool ok = All(stream);
    if (ok && stream.Position != stream.Size) {
        RA2LogAlways("Get_All: %u bytes left after the last block", stream.Size - stream.Position);
        ok = false;
    }
    if (!ok) {
        Pendings_Free();
        Loaded.Clear();
        Team_Persist_Links_Clear();
        Swizzle_Reset();
        return false;
    }
    // SwizzleManagerClass::Reset 0x0069FB10 after the load: every pointer
    // fixed; then the lists of pointers filled and each object's load-time
    // fix-ups.
    Swizzle_Process();
    Pendings_Resolve();
    for (int i = 0; i < Loaded.Count(); i++)
        Loaded[i]->Persist_Loaded();
    Drop_Building_Anims();
    Team_Persist_Links_Clear();  // the member chain read by FootClass (Team.cpp)
    Persist_Log("Get_All: %d objects loaded", Loaded.Count());
    Loaded.Clear();
    Swizzle_Reset();
    return true;
}

// ---------------------------------------------------------------------------
// SavegameInformation 0x00659240 written (SavegameInformation::Write): the
// plain streams and the "\005SummaryInformation" property set the load
// list reads (Scenario.cpp ReadFromFile).

namespace {

struct Bytes {
    unsigned char *Data;
    unsigned Size, Max;
    Bytes(void) : Data(0), Size(0), Max(0) {}
    ~Bytes(void) { free(Data); }
    void Put(void const *p, unsigned n)
    {
        if (Size + n > Max) {
            unsigned m = Max ? Max * 2 : 256;
            while (m < Size + n)
                m *= 2;
            Data = (unsigned char *)realloc(Data, m);
            Max = m;
        }
        memcpy(Data + Size, p, n);
        Size += n;
    }
    void U32(unsigned v)
    {
        unsigned char b[4] = {(unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16), (unsigned char)(v >> 24)};
        Put(b, 4);
    }
    void U16(unsigned v)
    {
        unsigned char b[2] = {(unsigned char)v, (unsigned char)(v >> 8)};
        Put(b, 2);
    }
    void Set32(unsigned at, unsigned v)
    {
        Data[at] = (unsigned char)v;
        Data[at + 1] = (unsigned char)(v >> 8);
        Data[at + 2] = (unsigned char)(v >> 16);
        Data[at + 3] = (unsigned char)(v >> 24);
    }
    // UTF-16LE with the terminating zero.
    void WString(wchar_t const *s)
    {
        for (; s != 0 && *s != 0; s++)
            U16((unsigned)*s & 0xFFFF);
        U16(0);
    }
    void Pad4(void)
    {
        while (Size & 3)
            U16(0), Size -= (Size & 3) == 1 ? 1 : 0;
    }
};

unsigned Wide_Length(wchar_t const *s)
{
    unsigned n = 0;
    while (s != 0 && s[n] != 0)
        n++;
    return n;
}

// The property set (FMTID_SummaryInformation, byte order 0xFFFE, code page
// 1200), the properties in the order of the exe's saves.
void Summary_Property_Set(Bytes &out, SavegameInformation const &info, wchar_t const *app)
{
    static unsigned char const fmtid[16] = {0xE0, 0x85, 0x9F, 0xF2, 0xF9, 0x4F, 0x68, 0x10,
                                            0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9};
    out.U16(0xFFFE);
    out.U16(0);
    out.U32(0x00020206);  // the system version of the exe's saves
    unsigned char zero[16];
    memset(zero, 0, sizeof(zero));
    out.Put(zero, 16);
    out.U32(1);
    out.Put(fmtid, 16);
    out.U32(0x30);
    static wchar_t const empty[1] = {0};
    struct Prop {
        unsigned Id;
        unsigned Type;
        int Value;
        wchar_t const *Text;
        FILETIME const *Time;
    } props[] = {
        {1, 2, 1200, 0, 0},
        {0x66, 3, info.GameType, 0, 0},
        {0x64, 3, info.ScenarioNumber, 0, 0},
        {4, 0x1F, 0, empty, 0},
        {0xA, 0x40, 0, 0, &info.PlayTime},
        {0xC, 0x40, 0, 0, &info.StartTime},
        {9, 3, info.Version, 0, 0},
        {2, 0x1F, 0, info.Description, 0},
        {3, 0x1F, 0, info.PlayerHouse, 0},
        {0x10, 3, info.InternalVersion, 0, 0},
        {0xD, 0x40, 0, 0, &info.LastSaveTime},
        {0x12, 0x1F, 0, app, 0},
        {8, 0x1F, 0, empty, 0},
        {0x65, 3, info.CampaignIndex, 0, 0},
    };
    int const count = (int)(sizeof(props) / sizeof(props[0]));
    unsigned section = out.Size;
    out.U32(0);  // size, patched
    out.U32((unsigned)count);
    unsigned table = out.Size;
    for (int i = 0; i < count; i++) {
        out.U32(props[i].Id);
        out.U32(0);
    }
    for (int i = 0; i < count; i++) {
        out.Set32(table + 8 * i + 4, out.Size - section);
        out.U32(props[i].Type);
        switch (props[i].Type) {
        case 2:
            out.U16((unsigned)props[i].Value);
            out.U16(0);
            break;
        case 3:
            out.U32((unsigned)props[i].Value);
            break;
        case 0x40:
            out.U32(props[i].Time->dwLowDateTime);
            out.U32(props[i].Time->dwHighDateTime);
            break;
        default:
            out.U32(Wide_Length(props[i].Text) + 1);
            out.WString(props[i].Text);
            if (out.Size & 3)
                out.U16(0);
            break;
        }
    }
    out.Set32(section, out.Size - section);
}

void Copy_Wide(wchar_t *to, int max, wchar_t const *from)
{
    int i = 0;
    for (; from != 0 && from[i] != 0 && i < max - 1; i++)
        to[i] = from[i];
    to[i] = 0;
}

} // namespace

// game.exe 0x006554A0
bool Save_Game(char const *file, wchar_t const *description)
{
    RA2Log("SAVING GAME [%s]", file);
    SavegameInformation info;
    info.InternalVersion = SAVEGAME_VERSION;    // 0x006592D0(0x007F1B18)
    Copy_Wide(info.Description, 0x80, description);
    info.Version = 1;                           // 0x006592B0(1)
    if (PlayerPtr != 0 && PlayerPtr->Type != 0)  // PlayerPtr->Type +0x60, its UIName's text
        Copy_Wide(info.PlayerHouse, 0x40, PlayerPtr->Type->UINameText);
    info.CampaignIndex = Scen.ScenarioIndex;    // Scen +0x224C
    info.ScenarioNumber = Scen.MissionNumber;   // Scen +0x834
    strcpy(info.ExecutableName, "SUN.EXE");
    info.GameType = SessionType;                // 0x00A3D298
    SYSTEMTIME now;
    GetSystemTime(&now);
    SystemTimeToFileTime(&now, &info.StartTime);  // CoFileTimeNow, all three
    info.PlayTime = info.StartTime;
    info.LastSaveTime = info.StartTime;

    // The state is packed block by block as Put_All writes it (the
    // exe's CStreamClass over CONTENTS), never held whole.
    PersistStream state(false);
    state.Begin_Packed();
    Swizzle_Reset();
    bool ok = Put_All(state);
    Persist_Trace_Dump();  // RA2_PERSIST_TRACE (m9.4 test aid)
    if (!ok || state.Failed) {
        RA2LogAlways("SAVING GAME [%s] failed in Put_All", file);
        return false;
    }
    unsigned char *contents = 0;
    unsigned contents_size = 0;
    if (!state.Finish_Packed(&contents, &contents_size))
        return false;

    static wchar_t const app[] = {'S', 'U', 'N', '.', 'E', 'X', 'E', 0};
    static wchar_t const empty[1] = {0};
    Bytes summary, version, internal, gametype, campaign, number, desc, name, name2, house, exe, start, play,
        last;
    Summary_Property_Set(summary, info, app);
    version.U32((unsigned)info.Version);
    internal.U32((unsigned)info.InternalVersion);
    gametype.U32((unsigned)info.GameType);
    campaign.U32((unsigned)info.CampaignIndex);
    number.U32((unsigned)info.ScenarioNumber);
    desc.WString(info.Description);
    name.WString(empty);
    name2.WString(empty);
    house.WString(info.PlayerHouse);
    exe.WString(app);
    start.U32(info.StartTime.dwLowDateTime);
    start.U32(info.StartTime.dwHighDateTime);
    play.U32(info.PlayTime.dwLowDateTime);
    play.U32(info.PlayTime.dwHighDateTime);
    last.U32(info.LastSaveTime.dwLowDateTime);
    last.U32(info.LastSaveTime.dwHighDateTime);
    char const *names[] = {"Version", "Internal Version", "GameType", "Campaign", "Scenario Number",
                           "Scenario Description", "Player Name", "Player Name2", "Player House",
                           "Executable Name", "Start Time", "Play Time", "Last Save Time",
                           "\005SummaryInformation", "CONTENTS"};
    Bytes *parts[] = {&version, &internal, &gametype, &campaign, &number, &desc, &name, &name2, &house,
                      &exe, &start, &play, &last, &summary};
    unsigned char const *datas[15];
    DWORD sizes[15];
    for (int i = 0; i < 14; i++) {
        datas[i] = parts[i]->Data;
        sizes[i] = parts[i]->Size;
    }
    datas[14] = contents;
    sizes[14] = contents_size;
    ok = RA2StgWriteFile(file, 15, names, datas, sizes) != FALSE;
    free(contents);
    RA2Log("SAVING GAME [%s] %s (%u bytes of state)", file, ok ? "Complete" : "FAILED", state.Size);
    return ok;
}

// game.exe 0x00656890
bool Load_Game(char const *file)
{
    RA2Log("LOADING GAME [%s]", file);
    SavegameInformation info;
    if (!info.ReadFromFile(file)) {
        RA2LogAlways("Load_Game: %s is no save game", file);
        return false;
    }
    if (info.InternalVersion != SAVEGAME_VERSION) {
        RA2LogAlways("Load_Game: %s has version 0x%X, not 0x%X", file, info.InternalVersion, SAVEGAME_VERSION);
        return false;
    }
    unsigned char *contents = 0;
    DWORD contents_size = 0;
    if (!RA2StgReadStream(file, "CONTENTS", &contents, &contents_size)) {
        RA2LogAlways("Load_Game: %s has no CONTENTS", file);
        return false;
    }
    // Unpacked one 64 KB block at a time while Get_All reads (the Mac's
    // heap has no room for a whole 5..11 MB state); `contents` stays
    // until the stream is done.
    PersistStream state(true);
    bool ok = state.Open_Packed(contents, contents_size);
    unsigned char b[4] = {0, 0, 0, 0};
    // The scenario the save was made in: Scen +0x83C of the image.
    char name[0x105];
    memset(name, 0, sizeof(name));
    if (!ok || state.Size < SCENARIO_IMAGE || !state.Peek(Scenario_Image_Offset(0x83C), name, 0x104) ||
        !state.Peek(Scenario_Image_Offset(0x224C), b, 4)) {
        RA2LogAlways("Load_Game: %s: CONTENTS does not unpack", file);
        free(contents);
        return false;
    }
    name[0x104] = 0;
    int index = (int)(b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned)b[3] << 24));
    Persist_Log("Load_Game: %s, scenario %s, game type %d, %u bytes of state", file, name, info.GameType,
                state.Size);

    // 0x00656925: Session.Type from the save. The port then loads the
    // scenario as Start_Scenario does (without the movies and the theme;
    // the save's random state replaces the generator's below).
    SessionType = info.GameType;
    if (SessionType == 5 && SessionPlayerCount == 0)
        Session_Read_MultiPlayer_Settings();
    Scen.ScenarioIndex = index;
    strncpy(Scen.FileName, name, sizeof(Scen.FileName) - 1);
    Scen.FileName[sizeof(Scen.FileName) - 1] = 0;
    // A load from a running game: the factories' objects in production
    // go first (Read_Scenario_Data deletes the units before the buildings,
    // whose AI factories still point at them).
    for (int i = 0; i < Factories.Count(); i++)
        if (Factories[i]->Object != 0)
            Factories[i]->Abandon();
    // The objects combat queued for deletion after this frame's flush
    // (Combat_Remove: off the map, still in their vectors) go now, as at
    // the end of a frame. Objects the clear below deletes leave the queue
    // themselves (~ObjectClass, Combat_Unqueue): the units' spawn
    // managers queue their nodes while the vector loops delete them.
    Combat_Flush_Deletes();
    if (!Read_Scenario(name)) {
        RA2LogAlways("Load_Game: the scenario %s does not load", name);
        free(contents);
        return false;
    }
    // Port: the re-read (Init_Side_Art -> Init_For_House) replaced the side
    // art the gadgets held (radar, command bar and sidebar buttons: shapes
    // in the side's MIX, the command bar's shapes); the screen set-up of
    // Run_Game (Conquer.cpp) wires them again. Get_All then restores the
    // sidebar strips over the cleared ones.
    Map.Init_IO();
    Map.Activate(1);
    Map.Reposition_Buttons();
    Remove_Dynamic_Objects();
    Swizzle_Reset();
    ok = Get_All(state);
    free(contents);
    if (!ok) {
        RA2LogAlways("LOADING GAME [%s] FAILED", file);
        return false;
    }
    // The exe's steps after Get_All: 0x0065D2C0 (partial: the map's zones
    // here), the tab and sidebar redraw (TabClass vf8/vf36, Sidebar vf22),
    // the Tiberium heaps 0x006E9FE0 / 0x006E9520, the radar 0x00634030
    // (not ported), 0x00A40D04 (the in-game sidebar blit, not ported),
    // GameActive 0x00A40380, 0x006F30F0 (TextLabel, not ported).
    Map_Init_Zones();
    // The tab and sidebar redraw (TabClass vf8 / vf36, Sidebar vf22):
    // the command bar and the side art are drawn again everywhere (on the
    // Mac the scenario re-read left the command bar empty).
    Map.IsToRedrawBar = true;
    Map.IsToRedraw = true;
    Map.IsToFullRedraw = true;
    Map.Flag_To_Redraw(true);
    // The AI's base edge cells (House +0x5610) come from the save
    // (BaseClass load 0x0042C6A0, vector at Base +0x20).
    TiberiumClass::Init_Growth();
    TiberiumClass::Init_Spread();
    GameActive = true;
    RA2Log("unported: 0x0065D2C0's rest, the tab/sidebar/radar refresh, 0x00A40D04, 0x006F30F0 after a load");
    RA2Log("LOADING GAME [%s] Complete", file);
    return true;
}

// ---------------------------------------------------------------------------
// Port only (tests).

bool Saveload_Autotest_Frame(int frame)
{
    static int save_at = -2;
    static int load_at = -2;
    if (save_at == -2) {
        char const *s = RA2GetEnv("RA2_SAVE_AT_FRAME");
        char const *l = RA2GetEnv("RA2_LOAD_AT_FRAME");
        save_at = s != 0 ? atoi(s) : -1;
        load_at = l != 0 ? atoi(l) : -1;
    }
    if (frame == save_at) {
        char const *file = RA2GetEnv("RA2_SAVE_FILE");
        if (file == 0)
            file = "RA2TEST.SAV";
        static wchar_t const text[] = {'A', 'u', 't', 'o', 't', 'e', 's', 't', 0};
        save_at = -1;  // once (a load may bring the frame back)
        bool ok = Save_Game(file, text);
        RA2LogAlways("Saveload: save to %s at frame %d %s", file, frame, ok ? "done" : "FAILED");
    }
    if (frame == load_at) {
        char const *file = RA2GetEnv("RA2_LOAD_FILE");
        if (file == 0)
            file = "RA2TEST.SAV";
        load_at = -1;  // once (the save's frame may lie before it)
        bool ok = Load_Game(file);
        RA2LogAlways("Saveload: load of %s at frame %d %s", file, frame, ok ? "done" : "FAILED");
        // A failed load leaves the game state undefined (Saveload.h): the
        // test game ends here.
        if (!ok)
            return false;
        // RA2_RESAVE_FILE=<file>: saved again at once, before any frame
        // runs (agent J's check: the loaded objects written back compare
        // with the save's, tools/save_compare.py).
        char const *resave = RA2GetEnv("RA2_RESAVE_FILE");
        if (resave != 0) {
            static wchar_t const text[] = {'R', 'e', 's', 'a', 'v', 'e', 0};
            ok = Save_Game(resave, text);
            RA2LogAlways("Saveload: resave to %s at frame %d %s", resave, Frame, ok ? "done" : "FAILED");
        }
    }
    return true;
}
