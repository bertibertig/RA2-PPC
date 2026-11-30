// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LogicClass of game.exe 1.006 (Logic.cpp; the logic list at 0x00832470,
// a LayerClass: vtable 0x0079A8EC, data +4, count +0x10) and its AI
// (0x0053D890), the frame of the simulation MainLoop runs once per
// frame. Phase 5 m5.1.
//
// The other Phase 5 milestones fill the call sites marked below. Each is
// a function with an empty default that is defined weak in Logic.cpp: a
// milestone defines the function (strong) in its own file and the linker
// takes that one, without an edit here.

#ifndef RA2_LOGIC_H
#define RA2_LOGIC_H

#include "Layer.h"

class AbstractClass;

class LogicClass : public LayerClass
{
public:
    // game.exe 0x0053D890 (LogicClass::AI), in the exe's order:
    //  1. 0x00A6EB18++ (a frame counter of the logic; not kept)
    //  2. the global trigger events (0x00866170 with 0x006B3DF0): m5.6
    //     Triggers_AI (Trigger.cpp)
    //  3. the scenario timers (Scen +0x7C8 ..; the mission timer and the
    //     sidebar redraw): m5.6 (in Logic_Trigger_Events_AI)
    //  4. lightning and ion storms, every 120 frames 0x0055A300, the cell
    //     lighting: not ported (no storms in a skirmish without them)
    //  5. 0x006E9F20 and 0x006E9490 (the Tiberium growth and spread; they
    //     draw from Scen.Random): Logic_Tiberium_AI (m5.4, Tiberium.cpp)
    //  6. the bombs (0x004361F0), 0x005317C0, 0x0053E3D0(0, 0): not ported
    //     (empty at rest)
    //  7. every team's AI (a copy of the Teams vector 0x0086617C): m5.6
    //     Teams_AI (Team.cpp)
    //  8. 0x005DD6D0, 0x005333F0, 0x00520200 (the ion cannon/weather):
    //     not ported
    //  9. the vector 0x00AB6624 backwards (AI each; the radiation sites):
    //     not ported (empty)
    // 10. the light converts' update and the EM pulses: not ported
    // 11. every object of this list: AI (vtable +0x5C), in index order;
    //     an object that is not active afterwards leaves the list
    // 12. outside single player the vector 0x00A35E64: not ported
    // 13. 0x00521A70, 0x0041F110, MapClass vf1b, TacticalMap's AI: the
    //     tactical view's AI runs in MainLoop already (port)
    // 14. the factories (the vector 0x00A35E94, AI each): m5.4
    //     Logic_Factories_AI
    // 15. every house's AI (vtable +0x5C) in house order: m5.5
    //     Logic_Houses_AI (HouseClass::AI, the trigger part
    //     House_Triggers_AI of m5.6 inside)
    // 16. the followed object (0x0049EC40): the view follows it: not
    //     ported
    void AI(void);
};

extern LogicClass Logic;  // 0x00832470

// The milestone call sites of LogicClass::AI (weak empty defaults).
void Logic_Tiberium_AI(void);        // m5.4 Tiberium growth and spread (Tiberium.cpp)
void Logic_Factories_AI(void);       // m5.4
void Logic_Houses_AI(void);          // m5.5
// ---- m5.7-rocket ----
// Step 6's 0x005317C0 (KamikazeControl AI, SpawnManager.cpp): the
// launched missiles are ordered at their target cells every 30 frames.
void Logic_Kamikaze_AI(void);
// ---- end ----
// m5.3 (port only, Combat.cpp): after the objects' AI (bullets and anims
// are logic objects, TechnoClass::AI runs Combat_AI): the deferred
// deletes of the dead objects and the combat test harness.
void Logic_Combat_AI(void);

// The exe's FPU mode for the game state: after the first float-to-int
// conversion (_ftol 0x0077F110 loads the control word 0x0E7F from
// 0x007D8964 and never restores it) the whole game runs with 53-bit
// precision and rounding toward zero. MainLoop sets it around
// LogicClass::AI and Queue_AI (x87 control word and MXCSR on the host,
// FPSCR RN on the PPC) and restores the caller's mode afterwards, so the
// drawing keeps round-to-nearest (what Phase 4 matched against).
void Logic_FPU_Enter(void);
void Logic_FPU_Leave(void);

// game.exe 0x006ECB90 (AnnounceExpiredPointer, inferred name Detach_All):
// every holder of a pointer to `target` drops it: the objects of the
// logic list and of the layers (Detach), the selection, then each
// registered hook (the other milestones' lists: teams, triggers,
// factories, houses). `all` false is a removal from the map only.
void Detach_All(AbstractClass *target, bool all);
typedef void (*DetachHook)(AbstractClass *target, bool all);
// Up to 16 hooks; registering one twice keeps one.
void Register_Detach_Hook(DetachHook hook);

// 0x00A35DB0: an EXIT event was executed (MainLoop stops counting frames
// and the game loop ends).
extern bool ExitEventProcessed;

#endif
