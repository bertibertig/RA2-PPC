// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The event system of Westwood's audio library in game.exe 1.006: event
// types (one per SOUND.INI section, VocClass), the events played from
// them, the AudioController handles the game keeps on its events, and the
// event manager that starts them on the device's channels. File name
// inferred (docs/findings.md, "Sounds in the battle (m6.3)").
//
// An event plays a sequence of its type's samples: an attack sample
// (Attack= first samples) once, then the body (every body sample with
// Control ALL, else one: a random one with RANDOM, else the first body
// sample), repeated with LOOP (Loop= times, 0 for ever), and a decay
// sample (Decay= last samples) at the end or when it is ended. A type
// with Delay= of 33 ms or more waits a random delay between its samples;
// PREDELAY and AMBIENT also before the first. FShift= and VShift= shift
// each event's pitch and volume by a random amount. Every random draw is
// the audio Randomizer's (0x00839218), never the scenario's.
//
// Port deviations (documented at each place): the events sit in a fixed
// pool of 64 (the exe's mempool holds 200, then operator new); an event
// takes its channel when its first sample starts, not when it is created
// (0x00405B60 in state 0); the per-pass priority table 0x00404E00 (which
// stops every event of a lower-priority type when no channel is free) is
// folded into Find_Channel's choice of the quietest lower-priority
// channel; without a delay the next sample goes to the channel through
// its Get_More_Data callback (gapless, as the exe's 0x00405AD0), with a
// delay the event waits and starts the next sample on a new pass.

#include "Audio.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "ra2_platform.h"

// game.exe 0x004063C0 creates them (0x148 bytes).
struct AudioEventTypeClass {
    AudioEventTypeClass *Next;
    bool Valid;                 // +0x0C a missing sample clears it
    unsigned Control;           // +0x10 0x00406830 tokens (LOOP 1, RANDOM 2, ALL 4, PREDELAY 8, INTERRUPT 0x10, ATTACK 0x20, DECAY 0x40, AMBIENT 0x80)
    unsigned TypeFlags;         // +0x14 0x00406880 tokens (GLOBAL 0x10, SCREEN 0x20, LOCAL 0x40, SHROUD 0x800, ...)
    AudioLevelClass Volume;     // +0x18 (current at +0x1C)
    int Priority;               // +0x40 LOWEST 0 .. CRITICAL 4
    int Playing;                // +0x44 events of this type this pass
    int Limit;                  // +0x48
    int Loop;                   // +0x4C 0x00406650 (0: for ever with LOOP)
    int Range;                  // +0x50 cells (x 60 pixels)
    float MinVolume;            // +0x54 0x00406600 (0.2 until SOUND.INI sets it)
    unsigned DelayMin;          // +0x58 0x00406610 ms
    unsigned DelayMax;          // +0x5C
    int FShiftMin;              // +0x60 0x00406620 percent of the rate
    int FShiftMax;              // +0x64
    int VShift;                 // +0x68 0x00406630 percent, 0..100
    char Name[32];              // +0x6C
    int Samples[32];            // +0xB4
    int SampleCount;            // +0x134
    int Attack;                 // +0x138 the first Attack samples are attack samples
    int Decay;                  // +0x13C the last Decay samples are decay samples
    // The type's list of this pass (+0x8C, built by the first loop of
    // 0x004041B0): its events, loudest first.
    AudioEventClass *List[64];
    int ListCount;
};

// game.exe 0x00405170 takes them from a pool (0x280 bytes each).
struct AudioEventClass {
    bool Used;
    unsigned Flags;              // +0x18 1 dead, 2 on its channel, 8 attack played, 0x10 decay played, 0x20 ending, 0x40 end requested
    int State;                   // +0x1C 0 new, 1 next sample, 2 waiting, 3 playing, 4 dead
    int NextState;               // +0x20 the state after the wait
    AudioEventTypeClass *Type;   // +0x24
    AudioChannelClass *Channel;  // +0xB0
    AudioLevelClass Volume;      // +0xB8 (current at +0xBC)
    AudioLevelClass Pan;
    int Serial;                  // +0x138 (0 once dead)
    unsigned Delay;              // +0x13C the wait after the sample that plays
    long long WaitUntil;         // +0x140 (the time left while paused)
    int Pitch;                   // +0x14C 100 + FShift
    int VolumeShift;             // +0x150 percent
    int PauseCount;              // +0x158 0x004053F0/0x00405440
    int Passes;                  // +0x26C the passes through the body begun
    int BodyPick;                // +0x274 the RANDOM body sample of the event
    int Queue[34];               // +0x1E8 the samples of the pass, in order
    int QueueCount;              // +0x268
    int QueuePos;                // +0x270
    AudioController *Controller; // +0x278
    AudioSampleClass *Sample;
};

namespace {

const int MaxEvents = 64;  // the pool has 200 blocks of 0x2000 bytes ("event mempool size = 64000")
AudioEventClass Events[MaxEvents];
// The events in creation order (the list 0x00830EA0; the exe appends).
AudioEventClass *Order[MaxEvents];
int OrderCount = 0;
AudioEventTypeClass *EventTypes = 0;     // the list 0x004072F0 walks
AudioDeviceClass *EventDevice = 0;       // 0x00830FB4
AudioIDXData *EventIndex = 0;            // 0x00830FAC (the AudioController magic is its address)
bool EventsReady = false;                // 0x00830FBC
bool EventsOn = false;                   // 0x00830FB8
bool EventsEnabled = true;               // 0x007CCBD8
bool EventsBusy = false;                 // 0x00830FCC
int EventSerial = 1;                     // 0x007CCBDC
int EventCount = 0, EventPeak = 0;       // 0x00830FA4, 0x00830FA8
char const ControllerMagic = 0;          // stands for &0x00830FAC

const unsigned MinDelay = 0x21;  // 33 ms: below it a type has no delay

bool Has_Delay(AudioEventTypeClass const *type)
{
    return type->DelayMax >= MinDelay;
}

void Remove_From_Order(AudioEventClass *event)
{
    for (int i = 0; i < OrderCount; i++) {
        if (Order[i] == event) {
            OrderCount--;
            for (int j = i; j < OrderCount; j++)
                Order[j] = Order[j + 1];
            return;
        }
    }
}

// game.exe 0x00404120: the event lets go of its channel (stopped first
// while its data plays).
void Release_Channel(AudioEventClass *event)
{
    AudioChannelClass *channel = event->Channel;
    if (channel == 0)
        return;
    event->Channel = 0;
    if (channel->Owner == event) {
        channel->Owner = 0;
        channel->Stopped = 0;
        channel->Get_More_Data = 0;
        if (event->Flags & 2)
            channel->Stop();
    }
    event->Flags &= ~2u;
}

// game.exe 0x00405300 (and the same steps inline in 0x004041B0 and
// 0x004055D0): the event ends at once.
void Kill_Event(AudioEventClass *event)
{
    if (event->Flags & 1)
        return;
    Release_Channel(event);
    event->State = 4;
    event->Serial = 0;
    event->Controller = 0;
    event->Flags |= 1;
}

// game.exe 0x00404DB0: back to the pool.
void Free_Event(AudioEventClass *event)
{
    Remove_From_Order(event);
    event->Used = false;
    event->Serial = 0;
    EventCount--;
}

int Body_Begin(AudioEventTypeClass const *type)
{
    return type->Attack;
}

int Body_End(AudioEventTypeClass const *type)
{
    return type->SampleCount - type->Decay;
}

// game.exe 0x00404B90 (with 0x00404890's choice for the gapless case):
// the samples of the next pass through the body, or false when the event
// has played all of its passes.
bool Build_Pass(AudioEventClass *event)
{
    AudioEventTypeClass *type = event->Type;
    if (event->Flags & 0x20)
        return false;
    bool loop = (type->Control & 1) != 0;
    if ((!loop && event->Passes >= 1) || (loop && type->Loop != 0 && event->Passes >= type->Loop))
        return false;
    event->QueueCount = 0;
    event->QueuePos = 0;
    if (type->Attack > 0 && !(event->Flags & 8))
        event->Queue[event->QueueCount++] = Audio_Random_Ranged(0, type->Attack - 1);
    int begin = Body_Begin(type);
    int end = Body_End(type);
    if (begin < end) {
        if (type->Control & 4) {
            // ALL: the body in order; RANDOM draws from the rest below.
            for (int i = begin; i < end && event->QueueCount < 34; i++)
                event->Queue[event->QueueCount++] = i;
        } else if (type->Control & 2) {
            if (event->Passes == 0)
                event->BodyPick = Audio_Random_Ranged(begin, end - 1);
            event->Queue[event->QueueCount++] = event->BodyPick;
        } else {
            event->Queue[event->QueueCount++] = begin;
        }
    }
    event->Passes++;
    return event->QueueCount > 0;
}

// game.exe 0x00404790 / 0x00404B90: the next sample of the event (an
// index into the type's samples), or -1.
int Next_Sample(AudioEventClass *event)
{
    AudioEventTypeClass *type = event->Type;
    if (event->QueuePos >= event->QueueCount && !Build_Pass(event)) {
        // The decay sample at the end.
        if ((type->Control & 0x40) && type->Decay > 0 && !(event->Flags & 0x10)) {
            event->Flags |= 0x10;
            return Audio_Random_Ranged(type->SampleCount - type->Decay, type->SampleCount - 1);
        }
        return -1;
    }
    if (event->QueuePos >= event->QueueCount)
        return -1;
    int pos = event->QueuePos;
    // ALL with RANDOM: a random one of the body samples left (the attack
    // sample stays first).
    if ((type->Control & 6) == 6) {
        int first = pos;
        if (type->Attack > 0 && !(event->Flags & 8) && pos == 0)
            first = pos + 1;
        if (pos == first && first < event->QueueCount) {
            int pick = Audio_Random_Ranged(first, event->QueueCount - 1);
            int swap = event->Queue[pos];
            event->Queue[pos] = event->Queue[pick];
            event->Queue[pick] = swap;
        }
    }
    event->QueuePos++;
    return event->Queue[pos];
}

bool More_After(AudioEventClass const *event)
{
    AudioEventTypeClass const *type = event->Type;
    if (event->QueuePos < event->QueueCount)
        return true;
    bool loop = (type->Control & 1) != 0;
    return loop && (type->Loop == 0 || event->Passes < type->Loop);
}

void Event_Channel_Stopped(AudioChannelClass *channel);
void Event_More_Data(AudioChannelClass *channel);

// The channel's levels from the event's (the exe multiplies the event's
// attributes in through the channel's +0x90; the port folds them in).
void Apply_Levels(AudioEventClass *event)
{
    AudioChannelClass *channel = event->Channel;
    if (channel == 0)
        return;
    int volume = event->Volume.Value();
    if (event->VolumeShift > 0)
        volume = volume * (0x4000 - (event->VolumeShift << 14) / 100) >> 14;
    channel->Attribs.Volume.Set(volume);
    channel->Attribs.Pan.Set(event->Pan.Value());
}

// game.exe 0x004035F0 with 0x00405B60: a free channel, else the busy
// channel of the lowest priority (the quietest among equals) when its
// priority is not above the event's.
AudioChannelClass *Find_Channel(AudioEventClass *event)
{
    AudioChannelClass *channel = EventDevice->Free_Channel();
    if (channel != 0)
        return channel;
    AudioEventClass *victim = 0;
    for (int i = 0; i < EventDevice->ChannelCount; i++) {
        AudioChannelClass *busy = EventDevice->Channels[i];
        if (busy->Reserved)
            continue;
        AudioEventClass *other = (AudioEventClass *)busy->Owner;
        if (other == 0 || other == event || other->Channel != busy)
            continue;
        if (victim == 0 || other->Type->Priority < victim->Type->Priority ||
            (other->Type->Priority == victim->Type->Priority &&
             busy->Attribs.Volume.Value() < victim->Channel->Attribs.Volume.Value()))
            victim = other;
    }
    if (victim == 0 || event->Type->Priority < victim->Type->Priority)
        return 0;
    channel = victim->Channel;
    Kill_Event(victim);
    return channel;
}

// game.exe 0x004054B0 (with the sample choice of 0x00404890/0x004046E0):
// the event's next sample starts on a channel. False when it has no
// sample left or no channel.
bool Start_Sample(AudioEventClass *event)
{
    if (EventIndex == 0)
        return false;
    AudioEventTypeClass *type = event->Type;
    int which = Next_Sample(event);
    if (which < 0 || which >= type->SampleCount)
        return false;
    AudioSampleClass *sample = EventIndex->Load_Sample(type->Samples[which]);
    if (sample == 0)
        return false;
    AudioChannelClass *channel = event->Channel;
    if (channel == 0 || channel->Owner != event) {
        channel = Find_Channel(event);
        if (channel == 0)
            return false;
    }
    event->Flags |= 8;
    channel->Owner = event;
    channel->Stopped = Event_Channel_Stopped;
    channel->Data_Done = 0;
    channel->Get_More_Data = Event_More_Data;
    channel->Category = SoundAttribs;
    event->Channel = channel;
    event->Sample = sample;
    event->Volume.Update();
    event->Pan.Update();
    Apply_Levels(event);
    channel->Attribs.Volume.Update();
    channel->Attribs.Pan.Update();
    channel->Attribs.Pitch.Set(event->Pitch);
    channel->Attribs.Pitch.Update();
    event->State = 3;
    event->Flags |= 2;
    if (!channel->Start(sample)) {
        event->Flags &= ~2u;
        event->Channel = 0;
        channel->Owner = 0;
        channel->Stopped = 0;
        channel->Get_More_Data = 0;
        return false;
    }
    if (Audio_Log_Enabled())
        RA2Log("audio: event %s plays %s", type->Name, EventIndex->Sample_Name(type->Samples[which]));
    return true;
}

// game.exe 0x00405AD0 (the channel's +0xB4): its data is used up. A type
// without a delay hands the next sample on at once; one with a delay
// draws the wait before the next.
void Event_More_Data(AudioChannelClass *channel)
{
    AudioEventClass *event = (AudioEventClass *)channel->Owner;
    if (event == 0 || event->Channel != channel || (event->Flags & 1))
        return;
    AudioEventTypeClass *type = event->Type;
    if (!Has_Delay(type)) {
        if (event->Flags & 0x60)
            return;
        int which = Next_Sample(event);
        if (which < 0 || which >= type->SampleCount || EventIndex == 0)
            return;
        AudioSampleClass *sample = EventIndex->Load_Sample(type->Samples[which]);
        if (sample == 0)
            return;
        event->Sample = sample;
        channel->Sample = sample;
        channel->Data = sample->Data;
        channel->DataSize = sample->Data != 0 ? sample->Size : 0;
        return;
    }
    bool more = More_After(event);
    if ((type->Control & 0x88) == 0 || more) {
        unsigned delay = (unsigned)Audio_Random_Ranged((int)type->DelayMin, (int)type->DelayMax);
        if (delay >= MinDelay)
            event->Delay = delay;
    }
}

// game.exe 0x00405A10 (the channel's +0xB8): the channel has stopped by
// itself. The event waits its delay, goes on with the next sample, or
// ends.
void Event_Channel_Stopped(AudioChannelClass *channel)
{
    AudioEventClass *event = (AudioEventClass *)channel->Owner;
    channel->Owner = 0;
    channel->Stopped = 0;
    channel->Get_More_Data = 0;
    if (event == 0 || event->Channel != channel)
        return;
    event->Channel = 0;
    event->Flags &= ~2u;
    if (event->State == 4)
        return;
    // The next sample (or the end: Start_Sample finds none) on the next
    // pass, after the wait if there is one.
    if (event->Delay == 0) {
        event->State = 1;
        return;
    }
    event->NextState = 1;
    if (event->PauseCount == 0)
        event->WaitUntil = Audio_Get_Time() + event->Delay;
    else
        event->WaitUntil = event->Delay;
    event->State = 2;
    event->Delay = 0;
}

// game.exe 0x004055D0: one event's state.
void Update_Event(AudioEventClass *event)
{
    if (!EventsEnabled)
        event->State = 4;
    AudioEventTypeClass *type = event->Type;
    switch (event->State) {
    case 0: {
        // New: its pitch and volume shift, the wait before the first
        // sample (PREDELAY, AMBIENT).
        if (type->SampleCount == 0 || !type->Valid) {
            Kill_Event(event);
            return;
        }
        event->Pitch = Audio_Random_Ranged(type->FShiftMin, type->FShiftMax) + 100;
        event->VolumeShift = Audio_Random_Ranged(0, type->VShift);
        event->State = 1;
        if ((type->Control & 0x88) == 0)
            return;
        int delay = Audio_Random_Ranged((type->Control & 0x80) ? (int)MinDelay : (int)type->DelayMin,
                                        (int)type->DelayMax);
        if (delay < (int)MinDelay)
            return;
        event->NextState = 1;
        if (event->PauseCount == 0)
            event->WaitUntil = Audio_Get_Time() + delay;
        else
            event->WaitUntil = delay;
        event->State = 2;
        return;
    }
    case 2:
        if (event->Flags & 0x40) {
            Kill_Event(event);
            return;
        }
        if (event->PauseCount != 0 || Audio_Get_Time() <= event->WaitUntil)
            return;
        event->State = event->NextState;
        if (event->State == 4)
            Kill_Event(event);
        return;
    case 3:
        // A sound that loops for ever ends once its controller has let go
        // of it.
        if ((type->Control & 1) && type->Loop == 0 && !(event->Flags & 0x20)) {
            AudioController *controller = event->Controller;
            if (controller == 0 || controller->Get_Event() != event) {
                Kill_Event(event);
                return;
            }
        }
        if (event->Flags & 0x40) {
            // Ended: the channel stops; a DECAY type plays its decay
            // sample first.
            event->Flags &= ~0x40u;
            Release_Channel(event);
            if ((type->Control & 0x40) && type->Decay > 0 && !(event->Flags & 0x10)) {
                event->QueueCount = event->QueuePos = 0;
                event->State = 1;
                if (event->PauseCount == 0 && !Start_Sample(event))
                    Kill_Event(event);
            } else {
                Kill_Event(event);
            }
        }
        return;
    default:
        return;
    }
}

// The first loop of 0x004041B0 for one event: into its type's list of
// the pass (loudest first; within a tenth of the type's volume an
// INTERRUPT type puts the new event before the playing ones, others after
// them); over the type's Limit the last one of the list ends.
void Rank_Event(AudioEventClass *event)
{
    AudioEventTypeClass *type = event->Type;
    int volume = event->Volume.Value();
    int band = type->Volume.Value() / 10;
    int at = type->ListCount;
    for (int i = 0; i < type->ListCount; i++) {
        AudioEventClass *other = type->List[i];
        int diff = other->Volume.Value() - volume;
        if (diff < 0)
            diff = -diff;
        if (diff < band) {
            if (type->Control & 0x10) {
                if (other->State != 0) {
                    at = i;
                    break;
                }
            } else if (other->State == 0) {
                at = i;
                break;
            }
        } else if (other->Volume.Value() < volume) {
            at = i;
            break;
        }
    }
    if (type->ListCount < 64) {
        for (int i = type->ListCount; i > at; i--)
            type->List[i] = type->List[i - 1];
        type->List[at] = event;
        type->ListCount++;
    }
    type->Playing++;
    if (type->Limit != 0 && type->Playing > type->Limit) {
        AudioEventClass *last = type->List[type->ListCount - 1];
        type->ListCount--;
        Kill_Event(last);
        type->Playing--;
    }
}

} // namespace

// ---------------------------------------------------------------------
// AudioController (game.exe 0x00405BF0..0x00406320): a handle the game
// keeps on an event it may change later (the volume and pan of a sound
// that follows its object, a loop to end). It holds the event and its
// serial and stays valid only while the event has that serial.

// game.exe 0x00405BF0
void AudioController::Init(void)
{
    Magic = &ControllerMagic;
    Event = 0;
    Serial = 0;
    Type = 0;
}

AudioController::AudioController(void)
{
    Init();
}

AudioController::~AudioController(void)
{
    Destroy();
}

bool AudioController::Is_Valid_Event(void) const
{
    return EventsOn && Magic == &ControllerMagic && Event != 0 && Event->Used && Type == Event->Type &&
           Serial == Event->Serial;
}

// game.exe 0x00405C10 (the destructor): the event stops at once.
void AudioController::Destroy(void)
{
    Stop();
    Magic = 0;
}

// game.exe 0x00405D50: the event stops at once.
void AudioController::Stop(void)
{
    if (Is_Valid_Event() && !(Event->Flags & 1))
        Kill_Event(Event);
    Event = 0;
    Type = 0;
}

// game.exe 0x00405FE0: the event ends (a DECAY type plays its decay
// sample first).
void AudioController::End(void)
{
    if (Is_Valid_Event() && !(Event->Flags & 0x20))
        Event->Flags |= 0x60;
    Event = 0;
    Type = 0;
}

// game.exe 0x00406070: End, but only for a sound that loops for ever.
// Any other sound plays on; the controller forgets its type, so that the
// destructor (0x00405C10) leaves the sound alone too.
void AudioController::End_Looping(void)
{
    if (EventsOn && Magic == &ControllerMagic && Event != 0) {
        if (Is_Valid_Event()) {
            AudioEventTypeClass const *type = Event->Type;
            if (!(type->Control & 1) || type->Loop != 0) {
                Type = 0;
                return;
            }
            if (!(Event->Flags & 0x20))
                Event->Flags |= 0x60;
        }
        Event = 0;
    }
    Type = 0;
}

// game.exe 0x00406100
void AudioController::Set_Event(AudioEventClass *event, AudioEventTypeClass *type)
{
    if (Magic != &ControllerMagic)
        return;
    Event = event;
    Type = type;
    if (event != 0) {
        Serial = event->Serial;
        if (type == 0)
            Type = event->Type;
        event->Controller = this;
    }
}

// game.exe 0x00406140: the event while it is still the one set.
AudioEventClass *AudioController::Get_Event(void)
{
    if (!EventsOn || Magic != &ControllerMagic)
        return 0;
    if (Event != 0 && !Is_Valid_Event())
        Event = 0;
    return Event;
}

// game.exe 0x00406180
AudioEventTypeClass *AudioController::Get_Event_Type(void) const
{
    if (!EventsOn || Magic != &ControllerMagic)
        return 0;
    return Type;
}

// ---------------------------------------------------------------------

// game.exe 0x00403EB0
bool Audio_Events_Init(AudioDeviceClass *device, AudioIDXData *index)
{
    EventIndex = index;
    EventDevice = device;
    EventCount = EventPeak = 0;
    OrderCount = 0;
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
// defaults: priority NORMAL, limit 3, range 10, minimum volume 0.2).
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
    type->Limit = 3;
    type->Priority = 2;
    type->Range = 10;
    type->MinVolume = 0.2f;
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
    type->MinVolume = volume;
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

// game.exe 0x00406580: the Control= flags; ATTACK and DECAY make one
// attack/decay sample unless Attack=/Decay= said how many.
void Audio_Event_Type_Set_Control(AudioEventTypeClass *type, unsigned control)
{
    type->Control = control;
    if (control & 0x20) {
        if (type->Attack == 0)
            type->Attack = 1;
    } else {
        type->Attack = 0;
    }
    if (control & 0x40) {
        if (type->Decay == 0)
            type->Decay = 1;
    } else {
        type->Decay = 0;
    }
}

// game.exe 0x004065D0
void Audio_Event_Type_Set_Type(AudioEventTypeClass *type, unsigned flags)
{
    type->TypeFlags = flags;
}

// game.exe 0x00406530
void Audio_Event_Type_Set_Attack(AudioEventTypeClass *type, int count)
{
    type->Attack = count;
}

// game.exe 0x00406540
void Audio_Event_Type_Set_Decay(AudioEventTypeClass *type, int count)
{
    type->Decay = count;
}

// game.exe 0x00406650
void Audio_Event_Type_Set_Loop(AudioEventTypeClass *type, int count)
{
    type->Loop = count;
}

// game.exe 0x00406610 (ms)
void Audio_Event_Type_Set_Delay(AudioEventTypeClass *type, int low, int high)
{
    type->DelayMin = (unsigned)low;
    type->DelayMax = (unsigned)high;
}

// game.exe 0x00406620 (percent)
void Audio_Event_Type_Set_Frequency_Shift(AudioEventTypeClass *type, int low, int high)
{
    type->FShiftMin = low;
    type->FShiftMax = high;
}

// game.exe 0x00406630 (percent, clamped to 0..100)
void Audio_Event_Type_Set_Volume_Shift(AudioEventTypeClass *type, int shift)
{
    if (shift > 100)
        shift = 100;
    else if (shift < 0)
        shift = 0;
    type->VShift = shift;
}

// game.exe 0x00406660: LOOP without a count (it loops until ended).
bool Audio_Event_Type_Is_Looping(AudioEventTypeClass const *type)
{
    return type != 0 && (type->Control & 1) && type->Loop == 0;
}

// game.exe 0x00405110
int Audio_Event_Type_Range(AudioEventTypeClass const *type)
{
    return EventsOn ? type->Range : 0;
}

// game.exe 0x00405120
float Audio_Event_Type_Min_Volume(AudioEventTypeClass const *type)
{
    return EventsOn ? type->MinVolume : 0.0f;
}

// game.exe 0x00405140
unsigned Audio_Event_Type_Flags(AudioEventTypeClass const *type)
{
    return EventsOn ? type->TypeFlags : 0;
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
// service pass), or NULL. When the pool is full the dead events go back
// to it first.
AudioEventClass *Audio_Event_Create(AudioEventTypeClass *type)
{
    if (!EventsEnabled || !EventsReady || type == 0 || !type->Valid)
        return 0;
    AudioEventClass *event = 0;
    for (int i = 0; i < MaxEvents && event == 0; i++)
        if (!Events[i].Used)
            event = &Events[i];
    if (event == 0) {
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
    event->Pitch = 100;
    event->Volume.Init(0x4000);
    event->Pan.Init(0x2000);
    event->Serial = EventSerial++;
    if (EventSerial == 0)
        EventSerial = 1;
    Order[OrderCount++] = event;
    if (++EventCount > EventPeak)
        EventPeak = EventCount;
    return event;
}

// game.exe 0x00405300
void Audio_Event_Stop(AudioEventClass *event)
{
    if (event != 0 && event->Used)
        Kill_Event(event);
}

// game.exe 0x004052F0: the attack sample counts as played (a loop that a
// controller starts again).
void Audio_Event_Skip_Attack(AudioEventClass *event)
{
    if (event != 0)
        event->Flags |= 8;
}

AudioEventTypeClass *Audio_Event_Get_Type(AudioEventClass const *event)
{
    return event->Type;
}

// game.exe 0x004061E0 (AudioController::AdjustAudioEventVolume): the
// volume times the type's (0..0x4000); playing events ramp to it.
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

// game.exe 0x00406280 (AudioController::AdjustAudioEventPanning)
void Audio_Event_Set_Pan(AudioEventClass *event, int pan)
{
    if (event->State == 3)
        event->Pan.Adjust(pan);
    else
        event->Pan.Set(pan);
}

// game.exe 0x004041B0 (see the file comment for the port's deviations):
// the types rank this pass's events and end those over their limit,
// each event's state moves on, the dead go back to the pool, and the
// events waiting for their next sample start it.
void Audio_Events_AI(void)
{
    if (!EventsOn || EventsBusy)
        return;
    EventsBusy = true;
    for (AudioEventTypeClass *type = EventTypes; type != 0; type = type->Next) {
        type->Playing = 0;
        type->ListCount = 0;
    }
    for (int i = 0; i < OrderCount; i++) {
        AudioEventClass *event = Order[i];
        event->Volume.Update();
        event->Pan.Update();
        if (event->State != 4 && !(event->Flags & 1))
            Rank_Event(event);
    }
    for (int i = 0; i < OrderCount; i++) {
        AudioEventClass *event = Order[i];
        if (!(event->Flags & 1))
            Update_Event(event);
    }
    // The dead go back to the pool; the playing ones pass their levels to
    // their channels.
    for (int i = 0; i < OrderCount;) {
        AudioEventClass *event = Order[i];
        bool own = event->Channel != 0 && event->Channel->Owner == event;
        if ((event->Flags & 1) && !own) {
            Free_Event(event);
            continue;
        }
        if (own && (event->Flags & 2))
            Apply_Levels(event);
        i++;
    }
    for (int i = 0; i < OrderCount; i++) {
        AudioEventClass *event = Order[i];
        if (event->State == 1 && event->PauseCount == 0 && !(event->Flags & 1) && !Start_Sample(event))
            Kill_Event(event);
    }
    EventsBusy = false;
}

// game.exe 0x00404FB0: every event's wait pauses (counted).
void Audio_Events_Pause(void)
{
    if (!EventsOn)
        return;
    long long now = Audio_Get_Time();
    for (int i = 0; i < OrderCount; i++) {
        AudioEventClass *event = Order[i];
        if (event->PauseCount == 0 && event->State == 2)
            event->WaitUntil -= now;
        event->PauseCount++;
    }
}

// game.exe 0x00405020
void Audio_Events_Resume(void)
{
    if (!EventsOn)
        return;
    long long now = Audio_Get_Time();
    for (int i = 0; i < OrderCount; i++) {
        AudioEventClass *event = Order[i];
        if (event->PauseCount == 0)
            continue;
        if (--event->PauseCount < 0)
            event->PauseCount = 0;
        if (event->PauseCount == 0 && event->State == 2)
            event->WaitUntil += now;
    }
}

// game.exe 0x004053F0: one event's wait pauses.
void Audio_Event_Pause(AudioEventClass *event)
{
    if (event->PauseCount == 0 && event->State == 2)
        event->WaitUntil -= Audio_Get_Time();
    event->PauseCount++;
}

// game.exe 0x00405440
void Audio_Event_Resume(AudioEventClass *event)
{
    if (event->PauseCount == 0)
        return;
    if (--event->PauseCount < 0)
        event->PauseCount = 0;
    if (event->PauseCount == 0 && event->State == 2)
        event->WaitUntil += Audio_Get_Time();
}

// game.exe 0x00404E50
void Audio_Events_Stop_All(void)
{
    while (OrderCount > 0) {
        AudioEventClass *event = Order[0];
        Kill_Event(event);
        Free_Event(event);
    }
    for (int i = 0; i < MaxEvents; i++)
        Events[i].Used = false;
    EventCount = 0;
}

// Port debugging aid: the number of events alive and the most at once.
void Audio_Events_Counts(int *alive, int *peak)
{
    if (alive != 0)
        *alive = EventCount;
    if (peak != 0)
        *peak = EventPeak;
}

// game.exe 0x00638840 on the audio Randomizer 0x00839218 (stand-in, see
// Audio_Random_Ranged in Audio.cpp).
unsigned Audio_Random(void)
{
    unsigned high = (unsigned)RA2Rand();
    return (high << 15) ^ (unsigned)RA2Rand();
}
