// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// EventClass of game.exe 1.006 (Event.cpp, assert path D:\Ra2\Event.CPP):
// one player command as it goes over the wire and through the queues,
// 0x6F bytes (packed). The header is the same for every type:
//
//   +0x00 Type (EventType)
//   +0x01 flags: bit 0 executed (Execute_DoList sets it), set to 0 when
//         an event moves from the OutList to the DoList
//   +0x02 house index (signed char; -1 for an event without a house)
//   +0x03 frame (dword): the frame it executes on (the constructors put
//         the current Frame; the multiplayer queue adds the latency)
//   +0x07 the data, by type (below)
//
// The port keeps the event as those bytes (little-endian, as in the exe
// and on the wire) and reads and writes the fields one by one. Phase 5
// m5.1.

#ifndef RA2_EVENT_H
#define RA2_EVENT_H

#include "Object.h"
#include "Target.h"

// The event names table 0x007D65CC (46 entries, the order of the types).
enum EventType {
    EVENT_EMPTY = 0,
    EVENT_POWERON,
    EVENT_POWEROFF,
    EVENT_ALLY,
    EVENT_MEGAMISSION,      // 4
    EVENT_MEGAMISSION_F,    // 5 (formation)
    EVENT_IDLE,             // 6 the S key (stop)
    EVENT_SCATTER,          // 7
    EVENT_DESTRUCT,
    EVENT_DEPLOY,           // 9
    EVENT_DETONATE,
    EVENT_PLACE,            // 0x0B
    EVENT_OPTIONS,          // 0x0C
    EVENT_GAMESPEED,        // 0x0D
    EVENT_PRODUCE,          // 0x0E
    EVENT_SUSPEND,          // 0x0F
    EVENT_ABANDON,          // 0x10
    EVENT_PRIMARY,
    EVENT_SPECIAL_PLACE,
    EVENT_EXIT,             // 0x13
    EVENT_ANIMATION,
    EVENT_REPAIR,
    EVENT_SELL,             // 0x16
    EVENT_SELLCELL,
    EVENT_SPECIAL,
    EVENT_FRAMESYNC,
    EVENT_MESSAGE,
    EVENT_RESPONSE_TIME,
    EVENT_FRAMEINFO,        // 0x1C
    EVENT_SAVEGAME,
    EVENT_ARCHIVE,
    EVENT_ADDPLAYER,
    EVENT_TIMING,
    EVENT_PROCESS_TIME,
    EVENT_PAGEUSER,
    EVENT_REMOVEPLAYER,
    EVENT_LATENCYFUDGE,
    EVENT_MEGAFRAMEINFO,
    EVENT_PACKETTIMING,
    EVENT_ABOUTTOEXIT,
    EVENT_FALLBACKHOST,
    EVENT_ADDRESSCHANGE,
    EVENT_PLANCONNECT,
    EVENT_PLANCOMMIT,
    EVENT_PLANNODEDELETE,
    EVENT_ALLCHEER,
    EVENT_COUNT             // 46
};

char const *Event_Name(int type);

class EventClass
{
public:
    enum { SIZE = 0x6F };

    // Offsets of the data fields (from the constructors and Execute).
    enum {
        OFS_TYPE = 0x00,
        OFS_FLAGS = 0x01,
        OFS_HOUSE = 0x02,
        OFS_FRAME = 0x03,
        OFS_DATA = 0x07,
        // TargetClass events (0x004B5EF0: IDLE, SCATTER, DEPLOY, SELL, ...)
        OFS_WHOM = 0x07,          // 5 bytes
        // MEGAMISSION (0x004B6170)
        OFS_MISSION = 0x0C,
        OFS_TARGET = 0x0E,        // 5 bytes
        OFS_DESTINATION = 0x13,   // 5 bytes
        OFS_FOLLOW = 0x18,        // 5 bytes
        OFS_PLANNING = 0x1D,      // 1: a planning-mode event
        // PLACE (0x004B63F0) / PRODUCE, SUSPEND, ABANDON (0x004B6090)
        OFS_RTTI = 0x07,          // dword
        OFS_HEAPID = 0x0B,        // dword
        OFS_ISNAVAL = 0x0F,       // dword (a bool)
        OFS_CELL = 0x13,          // two shorts
        // GAMESPEED, OPTIONS: a dword at +7; FRAMEINFO: the CRC at +7
        OFS_VALUE = 0x07
    };

    // An empty event (port: the bytes zeroed).
    EventClass(void);
    // game.exe 0x004B5FD0: `type` for house `house` (< 0: an empty
    // event with house 0xFF), at the current frame.
    EventClass(int house, EventType type);
    // game.exe 0x004B5EF0: with a target (IDLE, SCATTER, DEPLOY, SELL, ...).
    EventClass(int house, EventType type, TargetClass const &whom);
    // game.exe 0x004B6030: with a dword (GAMESPEED, ...).
    EventClass(int house, EventType type, long value);
    // game.exe 0x004B6170: MEGAMISSION.
    EventClass(int house, TargetClass const &whom, MissionType mission, TargetClass const &target,
               TargetClass const &destination, TargetClass const &follow);

    // game.exe 0x004B65C0 (EventClass::Execute, partial: see Event.cpp).
    void Execute(void);

    EventType Type(void) const { return (EventType)Data[OFS_TYPE]; }
    bool Is_Executed(void) const { return (Data[OFS_FLAGS] & 1) != 0; }
    void Set_Executed(bool on)
    {
        Data[OFS_FLAGS] = (unsigned char)(on ? Data[OFS_FLAGS] | 1 : Data[OFS_FLAGS] & ~1);
    }
    int House_Index(void) const { return (signed char)Data[OFS_HOUSE]; }
    int Frame_Of(void) const { return Get_Long(OFS_FRAME); }
    void Set_Frame(int frame) { Put_Long(OFS_FRAME, frame); }

    long Get_Long(int offset) const;
    void Put_Long(int offset, long value);
    short Get_Short(int offset) const;
    void Put_Short(int offset, short value);
    TargetClass Get_Target(int offset) const;
    void Put_Target(int offset, TargetClass const &target);

    // Port: the event for the log ("MEGAMISSION house 0 frame 12 ...").
    void Describe(char *buffer, int size) const;

    unsigned char Data[SIZE];
};

#endif
