// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 7 (m7.2) test aid, port only: the techno family's save/load
// (Object .. Unit/Infantry/Building/Aircraft and the locomotors).
//
// RA2_PERSIST_TECHNO=<frame>: at that frame every unit, infantry, building
// and aircraft is saved (Persist_Save_Object), loaded into a fresh
// NoInit object (Persist_Load_Object) and saved again; the two records
// must be the same bytes (apart from the object's and its locomotor's
// own swizzle IDs) and the load must consume the record exactly. The
// pointers of the copy are left unswizzled (they hold the original's
// addresses), so the second save writes the same IDs.
//
// RA2_PERSIST_SAV=<file.sav>[;<file.sav>...]: at the same frame (or at
// the first frame without RA2_PERSIST_TECHNO) the techno objects of
// Windows saves are loaded from their CONTENTS stream (found by their
// CLSIDs, as tools/save_walk.py does): each load must end exactly where
// the next record (or the next list's count) begins, and every byte the
// port writes back must equal the Windows byte (fields the port maps;
// unmapped ones are written as zero).
//
// Results: "Persist test: ..." lines in RA2PPC-Debug.log.

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "Aircraft.h"
#include "Building.h"
#include "Infantry.h"
#include "Locomotion.h"
#include "Persist.h"
#include "Saveload.h"
#include "Unit.h"
#include "ra2_platform.h"

void Persist_Techno_Test_Frame(void);

namespace {

void Clear_Type(TechnoClass *t)
{
    if (t->What_Am_I() == RTTI_UNIT)
        static_cast<UnitClass *>(t)->Type = 0;
    if (t->What_Am_I() == RTTI_INFANTRY)
        static_cast<InfantryClass *>(t)->Type = 0;
    if (t->What_Am_I() == RTTI_AIRCRAFT)
        static_cast<AircraftClass *>(t)->Type = 0;
    if (t->What_Am_I() == RTTI_BUILDING)
        static_cast<BuildingClass *>(t)->Type = 0;
}

// The copy must not take anything with it when it is deleted: its
// pointers are the original's (or Windows addresses).
void Neutralize(TechnoClass *t)
{
    t->IsSelected = false;
    t->IsDown = false;
    t->InLayer = LAYER_NONE;
    t->AttachedTag = 0;
    t->SpawnManager = 0;
    t->CaptureManager = 0;  // Phase 7 (mind control): the original's
    t->MindControlledBy = 0;
    t->House = 0;
    t->Next = 0;
    if (t->What_Am_I() == RTTI_BUILDING)
        static_cast<BuildingClass *>(t)->IsBaseMarked = false;
    Clear_Type(t);
}

FootClass *As_Foot(AbstractClass *a)
{
    RTTIType r = a->What_Am_I();
    return r == RTTI_UNIT || r == RTTI_INFANTRY || r == RTTI_AIRCRAFT ? static_cast<FootClass *>(a) : 0;
}

unsigned Get32(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

// Two records are the same when they differ only in 4-byte words where
// `a` holds one of the IDs `ida` and `b` the matching one of `idb`.
int Compare_Records(unsigned char const *a, unsigned char const *b, unsigned size, unsigned const *ida,
                    unsigned const *idb, int ids, unsigned *first)
{
    int bad = 0;
    for (unsigned i = 0; i < size; i++) {
        if (a[i] == b[i])
            continue;
        bool ok = false;
        for (unsigned w = i >= 3 ? i - 3 : 0; w <= i && !ok; w++) {
            if (w + 4 > size)
                continue;
            for (int k = 0; k < ids; k++)
                if (Get32(a + w) == ida[k] && Get32(b + w) == idb[k])
                    ok = true;
        }
        if (!ok) {
            if (bad == 0)
                *first = i;
            bad++;
        }
    }
    return bad;
}

template<class L>
void Round_Trip_List(char const *name, L &list, int &objects, int &failures)
{
    for (int i = 0; i < list.Count(); i++) {
        TechnoClass *original = list[i];
        objects++;
        PersistStream a(false);
        if (!Persist_Save_Object(a, original)) {
            RA2Log("Persist test: %s %d: save failed", name, i);
            failures++;
            continue;
        }
        PersistStream l(true);
        l.Data = (unsigned char *)malloc(a.Size);
        memcpy(l.Data, a.Data, a.Size);
        l.Size = a.Size;
        AbstractClass *loaded = Persist_Load_Object(l);
        TechnoClass *copy = static_cast<TechnoClass *>(loaded);
        if (copy == 0 || l.Position != l.Size) {
            RA2Log("Persist test: %s %d (%s): load failed or consumed %u of %u", name, i,
                   original->Name(), l.Position, l.Size);
            failures++;
            Swizzle_Reset();
            continue;
        }
        PersistStream b(false);
        Persist_Save_Object(b, copy);
        unsigned ida[2] = {Swizzle_Id(original), 0};
        unsigned idb[2] = {Swizzle_Id(copy), 0};
        FootClass *fo = As_Foot(original);
        FootClass *fc = As_Foot(copy);
        if (fo != 0 && fc != 0) {
            ida[1] = Swizzle_Id(fo->Locomotor);
            idb[1] = Swizzle_Id(fc->Locomotor);
        }
        unsigned first = 0;
        int bad = b.Size != a.Size ? -1 : Compare_Records(a.Data, b.Data, a.Size, ida, idb, 2, &first);
        // A few members by name as well (the byte compare covers the rest).
        bool members = copy->Strength == original->Strength && copy->Coord.X == original->Coord.X &&
                       copy->Coord.Y == original->Coord.Y && copy->Coord.Z == original->Coord.Z &&
                       copy->Mission == original->Mission && copy->House == original->House &&
                       copy->UniqueID == original->UniqueID && copy->TarCom == original->TarCom &&
                       copy->PrimaryFacing.Current() == original->PrimaryFacing.Current() &&
                       copy->Veterancy == original->Veterancy;
        if (fo != 0 && fc != 0)
            members = members && fc->NavCom == fo->NavCom && fc->NavQueue.Count() == fo->NavQueue.Count() &&
                      (fc->Locomotor == 0) == (fo->Locomotor == 0) &&
                      (fo->Locomotor == 0 || fc->Locomotor->Kind() == fo->Locomotor->Kind());
        if (bad != 0 || !members) {
            failures++;
            if (failures <= 20)
                RA2Log("Persist test: %s %d (%s): %d differing bytes (first at %u of %u/%u), members %s",
                       name, i, original->Name(), bad, first, a.Size, b.Size, members ? "same" : "differ");
        }
        Swizzle_Reset();  // the copy's fix-up requests point into it
        Neutralize(copy);
        delete copy;
    }
}

void Round_Trip(void)
{
    int objects = 0;
    int failures = 0;
    Swizzle_Reset();
    Round_Trip_List("Unit", Units, objects, failures);
    Round_Trip_List("Infantry", Infantry, objects, failures);
    Round_Trip_List("Building", Buildings, objects, failures);
    Round_Trip_List("Aircraft", Aircraft, objects, failures);
    RA2LogAlways("Persist test: round trip at frame %d: %d objects (%d units, %d infantry, %d "
                 "buildings, %d aircraft), %d failures",
                 Frame, objects, Units.Count(), Infantry.Count(), Buildings.Count(), Aircraft.Count(),
                 failures);
    if (failures != 0)
        RA2LogAlways("Persist test: FAILED (round trip)");
}

// ---- Windows saves ----

struct Hit {
    unsigned Offset;
    RTTIType RTTI;
};

void Windows_Save(char const *path)
{
    unsigned char *contents = 0;
    DWORD size = 0;
    if (!RA2StgReadStream(path, "CONTENTS", &contents, &size)) {
        RA2LogAlways("Persist test: FAILED (%s: no CONTENTS)", path);
        return;
    }
    PersistStream state(true);
    bool unpacked = Saveload_Unpack_Contents(contents, size, state);
    free(contents);
    if (!unpacked) {
        RA2LogAlways("Persist test: FAILED (%s: CONTENTS does not unpack)", path);
        return;
    }
    RTTIType const kinds[4] = {RTTI_UNIT, RTTI_INFANTRY, RTTI_BUILDING, RTTI_AIRCRAFT};
    PersistClassEntry const *entries[4];
    for (int k = 0; k < 4; k++)
        entries[k] = Persist_Class_By_RTTI(kinds[k]);
    // The records: every CLSID of the four classes outside an image.
    TypeList<Hit> hits;
    for (unsigned pos = 0; pos + 16 <= state.Size; pos++) {
        for (int k = 0; k < 4; k++) {
            if (memcmp(state.Data + pos, entries[k]->CLSID.Bytes, 16) == 0) {
                Hit h;
                h.Offset = pos;
                h.RTTI = kinds[k];
                hits.Add(h);
                pos += 20 + (unsigned)entries[k]->Size - 1;
                break;
            }
        }
    }
    int counts[4] = {0, 0, 0, 0};
    int failures = 0;
    int byte_failures = 0;
    for (int i = 0; i < hits.Count(); i++) {
        int k = 0;
        while (kinds[k] != hits[i].RTTI)
            k++;
        counts[k]++;
        Swizzle_Reset();
        state.Position = hits[i].Offset;
        state.Failed = false;
        AbstractClass *loaded = Persist_Load_Object(state);
        TechnoClass *copy = static_cast<TechnoClass *>(loaded);
        if (copy == 0) {
            failures++;
            RA2Log("Persist test: %s: %s at %u does not load", path, entries[k]->Name, hits[i].Offset);
            continue;
        }
        unsigned end = state.Position;
        // The record ends where the next one of the same list starts, or
        // where the list ends: a u32 count and then a known CLSID.
        bool exact;
        if (i + 1 < hits.Count() && hits[i + 1].RTTI == hits[i].RTTI) {
            exact = end == hits[i + 1].Offset;
        } else {
            PersistCLSID next;
            exact = end + 20 <= state.Size;
            if (exact) {
                memcpy(next.Bytes, state.Data + end + 4, 16);
                exact = Persist_Class_By_CLSID(next) != 0;
            }
        }
        if (!exact) {
            failures++;
            if (failures <= 20)
                RA2Log("Persist test: %s: %s at %u: the record ends at %u, not at the next one", path,
                       entries[k]->Name, hits[i].Offset, end);
        }
        // What the port writes back equals the Windows bytes.
        // Type 0 (its pointer holds a Windows address; Unit::Persist reads
        // the type when saving); written as 0, which the compare skips.
        Clear_Type(copy);
        PersistStream b(false);
        Persist_Save_Object(b, copy);
        Neutralize(copy);
        unsigned char const *w = state.Data + hits[i].Offset;
        unsigned n = 20 + (unsigned)entries[k]->Size;
        // Fields the neutralising cleared, and the ID itself, are skipped.
        int differ = 0;
        unsigned first = 0;
        for (unsigned j = 20; j < n && j < b.Size; j++) {
            if (b.Data[j] == 0 || b.Data[j] == w[j])
                continue;
            if (differ == 0)
                first = j - 20;
            differ++;
        }
        if (differ != 0) {
            byte_failures++;
            if (byte_failures <= 20)
                RA2Log("Persist test: %s: %s at %u: %d written bytes differ from Windows (first at "
                       "image +0x%X: port 0x%02X, Windows 0x%02X)",
                       path, entries[k]->Name, hits[i].Offset, differ, first, b.Data[first + 20],
                       w[first + 20]);
        }
        Swizzle_Reset();
        delete copy;
    }
    RA2LogAlways("Persist test: %s: %d units, %d infantry, %d buildings, %d aircraft; %d record "
                 "failures, %d objects with differing bytes",
                 path, counts[0], counts[1], counts[2], counts[3], failures, byte_failures);
    if (failures != 0 || byte_failures != 0)
        RA2LogAlways("Persist test: FAILED (%s)", path);
}

} // namespace

// Called once per frame from the game loop (Conquer.cpp).
void Persist_Techno_Test_Frame(void)
{
    static bool done = false;
    if (done)
        return;
    char const *frame = RA2GetEnv("RA2_PERSIST_TECHNO");
    char const *savs = RA2GetEnv("RA2_PERSIST_SAV");
    bool round_trip = frame != 0 && *frame != 0;
    bool windows = savs != 0 && *savs != 0;
    if (!round_trip && !windows) {
        done = true;
        return;
    }
    if (round_trip && Frame < atoi(frame))
        return;
    done = true;
    if (round_trip)
        Round_Trip();
    if (windows) {
        char list[1024];
        strncpy(list, savs, sizeof(list) - 1);
        list[sizeof(list) - 1] = 0;
        for (char *p = strtok(list, ";"); p != 0; p = strtok(0, ";"))
            Windows_Save(p);
    }
    RA2LogAlways("Persist test: done");
}
