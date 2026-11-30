// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The event queues of game.exe 1.006 (Queue.CPP): the OutList (the
// player's events of this frame, 128 entries at 0x00A32344, count
// 0x00A32338, head 0x00A3233C, tail 0x00A32340, the send times at
// 0x00A35AC4), the DoList (the events to execute, 0x4000 entries at
// 0x0086627C, count 0x00866270, head 0x00866274, tail 0x00866278) and the
// MEGAMISSION ring Execute_DoList collects (256 entries at 0x00A35F3C,
// count 0x00A35F30, head 0x00A35F34). Queue_AI moves the OutList to the
// DoList and executes what is due; the per-frame CRC (ComputeFrameCRC
// 0x00629FA0) runs only for recordings and network games. Phase 5 m5.1.

#ifndef RA2_QUEUE_H
#define RA2_QUEUE_H

class EventClass;

// The OutList add every caller inlines (0x006CC510, 0x006233A0,
// 0x0049BB20 ...): the event at the tail when there is room (the send
// time from timeGetTime). False when the list is full.
bool Queue_Out_Event(EventClass const &event);

// game.exe 0x00623770 (Queue_AI, the single-player path for session types
// 0 and 5): the OutList into the DoList (executed bit cleared), the
// recording write (not ported), Execute_DoList and Clean_DoList.
// The network paths (0x00623B00 ...) are Phase 10.
void Queue_AI(void);

// Clear every queue (Clear_Scenario).
void Queue_Clear(void);

int Out_List_Count(void);
int Do_List_Count(void);
// Port: the events executed since the game started (the autotest's log).
int Events_Executed(void);

// game.exe 0x00629FA0 (Queue.CPP, ComputeFrameCRC): the frame CRC the
// network compares. crc = rol(crc, 1) + value over: every infantry
// (X/10 + (Y/10 << 16) + its body facing in 8 bits), every unit (the
// same plus the turret facing), every building (as infantry), every
// object of the five display layers and of the logic list (X/10 +
// What_Am_I + (Y/10 << 16)), then one Scen.Random.Random() draw; then
// 0x0062CF40 stores it in the history (0x00AB5EDC[Frame & 0xFF]) and
// draws Random() once more. Not called in a skirmish, as in the exe.
unsigned Compute_Frame_CRC(void);

// Port: the same sum without the draws (the reference's value read from
// its memory at the same point, tools/ra2ref_crc.sh), logged with the
// generator's state as one line per frame when RA2_CRC_LOG is set:
//   "CRC frame <n> hash <hex> rnd <next1> <next2> <table[next1]> objs <count>
//    counts <infantry> <units> <buildings> <layers> <logic> draws <n>"
// and with RA2_CRC_DETAIL=<frame> the objects of that frame ("obj ...").
// The draws are not counted in the exe; Next1/Next2 give the draw count
// modulo 250 and the table entry tells two states apart.
unsigned Sync_Hash(int *objects);
void Sync_Hash_Log(void);

#endif
