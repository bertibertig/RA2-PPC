// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Port-only test harness of Phase 7 (agent D's area: the types, the cells,
// the Tactical, the tiberiums). Off unless an environment variable is set;
// runs once at "Game loop started" (Conquer.cpp).
//
//   RA2_PERSIST_TEST=1            round trip in the running game: every type,
//                                 cell, the Tactical and the tiberiums saved
//                                 into a PersistStream, the cells' and the
//                                 Tactical's run-time fields scrambled, the
//                                 stream loaded back (matched objects), the
//                                 fields compared; the stream must be consumed
//                                 exactly.
//   RA2_PERSIST_STATE=FILE        a Windows save's decompressed state
//                                 (tools/save_lzo.py): each list of these
//                                 classes found by its first CLSID, its count
//                                 read, the objects loaded into the port's;
//                                 logs where each list ends. Leaves the game
//                                 state unusable (pointers to unloaded
//                                 objects become 0): quit afterwards.
//
// Results go to RA2PPC-Debug.log ("PersistTest: ...").

#include "PersistTest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "Cell.h"
#include "Map.h"
#include "Mouse.h"
#include "Persist.h"
#include "Tactical.h"
#include "Tiberium.h"
#include "Type.h"
#include "ra2_platform.h"

namespace {

// The run-time fields CellClass::Persist loads.
struct CellSnap {
    CellClass *Cell;
    void *Tag;
    int Overlay, Smudge, InfOwner, AltInfOwner, LandType;
    unsigned BaseOwners, Occupation, AltOccupation, Sight, Flags;
    void *Jumpjet, *Occupier, *AltOccupier;
    unsigned char OverlayData, SmudgeData, TerrainAround;
    signed char Shroud, Fog;
};

void Snap(CellSnap &s, CellClass *c)
{
    s.Cell = c;
    s.Tag = c->CellTag;
    s.Overlay = c->OverlayTypeIndex;
    s.Smudge = c->SmudgeTypeIndex;
    s.InfOwner = c->InfantryOwner;
    s.AltInfOwner = c->AltInfantryOwner;
    s.LandType = c->LandType;
    s.BaseOwners = c->BaseOwners;
    s.Occupation = c->OccupationFlags;
    s.AltOccupation = c->AltOccupationFlags;
    s.Sight = c->SightFlags;
    s.Flags = c->Flags;
    s.Jumpjet = c->Jumpjet;
    s.Occupier = c->OccupierPtr;
    s.AltOccupier = c->AltOccupierPtr;
    s.OverlayData = c->OverlayData;
    s.SmudgeData = c->SmudgeData;
    s.TerrainAround = c->TerrainAround;
    s.Shroud = c->ShroudMask;
    s.Fog = c->FogMask;
}

void Scramble(CellClass *c)
{
    c->CellTag = 0;
    c->OverlayTypeIndex = 77;
    c->SmudgeTypeIndex = 5;
    c->InfantryOwner = c->AltInfantryOwner = 3;
    c->LandType = 9;
    c->BaseOwners = 0x55;
    c->OccupationFlags = c->AltOccupationFlags = 0x1F;
    c->SightFlags = 0x10;
    c->Flags = 0x12345;
    c->Jumpjet = 0;
    c->OccupierPtr = c->AltOccupierPtr = 0;
    c->OverlayData = 9;
    c->SmudgeData = 9;
    c->TerrainAround = 9;
    c->ShroudMask = c->FogMask = 3;
}

bool Same(CellSnap const &a, CellSnap const &b)
{
    return a.Tag == b.Tag && a.Overlay == b.Overlay && a.Smudge == b.Smudge && a.InfOwner == b.InfOwner
        && a.AltInfOwner == b.AltInfOwner && a.LandType == b.LandType && a.BaseOwners == b.BaseOwners
        && a.Occupation == b.Occupation && a.AltOccupation == b.AltOccupation && a.Sight == b.Sight
        && a.Flags == b.Flags && a.Jumpjet == b.Jumpjet && a.Occupier == b.Occupier
        && a.AltOccupier == b.AltOccupier && a.OverlayData == b.OverlayData && a.SmudgeData == b.SmudgeData
        && a.TerrainAround == b.TerrainAround && a.Shroud == b.Shroud && a.Fog == b.Fog;
}

// Identity announcements for the pointers a snapshot holds (objects that
// are not part of this test's stream).
void Announce(void *p)
{
    if (p != 0)
        Swizzle_Here_I_Am(Swizzle_Id(p), p);
}

int Cell_Count(void)
{
    int n = 0;
    for (int y = 0; y < 512; y++)
        for (int x = 0; x < 512; x++)
            if (Map.Cell_Ptr(x, y) != 0)
                n++;
    return n;
}

template<class T>
bool Save_Types(PersistStream &stream, TypeList<T *> &list)
{
    return Persist_Save_List<T>(stream, list);
}

// Loads a list written by Save_Types: every record must come back as the
// same type.
template<class T>
int Load_Types(PersistStream &stream, TypeList<T *> &list, char const *name)
{
    int count = 0;
    stream.I32(count);
    int bad = 0;
    for (int i = 0; i < count; i++) {
        AbstractClass *object = Persist_Load_Object(stream);
        if (object != (i < list.Count() ? list[i] : 0))
            bad++;
    }
    if (bad != 0 || count != list.Count())
        RA2LogAlways("PersistTest: %s: %d of %d not matched to themselves", name, bad, count);
    return bad;
}

#define TYPE_LISTS(X) \
    X(AnimTypeClass) X(UnitTypeClass) X(InfantryTypeClass) X(BuildingTypeClass) X(AircraftTypeClass) \
    X(VoxelAnimTypeClass) X(WarheadTypeClass) X(WeaponTypeClass) X(ParticleTypeClass) \
    X(ParticleSystemTypeClass) X(BulletTypeClass) X(SmudgeTypeClass) X(OverlayTypeClass) \
    X(TiberiumClass) X(SuperWeaponTypeClass) X(TerrainTypeClass)

void Round_Trip(void)
{
    PersistStream out(false);
    Swizzle_Reset();
#define SAVE_TYPES(T) Save_Types(out, T::Array);
    TYPE_LISTS(SAVE_TYPES)
#undef SAVE_TYPES
    int cells = Cell_Count();
    CellSnap *snaps = (CellSnap *)malloc(sizeof(CellSnap) * (size_t)(cells > 0 ? cells : 1));
    if (snaps == 0)
        return;
    int n = 0;
    out.I32(cells);
    for (int y = 0; y < 512; y++)
        for (int x = 0; x < 512; x++) {
            CellClass *c = Map.Cell_Ptr(x, y);
            if (c == 0)
                continue;
            Snap(snaps[n++], c);
            Persist_Save_Object(out, c);
        }
    Point2D center = TacticalMap->Center, tacpos = TacticalMap->TacPos;
    Persist_Save_Object(out, TacticalMap);
    int timers[8][2];
    for (int i = 0; i < TiberiumClass::Array.Count() && i < 4; i++) {
        timers[2 * i][0] = TiberiumClass::Array[i]->SpreadTimer.StartFrame;
        timers[2 * i][1] = TiberiumClass::Array[i]->SpreadTimer.TimeLeft;
        timers[2 * i + 1][0] = TiberiumClass::Array[i]->GrowthTimer.StartFrame;
        timers[2 * i + 1][1] = TiberiumClass::Array[i]->GrowthTimer.TimeLeft;
    }
    if (out.Failed) {
        RA2LogAlways("PersistTest: save failed");
        free(snaps);
        return;
    }
    RA2LogAlways("PersistTest: saved %u bytes (%d cells)", out.Size, cells);

    for (int i = 0; i < n; i++)
        Scramble(snaps[i].Cell);
    TacticalMap->Center.X += 300;
    for (int i = 0; i < TiberiumClass::Array.Count(); i++)
        TiberiumClass::Array[i]->GrowthTimer.Set(12345);

    PersistStream in(true);
    in.Write(out.Data, out.Size);
    in.Loading = true;
    in.Position = 0;
    Swizzle_Reset();
    int bad = 0;
#define LOAD_TYPES(T) bad += Load_Types(in, T::Array, #T);
    TYPE_LISTS(LOAD_TYPES)
#undef LOAD_TYPES
    int count = 0;
    in.I32(count);
    int cellbad = 0;
    for (int i = 0; i < count; i++)
        if (Persist_Load_Object(in) != (i < n ? snaps[i].Cell : 0))
            cellbad++;
    Persist_Load_Into(in, TacticalMap);
    for (int i = 0; i < n; i++) {
        Announce(snaps[i].Tag);
        Announce(snaps[i].Jumpjet);
        Announce(snaps[i].Occupier);
        Announce(snaps[i].AltOccupier);
    }
    int missing = Swizzle_Process();
    TacticalMap->Persist_Loaded();
    int differ = 0;
    for (int i = 0; i < n; i++) {
        CellSnap now;
        Snap(now, snaps[i].Cell);
        if (!Same(now, snaps[i])) {
            // 0x00478E8F: the overlays 0xB3 and 0xF2 do not survive a load.
            CellSnap expect = snaps[i];
            if (expect.Overlay == 0xB3 || expect.Overlay == 0xF2) {
                expect.Overlay = -1;
                expect.OverlayData = 0;
            }
            if (Same(now, expect))
                continue;
            if (differ < 5)
                RA2LogAlways("PersistTest: cell (%d,%d) differs after the round trip (overlay %d/%d -> %d/%d)",
                             snaps[i].Cell->MapCoords.X, snaps[i].Cell->MapCoords.Y, snaps[i].Overlay,
                             snaps[i].OverlayData, now.Overlay, now.OverlayData);
            differ++;
        }
    }
    int timerbad = 0;
    for (int i = 0; i < TiberiumClass::Array.Count() && i < 4; i++) {
        if (TiberiumClass::Array[i]->SpreadTimer.StartFrame != timers[2 * i][0]
            || TiberiumClass::Array[i]->SpreadTimer.TimeLeft != timers[2 * i][1]
            || TiberiumClass::Array[i]->GrowthTimer.StartFrame != timers[2 * i + 1][0]
            || TiberiumClass::Array[i]->GrowthTimer.TimeLeft != timers[2 * i + 1][1])
            timerbad++;
    }
    RA2LogAlways("PersistTest: round trip: read %u of %u bytes, failed %d, types not matched %d, cells not matched "
                 "%d, cells differing %d, unresolved pointers %d, tiberium timers differing %d, tactical centre "
                 "(%d,%d) -> (%d,%d), TacPos (%d,%d) -> (%d,%d)",
                 in.Position, in.Size, (int)in.Failed, bad, cellbad, differ, missing, timerbad, center.X, center.Y,
                 TacticalMap->Center.X, TacticalMap->Center.Y, tacpos.X, tacpos.Y, TacticalMap->TacPos.X,
                 TacticalMap->TacPos.Y);
    free(snaps);
}

// The offset of the first record of `rtti`'s class in `state`, or -1.
long Find_Class(PersistStream const &state, RTTIType rtti)
{
    PersistClassEntry const *entry = Persist_Class_By_RTTI(rtti);
    if (entry == 0)
        return -1;
    for (unsigned at = 4; at + 16 <= state.Size; at++)
        if (memcmp(state.Data + at, entry->CLSID.Bytes, 16) == 0)
            return (long)at;
    return -1;
}

void Load_List(PersistStream &state, RTTIType rtti, char const *name, bool counted)
{
    long at = Find_Class(state, rtti);
    if (at < 0) {
        RA2LogAlways("PersistTest: state: no %s", name);
        return;
    }
    int count = 1;
    if (counted) {
        state.Position = (unsigned)at - 4;
        state.I32(count);
    } else {
        state.Position = (unsigned)at;
    }
    state.Failed = false;
    int matched = 0, loaded = 0;
    for (int i = 0; i < count && !state.Failed; i++) {
        AbstractClass *object = rtti == RTTI_TACTICALMAP && TacticalMap != 0
            ? (Persist_Load_Into(state, TacticalMap) ? TacticalMap : 0)
            : Persist_Load_Object(state);
        if (!state.Failed)
            loaded++;
        if (object != 0)
            matched++;
    }
    unsigned next = 0;
    if (state.Position + 4 <= state.Size)
        next = state.Data[state.Position] | (state.Data[state.Position + 1] << 8)
            | (state.Data[state.Position + 2] << 16) | ((unsigned)state.Data[state.Position + 3] << 24);
    RA2LogAlways("PersistTest: state: %s at 0x%lX: %d of %d read (%d matched to port objects), end 0x%X, next u32 "
                 "0x%X%s",
                 name, at, loaded, count, matched, state.Position, next, state.Failed ? " FAILED" : "");
}

void Load_State(char const *path)
{
    FILE *file = fopen(path, "rb");
    if (file == 0) {
        RA2LogAlways("PersistTest: cannot open %s", path);
        return;
    }
    PersistStream state(false);
    unsigned char buffer[0x10000];
    size_t got;
    while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
        state.Write(buffer, (unsigned)got);
    fclose(file);
    state.Loading = true;
    state.Position = 0;
    Swizzle_Reset();
    Load_List(state, RTTI_ANIMTYPE, "AnimTypeClass", true);
    Load_List(state, RTTI_CELL, "CellClass", true);
    Load_List(state, RTTI_TACTICALMAP, "Tactical", false);
    Load_List(state, RTTI_UNITTYPE, "UnitTypeClass", true);
    Load_List(state, RTTI_INFANTRYTYPE, "InfantryTypeClass", true);
    Load_List(state, RTTI_BUILDINGTYPE, "BuildingTypeClass", true);
    Load_List(state, RTTI_AIRCRAFTTYPE, "AircraftTypeClass", true);
    Load_List(state, RTTI_VOXELANIMTYPE, "VoxelAnimTypeClass", true);
    Load_List(state, RTTI_WARHEADTYPE, "WarheadTypeClass", true);
    Load_List(state, RTTI_WEAPONTYPE, "WeaponTypeClass", true);
    Load_List(state, RTTI_PARTICLETYPE, "ParticleTypeClass", true);
    Load_List(state, RTTI_PARTICLESYSTEMTYPE, "ParticleSystemTypeClass", true);
    Load_List(state, RTTI_BULLETTYPE, "BulletTypeClass", true);
    Load_List(state, RTTI_SMUDGETYPE, "SmudgeTypeClass", true);
    Load_List(state, RTTI_OVERLAYTYPE, "OverlayTypeClass", true);
    Load_List(state, RTTI_TIBERIUM, "TiberiumClass", true);
    Load_List(state, RTTI_SUPERWEAPONTYPE, "SuperWeaponTypeClass", true);
    Load_List(state, RTTI_TERRAINTYPE, "TerrainTypeClass", true);
    Load_List(state, RTTI_SPAWNMANAGER, "SpawnManagerClass", true);
    int missing = Swizzle_Process();
    TacticalMap->Persist_Loaded();
    int overlays = 0, smudges = 0, tags = 0, revealed = 0;
    for (int y = 0; y < 512; y++)
        for (int x = 0; x < 512; x++) {
            CellClass *c = Map.Cell_Ptr(x, y);
            if (c == 0)
                continue;
            overlays += c->OverlayTypeIndex != -1;
            smudges += c->SmudgeTypeIndex != -1;
            tags += c->CellTag != 0;
            revealed += (c->SightFlags & 0x18) != 0;
        }
    RA2LogAlways("PersistTest: state: unresolved pointers %d (objects of other classes); port cells with overlay "
                 "%d, smudge %d, tag %d, revealed %d; Tactical centre (%d,%d)",
                 missing, overlays, smudges, tags, revealed, TacticalMap->Center.X, TacticalMap->Center.Y);
}

} // namespace

void Persist_Test_Setup(void)
{
    char const *test = RA2GetEnv("RA2_PERSIST_TEST");
    if (test != 0 && *test != 0 && *test != '0' && TacticalMap != 0)
        Round_Trip();
    char const *state = RA2GetEnv("RA2_PERSIST_STATE");
    if (state != 0 && *state != 0 && TacticalMap != 0)
        Load_State(state);
}
