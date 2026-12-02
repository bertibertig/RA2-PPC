// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 7 m7.2, port only (a test aid, no original counterpart): a round
// trip of the houses and the scenario logic in a running game.
// RA2_PERSIST_LOGIC=N (host autotest env) at game frame N:
//  1. save every object of the lists below (Persist_Save_List, the
//     exe's record format) into stream A;
//  2. load stream A back into the same objects (Persist_Load_Into), the
//     pointers swizzled against the live objects, Persist_Loaded;
//  3. save again into stream B and compare A and B byte by byte.
// The game then plays on with the loaded state (compare its CRC log with
// a run without the test: RA2_CRC_LOG). Logs "Persist test: ...".

#include "PersistVector.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AITriggerType.h"
#include "Factory.h"
#include "Foot.h"
#include "Hdata.h"
#include "House.h"
#include "Layer.h"
#include "Logic.h"
#include "Mouse.h"
#include "Script.h"
#include "Side.h"
#include "Super.h"
#include "TAction.h"
#include "TEvent.h"
#include "Tag.h"
#include "Team.h"
#include "Trigger.h"
#include "Type.h"
#include "WaypointPath.h"
#include "ra2_platform.h"

namespace {

struct RecordMark {
    unsigned Start;
    AbstractClass *Object;
};
RecordMark *Marks = 0;
int MarkCount = 0, MarkMax = 0;

void Mark(unsigned start, AbstractClass *object)
{
    if (MarkCount >= MarkMax) {
        int max = MarkMax ? MarkMax * 2 : 1024;
        RecordMark *m = (RecordMark *)realloc(Marks, sizeof(RecordMark) * (size_t)max);
        if (m == 0)
            return;
        Marks = m;
        MarkMax = max;
    }
    Marks[MarkCount].Start = start;
    Marks[MarkCount].Object = object;
    MarkCount++;
}

template<class T>
bool Save_List(PersistStream &stream, TypeList<T *> &list, bool marks)
{
    int count = list.Count();
    if (!stream.I32(count))
        return false;
    for (int i = 0; i < count; i++) {
        if (marks)
            Mark(stream.Size, list[i]);
        if (!Persist_Save_Object(stream, list[i]))
            return false;
    }
    return true;
}

// The objects are loaded into themselves: a copy of the list, since
// Persist_Loaded may reorder the global ones.
template<class T>
bool Load_List(PersistStream &stream, TypeList<T *> &list, TypeList<AbstractClass *> &loaded)
{
    int count = 0;
    if (!stream.I32(count) || count != list.Count()) {
        Persist_Log("test: count %d, list %d", count, list.Count());
        return false;
    }
    TypeList<T *> copy;
    for (int i = 0; i < count; i++)
        copy.Add(list[i]);
    for (int i = 0; i < count; i++) {
        if (!Persist_Load_Into(stream, copy[i]))
            return false;
        loaded.Add(copy[i]);
    }
    return true;
}

bool All_Lists(PersistStream &stream, TypeList<AbstractClass *> *loaded, bool marks)
{
    if (!stream.Loading) {
        return Save_List(stream, HouseTypeClass::Array, marks) && Save_List(stream, SideClass::Array, marks)
               && Save_List(stream, AITriggerTypes, marks) && Save_List(stream, TaskForces, marks)
               && Save_List(stream, ScriptTypes, marks) && Save_List(stream, TeamTypes, marks)
               && Save_List(stream, TriggerTypes, marks) && Save_List(stream, TagTypes, marks)
               && Save_List(stream, TActions, marks) && Save_List(stream, TEvents, marks)
               && Save_List(stream, Houses, marks) && Save_List(stream, Factories, marks)
               && Save_List(stream, Supers, marks) && Save_List(stream, Scripts, marks)
               && Save_List(stream, Teams, marks) && Save_List(stream, Triggers, marks)
               && Save_List(stream, Tags, marks) && Save_List(stream, WaypointPaths, marks);
    }
    return Load_List(stream, HouseTypeClass::Array, *loaded) && Load_List(stream, SideClass::Array, *loaded)
           && Load_List(stream, AITriggerTypes, *loaded) && Load_List(stream, TaskForces, *loaded)
           && Load_List(stream, ScriptTypes, *loaded) && Load_List(stream, TeamTypes, *loaded)
           && Load_List(stream, TriggerTypes, *loaded) && Load_List(stream, TagTypes, *loaded)
           && Load_List(stream, TActions, *loaded) && Load_List(stream, TEvents, *loaded)
           && Load_List(stream, Houses, *loaded) && Load_List(stream, Factories, *loaded)
           && Load_List(stream, Supers, *loaded) && Load_List(stream, Scripts, *loaded)
           && Load_List(stream, Teams, *loaded) && Load_List(stream, Triggers, *loaded)
           && Load_List(stream, Tags, *loaded) && Load_List(stream, WaypointPaths, *loaded);
}

// The objects outside the test the loaded pointers lead to.
void Announce_Live(void)
{
    for (int i = 0; i < Logic.Count(); i++)
        if (Logic[i] != 0)
            Swizzle_Here_I_Am(Swizzle_Id(Logic[i]), Logic[i]);
    for (int layer = 0; layer < LAYER_COUNT; layer++)
        for (int i = 0; i < Layers[layer].Count(); i++)
            if (Layers[layer][i] != 0)
                Swizzle_Here_I_Am(Swizzle_Id(Layers[layer][i]), Layers[layer][i]);
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next())
        Swizzle_Here_I_Am(Swizzle_Id(cell), cell);
    TypeList<TechnoTypeClass *> &types = TechnoTypeClass::All();
    for (int i = 0; i < types.Count(); i++)
        Swizzle_Here_I_Am(Swizzle_Id(types[i]), types[i]);
    // The objects in production are in limbo (in no layer).
    for (int i = 0; i < Factories.Count(); i++)
        if (Factories[i]->Object != 0)
            Swizzle_Here_I_Am(Swizzle_Id(Factories[i]->Object), Factories[i]->Object);
    for (int i = 0; i < Supers.Count(); i++) {
        Swizzle_Here_I_Am(Swizzle_Id(Supers[i]->Type), Supers[i]->Type);
        if (Supers[i]->Anim != 0)
            Swizzle_Here_I_Am(Swizzle_Id(Supers[i]->Anim), Supers[i]->Anim);
    }
}

// FootClass::Persist's part (+0x4C4, +0x4C8) for every team member, as
// the techno family's Load/Save will call it.
void Member_Links(bool loading, unsigned char *images, TypeList<FootClass *> &feet)
{
    for (int i = 0; i < feet.Count(); i++) {
        PersistImage image(images + i * 0x4CC, 0x4CC, loading);
        Team_Persist_Member(image, feet[i]);
    }
}

void Run(int frame)
{
    MarkCount = 0;
    TypeList<FootClass *> feet;
    for (int t = 0; t < Teams.Count(); t++)
        for (int m = 0; m < Teams[t]->Members.Count(); m++)
            feet.Add(Teams[t]->Members[m]);
    unsigned char *links = (unsigned char *)calloc((size_t)(feet.Count() + 1), 0x4CC);

    PersistStream a(false);
    bool ok = All_Lists(a, 0, true);
    Member_Links(false, links, feet);
    if (!ok) {
        RA2LogAlways("Persist test: save A failed at frame %d", frame);
        free(links);
        return;
    }

    PersistStream in(true);
    in.Data = (unsigned char *)malloc(a.Size);
    memcpy(in.Data, a.Data, a.Size);
    in.Size = a.Size;
    Swizzle_Reset();
    TypeList<AbstractClass *> loaded;
    ok = All_Lists(in, &loaded, false);
    Member_Links(true, links, feet);
    for (int i = 0; i < feet.Count(); i++)
        Swizzle_Here_I_Am(Swizzle_Id(feet[i]), feet[i]);
    Announce_Live();
    int missing = Swizzle_Process();
    for (int i = 0; i < loaded.Count(); i++)
        loaded[i]->Persist_Loaded();
    Team_Persist_Links_Clear();
    free(links);
    if (!ok || in.Position != in.Size) {
        RA2LogAlways("Persist test: load failed at frame %d (read %u of %u)", frame, in.Position, in.Size);
        return;
    }

    PersistStream b(false);
    ok = All_Lists(b, 0, false);
    int diffs = 0;
    unsigned n = a.Size < b.Size ? a.Size : b.Size;
    for (unsigned i = 0; i < n && diffs < 20; i++) {
        if (a.Data[i] == b.Data[i])
            continue;
        int r = MarkCount - 1;
        while (r > 0 && Marks[r].Start > i)
            r--;
        AbstractClass *object = MarkCount > 0 ? Marks[r].Object : 0;
        RA2LogAlways("Persist test: differs at %u: RTTI %d record +0x%X (image +0x%X): %02X -> %02X", i,
                     object != 0 ? (int)object->What_Am_I() : -1, i - Marks[r].Start, i - Marks[r].Start - 20,
                     a.Data[i], b.Data[i]);
        diffs++;
        // To the next record.
        if (r + 1 < MarkCount)
            i = Marks[r + 1].Start - 1;
    }
    RA2LogAlways("Persist test: frame %d, %d objects, %u bytes, %d unknown pointers, %s", frame, loaded.Count(), a.Size,
                 missing, ok && diffs == 0 && a.Size == b.Size ? "round trip identical" : "ROUND TRIP DIFFERS");
    RA2LogAlways("Persist test: houses %d, factories %d, supers %d, teams %d (members %d), scripts %d, triggers %d, "
                 "tags %d, actions %d, events %d, paths %d",
                 Houses.Count(), Factories.Count(), Supers.Count(), Teams.Count(), feet.Count(), Scripts.Count(),
                 Triggers.Count(), Tags.Count(), TActions.Count(), TEvents.Count(), WaypointPaths.Count());
}

// RA2_PERSIST_LOGIC_RECORDS=<file>: records cut from a Windows save (a test tool
// outside the repository writes u32 count, then per record u32 length +
// the record: CLSID, ID, image, extras, possibly followed by the next
// list's count). Each is loaded with Persist_Load_Object (types and
// actions/events matched, the rest new objects in no list; nothing is
// fixed up afterwards, Persist_Loaded does not run): the bytes each
// record consumed are logged against its length. The game state is
// changed by the matched types; the test ends the game afterwards.
void Load_Records(char const *path)
{
    FILE *file = fopen(path, "rb");
    if (file == 0) {
        RA2LogAlways("Persist records: cannot open %s", path);
        return;
    }
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    PersistStream in(true);
    in.Data = (unsigned char *)malloc((size_t)size);
    in.Size = (unsigned)size;
    if (in.Data == 0 || fread(in.Data, 1, (size_t)size, file) != (size_t)size) {
        fclose(file);
        RA2LogAlways("Persist records: cannot read %s", path);
        return;
    }
    fclose(file);
    Swizzle_Reset();
    int count = 0;
    in.I32(count);
    int exact = 0, short_by_count = 0, bad = 0, matched = 0, made = 0, dropped = 0;
    TypeList<HouseClass *> houses;
    for (int i = 0; i < count && !in.Failed; i++) {
        int length = 0;
        in.I32(length);
        unsigned start = in.Position;
        unsigned rtti_probe = in.Position;
        AbstractClass *object = Persist_Load_Object(in);
        unsigned used = in.Position - start;
        if (in.Failed) {
            RA2LogAlways("Persist records: record %d at %u failed", i, rtti_probe);
            bad++;
            break;
        }
        if (used == (unsigned)length) {
            exact++;
        } else if (used + 4 == (unsigned)length) {
            short_by_count++;  // the next list's count follows
        } else {
            RA2LogAlways("Persist records: record %d (%s) used %u of %d bytes", i,
                         object != 0 ? "object" : "scratch", used, length);
            bad++;
        }
        in.Position = start + (unsigned)length;
        if (object == 0) {
            dropped++;
            continue;
        }
        RTTIType rtti = object->What_Am_I();
        bool live = false;
        switch (rtti) {
        case RTTI_ACTION: live = true; break;
        case RTTI_EVENT: live = true; break;
        case RTTI_HOUSETYPE: case RTTI_SIDE: case RTTI_AITRIGGERTYPE: case RTTI_TASKFORCE: case RTTI_SCRIPTTYPE:
        case RTTI_TEAMTYPE: case RTTI_TRIGGERTYPE: case RTTI_TAGTYPE: live = true; break;
        default: break;
        }
        if (live)
            matched++;
        else
            made++;
        if (rtti == RTTI_HOUSE)
            houses.Add((HouseClass *)object);
    }
    int missing = Swizzle_Process();
    RA2LogAlways("Persist records: %d records, %d exact, %d before a list count, %d bad, %d matched, %d new, "
                 "%d dropped (unmatched), %d unknown pointers (unported classes)",
                 count, exact, short_by_count, bad, matched, made, dropped, missing);
    for (int i = 0; i < houses.Count(); i++) {
        HouseClass *h = houses[i];
        RA2LogAlways("Persist records: house %d '%s' type %s human %d balance %d supers %d anger %d nodes %d "
                     "basecells %d tags %d",
                     h->ArrayIndex, h->IniName, h->Type != 0 ? h->Type->ID : "-", (int)h->IsHuman, h->Balance,
                     h->SuperList.Count(), h->AIData.AngerNodes.Count(), h->AIData.Nodes.Count(),
                     h->AIData.BaseCells.Count(), House_Triggers(h).Count());
    }
}

}  // namespace

void Persist_Logic_Test(int frame)
{
    static int at = -1;
    if (at < 0) {
        char const *value = RA2GetEnv("RA2_PERSIST_LOGIC");
        at = value != 0 ? atoi(value) : 0;
    }
    if (at > 0 && frame == at) {
        Run(frame);
        char const *records = RA2GetEnv("RA2_PERSIST_LOGIC_RECORDS");
        if (records != 0 && *records != 0)
            Load_Records(records);
    }
}
