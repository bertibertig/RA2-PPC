// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// ScriptTypeClass (ScriptType.cpp; size 0x234, What_Am_I 27) and
// ScriptClass (Script.cpp; size 0x30, What_Am_I 26) of game.exe 1.006: a
// team's script, at most 50 lines "action,argument" (keys 0..49 of the
// script type's section), and the team's position in it. Hand-written
// from the analysis of the exe (docs/findings.md "Triggers, teams, scripts
// and the campaign start").

#ifndef RA2_SCRIPT_H
#define RA2_SCRIPT_H

#include "Abstract.h"
#include "Typelist.h"

class CCINIClass;

// The script actions (TeamClass::AI's switch, 0x006B7AD0; names after the
// RA2 map editor's).
enum ScriptActionType {
    SCRIPT_ATTACK = 0,             // attack quarry (0x006BB480)
    SCRIPT_ATTACK_WAYPOINT = 1,    // (0x006BB020)
    SCRIPT_GO_BERZERK = 2,
    SCRIPT_MOVE_TO_WAYPOINT = 3,   // (0x006BAE60)
    SCRIPT_MOVE_TO_CELL = 4,       // the argument a cell number x + y * 128
    SCRIPT_GUARD = 5,              // for argument * 15 frames
    SCRIPT_JUMP_TO_LINE = 6,       // to line argument (1-based)
    SCRIPT_PLAYER_WINS = 7,
    SCRIPT_UNLOAD = 8,             // (0x006BD4B0)
    SCRIPT_DEPLOY = 9,             // (0x006BB8B0)
    SCRIPT_FOLLOW_FRIENDLIES = 10, // (0x006BBF20)
    SCRIPT_ASSIGN_MISSION = 11,    // (0x006BBBB0)
    SCRIPT_SET_GLOBAL = 12,
    SCRIPT_IDLE_ANIM = 13,
    SCRIPT_LOAD_ONTO_TRANSPORT = 14,  // (0x006BB5F0)
    SCRIPT_SPY_ON_BUILDING = 15,   // (0x006BB260)
    SCRIPT_PATROL_TO_WAYPOINT = 16,  // (0x006BB0F0)
    SCRIPT_CHANGE_SCRIPT = 17,
    SCRIPT_CHANGE_TEAM = 18,
    SCRIPT_PANIC = 19,
    SCRIPT_CHANGE_HOUSE = 20,
    SCRIPT_SCATTER = 21,
    SCRIPT_GOTO_SHROUD = 22,
    SCRIPT_PLAYER_LOSES = 23,
    SCRIPT_PLAY_SPEECH = 24,
    SCRIPT_PLAY_SOUND = 25,
    SCRIPT_PLAY_MOVIE = 26,
    SCRIPT_PLAY_MUSIC = 27
};

struct ScriptActionStruct
{
    int Action;
    int Argument;
};

class ScriptTypeClass : public AbstractTypeClass
{
public:
    enum { MAX_ACTIONS = 50 };

    explicit ScriptTypeClass(char const *name);
    virtual ~ScriptTypeClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_SCRIPTTYPE; }
    virtual int Size_Of(void) const { return 0x234; }

    // ---- Phase 7: save games (Script.cpp; Load 0x00669100, Save 0x00669150, no extras).
    // Re-created from the INI files and matched by ID (+0x24); the load
    // constructor only builds a scratch object for an unmatched record.
    explicit ScriptTypeClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x00668C10 (vtable +0x64): keys "0".."49", sscanf "%d,%d".
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x00668CE0 (__fastcall ini, global): every [ScriptTypes]
    // value (the script type's ID), found or made, read; IsGlobal set to
    // `global` (AI.INI's are global).
    static void Read_All(CCINIClass &ini, bool global);
    // game.exe 0x00668F70 (FindOrAllocate)
    static ScriptTypeClass *Find_Or_Make(char const *name);
    static void Clear_All(void);

    int ArrayIndex;              // +0x98
    bool IsGlobal;               // +0x9C
    int ActionCount;             // +0xA0
    ScriptActionStruct Actions[MAX_ACTIONS];  // +0xA4
};

class ScriptClass : public AbstractClass
{
public:
    // game.exe 0x00668730 (the decompiler's ScriptClass::AbstractClass):
    // before the first line; listed in Scripts (0x00839904).
    explicit ScriptClass(ScriptTypeClass *type);
    virtual ~ScriptClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_SCRIPT; }
    virtual int Size_Of(void) const { return 0x30; }

    // ---- Phase 7: save games (Script.cpp; Load 0x006689A0, Save
    // 0x00668A00, no extras).
    explicit ScriptClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);  // into Scripts
    // ---- end Phase 7 ----

    // game.exe 0x00668870 (GetCurrentAction): the current line (action -1
    // before the first). 0x006688B0 (GetNextAction): the line after it.
    ScriptActionStruct Get_Current_Action(void) const;
    ScriptActionStruct Get_Next_Action(void) const;
    // game.exe 0x00668920 (HasNextMission): on to the next line; true
    // when there is one.
    bool Next_Mission(void);
    // game.exe 0x00668940: the current line exists (unsigned compare, so
    // not before the first).
    bool Is_Valid_Mission(void) const;
    // game.exe 0x00668900 (ClearMission): back before the first line.
    void Clear_Mission(void) { CurrentMission = -1; }
    // game.exe 0x00668910 (SetMission)
    void Set_Mission(int line) { CurrentMission = line; }

    ScriptTypeClass *Type;       // +0x24
    int Unknown28;               // +0x28 (0)
    int CurrentMission;          // +0x2C the line (-1 before the first)
};

extern TypeList<ScriptClass *> Scripts;          // 0x00839904
extern TypeList<ScriptTypeClass *> ScriptTypes;  // 0x0086625C

#endif
