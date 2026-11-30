// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LogicClass of game.exe 1.006 (Logic.cpp; see Logic.h). Phase 5 m5.1.

#include "Logic.h"

#include "House.h"
#include "Object.h"
#include "Super.h"  // m5.9
#include "Team.h"     // m5.6
#include "Trigger.h"  // m5.6
#include "Typelist.h"
#include "ra2_platform.h"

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
RA2_WEAK void Logic_Houses_AI(void) {}
RA2_WEAK void Logic_Combat_AI(void) {}
RA2_WEAK void Logic_Kamikaze_AI(void) {}  // m5.7-rocket

// game.exe 0x0053D890
void LogicClass::AI(void)
{
    // 2./3. the global trigger events and the scenario timers (m5.6).
    Triggers_AI();
    Logic_Tiberium_AI();
    // ---- m5.7-rocket ----
    // 6. 0x005317C0: the kamikaze missiles' orders.
    Logic_Kamikaze_AI();
    // ---- end ----
    // 7. every team's AI (m5.6).
    Teams_AI();
    // 8. the lightning storm (m5.9, Ion.cpp 0x00520200) and the
    // superweapon test harness (RA2_SUPER_TEST).
    Ion_Storm_AI();
    Super_Test_AI();
    // Every object's AI in index order. The exe's loop reads the count
    // again each round; an object that is no longer active after its AI
    // is taken out (the exe: Remove and the index stays).
    for (int i = 0; i < Count(); i++) {
        ObjectClass *object = (*this)[i];
        if (object == 0)
            continue;
        object->AI();
        if (i < Count() && (*this)[i] == object && !object->IsActive) {
            Remove(object);
            i--;
        }
    }
    // Port (m5.3): the deferred deletes of the objects that died in the
    // loop above (the exe deletes at once) and the combat test harness.
    Logic_Combat_AI();
    Logic_Factories_AI();
    // 15. every house's AI: its trigger part (HouseClass::AI 0x004E4B72,
    // m5.6) here, the rest is m5.5's.
    for (int i = 0; i < Houses.Count(); i++) {
        House_Victory_AI(Houses[i]);  // m5.9: the flags, supers, defeat check
        House_Triggers_AI(Houses[i]);
    }
    Logic_Houses_AI();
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
