// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TriggerTypeClass (Trigtype.cpp; size 0xB4, What_Am_I 39) and
// TriggerClass (Trigger.cpp; size 0x44, What_Am_I 38) of game.exe 1.006,
// and the per-frame trigger work of LogicClass::AI (0x0053D890). A map's
// [Triggers] line names the house, a linked trigger, the name, the
// disabled flag and the difficulties; [Events] and [Actions] hold the
// events and actions. A tag (Tag.h) makes one TriggerClass per trigger
// type of its chain; springing the tag registers the event with each
// trigger, which fires its actions once all its events are met.
// Hand-written from the analysis of the exe (docs/findings.md "Triggers,
// teams, scripts and the campaign start").

#ifndef RA2_TRIGGER_H
#define RA2_TRIGGER_H

#include <stdlib.h>
#include <string.h>

#include "Abstract.h"
#include "Cell.h"
#include "Typelist.h"

class CCINIClass;
class HouseClass;
class HouseTypeClass;
class ObjectClass;
class TechnoClass;
class TEventClass;
class TActionClass;
class TagClass;
class TriggerClass;
class TagTypeClass;

// The exe's strtok(",") over a line of at most 0x1FF characters (the
// [Triggers], [Events], [Actions], [Tags] and [AITriggerTypes] readers
// read into a 0x200 buffer).
class TriggerTokens
{
public:
    explicit TriggerTokens(char const *text)
    {
        strncpy(Buffer, text, sizeof(Buffer) - 1);
        Buffer[sizeof(Buffer) - 1] = 0;
        Rest = Buffer;
    }
    char const *Next(void)
    {
        if (Rest == 0)
            return 0;
        while (*Rest == ',')
            Rest++;
        if (*Rest == 0) {
            Rest = 0;
            return 0;
        }
        char *start = Rest;
        char *comma = strchr(Rest, ',');
        if (comma != 0) {
            *comma = 0;
            Rest = comma + 1;
        } else
            Rest = 0;
        return start;
    }
    // atoi of the next token; 0 without one (the exe's atoi(strtok) on a
    // missing token would crash; the maps always have it).
    int Next_Int(void)
    {
        char const *token = Next();
        return token != 0 ? atoi(token) : 0;
    }

private:
    char Buffer[0x200];
    char *Rest;
};

// The exe's CDTimerClass<FrameTimerClass> of the trigger (+0x30) and of
// the mission timer (Scen +0x7C8): the start frame (-1 while it does not
// run), a word the exe leaves uninitialised, the time left.
struct TriggerTimer
{
    int Start;
    int Unused;
    int Left;

    void Clear(void) { Start = -1; Unused = 0; Left = 0; }
    void Set(int frames);
    // The frames left (Left while stopped).
    int Remaining(void) const;
    bool Expired(void) const { return Remaining() == 0; }
    void Stop(void);
    void Start_Timer(void);
};

// game.exe 0x00724A70: "A".."Z" 0..25, "AA".."ZZ" 26..701 (
// inferred name Waypoint_From_Name); -1 for anything else.
int Waypoint_From_Name(char const *name);

class TriggerTypeClass : public AbstractTypeClass
{
public:
    // game.exe 0x006EDEB0
    explicit TriggerTypeClass(char const *name);
    virtual ~TriggerTypeClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_TRIGGERTYPE; }
    virtual int Size_Of(void) const { return 0xB4; }

    // ---- Phase 7: save games (Trigtype.cpp; Load 0x006EEE10, Save 0x006EEEA0, no extras).
    // Re-created from the INI files and matched by ID (+0x24); the load
    // constructor only builds a scratch object for an unmatched record.
    explicit TriggerTypeClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // ---- end Phase 7 ----

    // game.exe 0x006EE470 (vtable +0x64): [Triggers], [Events], [Actions].
    virtual bool Read_INI(CCINIClass &ini);

    // game.exe 0x006EE410 (inferred name Attaches): the ATTACH_ bits of the
    // events, the actions and the linked trigger's chain.
    unsigned Attaches(void) const;
    // game.exe 0x006EE240 / 0x006EE280: an event of kind 0x1B/0x1C (global)
    // or 0x24/0x25 (local) on variable `index`.
    bool Has_Global_Event(int index) const;
    bool Has_Local_Event(int index) const;
    // An action 0xF (allow win) (the tag type's HasAllowWinAction,
    // 0x006B4C30, asks each trigger type).
    bool Has_Allow_Win(void) const;

    // game.exe 0x006EE7F0: every [Triggers] key (Find_Or_Make, Read_INI).
    static void Read_All(CCINIClass &ini);
    // game.exe 0x006EECC0
    static TriggerTypeClass *Find_Or_Make(char const *name);
    static TriggerTypeClass *Find(char const *name);
    static void Clear_All(void);

    int ArrayIndex;              // +0x98
    bool Easy;                   // +0x9C
    bool Normal;                 // +0x9D
    bool Hard;                   // +0x9E
    bool Enabled;                // +0x9F (the line's fourth field is 0)
    bool Field8;                 // +0xA0 (the eighth field; not used by the exe's RA2 code paths found)
    HouseTypeClass *House;       // +0xA4 the country (HouseTypes[0] for <none>)
    TriggerTypeClass *Linked;    // +0xA8 the linked trigger type
    TEventClass *FirstEvent;     // +0xAC (in reverse [Events] order)
    TActionClass *FirstAction;   // +0xB0 (in [Actions] order)
};

class TriggerClass : public AbstractClass
{
public:
    // game.exe 0x006ED220
    explicit TriggerClass(TriggerTypeClass *type);
    virtual ~TriggerClass(void);

    virtual RTTIType What_Am_I(void) const { return RTTI_TRIGGER; }
    virtual int Size_Of(void) const { return 0x44; }

    // ---- Phase 7: save games (Trigger.cpp; Load 0x006EDAD0, Save
    // 0x006EDB40, no extras).
    explicit TriggerClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    virtual void Persist_Loaded(void);  // into Triggers
    // ---- end Phase 7 ----

    // game.exe 0x006ED740 (ret 0x14): the event happened; true when the
    // trigger's events are all met now.
    bool Register_Event(int event, ObjectClass *object, bool forced, bool persistent, TechnoClass *source);
    // game.exe 0x006ED830: every action in order; true when one did
    // something.
    bool Fire_Actions(ObjectClass *object, CellStruct const &cell);
    // game.exe 0x006ED680: the timers of the elapsed-time and random-delay
    // events start anew (a random delay draws Scen.Random).
    void Reset_Timers(void);
    // game.exe 0x006ED990 (vtable +0x20 of the exe's "remove"): marked
    // and queued for the deferred delete (0x006ECF10).
    void Destroy(void);
    // game.exe 0x006EDB60 / 0x006EDB70
    void Enable(void);
    void Disable(void) { Enabled = false; }
    // The house of the trigger's country (0x004ED760).
    HouseClass *House(void) const;

    TriggerTypeClass *Type;      // +0x24
    TriggerClass *Next;          // +0x28 the tag's next trigger
    bool Destroyed;              // +0x2C
    TriggerTimer Timer;          // +0x30
    unsigned Occurred;           // +0x3C a bit per event (in the type's list order)
    bool Enabled;                // +0x40
};

// game.exe 0x004ED760 (__fastcall, inferred name House_By_Country): the
// house whose country (HouseType) has heap index `country`; 0 when none.
HouseClass *House_By_Country(int country);

extern TypeList<TriggerTypeClass *> TriggerTypes;  // 0x0086620C
extern TypeList<TriggerClass *> Triggers;          // 0x00A40AA4
extern TypeList<TagClass *> LogicTriggers;         // 0x00866164 (tags sprung every frame)
extern TypeList<TagClass *> MapTriggers;           // 0x0086623C
extern int LogicTriggerIndex;                      // 0x00A35D44 the logic loop's index
extern int MapTriggerIndex;                        // 0x00A35E24

// ---------------------------------------------------------------------------
// m5.6: the trigger work of the game loop. Until m5.1's LogicClass::AI
// (0x0053D890) exists, Conquer.cpp's temporary m5.6 block calls these.

// LogicClass::AI 0x0053D890's trigger part: each logic tag in order is
// sprung with the scenario's flag events (0x32 a crate was picked up,
// 0x1B/0x1C/0x24/0x25 a variable changed, 0x2D/0x2E the ambient light
// changed), then 0xD and 0x33, and 0xE once the mission timer has run
// out; then the mission timer and the flags are cleared.
void Triggers_AI(void);
// HouseClass::AI 0x004E414C (at 0x004E4B72): every 8th frame each house's
// trigger list is sprung with event 8, from the last tag to the first.
void House_Triggers_AI(HouseClass *house);
// game.exe 0x006ECF10: the triggers and tags destroyed this frame are
// deleted (the exe's deferred delete list 0x00AC0CDC).
void Delete_Expired_Triggers(void);
// The deferred delete (0x00AC0CDC): queued once, deleted by
// Delete_Expired_Triggers.
void Queue_Expired_Tag(TagClass *tag);
void Queue_Expired_Trigger(TriggerClass *trigger);
// The scenario clear (0x0065D370's trigger, tag, team and script part):
// every instance and type deleted.
void Clear_Scenario_Triggers(void);
// Read_Scenario_Data's readers (0x0065EB40, after Map ... in this order):
// team types, script types and task forces from AI.INI and then the map,
// the map's trigger types and tag types, AI trigger types (AI.INI, then
// the map), then 0x006C0220.
void Read_Scenario_Triggers(CCINIClass &map);
// Read_Scenario's fill-in (0x0065CDD0): the tags of the trigger types that
// attach to the map, the logic and the houses are made and listed; the
// allow-win counts of the houses.
void Attach_Scenario_Triggers(void);
// The ore twinkle anims of Read_Scenario's fill-in (0x0065D1F0..): a
// Scen.Random draw per tiberium cell while Rules' OreTwinkle is set.
void Scenario_Ore_Twinkle(void);
// The house's trigger list (HouseClass +0x3C in the exe; kept here
// until HouseClass grows it): index by house ArrayIndex.
TypeList<TagClass *> &House_Triggers(HouseClass const *house);
// Port: the counts of the trigger log ("Triggers: ...").
void Log_Trigger_Summary(void);
// The exe's Frame (0x00A40D2C): the logic frame counter (Read_Scenario
// sets it to 0). Defined in Conquer.cpp's temporary m5.6 block.
extern int Frame;

// Rules values the triggers and teams read (RulesClass in the exe;
// read by Read_Trigger_Rules from RulesClass::Process).
struct TriggerRulesStruct
{
    int RevealTriggerRadius;         // +0x54C [General]
    int CampaignMoneyDeltaEasy;      // +0xBF0 [General]
    int CampaignMoneyDeltaHard;      // +0xBF4 [General]
    int DissolveUnfilledTeamDelay;   // +0xE68 [General] (frames)
    int MaxIQLevels;                 // +0x109C [IQ]
    int OreTwinkleChance;            // +0x14B4 [AudioVisual]
    int CloseEnough;                 // +0x1384 [General] (leptons)
};
extern TriggerRulesStruct TriggerRules;
void Read_Trigger_Rules(CCINIClass &ini);

// The scenario state the triggers read and change (ScenarioClass fields
// in the exe; Scenario.h does not hold them yet).
struct TriggerScenarioStruct
{
    TriggerTimer MissionTimer;       // Scen +0x7C8
    wchar_t const *MissionTimerText; // Scen +0x7D4 the timer's caption (the label's CSF
                                     // string; the empty string 0x00839D4C without one)
    char MissionTimerLabel[0x20];    // Scen +0x7D8 the CSF label (trigger action 103)
    bool LocalValues[50];            // Scen +0x1A3A + i * 0x29 (the map's [VariableNames] values, 0x00661770)
    bool CrateTouched;               // Scen +0x223C (event 0x32)
    bool Flag222D;                   // Scen +0x222D (cleared with the others)
    bool VariableChanged;            // Scen +0x222E (events 0x1B, 0x1C, 0x24, 0x25)
    bool AmbientChanged;             // Scen +0x222F (events 0x2D, 0x2E)
    bool InputLocked;                // Scen +0x2306 / 0x00A40D44 (actions 0x2E, 0x2F)
    int TriggerFires;                // port: the actions fired (the log)
};
extern TriggerScenarioStruct TriggerScen;
// game.exe 0x006612C0 / 0x00661560: the variable set or cleared; on a
// change the flag is set and the tags' timers on that variable restart.
bool Set_Global_Variable(int index, bool value);
bool Set_Local_Variable(int index, bool value);

#endif
