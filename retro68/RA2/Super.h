// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Phase 5 m5.9: the superweapons (SuperClass of game.exe 1.006, Super.CPP,
// 0x0069C730..0x0069EF60), the lightning storm (Ion.cpp 0x0051F930..
// 0x00520BF0), and the end of a game: the houses' win/lose flags, the
// defeat check, the main loop's end (MainLoop.CPP 0x0053F840) and the
// score screen (MPScore.cpp 0x005AAA40). docs/findings.md "Superweapons,
// victory and defeat (m5.9)".
//
// The house parts (House.CPP) live in Super.cpp (supers) and HouseWin.cpp
// (victory); the house keeps its supers and its victory state in the m5.9
// block of House.h.

#ifndef RA2_SUPER_H
#define RA2_SUPER_H

#include "Abstract.h"
#include "CoordTypes.h"
#include "Typelist.h"

class HouseClass;
class SuperWeaponTypeClass;
class AnimClass;
class BulletClass;
class TechnoClass;
class InfantryTypeClass;
#if RA2_YURI
class AnimTypeClass;
class InfantryClass;
class WarheadTypeClass;
#endif

// SuperClass (Super.CPP; 0x68 bytes, an AbstractClass: it takes a
// UniqueID). One per SuperWeaponType per house, made by the house's
// constructor in type order (0x004E24AD).
class SuperClass : public AbstractClass
{
public:
    // game.exe 0x0069C730: the timer started at the current frame with
    // nothing left, CanHold set, the chrono cell invalid.
    SuperClass(SuperWeaponTypeClass *type, HouseClass *owner);
    virtual ~SuperClass(void);
    virtual RTTIType What_Am_I(void) const { return RTTI_SUPER; }
    virtual int Size_Of(void) const { return 0x68; }

    // ---- Phase 7: save games (Super.cpp; Load 0x0069E9F0, Save
    // 0x0069EAD0, no extras). Load swizzles +0x24, +0x28, +0x50 and
    // clears the charge drain timer (+0x40, +0x44).
    explicit SuperClass(NoInitClass const &x);
    virtual void Persist(PersistImage &image);
    // Into Supers (the exe's object was listed by its creation).
    virtual void Persist_Loaded(void);
    // ---- end Phase 7 ----

    // game.exe 0x0069CCF0 (Grant): present; the charge starts (or, with
    // ManualControl, waits). False when it was present already.
    bool Grant(bool one_time, bool announce, bool onhold);
    // game.exe 0x0069CF40 (Remove): gone (not ready, not present).
    bool Remove(void);
    // game.exe 0x0069CC60 (Set_On_Hold): the charge paused (low power) or
    // running again.
    bool Set_On_Hold(bool onhold);
    // game.exe 0x0069D390 (AI): the charge; true when the cameo changes
    // (ready, or another clock stage). The player hears the ready voice.
    bool AI(bool player);
    // game.exe 0x0069D560 (Anim_Stage): the clock frame 0..54 (54 ready).
    int Anim_Stage(void) const;
    // game.exe 0x0069D690 (Forced_Charge): ready at once.
    void Forced_Charge(bool announce);
    // game.exe 0x0069CFB0 / 0x0069CFC0 (Set_Ready, Reset): the ready flag;
    // the charge restarted from RechargeTime.
    void Set_Ready(bool ready) { IsReady = ready; }
    void Reset(void);
    // game.exe 0x0069D760: the type's IsPowered.
    bool Is_Powered(void) const;
    // game.exe 0x0069D820: ready and not on hold.
    bool Is_Ready(void) const { return !IsSuspended && IsReady; }
    // game.exe 0x0069E990: still charging (the cameo's clock).
    bool Is_Charging(void) const;
    // game.exe 0x0069D770: the cameo's label (TXT_HOLD, TXT_READY; the
    // charge drain's labels for Yuri's Force Shield), 0 for none.
    wchar_t const *Cameo_Text(void) const;
    // game.exe 0x0069D090 (Place): fired at `cell` when ready (or a
    // PostClick weapon). True when it was one-time and is used up.
    bool Place(CellStruct const &cell, bool player);
    // game.exe 0x0069D850 (Launch): the effect of the type.
    bool Launch(CellStruct const &cell, bool player);

    // The CDTimerClass at +0x2C (start, -1 stopped) / +0x34 (left).
    int Time_Left(void) const;
    void Timer_Start(int length);
    void Timer_Stop(void);

    SuperWeaponTypeClass *Type;  // +0x24
    HouseClass *Owner;           // +0x28
    int TimerStart;              // +0x2C
    int TimerLeft;               // +0x34
    bool BlinkState;             // +0x3C (cleared by Grant)
    // +0x40, +0x44: a 64-bit Audio_Get_Time (ms; low, high) at which the
    // countdown's flash (BlinkState) toggles next (Print_Timer
    // 0x006A5280); YRpp calls it the charge drain timer. Load clears it.
    int ChargeDrainTimer[2];
    bool CanHold;                // +0x48 (cleared by trigger action 0x22)
    CellStruct ChronoCell;       // +0x4A the Chronosphere's source cell
    AnimClass *Anim;             // +0x50 the Chronosphere's placement anim
    bool AnimInList;             // +0x54
    bool IsPresent;              // +0x55
    bool IsOneTime;              // +0x56
    bool IsReady;                // +0x57
    bool IsSuspended;            // +0x58 on hold
    int CameoStage;              // +0x5C the last clock stage (-1)
    int ChargeDrainState;        // +0x60 (-1)
#if RA2_YURI
    // m9.3 (gamemd.exe layout +0x50, +0x54): the Force Shield's fade
    // sound countdown (ForceShieldDuration - ForceShieldPlayFadeSoundTime
    // frames, -1 off; AI 0x006CBCA0 plays the type's SpecialSound at 0)
    // and the coordinate it plays at.
    int SpecialSoundTimer;
    CoordStruct SpecialSoundCoord;
#endif
};

// 0x00A35D28: every super, in creation order.
extern TypeList<SuperClass *> Supers;

// 0x00A35DB8 (count 0x00A35DC8): the supers whose countdown shows on the
// tactical view (ShowTimer= types, not of a MultiplayPassive house), in
// the order they were granted. Grant adds, Remove, the one-time Place and
// the destructor take out; Put_All/Get_All keep it (swizzled pointers);
// TacticalClass::Render draws it (Print_Timer 0x006A5280).
extern TypeList<SuperClass *> ShowTimers;

// 0x00833694: the super the player targets (-1 none; the Chronosphere's
// warp sets 4, its ChronoWarp).
extern int SuperTargeting;

// The session options the scenario start copies (Session 0x00A3D2C2
// ShortGame, 0x00A3D2C3 SuperWeapons).
extern bool SessionShortGame;
extern bool SessionSuperWeapons;

// The rules values of this milestone (RulesClass offsets), read once per
// rules file like Economy.h's.
struct SuperRulesStruct {
    int LightningDeferment;      // +0x13E8 [General] (250)
    int LightningDamage;         // +0x13EC (250)
    int LightningStormDuration;  // +0x13F0 (180)
    int LightningHitDelay;       // +0x13F4 (10)
    int LightningScatterDelay;   // +0x13F8 (5)
    int LightningCellSpread;     // +0x13FC (10)
    int LightningSeparation;     // +0x1400 (3)
    bool LightningPrintText;     // +0x1404
    int LightningSounds;         // +0x664 the count of [AudioVisual] LightningSounds
    int IronCurtainDuration;     // +0xCA4 (750)
    double SavourDelay;          // +0x1130 [General] minutes (.1)
    int ParaDropNum[3];          // Amer, Ally, Sov ParaDropNum (8, 6, 9)
#if RA2_YURI
    // ---- m9.3: Yuri's Revenge (RulesClass offsets of gamemd.exe) ----
    WarheadTypeClass *DominatorWarhead;   // +0x2F8 [General]
    AnimTypeClass *DominatorFirstAnim;    // +0x2FC
    AnimTypeClass *DominatorSecondAnim;   // +0x300
    int DominatorFireAtPercentage;        // +0x304
    int DominatorCaptureRange;            // +0x308
    int DominatorDamage;                  // +0x30C
    AnimTypeClass *PermaControlledAnim;   // +0x324 [CombatDamage] PermaControlledAnimationType
    AnimTypeClass *IonBlast;              // +0x298 [General] (the Genetic Mutator's anim)
    AnimTypeClass *ForceShieldInvokeAnim; // +0x34C
    AnimTypeClass *InfantryMutate;        // +0xB4 (InfDeath 9's anim)
    InfantryTypeClass *AnimToInfantry[4]; // +0xCE4 [General] AnimToInfantry (MakeInfantry= index)
    int AnimToInfantryCount;
    int MutateMakeInfantry;               // the InfantryMutate anim's MakeInfantry= (art, -1)
    WarheadTypeClass *MutateWarhead;      // +0xF98 [SpecialWeapons]
    WarheadTypeClass *MutateExplosionWarhead;  // +0xF9C
    bool MutateExplosion;                 // +0x17C8 [General]
    int PsychicRevealRadius;              // +0xFEC [CombatDamage]
    int DominatorSound;                   // +0x24C [AudioVisual] PsychicDominatorActivateSound
    int MutatorSound;                     // +0x250 GeneticMutatorActivateSound
    int RevealSound;                      // +0x254 PsychicRevealActivateSound
    int ForceShieldRadius;                // +0x17B8 [General] cells
    int ForceShieldDuration;              // +0x17BC
    int ForceShieldBlackoutDuration;      // +0x17C0
    int ForceShieldPlayFadeSoundTime;     // +0x17C4
    int AISuperDefenseProbability[3];     // +0xEC8 (per difficulty)
    int AISuperDefenseFrames;             // +0xEE0
    int AISuperDefenseDistance;           // +0xEE4 cells
    // +0x1194.. AIIonCannon<kind>Value= (3 per difficulty), the AI's
    // target values (0x0050CBF0): AIV_CONYARD .. AIV_TEMPLE.
    enum {
        AIV_CONYARD, AIV_WARFACTORY, AIV_POWER, AIV_TECHCENTER, AIV_ENGINEER, AIV_THIEF,
        AIV_HARVESTER, AIV_MCV, AIV_APC, AIV_BASEDEFENSE, AIV_PLUG, AIV_HELIPAD, AIV_TEMPLE, AIV_COUNT
    };
    int AIValue[AIV_COUNT][3];
#endif
};
extern SuperRulesStruct SuperRules;
void Read_Super_Rules(void);

// ---- the house's supers (House.CPP) ----
// The house constructor's part (0x004E24AD): one SuperClass per type.
void House_Make_Supers(HouseClass *house);
void House_Free_Supers(HouseClass *house);
// game.exe 0x004F4B20 (inferred name Update_Supers_Power): supers whose
// building is gone are removed, the others on hold on low power.
void House_Update_Supers_Power(HouseClass *house);
// game.exe 0x004F4DB0 (inferred name Update_Supers_Grant): supers whose
// building the house has are granted (and the player's cameo added).
void House_Update_Supers_Grant(HouseClass *house);
// game.exe 0x004E68D0 (Place_Special, inferred name): the SPECIAL_PLACE
// event's work.
void House_Place_Special(HouseClass *house, int index, CellStruct const &cell);
// HouseClass::AI 0x004E4110's supers loop: every present super's AI;
// the player's sidebar repainted when a cameo changed.
void House_Supers_AI(HouseClass *house);

// ---- the player's side (Sidebar.CPP / Display) ----
// game.exe 0x006809F0's special branch: a click on the super's cameo.
void Special_Cameo_Click(int index);
// The targeting mode's click on a cell: the SPECIAL_PLACE event. True
// when the mode took the click.
bool Special_Target_Click(CellStruct const &cell);
// The right button cancels the targeting mode. True when it was on.
bool Special_Target_Cancel(void);
// The SPECIAL_PLACE event (0x004B6470 ctor: id at +7, cell at +0xB/+0xD).
void Event_Special_Place(HouseClass *house, int index, CellStruct const &cell);

// ---- techno parts ----
// TechnoClass vtable +0x148 (game.exe 0x006D86B0): the iron curtain for
// `duration` frames; vtable +0x32C (0x0041B390) while it lasts.
void Techno_Set_Iron_Curtain(TechnoClass *techno, int duration);
bool Techno_Is_Iron_Curtained(TechnoClass const *techno);

// ---- bullets (Bullet.cpp's m5.9 block) ----
// game.exe 0x0045F710's Vertical= branch: the nuke missiles. Returns true
// when it handled the frame.
bool Bullet_Vertical_AI(BulletClass *bullet);

// ---- the lightning storm (Ion.cpp) ----
// game.exe 0x0051F930 (Start): a storm of `duration` frames at `cell`
// (a random legal one when invalid) after `deferment` frames.
void Ion_Storm_Start(int duration, int deferment, CellStruct cell, HouseClass *house);
// game.exe 0x0051FBB0 (Stop, trigger action 0x2D).
void Ion_Storm_Stop(void);
// game.exe 0x0051FC30 / 0x0051FC50: a storm runs (or is deferred).
bool Ion_Storm_Active(void);
bool Ion_Storm_Pending(void);
// game.exe 0x0051FE50: one strike at `coord`'s cell (trigger action 0x66).
void Ion_Strike(CoordStruct const &coord);
// game.exe 0x00520200: the storm's frame (LogicClass::AI).
void Ion_Storm_AI(void);
// Clear_Scenario: the storm's lists and state.
void Ion_Storm_Clear(void);

// ---- paradrops (m5.7) ----
// game.exe 0x0063A690: the paratroopers flown in by m5.7's PDPLANE
// (Paradrop_Reinforcements). False when no plane could be made.
bool Super_Paradrop_Hook(HouseClass *house, CellStruct const &cell,
                         InfantryTypeClass *const *types, int const *counts, int kinds);

// ---- the end of a game (HouseWin.cpp) ----
extern bool PlayerWins;      // 0x00A35DB1
extern bool PlayerLoses;     // 0x00A40C78
extern bool PlayerRestarts;  // 0x00866250
extern int PlayerObserving;  // 0x00A3D548
// HouseClass::AI 0x004E4110's flags, supers and defeat check (LogicClass::AI
// calls it per house before House_Triggers_AI).
void House_Victory_AI(HouseClass *house);
// MainLoop.CPP 0x0053F840: the game ends (win, lose or restart set).
bool Game_End_Pending(void);
// Do_Win / Do_Lose and the score screen after the loop; `seconds` of game
// time for the score. True when the campaign's next mission or replay was
// started (campaign pass 2): the game loop goes on.
bool Game_End_Run(unsigned long seconds);
// The score's kill and loss counts (TechnoClass::Take_Damage).
void Score_Record_Kill(TechnoClass *victim, TechnoClass *killer);

#if RA2_YURI
// ---- m9.3: Yuri's Revenge supers (Super.cpp; docs/findings.md "Phase 9
// m9.3: YR super weapons") ----
// gamemd.exe 0x0053AF40 (PsyDom::Update, called by the storm's AI
// 0x0053A6C0) and the port's Genetic Mutator follow-up (the BRUTE made
// when an InfDeath 9 anim ends, AnimClass 0x00423AC0's MakeInfantry=
// part). LogicClass::AI calls it before Ion_Storm_AI.
void Super_Logic_AI(void);
// gamemd.exe 0x0053B400: the Psychic Dominator's sequence runs.
bool PsyDom_Active(void);
// gamemd.exe 0x00517FA0's InfDeath 9 case: the infantry becomes the
// InfantryMutate anim (its MakeInfantry= infantry follows for the killer's
// house, else the house of the super's damage); false when it cannot
// (a building in the cell, land a foot cannot walk): it dies with Die2.
bool Infantry_Mutate(InfantryClass *infantry, TechnoClass *killer);
// gamemd.exe 0x005098F0 (HouseClass::AI_Super_Weapons, called by
// Expert_AI 0x004FD500; game.exe 0x004F3910 the same without the Yuri
// kinds): a computer house fires its ready supers.
void House_AI_Supers(HouseClass *house);
#endif

// ---- the test harness (RA2_SUPER_TEST) ----
void Super_Test_AI(void);
// Conquer.cpp: one logic frame's time (the burst's slowest frame).
void Super_Test_Logic_Time(unsigned long us);

#endif
