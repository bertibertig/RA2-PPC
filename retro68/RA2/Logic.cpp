// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LogicClass of game.exe 1.006 (Logic.cpp; see Logic.h). Phase 5 m5.1.

#include "Logic.h"
#include "Crate.h"  // Phase 5 finishing (skirmish-start)

#include "House.h"
#include "Object.h"
#include "Super.h"  // m5.9
#include "Team.h"     // m5.6
#include "Trigger.h"  // m5.6
#include "Typelist.h"
#include "ra2_platform.h"
#include "ra2_prof.h"  // perf: the Phase 5 logic zones
#include "Externs.h"  // perf (combat): Frame
#include "Type.h"     // perf (combat): ObjectTypeClass::ID
#include <stdlib.h>   // perf (combat): strtoul
#include <string.h>   // perf (combat): strncpy

#if defined(__GNUC__)
#define RA2_WEAK __attribute__((weak))
#else
#define RA2_WEAK
#endif

LogicClass Logic;
bool ExitEventProcessed = false;

// The exe's FPU mode (see Logic.h): 0x0077F110 (_ftol) loads the control
// word 0x0E7F from 0x007D8964 and never restores it.
namespace {
#if defined(__i386__)
unsigned short SavedControlWord = 0x037F;
#elif defined(__powerpc__) || defined(__ppc__)
double SavedFPSCR = 0.0;
#endif
}  // namespace

void Logic_FPU_Enter(void)
{
#if defined(__i386__)
    unsigned short chop = 0x0E7F;  // 53-bit precision, round toward zero, all masked
    unsigned mxcsr;
    __asm__ __volatile__("fnstcw %0" : "=m"(SavedControlWord));
    __asm__ __volatile__("fldcw %0" : : "m"(chop));
    __asm__ __volatile__("stmxcsr %0" : "=m"(mxcsr));
    mxcsr |= 0x6000;  // SSE code (the -msse2 files): toward zero as well
    __asm__ __volatile__("ldmxcsr %0" : : "m"(mxcsr));
#elif defined(__powerpc__) || defined(__ppc__)
    // Doubles are 53-bit already; RN = 01 (toward zero).
    __asm__ __volatile__("mffs %0" : "=f"(SavedFPSCR));
    __asm__ __volatile__("mtfsfi 7,1");
#endif
}

void Logic_FPU_Leave(void)
{
#if defined(__i386__)
    unsigned mxcsr;
    __asm__ __volatile__("fldcw %0" : : "m"(SavedControlWord));
    __asm__ __volatile__("stmxcsr %0" : "=m"(mxcsr));
    mxcsr &= ~0x6000u;
    __asm__ __volatile__("ldmxcsr %0" : : "m"(mxcsr));
#elif defined(__powerpc__) || defined(__ppc__)
    __asm__ __volatile__("mtfsf 0xFF,%0" : : "f"(SavedFPSCR));
#endif
}

// The weak defaults of the milestones' call sites (Logic.h).
RA2_WEAK void Logic_Tiberium_AI(void) {}
RA2_WEAK void Logic_Factories_AI(void) {}
// m5.5 defines it (HouseAI.cpp: HouseClass::AI with the trigger part);
// without it the houses' trigger part alone (m5.6).
RA2_WEAK void Logic_Houses_AI(void)
{
    for (int i = 0; i < Houses.Count(); i++) {
        House_Victory_AI(Houses[i]);  // m5.9
        House_Triggers_AI(Houses[i]);
    }
}
RA2_WEAK void Logic_Combat_AI(void) {}
RA2_WEAK void Logic_Kamikaze_AI(void) {}  // m5.7-rocket

// ---- perf (combat, Phase 5 finishing): the slow logic frames ----
// Port only. RA2_LOGIC_SLOW=<us> logs every logic frame slower than that
// with the time of each part of LogicClass::AI and its slowest object
// ("Logic slow: ..."); unset or 0 costs one test per mark. Works on the
// host and on the Mac (RA2PPC-Debug.log).
namespace {
enum { SLOW_START, SLOW_TRIGGERS, SLOW_OBJECTS, SLOW_COMBAT, SLOW_FACTORY, SLOW_HOUSES, SLOW_MARKS };
unsigned long SlowLimit = 0;
bool SlowRead = false;
unsigned long SlowMark[SLOW_MARKS] = {0, 0, 0, 0, 0, 0};
unsigned long SlowObjectTime = 0;
ObjectClass const *SlowObject = 0;
char SlowObjectName[0x19] = "";

inline void Slow_Mark(int mark)
{
    if (SlowLimit != 0)
        SlowMark[mark] = RA2Microseconds();
}

void Slow_Begin(void)
{
    if (!SlowRead) {
        SlowRead = true;
        char const *value = RA2GetEnv("RA2_LOGIC_SLOW");
        if (value != 0)
            SlowLimit = strtoul(value, 0, 0);
    }
    SlowObjectTime = 0;
    SlowObject = 0;
    SlowObjectName[0] = 0;
    Slow_Mark(SLOW_START);
}

void Slow_Object(ObjectClass const *object, unsigned long start)
{
    unsigned long took = RA2Microseconds() - start;
    if (took <= SlowObjectTime)
        return;
    SlowObjectTime = took;
    SlowObject = object;
    // The object may be gone after its AI: read its type's ID now only
    // when it is still active.
    SlowObjectName[0] = 0;
    if (object->IsActive && object->Class_Of() != 0) {
        strncpy(SlowObjectName, object->Class_Of()->ID, sizeof(SlowObjectName) - 1);
        SlowObjectName[sizeof(SlowObjectName) - 1] = 0;
    }
}

void Slow_End(void)
{
    if (SlowLimit == 0)
        return;
    unsigned long end = RA2Microseconds();
    if (end - SlowMark[SLOW_START] < SlowLimit)
        return;
    RA2Log("Logic slow: frame %d %lu us: triggers/teams %lu, objects %lu (slowest %s %lu), "
           "combat %lu, crates/factories %lu, houses %lu",
           Frame, end - SlowMark[SLOW_START], SlowMark[SLOW_TRIGGERS] - SlowMark[SLOW_START],
           SlowMark[SLOW_OBJECTS] - SlowMark[SLOW_TRIGGERS],
           SlowObjectName[0] != 0 ? SlowObjectName : (SlowObject != 0 ? "(gone)" : "-"),
           SlowObjectTime, SlowMark[SLOW_COMBAT] - SlowMark[SLOW_OBJECTS],
           SlowMark[SLOW_FACTORY] - SlowMark[SLOW_COMBAT], end - SlowMark[SLOW_FACTORY]);
}
}  // namespace
// ---- end ----

// game.exe 0x0053D890
void LogicClass::AI(void)
{
    Slow_Begin();  // perf (combat)
    // 2./3. the global trigger events and the scenario timers (m5.6).
    RA2_PROF_BEGIN(RA2_PROF_TRIGGERS);
    Triggers_AI();
    RA2_PROF_END(RA2_PROF_TRIGGERS);
    RA2_PROF_BEGIN(RA2_PROF_TIBERIUM);
    Logic_Tiberium_AI();
    RA2_PROF_END(RA2_PROF_TIBERIUM);
    // ---- m5.7-rocket ----
    // 6. 0x005317C0: the kamikaze missiles' orders.
    Logic_Kamikaze_AI();
    // ---- end ----
    // 7. every team's AI (m5.6).
    RA2_PROF_BEGIN(RA2_PROF_TRIGGERS);
    Teams_AI();
    RA2_PROF_END(RA2_PROF_TRIGGERS);
    // 8. the lightning storm (m5.9, Ion.cpp 0x00520200) and the
    // superweapon test harness (RA2_SUPER_TEST).
#if RA2_YURI
    Super_Logic_AI();  // m9.3: the dominator's sequence, the mutations
#endif
    Ion_Storm_AI();
    Super_Test_AI();
    Slow_Mark(SLOW_TRIGGERS);  // perf (combat)
    // Every object's AI in index order. The exe's loop reads the count
    // again each round; an object that is no longer active after its AI
    // is taken out (the exe: Remove and the index stays).
    RA2_PROF_BEGIN(RA2_PROF_OBJECTS);
    for (int i = 0; i < Count(); i++) {
        ObjectClass *object = (*this)[i];
        if (object == 0)
            continue;
        unsigned long objstart = SlowLimit != 0 ? RA2Microseconds() : 0;  // perf (combat)
        object->AI();
        if (SlowLimit != 0)
            Slow_Object(object, objstart);  // perf (combat)
        if (i < Count() && (*this)[i] == object && !object->IsActive) {
            Remove(object);
            i--;
        }
    }
    RA2_PROF_END(RA2_PROF_OBJECTS);
    Slow_Mark(SLOW_OBJECTS);  // perf (combat)
    // Port (m5.3): the deferred deletes of the objects that died in the
    // loop above (the exe deletes at once) and the combat test harness.
    RA2_PROF_BEGIN(RA2_PROF_COMBAT);
    Logic_Combat_AI();
    RA2_PROF_END(RA2_PROF_COMBAT);
    Slow_Mark(SLOW_COMBAT);  // perf (combat)
    // ---- Phase 5 finishing (skirmish-start) ----
    // 0x0053DE5C: MapClass vtable +0x6C, the crates' regeneration
    // (Crate.cpp), after the objects and before the tactical view, the
    // factories and the houses.
    Crates_AI();
    // ---- end ----
    RA2_PROF_BEGIN(RA2_PROF_FACTORY);
    Logic_Factories_AI();
    RA2_PROF_END(RA2_PROF_FACTORY);
    Slow_Mark(SLOW_FACTORY);  // perf (combat)
    // 15. every house's AI in house order (m5.5 Logic_Houses_AI:
    // HouseClass::AI 0x004E4110 calls m5.9's House_Victory_AI and then
    // m5.6's trigger part House_Triggers_AI 0x004E4B72 itself, so the
    // houses zone includes both).
    RA2_PROF_BEGIN(RA2_PROF_HOUSES);
    Logic_Houses_AI();
    RA2_PROF_END(RA2_PROF_HOUSES);
    Slow_End();  // perf (combat)
}

namespace {

DetachHook DetachHooks[16];
int DetachHookCount = 0;

}  // namespace

void Register_Detach_Hook(DetachHook hook)
{
    for (int i = 0; i < DetachHookCount; i++)
        if (DetachHooks[i] == hook)
            return;
    if (DetachHookCount < 16)
        DetachHooks[DetachHookCount++] = hook;
}

// game.exe 0x006ECB90 (partial: the notification lists 0x00AC0D64 ..,
// the bomb list, the kamikaze tracker, 0x004131D0, 0x006F7970 and the
// tactical view's Detach are the other milestones' hooks).
void Detach_All(AbstractClass *target, bool all)
{
    if (target == 0)
        return;
    for (int i = 0; i < Logic.Count(); i++) {
        ObjectClass *object = Logic[i];
        if (object != 0 && object != target)
            object->Detach(target, all);
    }
    for (int layer = 0; layer < LAYER_COUNT; layer++) {
        for (int i = 0; i < Layers[layer].Count(); i++) {
            ObjectClass *object = Layers[layer][i];
            if (object != 0 && object != target)
                object->Detach(target, all);
        }
    }
    if (all) {
        for (int i = 0; i < CurrentObjects.Count(); i++) {
            if (CurrentObjects[i] == target) {
                CurrentObjects[i]->Unselect();
                break;
            }
        }
    }
    for (int i = 0; i < DetachHookCount; i++)
        DetachHooks[i](target, all);
}
