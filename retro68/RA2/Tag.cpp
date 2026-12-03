// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TagClass of game.exe 1.006 (Tag.cpp; see Tag.h) and the cell tags of
// DisplayClass::Read_INI / CellClass.

#include "Tag.h"
#include "Persist.h"  // Phase 7

#include <stdlib.h>

#include <windows.h>

#include "Aircraft.h"
#include "Building.h"
#include "Ccini.h"
#include "Hdata.h"
#include "House.h"
#include "Infantry.h"
#include "Map.h"
#include "Mouse.h"
#include "Object.h"
#include "Scenario.h"
#include "TEvent.h"
#include "Terrain.h"
#include "Team.h"  // Phase 7 m7.4: TeamClass::Detach
#include "Trigger.h"
#include "Unit.h"
#include "ra2_platform.h"

TypeList<TagClass *> Tags;

namespace {

// The cells that got a tag (CellClass::ReplaceTag's list 0x00833638 and
// the map's +0x1158; the port keeps one).
TypeList<CellStruct> TaggedCells;

// Out of a list the logic loop walks with a global index: the index
// moves back when the tag was at or before it (0x006B39F0).
void Remove_Indexed(TypeList<TagClass *> &list, TagClass *tag, int *index)
{
    int at = list.Index_Of(tag);
    if (at < 0)
        return;
    if (index != 0 && at <= *index) {
        (*index)--;
        if (*index < 0 && list.Count() == 0)
            *index = 0;
    }
    list.Remove(tag);
}

template <class T>
void Detach_From(TypeList<T *> &list, TagClass const *tag)
{
    for (int i = 0; i < list.Count(); i++)
        if (list[i]->AttachedTag == tag)
            list[i]->Attach_Tag(0);
}

}  // namespace

CellStruct No_Cell(void)
{
    // 0x00ABFE28: BSS, never written (0,0); the exe compares with it.
    CellStruct cell;
    cell.X = 0;
    cell.Y = 0;
    return cell;
}

bool Is_No_Cell(CellStruct const &cell)
{
    CellStruct none = No_Cell();
    return cell.X == none.X && cell.Y == none.Y;
}

// game.exe 0x006B3870
TagClass::TagClass(TagTypeClass *type) :
    Type(type),
    FirstTrigger(0),
    InstanceCount(0),
    DefaultCell(No_Cell()),
    Destroyed(false),
    IsExecuting(false)
{
    Tags.Add(this);
    if (Type == 0)
        return;
    int guard = 0;
    for (TriggerTypeClass *link = Type->FirstTrigger; link != 0 && guard <= TriggerTypes.Count();
         link = link->Linked, guard++) {
        TriggerClass *trigger = new TriggerClass(link);
        trigger->Next = FirstTrigger;
        FirstTrigger = trigger;
    }
}

// game.exe 0x006B39F0
TagClass::~TagClass(void)
{
    if (Type != 0) {
        Remove_Indexed(LogicTriggers, this, &LogicTriggerIndex);
        Remove_Indexed(MapTriggers, this, &MapTriggerIndex);
        // A house tag with an allow-win action gives back its blocker.
        TriggerClass const *first = FirstTrigger;
        if (first != 0 && first->Type != 0 && first->Type->House != 0 && Type->Has_Allow_Win()) {
            HouseClass *house = House_By_Country(first->Type->House->ArrayIndex);
            if (house != 0 && house->AllowWinBlockers != 0)
                house->AllowWinBlockers--;
        }
    }
    for (int i = 0; i < Houses.Count(); i++)
        House_Triggers(Houses[i]).Remove(this);
    // The triggers go to the deferred delete.
    for (TriggerClass *trigger = FirstTrigger; trigger != 0; trigger = trigger->Next)
        Queue_Expired_Trigger(trigger);
    FirstTrigger = 0;
    // AnnounceExpiredPointer: the objects and cells that still hold it.
    Detach_From(Units, this);
    Detach_From(Infantry, this);
    Detach_From(Buildings, this);
    Detach_From(Aircraft, this);
    Detach_From(Terrains, this);
    // Phase 7 m7.4: TeamClass::Detach (0x006B9590) clears the team's own
    // tag (+0x70) too (ALL02: a team's tag expired, the team's destructor
    // used it).
    for (int i = 0; i < Teams.Count(); i++)
        if (Teams[i]->Tag == this)
            Teams[i]->Tag = 0;
    for (int i = 0; i < TaggedCells.Count(); i++) {
        CellClass *cell = Map.Cell_Ptr(TaggedCells[i].X, TaggedCells[i].Y);
        if (cell != 0 && cell->CellTag == this)
            cell->CellTag = 0;
    }
    Tags.Remove(this);
}

// game.exe 0x006B3D30
TagClass *TagClass::Get_Instance(TagTypeClass *type)
{
    for (int i = 0; i < Tags.Count(); i++)
        if (Tags[i]->Type == type)
            return Tags[i];
    return new TagClass(type);
}

// game.exe 0x006B3DD0
bool TagClass::Contains_Trigger(TriggerClass const *trigger) const
{
    for (TriggerClass const *t = FirstTrigger; t != 0; t = t->Next)
        if (t == trigger)
            return true;
    return false;
}

// game.exe 0x006B3CC0
void TagClass::Destroy(void)
{
    Destroyed = true;
    Queue_Expired_Tag(this);
}

// game.exe 0x006B3DF0
bool TagClass::Spring(int event, ObjectClass *object, CellStruct const &cell, bool forced, TechnoClass *source)
{
    if (IsExecuting)
        return false;
    IsExecuting = true;
    bool result = false;
    bool destroyed = false;
    bool detach = false;
    for (TriggerClass *trigger = FirstTrigger; trigger != 0; trigger = trigger->Next) {
        if (!trigger->Register_Event(event, object, forced, Type->Persistence == TAG_PERSISTENT, source))
            continue;
        switch (Type->Persistence) {
        case TAG_VOLATILE:
            trigger->Fire_Actions(object, cell);
            trigger->Destroy();
            result = true;
            destroyed = true;
            detach = true;
            break;
        case TAG_SEMI_PERSISTENT:
            if (InstanceCount != 1) {
                detach = true;
            } else {
                trigger->Fire_Actions(object, cell);
                trigger->Destroy();
                destroyed = true;
                result = true;
            }
            break;
        default:
            trigger->Fire_Actions(object, cell);
            result = true;
            break;
        }
    }
    if (detach) {
        if (object != 0 && object->AttachedTag == this)
            object->Attach_Tag(0);
        if (!Is_No_Cell(cell))
            Cell_Replace_Tag(cell, 0);
    }
    IsExecuting = false;
    if (destroyed) {
        // ---- campaign pass 3: AnnounceExpiredPointer (0x006ECB90) takes
        // the tag out of the logic list (LogicClass::PointerGotInvalid
        // 0x0053E110) and the map list (MapClass vf19, 0x00559E55) at
        // once, without moving the loops' indices: the next tag of the
        // list is skipped this frame (SOV01's Lock Input, Start Ambients 2
        // and 5 and ALL01's Mission Start 2 fire at frame 1 in the
        // reference, Panic Fat one frame after Panic Female/Thin).
        LogicTriggers.Remove(this);
        MapTriggers.Remove(this);
        // ---- end ----
        // AnnounceExpiredPointer, then the deferred delete of the tag.
        for (int i = 0; i < TaggedCells.Count(); i++) {
            CellClass *c = Map.Cell_Ptr(TaggedCells[i].X, TaggedCells[i].Y);
            if (c != 0 && c->CellTag == this)
                Cell_Replace_Tag(TaggedCells[i], 0);
        }
        Destroy();
    }
    return result;
}

void Attach_Tag_Token(ObjectClass *object, char const *token)
{
    if (object == 0 || token == 0)
        return;
    TagTypeClass *type = TagTypeClass::Find_By_Name_Or_ID(token);
    if (type == 0)
        return;
    TagClass *tag = TagClass::Get_Instance(type);
    if (tag != 0)
        object->Attach_Tag(tag);
}

// ---------------------------------------------------------------------------
// The cell tags.

TagClass *Cell_Tag(CellStruct const &cell)
{
    CellClass *c = Map.Cell_Ptr(cell.X, cell.Y);
    return c != 0 ? c->CellTag : 0;
}

// game.exe 0x0047A460 (CellClass::ReplaceTag)
void Cell_Replace_Tag(CellStruct const &cell, TagClass *tag)
{
    CellClass *c = Map.Cell_Ptr(cell.X, cell.Y);
    if (c == 0)
        return;
    if (c->CellTag != 0)
        c->CellTag->InstanceCount--;
    c->CellTag = tag;
    if (tag == 0)
        return;
    bool listed = false;
    for (int i = 0; i < TaggedCells.Count() && !listed; i++)
        listed = TaggedCells[i].X == cell.X && TaggedCells[i].Y == cell.Y;
    if (!listed)
        TaggedCells.Add(cell);
    tag->InstanceCount++;
}

int Tagged_Cell_Count(void)
{
    int count = 0;
    for (int i = 0; i < TaggedCells.Count(); i++)
        if (Cell_Tag(TaggedCells[i]) != 0)
            count++;
    return count;
}

void Clear_Cell_Tags(void)
{
    TaggedCells.Clear();
}

// Phase 7 (m7.2): ALL01T.sav has 360 entries, SOV01T.sav 316 (each cell
// twice: the exe's ReplaceTag adds a cell every time it gets a tag; the
// port's adds it once).
bool Tagged_Cells_Persist(PersistStream &stream)
{
    int count = TaggedCells.Count();
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        if (count < 0 || count > 0x100000) {
            stream.Failed = true;
            return false;
        }
        TaggedCells.Clear();
    }
    for (int i = 0; i < count; i++) {
        CellStruct cell;
        if (!stream.Loading)
            cell = TaggedCells[i];
        if (!stream.I16(cell.X) || !stream.I16(cell.Y))
            return false;
        if (stream.Loading)
            TaggedCells.Add(cell);
    }
    return true;
}

// game.exe 0x0049CFD0 (the [CellTags] part)
void Read_Cell_Tags(CCINIClass &ini)
{
    static char const section[] = "CellTags";
    int count = ini.Entry_Count(section);
    int tagged = 0;
    for (int i = 0; i < count; i++) {
        char const *key = ini.Get_Entry(section, i);
        char value[0x80];
        TagTypeClass *type = 0;
        if (ini.Get_String(section, key, "", value, sizeof(value)) != 0)
            type = TagTypeClass::Find_Or_Make(value);
        int number = atoi(key);
        CellStruct cell;
        if (NewINIFormat < 4) {
            cell.X = (short)(number % 128);
            cell.Y = (short)(number / 128);
        } else {
            cell.X = (short)(number % 1000);
            cell.Y = (short)(number / 1000);
        }
        if (type == 0)
            continue;
        // The exe's operator[] gives the work cell off the map; the port
        // skips those (the maps have none).
        CellClass *c = Map.Cell_Ptr(cell.X, cell.Y);
        if (c == 0 || c->CellTag != 0)
            continue;
        TagClass *tag = TagClass::Get_Instance(type);
        if (tag == 0)
            continue;
        tag->Set_Default_Cell(cell);
        Cell_Replace_Tag(cell, tag);
        tagged++;
    }
    RA2Log("Read_Cell_Tags: %d of %d cells tagged", tagged, count);
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TagClass::TagClass(NoInitClass const &x) :
    AbstractClass(x),
    Type(0),
    FirstTrigger(0),
    InstanceCount(0),
    DefaultCell(No_Cell()),
    Destroyed(false),
    IsExecuting(false)
{
}

// game.exe 0x006B4160 / 0x006B41D0: type (+0x24) and the first trigger
// (+0x28) swizzled, the instance count, the default cell, the flags.
void TagClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Type);
    image.Ptr(0x28, FirstTrigger);
    image.I32(0x2C, InstanceCount);
    image.Cell(0x30, DefaultCell);
    image.Bool(0x34, Destroyed);
    image.Bool(0x35, IsExecuting);
}

// Into Tags. The logic and map lists (0x00866164, 0x0086623C) are saved by
// the globals block (0x00657A60), the houses' lists by HouseClass.
void TagClass::Persist_Loaded(void)
{
    if (Tags.Index_Of(this) < 0)
        Tags.Add(this);
}

PERSIST_FACTORY(TagClass, RTTI_TAG);
