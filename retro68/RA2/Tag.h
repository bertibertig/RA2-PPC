// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TagTypeClass (TagType.cpp; size 0xA4, What_Am_I 45) and TagClass
// (Tag.cpp; size 0x38, What_Am_I 44) of game.exe 1.006. A map's [Tags]
// line "persistence,name,trigger" names the first trigger type of a
// chain (the trigger types' Linked). A tag instance sits on objects
// ([Units] etc.), cells ([CellTags]), teams, houses and the logic list;
// springing it (an event) registers the event with its triggers.
// Hand-written from the analysis of the exe (docs/findings.md "Triggers,
// teams, scripts and the campaign start").

#ifndef RA2_TAG_H
#define RA2_TAG_H

#include "Abstract.h"
#include "Cell.h"
#include "Typelist.h"

class CCINIClass;
class ObjectClass;
class TechnoClass;
class TriggerClass;
class TriggerTypeClass;

// TagType +0x9C: what becomes of a trigger that fired.
enum TagPersistence {
    TAG_VOLATILE = 0,       // destroyed when it fires
    TAG_SEMI_PERSISTENT = 1,  // destroyed when it fires on its last instance; else detached
    TAG_PERSISTENT = 2      // kept (its events' occurrences are kept too)
};

class TagTypeClass : public AbstractTypeClass
{
public:
    // game.exe 0x006B4570
    explicit TagTypeClass(char const *name);
    virtual ~TagTypeClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_TAGTYPE; }
    virtual int Size_Of(void) const { return 0xA4; }

    // ---- Phase 7: save games (TagType.cpp; Load 0x006B4E20, Save 0x006B4E80, no extras).
    // Re-created from the INI files and matched by ID (+0x24); the load
    // constructor only builds a scratch object for an unmatched record.
    explicit TagTypeClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x006B4A90 (vtable +0x64)
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x006B4C00 (GetFlags): the ATTACH_ bits of the chain.
    unsigned Attaches(void) const;
    // game.exe 0x006B4C30 (HasAllowWinAction)
    bool Has_Allow_Win(void) const;

    // game.exe 0x006B48E0: every [Tags] key with a value (Find_Or_Make,
    // Read_INI).
    static void Read_All(CCINIClass &ini);
    // game.exe 0x006B4D20
    static TagTypeClass *Find_Or_Make(char const *name);
    // game.exe 0x006B4880 (FindByNameOrID, __fastcall): by ID, then by
    // name, ignoring case; 0 when none (the object readers use this).
    static TagTypeClass *Find_By_Name_Or_ID(char const *name);
    static void Clear_All(void);

    int ArrayIndex;              // +0x98
    TagPersistence Persistence;  // +0x9C
    TriggerTypeClass *FirstTrigger;  // +0xA0
};

class TagClass : public AbstractClass
{
public:
    // game.exe 0x006B3870: a trigger per trigger type of the chain, the
    // first type's trigger first in the list (each new one is put at
    // the head while walking the chain, so the list is reversed).
    explicit TagClass(TagTypeClass *type);
    virtual ~TagClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_TAG; }
    virtual int Size_Of(void) const { return 0x38; }

    // ---- Phase 7: save games (Tag.cpp; Load 0x006B4160, Save 0x006B41D0,
    // no extras).
    explicit TagClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);  // into Tags
    // ---- end Phase 7 ----

    // game.exe 0x006B3DF0 (ret 0x14): the event happened to `object` (in
    // `cell`); each trigger registers it and fires when complete. True
    // when one fired.
    bool Spring(int event, ObjectClass *object, CellStruct const &cell, bool forced, TechnoClass *source);
    // game.exe 0x006B3D30 (GetInstance): the existing tag of the type, else
    // a new one.
    static TagClass *Get_Instance(TagTypeClass *type);
    // game.exe 0x006B3F90
    void Set_Default_Cell(CellStruct const &cell) { DefaultCell = cell; }
    // game.exe 0x006B3DD0 (ContainsTrigger)
    bool Contains_Trigger(TriggerClass const *trigger) const;
    // game.exe 0x006B3CC0 (Destroy): marked, queued for the deferred delete.
    void Destroy(void);

    TagTypeClass *Type;          // +0x24
    TriggerClass *FirstTrigger;  // +0x28
    int InstanceCount;           // +0x2C the objects it is attached to
    CellStruct DefaultCell;      // +0x30 (0x00ABFE28, the "no cell" value, until Set_Default_Cell)
    bool Destroyed;              // +0x34
    bool IsExecuting;            // +0x35 (Spring is not re-entered)
};

extern TypeList<TagTypeClass *> TagTypes;  // 0x00ABFEA4
extern TypeList<TagClass *> Tags;          // 0x00ABFE4C

// The object readers' tag token (0x00706AE0 and the others):
// FindByNameOrID, Get_Instance, then ObjectClass::Attach_Tag, before
// Unlimbo.
void Attach_Tag_Token(ObjectClass *object, char const *token);

// The "no cell" (0x00ABFE28): the default cell of a tag.
CellStruct No_Cell(void);
bool Is_No_Cell(CellStruct const &cell);

// game.exe DisplayClass::Read_INI 0x0049CFD0's [CellTags] part: "cell =
// tag type"; each untagged cell gets the tag type's instance.
void Read_Cell_Tags(CCINIClass &ini);
// The cell's tag (CellClass::Tag, +0x3C); 0 for none or off the map.
TagClass *Cell_Tag(CellStruct const &cell);
// game.exe 0x0047A460 (CellClass::ReplaceTag, partial: no event)
void Cell_Replace_Tag(CellStruct const &cell, TagClass *tag);
// The tagged cells (MapClass +0x1158 in the exe).
int Tagged_Cell_Count(void);
// The scenario clear: the list of tagged cells emptied.
void Clear_Cell_Tags(void);
// Phase 7 (m7.2): the tagged cells as MouseClass's save 0x0059FC80 /
// load 0x0059F530 write them after the cells (the vector +0x1158: u32
// count, then each CellStruct as X, Y little-endian shorts). Load
// replaces the list with the save's, duplicates and order kept.
bool Tagged_Cells_Persist(PersistStream &stream);

#endif
