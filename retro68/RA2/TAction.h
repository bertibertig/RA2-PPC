// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TActionClass of game.exe 1.006 (TAction.cpp; size 0x78, What_Am_I 47):
// one action of a trigger type ([Actions] of a map: "count,kind,param,
// value,int,int,int,int,last,..."). TriggerClass::Fire_Actions runs them
// in order (Execute). Hand-written from the analysis of the exe
// (docs/findings.md "Triggers, teams, scripts and the campaign start").

#ifndef RA2_TACTION_H
#define RA2_TACTION_H

#include "Abstract.h"
#include "Typelist.h"
#include "Cell.h"

class HouseClass;
class ObjectClass;
class TagTypeClass;
class TeamTypeClass;
class TriggerClass;
class TriggerTypeClass;
class TriggerTokens;

// The action kinds the exe's Execute switch (0x006ADAE0) covers (1..0x75;
// the names are YRpp's TriggerAction, the same numbering in RA2).
enum TActionType {
    TACTION_NONE = 0,
    TACTION_WIN = 1,
    TACTION_LOSE = 2,
    TACTION_PRODUCTION_BEGINS = 3,
    TACTION_CREATE_TEAM = 4,
    TACTION_DESTROY_TEAM = 5,
    TACTION_ALL_TO_HUNT = 6,
    TACTION_REINFORCEMENT = 7,
    TACTION_DROP_ZONE_FLARE = 8,
    TACTION_FIRE_SALE = 9,
    TACTION_PLAY_MOVIE = 10,
    TACTION_TEXT_TRIGGER = 11,
    TACTION_DESTROY_TRIGGER = 12,
    TACTION_AUTOCREATE_BEGINS = 13,
    TACTION_CHANGE_HOUSE = 14,
    TACTION_ALLOW_WIN = 15,
    TACTION_REVEAL_ALL_MAP = 16,
    TACTION_REVEAL_AROUND_WAYPOINT = 17,
    TACTION_REVEAL_WAYPOINT_ZONE = 18,
    TACTION_PLAY_SOUND_EFFECT = 19,
    TACTION_PLAY_MUSIC_THEME = 20,
    TACTION_PLAY_SPEECH = 21,
    TACTION_FORCE_TRIGGER = 22,
    TACTION_TIMER_START = 23,
    TACTION_TIMER_STOP = 24,
    TACTION_TIMER_EXTEND = 25,
    TACTION_TIMER_SHORTEN = 26,
    TACTION_TIMER_SET = 27,
    TACTION_GLOBAL_SET = 28,
    TACTION_GLOBAL_CLEAR = 29,
    TACTION_AUTO_BASE_BUILDING = 30,
    TACTION_GROW_SHROUD = 31,
    TACTION_DESTROY_ATTACHED_OBJECT = 32,
    TACTION_ADD_ONE_TIME_SUPER_WEAPON = 33,
    TACTION_ADD_REPEATING_SUPER_WEAPON = 34,
    TACTION_PREFERRED_TARGET = 35,
    TACTION_CHANGE_HOUSE_ALL = 36,
    TACTION_MAKE_ALLY = 37,
    TACTION_MAKE_ENEMY = 38,
    TACTION_CHANGE_ZOOM_LEVEL = 39,
    TACTION_RESIZE_PLAYER_VIEW = 40,
    TACTION_PLAY_ANIM_AT = 41,
    TACTION_DO_EXPLOSION_AT = 42,
    TACTION_CREATE_VOXEL_ANIM = 43,
    TACTION_ION_STORM_START = 44,
    TACTION_ION_STORM_STOP = 45,
    TACTION_LOCK_INPUT = 46,
    TACTION_UNLOCK_INPUT = 47,
    TACTION_MOVE_CAMERA_TO_WAYPOINT = 48,
    TACTION_ZOOM_IN = 49,
    TACTION_ZOOM_OUT = 50,
    TACTION_RESHROUD_MAP = 51,
    TACTION_CHANGE_LIGHT_BEHAVIOR = 52,
    TACTION_ENABLE_TRIGGER = 53,
    TACTION_DISABLE_TRIGGER = 54,
    TACTION_CREATE_RADAR_EVENT = 55,
    TACTION_LOCAL_SET = 56,
    TACTION_LOCAL_CLEAR = 57,
    TACTION_METEOR_SHOWER = 58,
    TACTION_REDUCE_TIBERIUM = 59,
    TACTION_SELL_BUILDING = 60,
    TACTION_TURN_OFF_BUILDING = 61,
    TACTION_TURN_ON_BUILDING = 62,
    TACTION_APPLY_100_DAMAGE = 63,
    TACTION_COUNT = 0x76
};

class TActionClass : public AbstractClass
{
public:
    // game.exe 0x006AD370
    TActionClass(void);
    virtual ~TActionClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_ACTION; }
    virtual int Size_Of(void) const { return 0x78; }

    // ---- Phase 7: save games (TAction.cpp; Load 0x006B2CC0, Save
    // 0x006B2D40, no extras). The actions belong to the trigger types the
    // port re-creates from the scenario; a save's action is matched by
    // its ArrayIndex (+0x24, the index in TActions) and kind.
    explicit TActionClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x006AD860 (inferred name Read_INI): eight tokens of the
    // [Actions] line.
    void Read_INI(TriggerTokens &tokens);

    // game.exe 0x006ADAE0 (__thiscall, ret 0x10): `house` the trigger's
    // house, `object` the tagged object (0 unless active), `trigger` the
    // firing one, `cell` the sprung cell. True when the action did
    // something (Fire_Actions reports it).
    bool Execute(HouseClass *house, ObjectClass *object, TriggerClass *trigger, CellStruct const &cell);

    // game.exe 0x006B2DF0: ATTACH_OBJECT for the actions on the tagged
    // objects (0xE, 0x20, 0x3C, 0x3D, 0x3E, 0x5B, 0x6F), else 0.
    static unsigned Attaches(int kind);

    int ArrayIndex;              // +0x24
    TActionClass *Next;          // +0x28 the trigger type's next action
    TActionType Kind;            // +0x2C
    TeamTypeClass *TeamType;     // +0x30 (parameter types 1 and 5)
    int Data[4];                 // +0x34..+0x40 the four numbers after the value
    int Waypoint;                // +0x44 the last token's letters ("A" 0 .. "ZZ"; -1)
    int Value2;                  // +0x48 (parameter type 9: the last token)
    TagTypeClass *TagType;       // +0x4C (parameter type 3)
    TriggerTypeClass *TriggerType;  // +0x50 (parameter type 2)
    char Text[0x20];             // +0x54 (parameter type 4: a CSF label, 31 characters)
    int Value;                   // +0x74
};

// 0x00ABFD8C (count 0x00ABFD98): every action, in creation order (the
// constructor sets ArrayIndex; Phase 7 matches a save's actions by it).
extern TypeList<TActionClass *> TActions;

#endif
