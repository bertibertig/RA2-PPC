// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The event system of Westwood's audio library in game.exe 1.006: event
// types (one per SOUND.INI section, VocClass), the events played from
// them, and the event manager that starts them on the device's channels.
// File name inferred.
//
// Partial: the types are complete as SOUND.INI fills them in; the event
// manager (0x004041B0, with 0x004055D0, 0x004046E0, 0x00404890, ...) is
// reduced to what global sounds need: an event starts on the next
// service pass with a sample of its type (RANDOM: a random one, else in
// turn), on a free channel or on the channel of a lower-priority event,
// at most Limit events of a type at once (the oldest ends), and ends with
// its channel. Positional sounds, delays, loops, attack/decay and the
// frequency shift are not ported (in-game).

#include "Audio.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "ra2_platform.h"

// game.exe 0x004063C0 creates them (0x148 bytes).
struct AudioEventTypeClass {
    AudioEventTypeClass *Next;
    bool Valid;                 // +0x0C a missing sample clears it
    unsigned TypeFlags;         // +0x10 0x00406880
    int MaxSamples;             // +0x14 32
    AudioLevelClass Volume;     // +0x18 (current at +0x1C)
    int Priority;               // +0x40 LOWEST 0 .. CRITICAL 4
    int Playing;                // +0x44 events of this type this pass
    int Limit;                  // +0x48
    int Range;                  // +0x50
    float RangeFactor;          // +0x54 0.2
    char Name[32];              // +0x6C
    int Samples[32];            // +0xB4
    int SampleCount;            // +0x134
    int MinVolume;              // 0..0x4000
    unsigned Control;           // 0x00406830
    int NextSample;             // the next one for a non-RANDOM type
};

// game.exe 0x00405170 takes them from a pool (0x280 bytes each).
struct AudioEventClass {
    bool Used;
    unsigned Flags;              // +0x18 bit 0 dead
    int State;                   // +0x1C 0 new, 1 playing, 3 fading, 4 dead (inferred)
    AudioEventTypeClass *Type;   // +0x24
    AudioLevelClass Volume;      // +0xB8
    AudioLevelClass Pan;
    int Serial;                  // +0x138
    AudioChannelClass *Channel;
    AudioSampleClass *Sample;
};

namespace {

const int MaxEvents = 64;  // the pool has 200 blocks of 0x2000 bytes ("event mempool size = 64000")
AudioEventClass Events[MaxEvents];
AudioEventTypeClass *EventTypes = 0;     // the list 0x004072F0 walks
AudioDeviceClass *EventDevice = 0;       // 0x00830FB4
AudioIDXData *EventIndex = 0;            // 0x00830FAC
bool EventsReady = false;                // 0x00830FBC
bool EventsOn = false;                   // 0x00830FB8
bool EventsEnabled = true;               // 0x007CCBD8
bool EventsBusy = false;                 // 0x00830FCC
bool EventsPaused = false;
int EventSerial = 0;                     // 0x007CCBDC
int EventCount = 0, EventPeak = 0;       // 0x00830FA4, 0x00830FA8

void End_Event(AudioEventClass *event)
{
    if (event->Channel != 0) {
        AudioChannelClass *channel = event->Channel;
        event->Channel = 0;
        channel->Owner = 0;
        channel->Stopped = 0;
        channel->Stop();
    }
    event->State = 4;
    event->Flags |= 1;
}

void Free_Event(AudioEventClass *event)
{
    event->Used = false;
    EventCount--;
}

// The channel ended (its Stopped callback, from the mixer).
void Event_Channel_Stopped(AudioChannelClass *channel)
{
    AudioEventClass *event = (AudioEventClass *)channel->Owner;
    channel->Owner = 0;
    channel->Stopped = 0;
    if (event != 0) {
        event->Channel = 0;
        event->State = 4;
        event->Flags |= 1;
    }
}

// A channel for `event`: a free one, else the one of the playing event of
// the lowest priority below its own.
AudioChannelClass *Find_Channel(AudioEventClass *event)
{
    AudioChannelClass *channel = EventDevice->Free_Channel();
    if (channel != 0)
        return channel;
    AudioEventClass *victim = 0;
    for (int i = 0; i < MaxEvents; i++) {
        AudioEventClass *other = &Events[i];
        if (!other->Used || other->Channel == 0 || other->Type->Priority >= event->Type->Priority)
            continue;
        if (victim == 0 || other->Type->Priority < victim->Type->Priority)
            victim = other;
    }
    if (victim == 0)
        return 0;
    channel = victim->Channel;
    End_Event(victim);
    return channel;
}

bool Start_Event(AudioEventClass *event)
{
    AudioEventTypeClass *type = event->Type;
    if (type->SampleCount == 0 || EventIndex == 0)
        return false;
    int choice;
    if ((type->Control & 2) != 0 || type->SampleCount > 1) {
        choice = (type->Control & 2) != 0 ? Audio_Random_Ranged(0, type->SampleCount - 1)
                                           : type->NextSample++ % type->SampleCount;
    } else {
        choice = 0;
    }
    AudioSampleClass *sample = EventIndex->Load_Sample(type->Samples[choice]);
    if (sample == 0)
        return false;
    AudioChannelClass *channel = Find_Channel(event);
    if (channel == 0)
        return false;
    channel->Owner = event;
    channel->Stopped = Event_Channel_Stopped;
    channel->Data_Done = 0;
    channel->Get_More_Data = 0;
    channel->Category = SoundAttribs;
    channel->Attribs.Volume.Set(event->Volume.Target_Value());
    channel->Attribs.Volume.Update();
    channel->Attribs.Pan.Set(event->Pan.Target_Value());
    channel->Attribs.Pan.Update();
    channel->Attribs.Pitch.Set(100);
    channel->Attribs.Pitch.Update();
    event->Channel = channel;
    event->Sample = sample;
    if (!channel->Start(sample)) {
        event->Channel = 0;
        channel->Owner = 0;
        channel->Stopped = 0;
        return false;
    }
    event->State = 1;
    RA2Log("audio: event %s plays %s", type->Name, EventIndex->Sample_Name(type->Samples[choice]));
    return true;
}

} // namespace

// game.exe 0x00403EB0
bool Audio_Events_Init(AudioDeviceClass *device, AudioIDXData *index)
{
    EventIndex = index;
    EventDevice = device;
    EventCount = EventPeak = 0;
    EventsOn = true;
    EventsEnabled = true;
    memset(Events, 0, sizeof(Events));
    if (EventIndex != 0)
        RA2Log("event mempool size = %d", 64000);
    if (EventIndex == 0 || EventDevice == 0)
        return false;
    EventsReady = true;
    return true;
}

// game.exe 0x00403F80
void Audio_Events_Shutdown(void)
{
    Audio_Events_Stop_All();
    while (EventTypes != 0) {
        AudioEventTypeClass *next = EventTypes->Next;
        delete EventTypes;
        EventTypes = next;
    }
    EventsReady = false;
}

// game.exe 0x004063C0: the event type of that name, made when new (the
// defaults: priority NORMAL, limit 3, range 10).
AudioEventTypeClass *Audio_Event_Type(char const *name)
{
    if (!EventsOn)
        return 0;
    for (AudioEventTypeClass *type = EventTypes; type != 0; type = type->Next)
        if (_stricmp(name, type->Name) == 0)
            return type;
    AudioEventTypeClass *type = new AudioEventTypeClass;
    memset(type, 0, sizeof(*type));
    type->Valid = true;
    type->TypeFlags = 0;
    type->MaxSamples = 32;
    type->Limit = 3;
    type->Priority = 2;
    type->Range = 10;
    type->RangeFactor = 0.2f;
    type->Volume.Init(0x4000);
    strncpy(type->Name, name, 31);
    type->Name[31] = '\0';
    // appended (0x00407350)
    AudioEventTypeClass **tail = &EventTypes;
    while (*tail != 0)
        tail = &(*tail)->Next;
    *tail = type;
    return type;
}

// game.exe 0x004064B0: a sample by name ('$' and '#' prefixes skipped);
// a missing sample is logged and makes the type invalid.
bool Audio_Event_Type_Add_Sample(AudioEventTypeClass *type, char const *name)
{
    if (type->SampleCount == 32)
        return false;
    if (EventsOn && EventIndex != 0) {
        while (*name == '$' || *name == '#')
            name++;
        int index = EventIndex->FindSampleIndex(name);
        if (index != -1) {
            type->Samples[type->SampleCount++] = index;
            return true;
        }
        RA2Log("Missing sample %s", name);
        type->Valid = false;
    }
    return true;
}

// game.exe 0x00406560
void Audio_Event_Type_Set_Volume(AudioEventTypeClass *type, int volume)
{
    type->Volume.Set(volume);
    type->Volume.Update();
}

// game.exe 0x00406600 (0.0..1.0)
void Audio_Event_Type_Set_Min_Volume(AudioEventTypeClass *type, float volume)
{
    type->MinVolume = (int)(volume * 16384.0f);
}

// game.exe 0x00406550
void Audio_Event_Type_Set_Priority(AudioEventTypeClass *type, int priority)
{
    type->Priority = priority;
}

// game.exe 0x004065E0
void Audio_Event_Type_Set_Limit(AudioEventTypeClass *type, int limit)
{
    type->Limit = limit;
}

// game.exe 0x004065F0
void Audio_Event_Type_Set_Range(AudioEventTypeClass *type, int range)
{
    type->Range = range;
}

// game.exe 0x00406580
void Audio_Event_Type_Set_Control(AudioEventTypeClass *type, unsigned control)
{
    type->Control = control;
}

// game.exe 0x004065D0
void Audio_Event_Type_Set_Type(AudioEventTypeClass *type, unsigned flags)
{
    type->TypeFlags = flags;
}

bool Audio_Event_Type_Valid(AudioEventTypeClass const *type)
{
    return type != 0 && type->Valid;
}

// game.exe 0x00405150
char const *Audio_Event_Type_Name(AudioEventTypeClass const *type)
{
    return type->Name;
}

// Port only (perf, Phase 5): on the G3 the first play of each sample read
// it from audio.bag in the frame (2-21 ms each, 200 ms in the first
// seconds of a battle). No Random draw, no event; only the cache fills.
void Audio_Event_Type_Preload(AudioEventTypeClass const *type)
{
    if (type == 0 || EventIndex == 0)
        return;
    for (int i = 0; i < type->SampleCount; i++)
        EventIndex->Load_Sample(type->Samples[i]);
}

namespace {

struct Token {
    char const *Name;
    unsigned Value;
};

// 0x007CCAE8, 0x007CCB90, 0x007CCB18 (the token tables of the parsers).
const Token PriorityTokens[] = {{"LOWEST", 0}, {"LOW", 1}, {"NORMAL", 2}, {"HIGH", 3}, {"CRITICAL", 4}, {0, 0}};
const Token ControlTokens[] = {{"ALL", 4},       {"LOOP", 1},    {"RANDOM", 2}, {"PREDELAY", 8}, {"INTERRUPT", 0x10},
                               {"ATTACK", 0x20}, {"DECAY", 0x40}, {"AMBIENT", 0x80}, {0, 0}};
const Token TypeTokens[] = {{"AMBIENT", 0x1000}, {"VIOLENT", 1},       {"MOVEMENT", 2},    {"QUIET", 4},
                            {"LOUD", 8},         {"GLOBAL", 0x10},     {"SCREEN", 0x20},   {"LOCAL", 0x40},
                            {"PLAYER", 0x80},    {"NORMAL", 0},        {"GUN_SHY", 0x200}, {"NOISE_SHY", 0x100},
                            {"UNSHROUD", 0x400}, {"SHROUD", 0x800},    {0, 0}};

Token const *Find_Token(Token const *table, char const *name)
{
    for (; table->Name != 0; table++)
        if (_stricmp(table->Name, name) == 0)
            return table;
    return table;
}

} // namespace

// game.exe 0x004067E0
bool Audio_Parse_Priority(char const *token, int *priority)
{
    Token const *found = Find_Token(PriorityTokens, token);
    if (priority != 0)
        *priority = (int)found->Value;
    return found->Name != 0;
}

// game.exe 0x00406830: one Control= token, or-ed in.
bool Audio_Parse_Control(char const *token, unsigned *control)
{
    Token const *found = Find_Token(ControlTokens, token);
    if (control != 0)
        *control |= found->Value;
    return found->Name != 0;
}

// game.exe 0x00406880: one Type= token, or-ed in; GLOBAL/SCREEN/LOCAL/
// PLAYER-like tokens replace SCREEN and LOCAL (0x60), UNSHROUD/SHROUD
// replace each other (0xC00).
bool Audio_Parse_Type(char const *token, unsigned *type)
{
    Token const *found = Find_Token(TypeTokens, token);
    if (type != 0) {
        if (found->Value & 0x60)
            *type &= ~0x60u;
        else if (found->Value & 0xC00)
            *type &= ~0xC00u;
        *type |= found->Value;
    }
    return found->Name != 0;
}

// game.exe 0x00405170: a new event of `type` (it starts on the next
// service pass), or NULL.
AudioEventClass *Audio_Event_Create(AudioEventTypeClass *type)
{
    if (!EventsEnabled || !EventsReady || type == 0 || !type->Valid)
        return 0;
    AudioEventClass *event = 0;
    for (int i = 0; i < MaxEvents && event == 0; i++)
        if (!Events[i].Used)
            event = &Events[i];
    if (event == 0) {
        // the dead ones go back to the pool first
        for (int i = 0; i < MaxEvents; i++)
            if (Events[i].Used && (Events[i].Flags & 1))
                Free_Event(&Events[i]);
        for (int i = 0; i < MaxEvents && event == 0; i++)
            if (!Events[i].Used)
                event = &Events[i];
        if (event == 0)
            return 0;
    }
    memset(event, 0, sizeof(*event));
    event->Used = true;
    event->Type = type;
    event->State = 0;
    event->Volume.Init(0x4000);
    event->Pan.Init(0x2000);
    event->Serial = EventSerial++;
    if (++EventCount > EventPeak)
        EventPeak = EventCount;
    return event;
}

// game.exe 0x00405300
void Audio_Event_Stop(AudioEventClass *event)
{
    if (event != 0 && event->Used)
        End_Event(event);
}

// game.exe 0x004061E0 (AudioController::AdjustAudioEventVolume's store):
// the volume times the type's (0..0x4000); fading events ramp to it.
void Audio_Event_Set_Volume(AudioEventClass *event, int volume)
{
    if (volume > 0x4000)
        volume = 0x4000;
    if (volume < 0)
        volume = 0;
    int level = (event->Type->Volume.Value() * volume) >> 14;
    if (event->State == 3) {
        event->Volume.Adjust(level);
    } else {
        event->Volume.Set(level);
        event->Volume.Update();
    }
}

// game.exe 0x00406280 (AudioController::AdjustAudioEventPanning's store)
void Audio_Event_Set_Pan(AudioEventClass *event, int pan)
{
    if (event->State == 3) {
        event->Pan.Adjust(pan);
    } else {
        event->Pan.Set(pan);
        event->Pan.Update();
    }
}

// game.exe 0x004041B0 (partial, see the file comment): the dead events go
// back to the pool, the types over their limit lose their oldest events,
// the new events start.
void Audio_Events_AI(void)
{
    if (!EventsOn || EventsBusy || EventsPaused)
        return;
    EventsBusy = true;
    for (AudioEventTypeClass *type = EventTypes; type != 0; type = type->Next)
        type->Playing = 0;
    for (int i = 0; i < MaxEvents; i++) {
        AudioEventClass *event = &Events[i];
        if (!event->Used)
            continue;
        if (event->Flags & 1) {
            Free_Event(event);
            continue;
        }
        if (event->Channel != 0) {
            event->Volume.Update();
            event->Pan.Update();
            event->Channel->Attribs.Volume.Set(event->Volume.Value());
            event->Channel->Attribs.Pan.Set(event->Pan.Value());
        }
        event->Type->Playing++;
    }
    // Over the limit: the oldest events of the type end.
    for (AudioEventTypeClass *type = EventTypes; type != 0; type = type->Next) {
        while (type->Limit != 0 && type->Playing > type->Limit) {
            AudioEventClass *oldest = 0;
            for (int i = 0; i < MaxEvents; i++) {
                AudioEventClass *event = &Events[i];
                if (event->Used && !(event->Flags & 1) && event->Type == type &&
                    (oldest == 0 || event->Serial < oldest->Serial))
                    oldest = event;
            }
            if (oldest == 0)
                break;
            End_Event(oldest);
            type->Playing--;
        }
    }
    for (int i = 0; i < MaxEvents; i++) {
        AudioEventClass *event = &Events[i];
        if (event->Used && !(event->Flags & 1) && event->State == 0 && !Start_Event(event))
            End_Event(event);
    }
    EventsBusy = false;
}

// game.exe 0x00404FB0
void Audio_Events_Pause(void)
{
    EventsPaused = true;
}

// game.exe 0x00405020
void Audio_Events_Resume(void)
{
    EventsPaused = false;
}

// game.exe 0x00404E50
void Audio_Events_Stop_All(void)
{
    for (int i = 0; i < MaxEvents; i++) {
        if (Events[i].Used) {
            End_Event(&Events[i]);
            Free_Event(&Events[i]);
        }
    }
}
