// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TriggerClass of game.exe 1.006 (Trigger.cpp; see Trigger.h), the
// per-frame trigger work of LogicClass::AI, the scenario's trigger set-up
// and the m5.6 glue (rules values, the scenario's trigger state).

#include "CampaignPlay.h"  // campaign pass
#include "Trigger.h"
#include "Persist.h"  // Phase 7

#include <ctype.h>
#include <string.h>

#include <windows.h>

#include "AITriggerType.h"
#include "Ccini.h"
#include "Cell.h"
#include "Externs.h"
#include "Hdata.h"
#include "House.h"
#include "Map.h"
#include "Mouse.h"
#include "Object.h"
#include "Overlay.h"
#include "Rules.h"
#include "Scenario.h"
#include "Script.h"
#include "Session.h"
#include "TAction.h"
#include "TEvent.h"
#include "Tag.h"
#include "Team.h"
#include "Tiberium.h"
#include "Type.h"
#include "ra2_platform.h"

TypeList<TriggerClass *> Triggers;
TypeList<TagClass *> LogicTriggers;
TypeList<TagClass *> MapTriggers;
int LogicTriggerIndex;
int MapTriggerIndex;
TriggerRulesStruct TriggerRules = {0, 0, 0, 0, 0, 0, 0};
TriggerScenarioStruct TriggerScen;

namespace {

// The deferred delete list (0x00AC0CDC) of the triggers and tags.
TypeList<TriggerClass *> ExpiredTriggers;
TypeList<TagClass *> ExpiredTags;

// HouseClass +0x3C, by house ArrayIndex (the houses are at most 32).
enum { MAX_HOUSES = 32 };
TypeList<TagClass *> HouseTriggerLists[MAX_HOUSES];
TypeList<TagClass *> NoHouseTriggers;

}  // namespace

// ---------------------------------------------------------------------------
// The timer of the triggers and the mission timer.

void TriggerTimer::Set(int frames)
{
    Start = Frame;
    Left = frames;
}

int TriggerTimer::Remaining(void) const
{
    int left = Left;
    if (Start != -1) {
        int elapsed = Frame - Start;
        if (left <= elapsed)
            return 0;
        left -= elapsed;
    }
    return left;
}

// game.exe 0x006B32C0 (the mission timer stopped: the time left kept)
void TriggerTimer::Stop(void)
{
    Left = Remaining();
    Start = -1;
}

void TriggerTimer::Start_Timer(void)
{
    if (Start == -1)
        Start = Frame;
}

// game.exe 0x00724A70
int Waypoint_From_Name(char const *name)
{
    if (name == 0 || !isalpha((unsigned char)name[0]))
        return -1;
    int index = toupper((unsigned char)name[0]) - 'A';
    if (isalpha((unsigned char)name[1]))
        return toupper((unsigned char)name[1]) - 'A' + 26 + index * 26;
    return index;
}

// game.exe 0x004ED760
HouseClass *House_By_Country(int country)
{
    for (int i = 0; i < Houses.Count(); i++)
        if (Houses[i]->Type != 0 && Houses[i]->Type->ArrayIndex == country)
            return Houses[i];
    return 0;
}

// ---------------------------------------------------------------------------
// TriggerClass

// game.exe 0x006ED220
TriggerClass::TriggerClass(TriggerTypeClass *type) :
    Type(type),
    Next(0),
    Destroyed(false),
    Occurred(0),
    Enabled(true)
{
    Timer.Start = Frame;
    Timer.Unused = 0;
    Timer.Left = 0;
    Triggers.Add(this);
    if (Type != 0) {
        Reset_Timers();
        int difficulty = Scen.Difficulty;
        if (!Type->Enabled || (difficulty == 0 && !Type->Easy) || (difficulty == 1 && !Type->Normal)
            || (difficulty == 2 && !Type->Hard))
            Enabled = false;
    }
}

TriggerClass::~TriggerClass(void)
{
    Triggers.Remove(this);
    ExpiredTriggers.Remove(this);
}

HouseClass *TriggerClass::House(void) const
{
    if (Type == 0 || Type->House == 0)
        return 0;
    return House_By_Country(Type->House->ArrayIndex);
}

// game.exe 0x006ED680
void TriggerClass::Reset_Timers(void)
{
    unsigned bit = 0;
    for (TEventClass const *event = Type->FirstEvent; event != 0; event = event->Next, bit++) {
        if (event->Kind == TEVENT_ELAPSED_TIME) {
            Timer.Start = Frame;
            Timer.Left = event->Value * 15;
            Occurred &= ~(1u << (bit & 0x1F));
        }
        if (event->Kind == TEVENT_RANDOM_DELAY) {
            int random = Scen.Random.Random_Ranged(0, event->Value);
            Timer.Start = Frame;
            Timer.Left = (event->Value / 2 + random) * 15;
            Occurred &= ~(1u << (bit & 0x1F));
        }
    }
}

// game.exe 0x006ED740
bool TriggerClass::Register_Event(int event, ObjectClass *object, bool forced, bool persistent, TechnoClass *source)
{
    if (!Enabled || Destroyed)
        return false;
    bool result = true;
    if (!forced) {
        unsigned bit = 0;
        for (TEventClass const *ev = Type->FirstEvent; ev != 0; ev = ev->Next, bit++) {
            unsigned mask = 1u << (bit & 0x1F);
            bool met = (Occurred & mask) != 0;
            if (!met) {
                // The exe passes the persistence flag's address as Check's
                // flag: an object event that happened sets it for the rest.
                if (ev->Check((TEventType)event, House(), object, Timer, &persistent, source))
                    met = true;
                else
                    result = false;
            }
            // Only object events are kept (0x006ED7D5: 0x006E6CF0 and
            // 0x006E6D50); a variable or a building count is asked again
            // every time (YR ALL01's power plant checks, repeating tags
            // with a "local cleared" event, fired every frame before).
            if (met && persistent && TEventClass::Is_Object_Event_Kind(ev->Kind)
                && TEventClass::Is_Persistent_Kind(ev->Kind))
                Occurred |= mask;
        }
        if (!result)
            return false;
    }
    if (persistent)
        Reset_Timers();
    return result;
}

// game.exe 0x006ED830
bool TriggerClass::Fire_Actions(ObjectClass *object, CellStruct const &cell)
{
    if (!Enabled || Destroyed)
        return false;
    bool any = false;
    HouseClass *house = House();
    RA2Log("Trigger fired: frame %d \"%s\" (%s)", Frame, Type->Name, Type->ID);
    Campaign_Play_Trigger_Fired(Type->Name);  // campaign pass: the scripted player's waits
    for (TActionClass *action = Type->FirstAction; action != 0; action = action->Next) {
        TriggerScen.TriggerFires++;
        if (action->Execute(house, object, this, cell))
            any = true;
        // An action may have destroyed this trigger (Destroyed is only a
        // mark, the object stays until the deferred delete).
    }
    return any;
}

// game.exe 0x006ED990
void TriggerClass::Destroy(void)
{
    if (Destroyed)
        return;
    Destroyed = true;
    Queue_Expired_Trigger(this);
}

// game.exe 0x006EDB60
void TriggerClass::Enable(void)
{
    Enabled = true;
    Reset_Timers();
}

// ---------------------------------------------------------------------------
// The variables (Scen +0x1210 globals, +0x1A3A locals).

// game.exe 0x006612C0
bool Set_Global_Variable(int index, bool value)
{
    if ((unsigned)index > 0x31u)
        return false;
    bool old = Scen.Variables[index].Value;
    if (old != value) {
        Scen.Variables[index].Value = value;
        TriggerScen.VariableChanged = true;
        // 0x006B4220: the tags' triggers waiting on the variable restart
        // their timers.
        for (int i = 0; i < Tags.Count(); i++)
            for (TriggerClass *trigger = Tags[i]->FirstTrigger; trigger != 0; trigger = trigger->Next)
                if (trigger->Type->Has_Global_Event(index))
                    trigger->Reset_Timers();
    }
    return old;
}

// game.exe 0x00661560
bool Set_Local_Variable(int index, bool value)
{
    if ((unsigned)index > 0x31u)
        return false;
    bool old = TriggerScen.LocalValues[index];
    if (old != value) {
        TriggerScen.LocalValues[index] = value;
        TriggerScen.VariableChanged = true;
        // 0x006B4250
        for (int i = 0; i < Tags.Count(); i++)
            for (TriggerClass *trigger = Tags[i]->FirstTrigger; trigger != 0; trigger = trigger->Next)
                if (trigger->Type->Has_Local_Event(index))
                    trigger->Reset_Timers();
    }
    return old;
}

// ---------------------------------------------------------------------------
// The game loop's trigger work.

TypeList<TagClass *> &House_Triggers(HouseClass const *house)
{
    if (house == 0 || house->ArrayIndex < 0 || house->ArrayIndex >= MAX_HOUSES)
        return NoHouseTriggers;
    return HouseTriggerLists[house->ArrayIndex];
}

// game.exe 0x0053D890 (the trigger part)
void Triggers_AI(void)
{
    CellStruct none = No_Cell();
    // The exe's loop index is a global: a tag destroyed while springing
    // moves it back (the tag's destructor, 0x006B39F0).
    for (LogicTriggerIndex = 0; LogicTriggerIndex < LogicTriggers.Count(); LogicTriggerIndex++) {
        TagClass *tag = LogicTriggers[LogicTriggerIndex];
        if (TriggerScen.CrateTouched && tag->Spring(TEVENT_PICKUP_CRATE_ANY, 0, none, false, 0))
            continue;
        if (TriggerScen.VariableChanged) {
            if (tag->Spring(TEVENT_GLOBAL_SET, 0, none, false, 0))
                continue;
            if (tag->Spring(TEVENT_GLOBAL_CLEARED, 0, none, false, 0))
                continue;
            if (tag->Spring(TEVENT_LOCAL_SET, 0, none, false, 0))
                continue;
            if (tag->Spring(TEVENT_LOCAL_CLEARED, 0, none, false, 0))
                continue;
        }
        if (TriggerScen.AmbientChanged) {
            if (tag->Spring(TEVENT_AMBIENT_LIGHT_BELOW, 0, none, false, 0))
                continue;
            if (tag->Spring(TEVENT_AMBIENT_LIGHT_ABOVE, 0, none, false, 0))
                continue;
        }
        if (tag->Spring(TEVENT_ELAPSED_TIME, 0, none, false, 0))
            continue;
        if (tag->Spring(TEVENT_RANDOM_DELAY, 0, none, false, 0))
            continue;
        if (TriggerScen.MissionTimer.Start != -1 && TriggerScen.MissionTimer.Expired())
            tag->Spring(TEVENT_MISSION_TIMER_EXPIRED, 0, none, false, 0);
    }
    // The mission timer that ran out stops (0x0053D9C8..).
    if (TriggerScen.MissionTimer.Start != -1 && TriggerScen.MissionTimer.Expired()) {
        TriggerScen.MissionTimer.Stop();
        TriggerScen.MissionTimer.Start = -1;
    }
    TriggerScen.VariableChanged = false;
    TriggerScen.Flag222D = false;
    TriggerScen.AmbientChanged = false;
    TriggerScen.CrateTouched = false;
}

// game.exe 0x004E4B72 (in HouseClass::AI)
void House_Triggers_AI(HouseClass *house)
{
    if ((Frame & 7) != 0)
        return;
    TypeList<TagClass *> &list = House_Triggers(house);
    CellStruct none = No_Cell();
    for (int i = list.Count() - 1; i >= 0; i--)
        if (i < list.Count())
            list[i]->Spring(TEVENT_ANY, 0, none, false, 0);
}

// game.exe 0x006ECF10
void Delete_Expired_Triggers(void)
{
    // The tags first: a tag's destructor queues its triggers.
    while (ExpiredTags.Count() > 0) {
        TagClass *tag = ExpiredTags[0];
        ExpiredTags.Remove(tag);
        delete tag;
    }
    while (ExpiredTriggers.Count() > 0) {
        TriggerClass *trigger = ExpiredTriggers[0];
        ExpiredTriggers.Remove(trigger);
        // Out of its tag's list.
        for (int i = 0; i < Tags.Count(); i++) {
            TagClass *tag = Tags[i];
            if (tag->FirstTrigger == trigger) {
                tag->FirstTrigger = trigger->Next;
                break;
            }
            bool found = false;
            for (TriggerClass *t = tag->FirstTrigger; t != 0; t = t->Next)
                if (t->Next == trigger) {
                    t->Next = trigger->Next;
                    found = true;
                    break;
                }
            if (found)
                break;
        }
        delete trigger;
    }
}

void Queue_Expired_Tag(TagClass *tag)
{
    if (ExpiredTags.Index_Of(tag) < 0)
        ExpiredTags.Add(tag);
}

void Queue_Expired_Trigger(TriggerClass *trigger)
{
    if (ExpiredTriggers.Index_Of(trigger) < 0)
        ExpiredTriggers.Add(trigger);
}

// game.exe 0x0065D370 (the trigger part)
void Clear_Scenario_Triggers(void)
{
    Clear_Teams();
    ExpiredTags.Clear();
    LogicTriggers.Clear();
    MapTriggers.Clear();
    for (int i = 0; i < MAX_HOUSES; i++)
        HouseTriggerLists[i].Clear();
    NoHouseTriggers.Clear();
    while (Tags.Count() > 0)
        delete Tags[Tags.Count() - 1];
    while (Triggers.Count() > 0)
        delete Triggers[Triggers.Count() - 1];
    ExpiredTriggers.Clear();
    ExpiredTags.Clear();
    Clear_Cell_Tags();
    TagTypeClass::Clear_All();
    TriggerTypeClass::Clear_All();
    AITriggerTypeClass::Clear_All();
    TeamTypeClass::Clear_All();
    ScriptTypeClass::Clear_All();
    TaskForceClass::Clear_All();
    LogicTriggerIndex = 0;
    MapTriggerIndex = 0;
    TriggerScen.MissionTimer.Clear();
    TriggerScen.MissionTimer.Start = -1;
    TriggerScen.MissionTimerText = L"";
    memset(TriggerScen.MissionTimerLabel, 0, sizeof(TriggerScen.MissionTimerLabel));
    memset(TriggerScen.LocalValues, 0, sizeof(TriggerScen.LocalValues));
    TriggerScen.CrateTouched = false;
    TriggerScen.Flag222D = false;
    TriggerScen.VariableChanged = false;
    TriggerScen.AmbientChanged = false;
    TriggerScen.InputLocked = false;
    TriggerScen.TriggerFires = 0;
}

// game.exe 0x0065EB40 (the readers of 0x0065F4A4..)
void Read_Scenario_Triggers(CCINIClass &map)
{
    CCINIClass *ai = AIINI;
    if (ai != 0)
        TeamTypeClass::Read_All(*ai, true);
    TeamTypeClass::Read_All(map, false);
    if (ai != 0)
        ScriptTypeClass::Read_All(*ai, true);
    ScriptTypeClass::Read_All(map, false);
    if (ai != 0)
        TaskForceClass::Read_All(*ai, true);
    TaskForceClass::Read_All(map, false);
    TriggerTypeClass::Read_All(map);
    TagTypeClass::Read_All(map);
    if (ai != 0)
        AITriggerTypeClass::Read_All(*ai, true);
    AITriggerTypeClass::Read_All(map, false);
    // 0x006C0220
    for (int i = 0; i < TeamTypes.Count(); i++)
        TeamTypes[i]->Process_Task_Force();
    int events = 0;
    int actions = 0;
    for (int i = 0; i < TriggerTypes.Count(); i++) {
        for (TEventClass const *e = TriggerTypes[i]->FirstEvent; e != 0; e = e->Next)
            events++;
        for (TActionClass const *a = TriggerTypes[i]->FirstAction; a != 0; a = a->Next)
            actions++;
    }
    RA2Log("Read_Scenario_Triggers: %d team types, %d script types, %d task forces, %d trigger types "
           "(%d events, %d actions), %d tag types, %d AI trigger types",
           TeamTypes.Count(), ScriptTypes.Count(), TaskForces.Count(), TriggerTypes.Count(), events, actions,
           TagTypes.Count(), AITriggerTypes.Count());
}

// game.exe 0x0065CDD0 (the tag part)
void Attach_Scenario_Triggers(void)
{
    ScenarioLoading++;
    for (int i = 0; i < TagTypes.Count(); i++) {
        TagTypeClass *type = TagTypes[i];
        unsigned bits = type->Attaches();
        if ((bits & ATTACH_MAP) != 0)
            MapTriggers.Add(TagClass::Get_Instance(type));
        if ((bits & ATTACH_LOGIC) != 0)
            LogicTriggers.Add(TagClass::Get_Instance(type));
        if ((bits & ATTACH_HOUSE) != 0) {
            TagClass *tag = TagClass::Get_Instance(type);
            // The house of the chain's first trigger type's country.
            TriggerTypeClass const *trigger = type->FirstTrigger;
            HouseClass *house = trigger != 0 && trigger->House != 0 ? House_By_Country(trigger->House->ArrayIndex) : 0;
            if (house != 0)
                House_Triggers(house).Add(tag);
        }
    }
    ScenarioLoading--;
    for (int i = 0; i < TagTypes.Count(); i++) {
        TagTypeClass const *type = TagTypes[i];
        if (!type->Has_Allow_Win())
            continue;
        TriggerTypeClass const *trigger = type->FirstTrigger;
        HouseClass *house = trigger != 0 && trigger->House != 0 ? House_By_Country(trigger->House->ArrayIndex) : 0;
        if (house != 0)
            house->AllowWinBlockers++;
    }
    Log_Trigger_Summary();
}

// game.exe 0x0065D1F0.. (the ore twinkle of Read_Scenario's fill-in)
void Scenario_Ore_Twinkle(void)
{
    AnimTypeClass *twinkle = Rule.Anims[RulesClass::AV_ORE_TWINKLE];  // [AudioVisual] OreTwinkle
    if (twinkle == 0)
        return;
    int draws = 0;
    int made = 0;
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
        // CellClass::GetContainedTiberiumValue (0x0047A230): the tiberium's
        // Value times the frame + 1; non-zero for every tiberium overlay
        // (the RA2 tiberiums all have a Value).
        if (TiberiumClass::From_Overlay(cell->OverlayTypeIndex) == -1)
            continue;
        draws++;
        if (Scen.Random.Random_Ranged(0, TriggerRules.OreTwinkleChance - 1) == 0)
            made++;
    }
    if (made != 0)
        RA2Log("unported: %d ore twinkle anims (AnimClass, %d draws)", made, draws);
}

void Log_Trigger_Summary(void)
{
    int house = 0;
    for (int i = 0; i < MAX_HOUSES; i++)
        house += HouseTriggerLists[i].Count();
    int enabled = 0;
    for (int i = 0; i < Triggers.Count(); i++)
        if (Triggers[i]->Enabled)
            enabled++;
    RA2Log("Triggers: %d tags, %d triggers (%d enabled), %d logic, %d map, %d house tags, %d tagged cells",
           Tags.Count(), Triggers.Count(), enabled, LogicTriggers.Count(), MapTriggers.Count(), house,
           Tagged_Cell_Count());
}

// RulesClass::Process's numbers the triggers and teams read.
void Read_Trigger_Rules(CCINIClass &ini)
{
    TriggerRules.RevealTriggerRadius = ini.Get_Int("General", "RevealTriggerRadius", TriggerRules.RevealTriggerRadius);
    TriggerRules.CampaignMoneyDeltaEasy =
        ini.Get_Int("General", "CampaignMoneyDeltaEasy", TriggerRules.CampaignMoneyDeltaEasy);
    TriggerRules.CampaignMoneyDeltaHard =
        ini.Get_Int("General", "CampaignMoneyDeltaHard", TriggerRules.CampaignMoneyDeltaHard);
    TriggerRules.DissolveUnfilledTeamDelay =
        ini.Get_Int("General", "DissolveUnfilledTeamDelay", TriggerRules.DissolveUnfilledTeamDelay);
    TriggerRules.MaxIQLevels = ini.Get_Int("IQ", "MaxIQLevels", TriggerRules.MaxIQLevels);
    TriggerRules.OreTwinkleChance = ini.Get_Int("AudioVisual", "OreTwinkleChance", TriggerRules.OreTwinkleChance);
    TriggerRules.CloseEnough = ini.Get_Lepton("General", "CloseEnough", TriggerRules.CloseEnough);
}

// ---------------------------------------------------------------------------
// Phase 7: save games (docs/findings.md "Save games: houses and scenario
// logic").

TriggerClass::TriggerClass(NoInitClass const &x) :
    AbstractClass(x),
    Type(0),
    Next(0),
    Destroyed(false),
    Occurred(0),
    Enabled(true)
{
    Timer.Clear();
}

// game.exe 0x006EDAD0 / 0x006EDB40: type (+0x24) and the tag's next trigger
// (+0x28) swizzled; the timer (CDTimerClass +0x30), the events met
// (+0x3C), enabled (+0x40).
void TriggerClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    image.Ptr(0x24, Type);
    image.Ptr(0x28, Next);
    image.Bool(0x2C, Destroyed);
    image.I32(0x30, Timer.Start);
    image.I32(0x34, Timer.Unused);
    image.I32(0x38, Timer.Left);
    image.U32(0x3C, Occurred);
    image.Bool(0x40, Enabled);
}

void TriggerClass::Persist_Loaded(void)
{
    if (Triggers.Index_Of(this) < 0)
        Triggers.Add(this);
}

PERSIST_FACTORY(TriggerClass, RTTI_TRIGGER);
