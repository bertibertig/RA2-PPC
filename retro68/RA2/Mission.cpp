// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// MissionClass of game.exe 1.006 (Mission.cpp; see Mission.h), the
// mission names and MissionControlClass.

#include "Mission.h"

#include <string.h>

#include <windows.h>

#include "Ccini.h"
#include "ra2_platform.h"

namespace {

// 0x007CD774
char const *const MissionNames[MISSION_COUNT] = {
    "Sleep", "Attack", "Move", "QMove", "Retreat", "Guard", "Sticky", "Enter", "Capture", "Eaten",
    "Harvest", "Area Guard", "Return", "Stop", "Ambush", "Hunt", "Unload", "Sabotage", "Construction",
    "Selling", "Repair", "Rescue", "Missile", "Harmless", "Open", "Patrol", "Paradrop Approach",
    "Paradrop Overfly", "Wait", "Attack Move"};

}  // namespace

// game.exe 0x00594FE0
MissionType Mission_From_Name(char const *name)
{
    if (name == 0)
        return MISSION_NONE;
    for (int i = 0; i < MISSION_COUNT; i++)
        if (_stricmp(MissionNames[i], name) == 0)
            return (MissionType)i;
    return MISSION_NONE;
}

char const *Mission_Name(int mission)
{
    return mission >= 0 && mission < MISSION_COUNT ? MissionNames[mission] : "<none>";
}

/*
 * MissionControlClass (Phase 5 m5.1).
 */

MissionControlClass MissionControl[MISSION_COUNT];

// game.exe 0x00594DD0
MissionControlClass::MissionControlClass(void) :
    Mission(MISSION_NONE),
    NoThreat(false),
    Zombie(false),
    Recruitable(true),
    Paralyzed(false),
    Retaliate(true),
    Scatter(true),
    Rate(0.016),
    AARate(0.016)
{
}

// game.exe 0x00594E30
bool MissionControlClass::Read_INI(CCINIClass &ini)
{
    char const *name = Mission == MISSION_NONE ? "<none>" : Mission_Name(Mission);
    if (!ini.Is_Present(name))
        return false;
    NoThreat = ini.Get_Bool(name, "NoThreat", NoThreat);
    Zombie = ini.Get_Bool(name, "Zombie", Zombie);
    Recruitable = ini.Get_Bool(name, "Recruitable", Recruitable);
    Paralyzed = ini.Get_Bool(name, "Paralyzed", Paralyzed);
    Retaliate = ini.Get_Bool(name, "Retaliate", Retaliate);
    Scatter = ini.Get_Bool(name, "Scatter", Scatter);
    Rate = ini.Get_Double(name, "Rate", Rate);
    AARate = ini.Get_Double(name, "AARate", 0.0);
    if (AARate == 0.0)
        AARate = Rate;
    return true;
}

// The exe inlines it: ftol(Rate * 900.0) (0x0079B608).
int MissionControlClass::Normal_Delay(void) const
{
    double frames = Rate * 900.0;
    return (int)frames;
}

int MissionControlClass::AA_Delay(void) const
{
    double frames = AARate * 900.0;
    return (int)frames;
}

// The loop at the end of 0x00652270.
void Mission_Control_Read_INI(CCINIClass &ini)
{
    int read = 0;
    for (int i = 0; i < MISSION_COUNT; i++) {
        MissionControl[i].Mission = (MissionType)i;
        if (MissionControl[i].Read_INI(ini))
            read++;
    }
    RA2Log("MissionControl: %d mission sections, Guard delay %d, Area Guard delay %d frames", read,
           MissionControl[MISSION_GUARD].Normal_Delay(),
           MissionControl[MISSION_AREA_GUARD].Normal_Delay());
}

// game.exe 0x00594DB0
bool Is_Recruitable_Mission(MissionType mission)
{
    if (mission == MISSION_NONE)
        return true;
    return MissionControl[mission].Recruitable;
}

/*
 * MissionClass.
 */

// game.exe 0x00594500
MissionClass::MissionClass(void) :
    Mission(MISSION_NONE),
    SuspendedMission(MISSION_NONE),
    MissionQueue(MISSION_NONE),
    IsMissionChanged(false),
    Status(0),
    MissionStartFrame(0)
{
    Timer.Set(0);
}

// game.exe 0x005950D0 (the exe indexes the table with Mission as it is;
// the port gives entry 0 for none).
MissionControlClass const &MissionClass::Control(void) const
{
    int index = Mission < 0 || Mission >= MISSION_COUNT ? 0 : (int)Mission;
    return MissionControl[index];
}

// game.exe 0x00594770
MissionType MissionClass::Get_Mission(void) const
{
    return Mission == MISSION_NONE ? MissionQueue : Mission;
}

// game.exe 0x00594CB0
void MissionClass::Queue_Mission(MissionType mission, bool start)
{
    if ((Mission == MISSION_WAIT && mission == MISSION_GUARD) || Mission == MISSION_SELLING)
        return;
    if (mission != MISSION_NONE
        && (Mission != mission || (MissionQueue != mission && MissionQueue != MISSION_NONE))) {
        MissionQueue = mission;
        IsMissionChanged = false;
    }
    if (start && Ready_To_Commence())
        Commence();
}

// game.exe 0x00594C50
bool MissionClass::Commence(void)
{
    if (MissionQueue == MISSION_NONE)
        return false;
    Mission = MissionQueue;
    MissionQueue = MISSION_NONE;
    Status = 0;
    Timer.Set(0);
    MissionStartFrame = Frame;
    IsMissionChanged = false;
    return true;
}

// game.exe 0x00594710
void MissionClass::Assign_Mission(MissionType mission)
{
    if (Mission == MISSION_WAIT && mission == MISSION_GUARD)
        return;
    Mission = mission;
    MissionQueue = MISSION_NONE;
    IsMissionChanged = false;
    Status = 0;
    MissionStartFrame = Frame;
    Timer.Set(0);
}

// game.exe 0x00594D20
void MissionClass::Override_Mission(MissionType mission)
{
    if ((Mission == MISSION_WAIT && mission == MISSION_GUARD) || Mission == MISSION_SELLING)
        return;
    if (MissionQueue != MISSION_NONE)
        SuspendedMission = MissionQueue;
    else
        SuspendedMission = Mission;
    Mission = mission;
    IsMissionChanged = false;
}

// game.exe 0x00594D80
bool MissionClass::Restore_Mission(void)
{
    if (SuspendedMission == MISSION_NONE)
        return false;
    Mission = SuspendedMission;
    SuspendedMission = MISSION_NONE;
    IsMissionChanged = false;
    return true;
}

// game.exe 0x00594790
void MissionClass::AI(void)
{
    ObjectClass::AI();
    if (!IsActive)
        return;
    if (!Timer.Expired() || Strength <= 0)
        return;
    int delay;
    switch (Mission) {
    case MISSION_SLEEP: delay = Mission_Sleep(); break;
    case MISSION_ATTACK: delay = Mission_Attack(); break;
    case MISSION_MOVE: delay = Mission_Move(); break;
    case MISSION_RETREAT: delay = Mission_Retreat(); break;
    case MISSION_GUARD:
    case MISSION_STICKY: delay = Mission_Guard(); break;
    case MISSION_ENTER: delay = Mission_Enter(); break;
    case MISSION_CAPTURE:
    case MISSION_SABOTAGE: delay = Mission_Capture(); break;
    case MISSION_EATEN: delay = Mission_Eaten(); break;
    case MISSION_HARVEST: delay = Mission_Harvest(); break;
    case MISSION_AREA_GUARD: delay = Mission_Area_Guard(); break;
    case MISSION_RETURN: delay = Mission_Return(); break;
    case MISSION_STOP: delay = Mission_Stop(); break;
    case MISSION_AMBUSH: delay = Mission_Ambush(); break;
    case MISSION_HUNT: delay = Mission_Hunt(); break;
    case MISSION_UNLOAD: delay = Mission_Unload(); break;
    case MISSION_CONSTRUCTION: delay = Mission_Construction(); break;
    case MISSION_SELLING: delay = Mission_Selling(); break;
    case MISSION_REPAIR: delay = Mission_Repair(); break;
    case MISSION_RESCUE: delay = Mission_Rescue(); break;
    case MISSION_MISSILE: delay = Mission_Missile(); break;
    case MISSION_HARMLESS: delay = Mission_Harmless(); break;
    case MISSION_OPEN: delay = Mission_Open(); break;
    case MISSION_PATROL: delay = Mission_Patrol(); break;
    case MISSION_PARADROP_APPROACH: delay = Mission_Paradrop_Approach(); break;
    case MISSION_PARADROP_OVERFLY: delay = Mission_Paradrop_Overfly(); break;
    case MISSION_WAIT: delay = Mission_Wait(); break;
    default:  // none, QMove and Attack Move
        delay = Mission_Sleep();
        break;
    }
    Timer.Set(delay);
}

// game.exe 0x00594570 .. 0x00594700: MissionClass's handlers all return
// 450 frames (0x1C2).
int MissionClass::Mission_Sleep(void) { return 450; }
int MissionClass::Mission_Harmless(void) { return 450; }
int MissionClass::Mission_Ambush(void) { return 450; }
int MissionClass::Mission_Attack(void) { return 450; }
int MissionClass::Mission_Capture(void) { return 450; }
#if RA2_YURI
// m9.3: a foot sent to the grinder (TechnoYR.cpp).
#include "Foot.h"
int Mission_Eaten_AI(FootClass *foot);
int MissionClass::Mission_Eaten(void)
{
    RTTIType rtti = What_Am_I();
    if (rtti == RTTI_UNIT || rtti == RTTI_INFANTRY)
        return Mission_Eaten_AI(static_cast<FootClass *>(this));
    return 450;
}
#else
int MissionClass::Mission_Eaten(void) { return 450; }
#endif
int MissionClass::Mission_Guard(void) { return 450; }
int MissionClass::Mission_Area_Guard(void) { return 450; }
int MissionClass::Mission_Harvest(void) { return 450; }
int MissionClass::Mission_Hunt(void) { return 450; }
int MissionClass::Mission_Move(void) { return 450; }
int MissionClass::Mission_Retreat(void) { return 450; }
int MissionClass::Mission_Return(void) { return 450; }
int MissionClass::Mission_Stop(void) { return 450; }
int MissionClass::Mission_Unload(void) { return 450; }
int MissionClass::Mission_Enter(void) { return 450; }
int MissionClass::Mission_Construction(void) { return 450; }
int MissionClass::Mission_Selling(void) { return 450; }
int MissionClass::Mission_Repair(void) { return 450; }
int MissionClass::Mission_Missile(void) { return 450; }
int MissionClass::Mission_Open(void) { return 450; }
int MissionClass::Mission_Rescue(void) { return 450; }
int MissionClass::Mission_Patrol(void) { return 450; }
int MissionClass::Mission_Paradrop_Approach(void) { return 450; }
int MissionClass::Mission_Paradrop_Overfly(void) { return 450; }
int MissionClass::Mission_Wait(void) { return 450; }

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. MissionClass has no Load/Save of its own
// (its IPersistStream slots are ObjectClass's 0x005D4760 / 0x004100C0);
// its fields are in the image.

#include "TechnoPersist.h"

MissionClass::MissionClass(NoInitClass const &x) :
    ObjectClass(x),
    Mission(MISSION_NONE),
    SuspendedMission(MISSION_NONE),
    MissionQueue(MISSION_NONE),
    IsMissionChanged(false),
    Status(0),
    MissionStartFrame(0)
{
}

void MissionClass::Persist(PersistImage &image)
{
    ObjectClass::Persist(image);
    image.Enum32(0x98, Mission);
    image.Enum32(0x9C, SuspendedMission);
    image.Enum32(0xA0, MissionQueue);
    image.Bool(0xA4, IsMissionChanged);
    image.I32(0xA8, Status);
    image.I32(0xAC, MissionStartFrame);
    Persist_Timer(image, 0xB0, Timer);
}
