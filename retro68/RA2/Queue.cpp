// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The event queues of game.exe 1.006 (Queue.CPP, assert path
// D:\Ra2\Queue.CPP; see Queue.h). Phase 5 m5.1.

#include "Queue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Building.h"
#include "Event.h"
#include "House.h"
#include "Infantry.h"
#include "Layer.h"
#include "Logic.h"
#include "Scenario.h"
#include "Unit.h"
#include "ra2_platform.h"

namespace {

// A ring of events (the exe's three queues share the layout: count,
// head, tail, the events, then a parallel array of timeGetTime stamps).
template<int SIZE>
struct EventRing {
    int Count;
    int Head;
    int Tail;
    EventClass Events[SIZE];
    DWORD Times[SIZE];

    void Clear(void)
    {
        Count = 0;
        Head = 0;
        Tail = 0;
    }
    bool Add(EventClass const &event)
    {
        if (Count >= SIZE)
            return false;
        Events[Tail] = event;
        Times[Tail] = timeGetTime();
        Tail = (Tail + 1) & (SIZE - 1);
        Count++;
        return true;
    }
    EventClass &At(int index) { return Events[(Head + index) & (SIZE - 1)]; }
    // 0x0062E9E0 (the OutList's pop; the DoList's is inlined in
    // Clean_DoList).
    void Pop(void)
    {
        if (Count == 0)
            return;
        Head = (Head + 1) & (SIZE - 1);
        Count--;
    }
};

EventRing<128> OutList;       // 0x00A32338
EventRing<0x4000> DoList;     // 0x00866270
EventRing<256> MegaMissions;  // 0x00A35F30

int Executed = 0;

// Port: the executed event in the debug log (the autotests wait for it).
void Execute_Logged(EventClass &event)
{
    char text[160];
    event.Describe(text, sizeof(text));
    RA2Log("Executing event %s on frame %d", text, Frame);
    event.Execute();
    Executed++;
}

// game.exe 0x00628880 (Execute_DoList, the single-player part). The
// exe also moves late events of disconnected players (0x00A3D23C), the
// EXIT handling of network games, the "too late" check and the FRAMEINFO
// CRC compare: network only. Per house in the house order, for the
// houses with IsHuman (+0x134) or IsPlayerControl (+0x135): every due
// event of that house not executed yet; MEGAMISSION (type 4) goes to the
// ring first. After the house: runs of the same order (mission, target,
// destination) go through 0x00629290 (the formation spread; m5.2) and
// the ring is executed in order.
bool Execute_DoList(void)
{
    for (int h = 0; h < Houses.Count(); h++) {
        HouseClass *house = Houses[h];
        if (house == 0 || (!house->IsHuman && !house->IsPlayerControl))
            continue;
        for (int i = 0; i < DoList.Count; i++) {
            EventClass &event = DoList.At(i);
            if (event.House_Index() != house->ArrayIndex)
                continue;
            if (event.Frame_Of() > Frame || event.Is_Executed())
                continue;
            EventType type = event.Type();
            if (type == EVENT_FRAMEINFO) {
                // The CRC history compare (0x00AB5EDC): network only.
            } else if (type == EVENT_MEGAMISSION) {
                MegaMissions.Add(event);
            } else {
                Execute_Logged(event);
            }
            event.Set_Executed(true);
        }
        // 0x00629290 for runs of more than one equal MEGAMISSION: not
        // ported (each unit gets the clicked destination; m5.2).
        while (MegaMissions.Count > 0) {
            Execute_Logged(MegaMissions.At(0));
            MegaMissions.Pop();
        }
    }
    return true;
}

// game.exe 0x00629E80 (Clean_DoList): the executed (or past) events off
// the head.
void Clean_DoList(void)
{
    while (DoList.Count > 0) {
        EventClass &event = DoList.At(0);
        if (!event.Is_Executed() && event.Frame_Of() >= Frame)
            break;
        DoList.Pop();
    }
}

// rol(crc, 1) + value (0x00629FA0: shr ecx, 0x1F; lea ecx, [ecx + edx*2];
// add).
inline unsigned Add_CRC(unsigned crc, unsigned value)
{
    return ((crc << 1) | (crc >> 31)) + value;
}

// The facing's 8-bit form the CRC adds: ((Current() >> 7) + 1) >> 1 of the
// 16-bit value, masked.
inline unsigned Facing8(FacingClass const &facing)
{
    unsigned value = (unsigned short)facing.Current();
    return (((value >> 7) + 1) >> 1) & 0xFF;
}

inline unsigned Coord_Term(CoordStruct const &coord)
{
    return (unsigned)(coord.X / 10) + ((unsigned)(coord.Y / 10) << 16);
}

// The kinds the port's sync hash leaves out: the short-lived objects the
// port does not make yet (both sides skip them, tools/ra2ref_crc.sh).
inline bool Volatile_Kind(RTTIType rtti)
{
    return rtti == RTTI_ANIM || rtti == RTTI_BULLET || rtti == RTTI_PARTICLE
           || rtti == RTTI_PARTICLESYSTEM || rtti == RTTI_VOXELANIM || rtti == RTTI_WAVE;
}

// The sum of 0x00629FA0 without its draw. `skip_volatile` is the port's
// sync-hash variant; the exe's own skips an anim whose second interface
// answers -2 (not ported: no anims).
unsigned Object_Sum(bool skip_volatile, int *objects, int *counts = 0)
{
    unsigned crc = 0;
    int count = 0;
    int section[5] = {0, 0, 0, 0, 0};
    for (int i = 0; i < Infantry.Count(); i++) {
        InfantryClass *infantry = Infantry[i];
        crc = Add_CRC(crc, Coord_Term(infantry->Coord) + Facing8(infantry->PrimaryFacing));
        count++;
        section[0]++;
    }
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass *unit = Units[i];
        crc = Add_CRC(crc, Coord_Term(unit->Coord) + Facing8(unit->PrimaryFacing)
                               + Facing8(unit->TurretFacing));
        count++;
        section[1]++;
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass *building = Buildings[i];
        crc = Add_CRC(crc, Coord_Term(building->Coord) + Facing8(building->PrimaryFacing));
        count++;
        section[2]++;
    }
    for (int layer = 0; layer < LAYER_COUNT; layer++) {
        for (int i = 0; i < Layers[layer].Count(); i++) {
            ObjectClass *object = Layers[layer][i];
            RTTIType rtti = object->What_Am_I();
            if (skip_volatile && Volatile_Kind(rtti))
                continue;
            crc = Add_CRC(crc, (unsigned)(object->Coord.X / 10) + (unsigned)rtti
                                   + ((unsigned)(object->Coord.Y / 10) << 16));
            count++;
            section[3]++;
        }
    }
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass *object = Logic[i];
        RTTIType rtti = object->What_Am_I();
        if (skip_volatile && Volatile_Kind(rtti))
            continue;
        crc = Add_CRC(crc, (unsigned)(object->Coord.X / 10) + (unsigned)rtti
                               + ((unsigned)(object->Coord.Y / 10) << 16));
        count++;
        section[4]++;
    }
    if (objects != 0)
        *objects = count;
    if (counts != 0)
        for (int i = 0; i < 5; i++)
            counts[i] = section[i];
    return crc;
}

unsigned CRCHistory[256];  // 0x00AB5EDC

}  // namespace

bool Queue_Out_Event(EventClass const &event)
{
    char text[160];
    event.Describe(text, sizeof(text));
    if (!OutList.Add(event)) {
        RA2Log("OutList full: %s dropped", text);
        return false;
    }
    // 0x004068F0 "Adding event %s" (the exe's debug log; the port adds the
    // fields).
    RA2Log("Adding event %s", text);
    return true;
}

// game.exe 0x00623770 (session types 0 and 5)
void Queue_AI(void)
{
    while (OutList.Count > 0) {
        EventClass event = OutList.At(0);
        event.Set_Executed(false);
        if (!DoList.Add(event))
            break;
        // The DoList keeps the OutList's send time (0x00A2227C).
        DoList.Times[(DoList.Tail - 1) & 0x3FFF] = OutList.Times[OutList.Head];
        OutList.Pop();
        // 0x00629ED0 (the recording, 0x00A3F600 & 1): not ported.
    }
    if (!Execute_DoList()) {
        // 0x00A40958 = 0 in the exe (the game ends).
        RA2Log("Execute_DoList failed");
    }
    Clean_DoList();
}

void Queue_Clear(void)
{
    OutList.Clear();
    DoList.Clear();
    MegaMissions.Clear();
    Executed = 0;
}

int Out_List_Count(void)
{
    return OutList.Count;
}

int Do_List_Count(void)
{
    return DoList.Count;
}

int Events_Executed(void)
{
    return Executed;
}

// game.exe 0x00629FA0 and 0x0062CF40 (LogFrameCRC: the history slot
// Frame & 0xFF, one more draw).
unsigned Compute_Frame_CRC(void)
{
    unsigned crc = Object_Sum(false, 0);
    crc = Add_CRC(crc, (unsigned)Scen.Random.Random());
    CRCHistory[Frame & 0xFF] = crc;
    Scen.Random.Random();
    return crc;
}

unsigned Sync_Hash(int *objects)
{
    return Object_Sum(true, objects);
}

void Sync_Hash_Log(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        char const *value = RA2GetEnv("RA2_CRC_LOG");
        enabled = value != 0 && atoi(value) != 0 ? 1 : 0;
    }
    if (!enabled)
        return;
    int objects = 0;
    int counts[5];
    unsigned hash = Object_Sum(true, &objects, counts);
    RandomClass const &r = Scen.Random;
    int next1 = r.Next1;
    int entry = next1 >= 0 && next1 < RandomClass::TABLE_SIZE ? r.Table[next1] : 0;
    RA2LogAlways("CRC frame %d hash %08X rnd %d %d %08X objs %d counts %d %d %d %d %d draws %u", Frame,
                 hash, next1, r.Next2, (unsigned)entry, objects, counts[0], counts[1], counts[2],
                 counts[3], counts[4], r.Draws);
    // RA2_CRC_DETAIL=<frame>: the objects of that frame, as
    // tools/ra2ref-peek/ra2crc.c writes them.
    static int detail = -2;
    if (detail == -2) {
        char const *value = RA2GetEnv("RA2_CRC_DETAIL");
        detail = value != 0 ? atoi(value) : -1;
    }
    if (Frame != detail)
        return;
    for (int i = 0; i < Infantry.Count(); i++) {
        InfantryClass *o = Infantry[i];
        RA2LogAlways("obj inf 15 %d %d %d %u", o->Coord.X, o->Coord.Y, o->Coord.Z, Facing8(o->PrimaryFacing));
    }
    for (int i = 0; i < Units.Count(); i++) {
        UnitClass *o = Units[i];
        RA2LogAlways("obj unit 1 %d %d %d %u %u", o->Coord.X, o->Coord.Y, o->Coord.Z,
                     Facing8(o->PrimaryFacing), Facing8(o->TurretFacing));
    }
    for (int i = 0; i < Buildings.Count(); i++) {
        BuildingClass *o = Buildings[i];
        RA2LogAlways("obj bld 6 %d %d %d %u", o->Coord.X, o->Coord.Y, o->Coord.Z, Facing8(o->PrimaryFacing));
    }
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass *o = Logic[i];
        unsigned facing = 0;
        if (o->Is_Techno())
            facing = Facing8(static_cast<TechnoClass *>(o)->PrimaryFacing);
        RA2LogAlways("obj logic %d %d %d %d %u", (int)o->What_Am_I(), o->Coord.X, o->Coord.Y, o->Coord.Z,
                     facing);
    }
    for (int layer = 0; layer < LAYER_COUNT; layer++) {
        for (int i = 0; i < Layers[layer].Count(); i++) {
            ObjectClass *o = Layers[layer][i];
            RA2LogAlways("obj layer%d %d %d %d %d", layer, (int)o->What_Am_I(), o->Coord.X, o->Coord.Y, o->Coord.Z);
        }
    }
}
