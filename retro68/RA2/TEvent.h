// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TEventClass of game.exe 1.006 (TEvent.cpp; size 0x38, What_Am_I 48):
// one event of a trigger type ([Events] of a map: "count,kind,param,value,
// ..."). The trigger asks Check whether the event is met when a tag is
// sprung (TagClass::Spring). Hand-written from the analysis of the exe
// (docs/findings.md "Triggers, teams, scripts and the campaign start").

#ifndef RA2_TEVENT_H
#define RA2_TEVENT_H

#include "Abstract.h"
#include "Typelist.h"

class HouseClass;
class ObjectClass;
class TechnoClass;
class TeamTypeClass;
class TriggerTokens;
struct TriggerTimer;

// The event kinds (the exe's switch in Check 0x006E6050 covers 0..0x39;
// the names are YRpp's TriggerEvent, the same numbering in RA2).
enum TEventType {
    TEVENT_NONE = 0,
    TEVENT_ENTERED_BY = 1,
    TEVENT_SPIED_BY = 2,
    TEVENT_THIEVED_BY = 3,
    TEVENT_DISCOVERED_BY_PLAYER = 4,
    TEVENT_HOUSE_DISCOVERED = 5,
    TEVENT_ATTACKED_BY_ANYBODY = 6,
    TEVENT_DESTROYED_BY_ANYBODY = 7,
    TEVENT_ANY = 8,
    TEVENT_DESTROYED_UNITS_ALL = 9,
    TEVENT_DESTROYED_BUILDINGS_ALL = 10,
    TEVENT_DESTROYED_ALL = 11,
    TEVENT_CREDITS_EXCEED = 12,
    TEVENT_ELAPSED_TIME = 13,
    TEVENT_MISSION_TIMER_EXPIRED = 14,
    TEVENT_DESTROYED_BUILDINGS_NUM = 15,
    TEVENT_DESTROYED_UNITS_NUM = 16,
    TEVENT_NO_FACTORIES_LEFT = 17,
    TEVENT_CIVILIANS_EVACUATED = 18,
    TEVENT_BUILD_BUILDING_TYPE = 19,
    TEVENT_BUILD_UNIT_TYPE = 20,
    TEVENT_BUILD_INFANTRY_TYPE = 21,
    TEVENT_BUILD_AIRCRAFT_TYPE = 22,
    TEVENT_TEAM_LEAVES_MAP = 23,
    TEVENT_ZONE_ENTRY_BY = 24,
    TEVENT_CROSSES_HORIZONTAL_LINE = 25,
    TEVENT_CROSSES_VERTICAL_LINE = 26,
    TEVENT_GLOBAL_SET = 27,
    TEVENT_GLOBAL_CLEARED = 28,
    TEVENT_DESTROYED_BY_ANYTHING_FAKE = 29,
    TEVENT_LOW_POWER = 30,
    TEVENT_BRIDGE_DESTROYED = 31,
    TEVENT_BUILDING_EXISTS = 32,
    TEVENT_SELECTED_BY_PLAYER = 33,
    TEVENT_COMES_NEAR_WAYPOINT = 34,
    TEVENT_ENEMY_IN_SPOTLIGHT = 35,
    TEVENT_LOCAL_SET = 36,
    TEVENT_LOCAL_CLEARED = 37,
    TEVENT_FIRST_DAMAGED_COMBAT = 38,
    TEVENT_HALF_HEALTH_COMBAT = 39,
    TEVENT_QUARTER_HEALTH_COMBAT = 40,
    TEVENT_FIRST_DAMAGED_ANY = 41,
    TEVENT_HALF_HEALTH_ANY = 42,
    TEVENT_QUARTER_HEALTH_ANY = 43,
    TEVENT_ATTACKED_BY_HOUSE = 44,
    TEVENT_AMBIENT_LIGHT_BELOW = 45,
    TEVENT_AMBIENT_LIGHT_ABOVE = 46,
    TEVENT_ELAPSED_SCENARIO_TIME = 47,
    TEVENT_DESTROYED_BY_ANYTHING = 48,
    TEVENT_PICKUP_CRATE = 49,
    TEVENT_PICKUP_CRATE_ANY = 50,
    TEVENT_RANDOM_DELAY = 51,
    TEVENT_CREDITS_BELOW = 52,
    TEVENT_SPY_AS_HOUSE = 53,
    TEVENT_SPY_AS_INFANTRY = 54,
    TEVENT_DESTROYED_UNITS_NAVAL = 55,
    TEVENT_DESTROYED_UNITS_LAND = 56,
    TEVENT_BUILDING_DOES_NOT_EXIST = 57,
#if RA2_YURI
    // gamemd.exe's switch in Check (0x0071E940) covers 0..0x3D.
    TEVENT_POWER_FULL = 58,                // 0x3A the house's power ratio at least 1.0
    TEVENT_ENTERED_OR_OVERFLOWN_BY = 59,   // 0x3B as ENTERED_BY
    TEVENT_TECHTYPE_EXISTS = 60,           // 0x3C at least Value objects of the named type
    TEVENT_TECHTYPE_DOES_NOT_EXIST = 61,   // 0x3D no object of the named type
    TEVENT_COUNT = 62
#else
    TEVENT_COUNT = 58
#endif
};

// TEventClass::Attaches (0x006E6A30): where a trigger with the event is
// sprung from.
enum {
    ATTACH_GLOBAL = 0x01,  // objects' tags of the whole map (the exe's global tags)
    ATTACH_OBJECT = 0x02,  // an object's tag
    ATTACH_MAP = 0x04,     // the map's trigger list (0x0086623C)
    ATTACH_HOUSE = 0x08,   // the house's trigger list (HouseClass +0x3C)
    ATTACH_LOGIC = 0x10    // the logic trigger list (0x00866164), sprung every frame
};

class TEventClass : public AbstractClass
{
public:
    // game.exe 0x006E5DE0
    TEventClass(void);
    virtual ~TEventClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_EVENT; }
    virtual int Size_Of(void) const { return 0x38; }

    // ---- Phase 7: save games (TEvent.cpp; Load 0x006E6C60, Save
    // 0x006E6CD0, no extras). Matched by ArrayIndex (+0x24) and kind, as
    // the actions.
    explicit TEventClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x006E6900 (inferred name Read_INI): three tokens of the
    // [Events] line: kind, parameter type (0 a number, 1 a team type
    // name), value.
    void Read_INI(TriggerTokens &tokens);

    // game.exe 0x006E6050 (__thiscall, ret 0x18): whether the event is
    // met for the sprung `event`. `house` the trigger's house, `object`
    // the object the tag sits on, `timer` the trigger's, `flag` set
    // when an object event was the one that happened, `source` the one
    // who did it.
    bool Check(TEventType event, HouseClass *house, ObjectClass *object, TriggerTimer const &timer,
               bool *flag, TechnoClass *source) const;

    // game.exe 0x006E6A30
    static unsigned Attaches(int kind);
    // game.exe 0x006E6CF0 / 0x006E6D50 (inferred names): an event whose
    // occurrence is kept while the trigger is persistent (every kind but
    // 1, 6 and 0x2C, which only count when sprung).
    static bool Is_Persistent_Kind(int kind);
    // game.exe 0x006E6CF0 / gamemd.exe 0x0071F950 (inferred name
    // Is_Object_Event): the kinds an object or house springs; only their
    // occurrence is kept (Register_Event 0x006ED740 tests both).
    static bool Is_Object_Event_Kind(int kind);

    int ArrayIndex;              // +0x24
    TEventClass *Next;           // +0x28 the trigger type's next event
    TEventType Kind;             // +0x2C
    TeamTypeClass *TeamType;     // +0x30 (parameter type 1)
    int Value;                   // +0x34
#if RA2_YURI
    // gamemd.exe +0x38: parameter type 2's fourth token, a techno type's
    // ID (events 0x3C/0x3D; size 0x58 in gamemd.exe).
    char TechnoName[0x19];
#endif
};

// 0x00AC080C (count 0x00AC0818): every event, in creation order.
extern TypeList<TEventClass *> TEvents;

#endif
