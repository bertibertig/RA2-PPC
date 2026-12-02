// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FactoryClass of game.exe 1.006 (Factory.h), Factory.cpp.

#include "Factory.h"

#include "Building.h"
#include "Combat.h"
#include "House.h"
#include "Production.h"
#include "Type.h"
#include "Techno.h"    // m6.3 (Techno_Is_Players)
#include "Vocclass.h"  // m6.3
#include "ra2_platform.h"

TypeList<FactoryClass *> Factories;

// game.exe 0x004B90A0
FactoryClass::FactoryClass(void)
    : Stage(0), TimerStart(-1), TimerLength(0), Rate(0), Step(1), Object(0), IsBlocked(false),
      IsDifferent(false), Balance(0), SpecialItem(-1), House(0), IsSuspended(true),
      IsManual(false)
{
    Factories.Add(this);
}

// game.exe 0x004B9F40
FactoryClass::~FactoryClass(void)
{
    if (House != 0)
        Abandon();
    Factories.Remove(this);
}

int FactoryClass::Timer_Left(void) const
{
    return Timer_Time_Left(TimerStart, TimerLength);
}

// game.exe 0x004B9300
void FactoryClass::AI(void)
{
    if (IsSuspended)
        return;
    if (Object == 0 && SpecialItem == -1)
        return;
    if (Object != 0 && Stage == STEP_COUNT)
        return;
    if (Timer_Left() != 0 || Rate == 0)
        return;
    Stage += Step;
    TimerStart = Production_Frame();
    TimerLength = Rate;
    IsDifferent = true;
    int pay = 0;
    if (Object != 0) {
        int left = STEP_COUNT - Stage;
        pay = left == 0 ? Balance : Balance / left;
    }
    if (pay > Balance)
        pay = Balance;
    if (House->Available_Money() < pay) {
        IsBlocked = true;
        Stage--;
    } else {
        House->Spend_Money(pay);
        IsBlocked = false;
        Balance -= pay;
    }
    if (Stage == STEP_COUNT) {
        IsSuspended = true;
        Rate = 0;
        TimerStart = -1;
        TimerLength = 0;
        House->Spend_Money(Balance);
        Balance = 0;
    }
}

// game.exe 0x004B9440
bool FactoryClass::Demand_Production(TechnoTypeClass const *type, HouseClass *house, bool force)
{
    bool building = type->What_Am_I() == RTTI_BUILDINGTYPE;
    if (building)
        Abandon();
    bool idle = (Rate == 0 || IsSuspended) && Queue.Count() == 0 &&
                (Object == 0 || !IsSuspended);
    if (building || idle || force) {
        IsDifferent = true;
        IsSuspended = true;
        Rate = 0;
        Stage = 0;
        House = house;
        Object = Type_Create_One_Of(type, house);
        // A computer house's building: object +0x59A (set; meaning not
        // traced, not kept by the port).
        Balance = Type_Cost_Of(type, house);
        // perf (Phase 5, port only): the buildup shape the placement will
        // load, read ahead now.
        if (building)
            Building_Type_Prefetch_Buildup((BuildingTypeClass const *)type);
        return Object != 0;
    }
    if (Queue.Count() >= ProductionRules.MaximumQueuedObjects || house->Limit_Reached(type)) {
        // m6.3: 0x004B950B, the player's house hears ScoldSound= (Rules
        // +0x620; global, centre pan).
        if (Techno_Is_Players(house))
            Play_Rules_Sound(0x620, 0x2000, 1.0f);
        return false;
    }
    Queue.Add(type);
    return true;
}

// game.exe 0x004B9630
bool FactoryClass::Suspend(bool manual)
{
    if (IsSuspended)
        return false;
    IsManual = manual;
    IsSuspended = true;
    Rate = 0;
    TimerStart = -1;
    TimerLength = 0;
    return true;
}

// game.exe 0x004B9670
bool FactoryClass::Start(void)
{
    if ((Object == 0 && SpecialItem == -1) || !IsSuspended || Is_Done())
        return false;
    IsSuspended = false;
    Rate = Build_Rate();
    TimerStart = Production_Frame();
    TimerLength = Rate;
    int left = STEP_COUNT - Stage;
    int pay = Object != 0 ? (left == 0 ? Balance : Balance / left) : 0;
    if (pay > Balance)
        pay = Balance;
    if (pay <= House->Available_Money()) {
        IsManual = true;
        return true;
    }
    return false;
}

// game.exe 0x004B9780
int FactoryClass::Build_Rate(void) const
{
    if (Object == 0)
        return 1;
    int rate = Techno_Time_To_Build(Object) / STEP_COUNT;
    if (rate < 1)
        rate = 1;
    if (rate > 255)
        rate = 255;
    return rate;
}

// game.exe 0x004B9EB0's part for one factory.
void FactoryClass::Update_Rate(void)
{
    if (Rate == 0 || IsSuspended || Object == 0)
        return;
    Rate = Build_Rate();
}

// game.exe 0x004B97C0
bool FactoryClass::Abandon(void)
{
    if (Object != 0) {
        RA2Log("Abandoning production of %s", Object->Name());
        House->Refund_Money(Type_Cost_Of(Object->Techno_Type_Class(), House) - Balance);
        Balance = 0;
    }
    SpecialItem = -1;
    Rate = 0;
    TimerStart = -1;
    TimerLength = 0;
    Stage = 0;
    IsSuspended = true;
    IsDifferent = true;
    // A computer house resets its AI's choice of the kind (+0x553C..
    // +0x5548): m5.5.
    if (Object != 0) {
        // The exe deletes the limbo object with ScenarioLoading raised
        // (no messages).
        TechnoClass *object = Object;
        Object = 0;
        delete object;
        return true;
    }
    return false;
}

// game.exe 0x004B9900
bool FactoryClass::Is_Done(void) const
{
    return (Object != 0 && Stage == STEP_COUNT) || (SpecialItem != -1 && Stage == STEP_COUNT);
}

// game.exe 0x004B9970
void FactoryClass::Completed(void)
{
    if (Object == 0 && SpecialItem == -1)
        return;
    if (Stage != STEP_COUNT)
        return;
    Object = 0;
    SpecialItem = -1;
    IsSuspended = true;
    IsDifferent = true;
    Stage = 0;
    TimerStart = -1;
    TimerLength = 0;
}

// game.exe 0x004B9430
bool FactoryClass::Has_Changed(void)
{
    bool changed = IsDifferent;
    IsDifferent = false;
    return changed;
}

// game.exe 0x004B9D70
void FactoryClass::Start_Next(void)
{
    if (Queue.Count() == 0 || Object != 0 || House == 0)
        return;
    TechnoTypeClass const *type = Queue[0];
    Queue.Remove(type);
    House->Begin_Production(type->What_Am_I(), Techno_Type_Index(type), type->Naval, true);
}

// game.exe 0x004B9DF0
bool FactoryClass::Remove_From_Queue(TechnoTypeClass const *type)
{
    for (int i = Queue.Count() - 1; i >= 0; i--) {
        if (Queue[i] == type) {
            Queue.Remove(type);
            IsDifferent = true;
            return true;
        }
    }
    return false;
}

// game.exe 0x004B9E40
int FactoryClass::Count_Total(TechnoTypeClass const *type) const
{
    int count = 0;
    if (Object != 0 && Object->Techno_Type_Class() == type)
        count++;
    for (int i = 0; i < Queue.Count(); i++)
        if (Queue[i] == type)
            count++;
    return count;
}

// game.exe 0x004B9E80
bool FactoryClass::Is_Queued(TechnoTypeClass const *type) const
{
    for (int i = 0; i < Queue.Count(); i++)
        if (Queue[i] == type)
            return true;
    return false;
}

// game.exe 0x004B9D50
void FactoryClass::Detach(TechnoClass *object)
{
    if (Object == object)
        Object = 0;
}
