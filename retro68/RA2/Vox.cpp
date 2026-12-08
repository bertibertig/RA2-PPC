// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// VoxClass of game.exe 1.006: EVA's speech (Vox.h; docs/findings.md
// "EVA speech (m6.2)"). Hand-written from the analysis of 0x007156D0..
// 0x007169F0.
//
// The queues (Westwood's audio-library lists, 0x004071F0..0x00407380,
// items appended at the tail):
//   0x00AD0868  QUEUED_INTERRUPT requests, the AI takes these first
//   0x00AD0890  CRITICAL requests of type STANDARD or INTERRUPT
//   0x00AD0948  the one pending STANDARD/INTERRUPT request (a later one
//               replaces it only with a higher priority, and only while
//               both lists above are empty; otherwise it is dropped)
//   0x00AD08E0  four QUEUE lists, one per priority (12 bytes each); the
//               AI takes the highest priority first
// A queued item (0x20 bytes) holds the voice (+0x0C), the priority
// (+0x14), the type (+0x18) and a serial number % 100 (+0x1C).
//
// Port deviations: the lists are plain doubly linked rings of the
// port's own item; an item the exe leaks (the replaced pending one) is
// freed; the second category level the exe gives the stream's channel
// (+0x9C = 0x00831460, which Play_Movie fades) is not modelled (Audio.h:
// one category per channel); the speech is suspended during movies
// anyway.

#include "Vox.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Audio.h"
#include "Ccini.h"
#include "Externs.h"
#include "House.h"
#include "Session.h"
#include "ra2_platform.h"

extern int Frame;        // 0x00A40D2C (Conquer.cpp)

namespace {

struct SpeechItem {
    SpeechItem *Next;    // +0x00
    SpeechItem *Prev;    // +0x04
    VoxClass *Vox;       // +0x0C
    int Priority;        // +0x14
    int Type;            // +0x18
    int Serial;          // +0x1C
};

// A list head (0x004071F0): an empty ring points at itself.
struct SpeechList {
    SpeechItem Head;
    void Init(void) { Head.Next = Head.Prev = &Head; }
    bool Is_Empty(void) const { return Head.Next == &Head; }
    SpeechItem *First(void) { return Is_Empty() ? 0 : Head.Next; }    // 0x004072F0
    SpeechItem *Next(SpeechItem *item) { return item->Next == &Head ? 0 : item->Next; }  // 0x00407310
    void Add_Tail(SpeechItem *item)                                   // 0x00407350
    {
        item->Next = &Head;
        item->Prev = Head.Prev;
        Head.Prev = item;
        item->Prev->Next = item;
    }
};

void Unlink(SpeechItem *item)  // 0x00407380
{
    item->Prev->Next = item->Next;
    item->Next->Prev = item->Prev;
    item->Next = item->Prev = item;
}

VoxClass **Voxes = 0;          // 0x00AD0934
int VoxCount = 0;              // 0x00AD0940
int VoxAlloc = 0;              // 0x00AD0938
int HoldCount = 0;             // 0x00AD0878 (Play_Index refuses while > 0)
int SuspendCount = 0;          // 0x00AD08C8 (Play_Movie)
SpeechList QueuedInterrupts;   // 0x00AD0868
SpeechList Criticals;          // 0x00AD0890
SpeechList Queues[4];          // 0x00AD08E0, by priority
SpeechItem *Pending = 0;       // 0x00AD0948
bool Initialized = false;      // 0x00AD094C
int Serial = 0;                // 0x00AD0950
VoxClass *Current = 0;         // 0x00AD0954 the line playing
int Side = 0;                  // 0x00AD0958 0 Allied, else Soviet (Russian=)
long long Delay = 0;           // 0x00AD0960 after the stream's last activity
int CurrentType = 0;           // 0x00AD0858
int CurrentPriority = 0;       // 0x00AD0880
int SpeechVolume = 0xFF;       // 0x007F9BD4 (set by Options, read nowhere in the exe)

char const *Type_Name(int type)
{
    static char const *const names[4] = {"STANDARD", "QUEUE", "INTERRUPT", "QUEUED_INTERRUPT"};
    return type >= 0 && type < 4 ? names[type] : "?";
}

// Every item of `list` freed, its voice idle again.
void Drain(SpeechList &list)
{
    SpeechItem *item;
    while ((item = list.First()) != 0) {
        Unlink(item);
        item->Vox->Status = VoxClass::STATUS_IDLE;
        delete item;
    }
}

// The line playing ends (the stream stops); the voice is idle.
void Stop_Current(void)
{
    if (Current != 0) {
        Current->Status = VoxClass::STATUS_IDLE;
        Current = 0;
    }
    if (SpeechStream != 0)
        Audio_Stream_Stop(SpeechStream);
}

// game.exe 0x007159D0 (__fastcall vox, type; stack priority)
void Enqueue(VoxClass *vox, int type, int priority)
{
    SpeechItem *item = new SpeechItem;
    item->Next = item->Prev = item;
    item->Vox = vox;
    item->Priority = priority;
    item->Type = type;
    item->Serial = Serial % 100;
    Serial++;
    vox->Status = VoxClass::STATUS_QUEUED;
    if (type == VoxClass::TYPE_QUEUED_INTERRUPT) {
        QueuedInterrupts.Add_Tail(item);
        return;
    }
    if (type == VoxClass::TYPE_QUEUE) {
        // The exe indexes the four lists with the priority unchecked.
        Queues[priority & 3].Add_Tail(item);
        return;
    }
    if (priority == VoxClass::PRIORITY_CRITICAL) {
        Criticals.Add_Tail(item);
        return;
    }
    if (QueuedInterrupts.Is_Empty() && Criticals.Is_Empty() &&
        (Pending == 0 || Pending->Priority < priority)) {
        // Port: the replaced pending item is freed (the exe leaks it and
        // leaves its voice's status at QUEUED).
        delete Pending;
        Pending = item;
        return;
    }
    RA2Log("EVA: %s dropped (%s, priority %d: a line with a higher priority waits)", vox->Name,
           Type_Name(type), priority);
    vox->Status = VoxClass::STATUS_IDLE;
    delete item;
}

// game.exe 0x00715AC0 (__fastcall vox): the queued item of `vox`.
SpeechItem *Find_Queued(VoxClass const *vox)
{
    for (SpeechItem *item = Criticals.First(); item != 0; item = Criticals.Next(item))
        if (item->Vox == vox)
            return item;
    if (Pending != 0 && Pending->Vox == vox)
        return Pending;
    for (int p = 3; p >= 0; p--)
        for (SpeechItem *item = Queues[p].First(); item != 0; item = Queues[p].Next(item))
            if (item->Vox == vox)
                return item;
    for (SpeechItem *item = QueuedInterrupts.First(); item != 0; item = QueuedInterrupts.Next(item))
        if (item->Vox == vox)
            return item;
    return 0;
}

} // namespace

int VoxClass::Count(void)
{
    return VoxCount;
}

// game.exe 0x007156D0 (from Audio_Init): the queues and the "EVA Stream"
// (3000 ms, raised to 7000 by the stream; the voice level 0x00831450).
bool VoxClass::Init_Speech(void)
{
    HoldCount = 0;
    SuspendCount = 0;
    for (int i = 0; i < 4; i++)
        Queues[i].Init();
    QueuedInterrupts.Init();
    Criticals.Init();
    Pending = 0;
    Initialized = true;
    if (SpeechStream == 0) {
        SpeechStream = Audio_Stream_Create(AudioDevice, 3000, VoiceAttribs);
        if (SpeechStream == 0)
            return false;
    }
    Audio_Stream_Set_Name(SpeechStream, "EVA Stream");
    return true;
}

// game.exe 0x00715780 (from Audio_Shutdown)
void VoxClass::Shutdown_Speech(void)
{
    Clear_Queues();
    if (SpeechStream != 0) {
        Audio_Stream_Stop(SpeechStream);
        Audio_Stream_Destroy(SpeechStream);
        SpeechStream = 0;
    }
    Current = 0;
}

// game.exe 0x007157B0
void VoxClass::Clear_Queues(void)
{
    if (!Initialized)
        return;
    if (Pending != 0) {
        Pending->Vox->Status = STATUS_IDLE;
        delete Pending;
        Pending = 0;
    }
    Drain(QueuedInterrupts);
    Drain(Criticals);
    for (int i = 0; i < 4; i++)
        Drain(Queues[i]);
}

// game.exe 0x007158A0
char const *VoxClass::Name_Of(int index)
{
    if (index < 0 || index >= VoxCount)
        return "none";
    return Voxes[index]->Name;
}

// game.exe 0x007158C0
void VoxClass::Play_Index(int index, int type, int priority)
{
    if (SpeechStream == 0 || index < 0 || index >= VoxCount || HoldCount != 0)
        return;
    VoxClass *vox = Voxes[index];
    if (vox == Current)
        return;
    if (type == -1)
        type = vox->Type;
    if (priority == -1)
        priority = vox->Priority;
    if (Current != 0 && type == TYPE_INTERRUPT) {
        // The line playing and every queue go.
        Drain(QueuedInterrupts);
        Stop_Current();
        Clear_Queues();
        Delay = 0;
        RA2Log("EVA: %s interrupts", vox->Name);
    }
    SpeechItem *queued = Find_Queued(vox);
    if (queued == 0 || queued->Type != type) {
        RA2Log("EVA: %s requested (%s, priority %d) at frame %d", vox->Name, Type_Name(type), priority, Frame);
        Enqueue(vox, type, priority);
    }
    AI();
}

// game.exe 0x00715B40 (__fastcall name, type; stack priority)
void VoxClass::Play(char const *name, int type, int priority)
{
    if (name == 0)
        return;
    int index = Index_Of(name);
    if (index == -1)
        RA2Log("EVA: %s is not in EVA.INI", name);
    Play_Index(index, type, priority);
}

// game.exe 0x00715BA0 (Audio_Service, Play_Index, Is_Speaking): once the
// stream has stopped and Delay ms have passed since its last activity
// (500 after a line, 0 after an interrupt), the next line: the queued
// interrupts first, then the criticals, the pending line, the queues
// from CRITICAL down to LOW.
void VoxClass::AI(void)
{
    // The exe also returns in quiet mode (0x00A40D0C, set by a command
    // line switch the port does not parse; Theme.cpp keeps it false).
    if (!Audio_Is_Available() || SpeechStream == 0 || Audio_Stream_Is_Playing(SpeechStream))
        return;
    if ((unsigned long long)Audio_Get_Time() <=
        (unsigned long long)(Audio_Stream_Last_Time(SpeechStream) + Delay))
        return;
    if (SuspendCount != 0)
        return;
    if (Current != 0) {
        Current->Status = STATUS_IDLE;
        Current = 0;
    }
    SpeechItem *item = QueuedInterrupts.First();
    if (item == 0)
        item = Criticals.First();
    if (item != 0) {
        Unlink(item);
        // The exe frees the pending line without making its voice idle.
        delete Pending;
        Pending = 0;
    } else if (Pending != 0) {
        item = Pending;
        Pending = 0;
    } else {
        for (int p = 3; p >= 0 && item == 0; p--)
            item = Queues[p].First();
        if (item == 0)
            return;
        Unlink(item);
    }
    VoxClass *vox = item->Vox;
    int type = item->Type;
    int priority = item->Priority;
    delete item;
    if (vox == 0)
        return;
    vox->Status = STATUS_IDLE;
    char file[256];
#if RA2_YURI
    // gamemd.exe 0x00752760: 0 Allied, 1 Russian, any other side Yuri.
    strcpy(file, Side == 0 ? vox->Allied : Side == 1 ? vox->Russian : vox->Yuri);
#else
    strcpy(file, Side != 0 ? vox->Russian : vox->Allied);
#endif
    strcat(file, ".WAV");
    if (!Audio_Stream_Play_WAV(SpeechStream, file, true)) {
        RA2LogAlways("EVA: %s: %s not played", vox->Name, file);
        return;
    }
    Delay = 500;
    CurrentType = type;
    CurrentPriority = priority;
    Current = vox;
    vox->Status = STATUS_PLAYING;
    RA2LogAlways("EVA: %s plays %s (%s, priority %d) at frame %d", vox->Name, file, Type_Name(type), priority,
                 Frame);
}

// game.exe 0x00715DE0 (__fastcall clear)
void VoxClass::Stop(bool clear)
{
    Stop_Current();
    if (clear)
        Clear_Queues();
}

// game.exe 0x00715E20: a line plays or waits.
bool VoxClass::Is_Speaking(void)
{
    AI();
    if (SpeechStream == 0)
        return false;
    if (Audio_Stream_Is_Playing(SpeechStream) || !QueuedInterrupts.Is_Empty() || !Criticals.Is_Empty() ||
        Pending != 0)
        return true;
    for (int i = 0; i < 4; i++)
        if (!Queues[i].Is_Empty())
            return true;
    return false;
}

// game.exe 0x00715E80: every queued request of voice `index` goes.
void VoxClass::Remove(int index)
{
    if (index < 0 || index >= VoxCount)
        return;
    VoxClass *vox = Voxes[index];
    SpeechItem *item;
    while ((item = Find_Queued(vox)) != 0) {
        if (item->Next != item)
            Unlink(item);
        if (item == Pending)
            Pending = 0;
        item->Vox->Status = STATUS_IDLE;
        delete item;
    }
}

// game.exe 0x00715EF0 (Options: ftol(VoiceVolume * 255)); at most 255.
void VoxClass::Set_Speech_Volume(int volume)
{
    SpeechVolume = volume > 0xFE ? 0xFF : volume;
}

// game.exe 0x00716590 (Init_Game before EVA.INI): the line playing
// stops, the queues and the voices go.
void VoxClass::Clear(void)
{
    Stop_Current();
    Clear_Queues();
    while (VoxCount > 0) {
        VoxClass *vox = Voxes[0];
        VoxCount--;
        for (int i = 0; i < VoxCount; i++)
            Voxes[i] = Voxes[i + 1];
        delete vox;
    }
}

// game.exe 0x007161E0: the voice's section.
bool VoxClass::Read_INI(CCINIClass &ini)
{
    Volume = 1.0f;
    if (ini.Find_Section(Name) == 0)
        return false;
    Volume = (float)ini.Get_Double(Name, "Volume", Volume);
    char buffer[500];
    if (ini.Get_String(Name, "Type", "", buffer, sizeof(buffer)) > 0) {
        if (_stricmp(buffer, "QUEUE") == 0)
            Type = TYPE_QUEUE;
        else if (_stricmp(buffer, "STANDARD") == 0)
            Type = TYPE_STANDARD;
        else if (_stricmp(buffer, "INTERRUPT") == 0)
            Type = TYPE_INTERRUPT;
        else if (_stricmp(buffer, "QUEUED_INTERRUPT") == 0)
            Type = TYPE_QUEUED_INTERRUPT;
    }
    if (ini.Get_String(Name, "Priority", "", buffer, sizeof(buffer)) > 0) {
        if (_stricmp(buffer, "LOW") == 0)
            Priority = PRIORITY_LOW;
        else if (_stricmp(buffer, "NORMAL") == 0)
            Priority = PRIORITY_NORMAL;
        else if (_stricmp(buffer, "IMPORTANT") == 0)
            Priority = PRIORITY_IMPORTANT;
        else if (_stricmp(buffer, "CRITICAL") == 0)
            Priority = PRIORITY_CRITICAL;
    }
#if RA2_YURI
    // gamemd.exe 0x00752F40..: Yuri= before Russian= and Allied=.
    ini.Get_String(Name, "Yuri", "", buffer, sizeof(buffer));
    strncpy(Yuri, buffer, 9);
    Yuri[8] = 0;
#endif
    ini.Get_String(Name, "Russian", "", buffer, sizeof(buffer));
    strncpy(Russian, buffer, 9);
    Russian[8] = 0;
    ini.Get_String(Name, "Allied", "", buffer, sizeof(buffer));
    strncpy(Allied, buffer, 9);
    Allied[8] = 0;
    return true;
}

// game.exe 0x007163F0: each [DialogList] name is a voice (a new one,
// unless it exists) that reads its section.
void VoxClass::Init(CCINIClass &ini)
{
    static char const list[] = "DialogList";
    if (ini.Find_Section(list) != 0) {
        int count = ini.Entry_Count(list);
        for (int i = 0; i < count; i++) {
            char name[200];
            if (ini.Get_String(list, ini.Get_Entry(list, i), "", name, sizeof(name)) == 0)
                continue;
            int index = Index_Of(name);
            VoxClass *vox;
            if (index != -1) {
                vox = Voxes[index];
            } else {
                vox = new VoxClass;
                memset(vox, 0, sizeof(*vox));
                vox->Volume = 1.0f;
                // The exe copies the name unbounded into its 0x28 bytes.
                strncpy(vox->Name, name, sizeof(vox->Name) - 1);
                vox->Name[sizeof(vox->Name) - 1] = 0;
                vox->Priority = PRIORITY_NORMAL;
                vox->Type = TYPE_STANDARD;
                vox->Status = STATUS_IDLE;
                if (VoxCount >= VoxAlloc) {
                    int grow = VoxAlloc == 0 ? 256 : VoxAlloc * 2;
                    VoxClass **list_items = (VoxClass **)realloc(Voxes, grow * sizeof(VoxClass *));
                    if (list_items == 0) {
                        delete vox;
                        continue;
                    }
                    Voxes = list_items;
                    VoxAlloc = grow;
                }
                Voxes[VoxCount++] = vox;
            }
            vox->Read_INI(ini);
        }
    }
    RA2Log("VoxClass: %d voices", VoxCount);
}

// game.exe 0x00716640
int VoxClass::Index_Of(char const *name)
{
    if (name == 0)
        return -1;
    for (int i = 0; i < VoxCount; i++)
        if (_stricmp(name, Voxes[i]->Name) == 0)
            return i;
    return -1;
}

// game.exe 0x00716690: voice `index` neither plays nor waits (an invalid
// index counts as idle).
bool VoxClass::Is_Idle(int index)
{
    if (index < 0 || index >= VoxCount)
        return true;
    return Voxes[index]->Status == STATUS_IDLE;
}

// game.exe 0x007168C0 (Init_Side_Art 0x0051A330): 0 Allied, else the
// Soviet (Russian=) voice. gamemd.exe 0x007534E0: 0, 1 or 2 (Yuri=);
// -1 gives 0 (Init_Side_Art passes the side so).
void VoxClass::Set_Side(int side)
{
    Side = side;
}

// game.exe 0x00716940 (the radar's incoming transmission, 0x00633C40):
// no new requests meanwhile.
void VoxClass::Hold(void)
{
    HoldCount++;
}

// game.exe 0x00716950
void VoxClass::Unhold(void)
{
    if (HoldCount != 0 && --HoldCount < 0)
        HoldCount = 0;
}

// game.exe 0x00716980 (Play_Movie, the pause 0x00406E40): the stream
// pauses and the AI starts nothing until Resume.
void VoxClass::Suspend(void)
{
    if (SpeechStream != 0)
        Audio_Stream_Pause(SpeechStream);
    SuspendCount++;
}

// game.exe 0x007169A0 (0x00672E70, the end of a game session)
void VoxClass::Reset(void)
{
    Stop_Current();
    Clear_Queues();
    SuspendCount = 0;
    HoldCount = 0;
}

// game.exe 0x007169F0
void VoxClass::Resume(void)
{
    if (SpeechStream != 0)
        Audio_Stream_Resume(SpeechStream);
    if (SuspendCount != 0 && --SuspendCount < 0)
        SuspendCount = 0;
}

// House::AI's wait (0x004E42B8 / 0x004E43F4; SystemTimer, port: the
// timeGetTime() >> 4 clock Select_Game's quit path uses too).
void VoxClass::Wait(int ticks)
{
    DWORD start = timeGetTime() >> 4;
    while (Is_Speaking()) {
        if ((int)((timeGetTime() >> 4) - start) >= ticks)
            break;
        Call_Back();
        Sleep(1);  // port only: the exe's audio threads run by themselves
    }
}

// game.exe 0x004F52B0
bool Vox_Is_Current_Player(HouseClass const *house)
{
    if (house == 0)
        return false;
    if (SessionType != 0)
        return house == PlayerPtr;
    return house->IsHuman || house->IsPlayerControl;
}

void EVA_Speak(char const *name)
{
    VoxClass::Play(name);
}
