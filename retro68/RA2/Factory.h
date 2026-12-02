// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// FactoryClass of game.exe 1.006 (Factory.cpp; 0x70 bytes, constructor
// 0x004B90A0): the production of one object (or a special) for a house,
// in 54 stages, the money taken a part at a time; the queue of the types
// to build after it. Every house keeps one factory per kind (HouseClass
// +0x52D8.. : aircraft, infantry, units, naval, buildings, defenses).
// docs/findings.md "Production, buildings and economy (m5.4)".

#ifndef RA2_FACTORY_H
#define RA2_FACTORY_H

#include "Abstract.h"
#include "Typelist.h"

class HouseClass;
class TechnoClass;
class TechnoTypeClass;

class FactoryClass : public AbstractClass
{
public:
    enum { STEP_COUNT = 54 };   // 0x36: a finished object

    // game.exe 0x004B90A0: suspended, no object, appended to Factories.
    // An AbstractClass in the exe (it takes a UniqueID; Phase 7).
    FactoryClass(void);
    // game.exe 0x004B9F40 (vf8): the object abandoned when the game is
    // not being cleared (0x00A40958), out of Factories.
    virtual ~FactoryClass(void);
    virtual RTTIType What_Am_I(void) const { return RTTI_FACTORY; }  // 0x004B9F20
    virtual int Size_Of(void) const { return 0x70; }                // 0x004B9F30
    using AbstractClass::Detach;

    // ---- Phase 7: save games (Factory.cpp; Load 0x004B9A40, Save
    // 0x004B9B90). The extras are the queue (count + type pointers).
    explicit FactoryClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    // Into Factories (the exe's object was listed by its creation).
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    // game.exe 0x004B9300: one logic frame (the stage and the money).
    void AI(void);
    // game.exe 0x004B9440: production of `type` for `house` (an object
    // made in limbo) or, when busy and `force` is not set, the queue.
    bool Demand_Production(TechnoTypeClass const *type, HouseClass *house, bool force);
    // game.exe 0x004B9630: halt; `manual` (the player's hold) is kept
    // in IsManual.
    bool Suspend(bool manual);
    // game.exe 0x004B9670: run again (the rate from Time_To_Build).
    bool Start(void);
    // game.exe 0x004B9780: the frames per stage, clamp(TimeToBuild / 54,
    // 1, 255).
    int Build_Rate(void) const;
    // game.exe 0x004B97C0: the object deleted, the money spent so far
    // back to the house.
    bool Abandon(void);
    // game.exe 0x004B98F0
    int Completion(void) const { return Stage; }
    // game.exe 0x004B9900
    bool Is_Done(void) const;
    // game.exe 0x004B9970: the object was placed; the factory is free.
    void Completed(void);
    // game.exe 0x004B9430: IsDifferent read and cleared.
    bool Has_Changed(void);
    // game.exe 0x004B9D70: the first queued type into production (House
    // Begin_Production with from_queue set).
    void Start_Next(void);
    // game.exe 0x004B9DF0: one queued `type` out of the queue.
    bool Remove_From_Queue(TechnoTypeClass const *type);
    // game.exe 0x004B9E40: `type` in production plus the queued ones.
    int Count_Total(TechnoTypeClass const *type) const;
    // game.exe 0x004B9E80
    bool Is_Queued(TechnoTypeClass const *type) const;
    // game.exe 0x004B9D50 (vfa): a deleted object lets go.
    void Detach(TechnoClass *object);
    // game.exe 0x004B9EB0 (for one factory): the rate again (the power
    // changed), keeping the stage.
    void Update_Rate(void);
    // The time left on the stage timer (0x00453EB0 on +0x28).
    int Timer_Left(void) const;

    int Stage;                  // +0x24 0..54
    int TimerStart;             // +0x28 (-1: stopped)
    int TimerLength;            // +0x30
    int Rate;                   // +0x34 frames per stage, 0 when halted
    int Step;                   // +0x38 1
    TypeList<TechnoTypeClass const *> Queue;  // +0x3C
    TechnoClass *Object;        // +0x54
    bool IsBlocked;             // +0x58 short of money
    bool IsDifferent;           // +0x59 a change the sidebar shows
    int Balance;                // +0x5C money still to take
    int SpecialItem;            // +0x64 superweapon (-1)
    HouseClass *House;          // +0x68
    bool IsSuspended;           // +0x6C
    bool IsManual;              // +0x6D
};

// 0x00A35E94 (count 0x00A35EA0): every factory.
extern TypeList<FactoryClass *> Factories;

#endif
