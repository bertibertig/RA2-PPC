// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// EventClass of game.exe 1.006 (Event.cpp; see Event.h). Phase 5 m5.1.

#include "Event.h"

#include <stdio.h>
#include <string.h>

#include <windows.h>

#include "Building.h"
#include "Cell.h"
#include "Foot.h"  // m5.7-transport
#include "House.h"
#include "Logic.h"
#include "Options.h"
#include "Techno.h"
#include "Wwendian.h"
#include "ra2_platform.h"
#include "Super.h"  // m5.9
#include "GOptions.h"  // Phase 5 finishing pass (ui): SpecialDialog

namespace {

// 0x007D65CC
char const *const EventNames[EVENT_COUNT] = {
    "EMPTY", "POWERON", "POWEROFF", "ALLY", "MEGAMISSION", "MEGAMISSION_F", "IDLE", "SCATTER",
    "DESTRUCT", "DEPLOY", "DETONATE", "PLACE", "OPTIONS", "GAMESPEED", "PRODUCE", "SUSPEND",
    "ABANDON", "PRIMARY", "SPECIAL_PLACE", "EXIT", "ANIMATION", "REPAIR", "SELL", "SELLCELL",
    "SPECIAL", "FRAMESYNC", "MESSAGE", "RESPONSE_TIME", "FRAMEINFO", "SAVEGAME", "ARCHIVE",
    "ADDPLAYER", "TIMING", "PROCESS_TIME", "PAGEUSER", "REMOVEPLAYER", "LATENCYFUDGE",
    "MEGAFRAMEINFO", "PACKETTIMING", "ABOUTTOEXIT", "FALLBACKHOST", "ADDRESSCHANGE",
    "PLANCONNECT", "PLANCOMMIT", "PLANNODEDELETE", "ALLCHEER"};

bool Is_Foot(TechnoClass const *techno)
{
    RTTIType rtti = techno->What_Am_I();
    return rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
}

// Execute's validity test of a techno (active, strength, out of limbo).
bool Is_Usable(TechnoClass const *techno)
{
    return techno != 0 && techno->IsActive && techno->Strength > 0 && !techno->IsInLimbo;
}

// ... and of an optional object (a target or destination that is no
// object passes).
bool Is_Usable_Or_None(ObjectClass const *object)
{
    return object == 0 || (object->IsActive && object->Strength != 0 && !object->IsInLimbo);
}

}  // namespace

char const *Event_Name(int type)
{
    return type >= 0 && type < EVENT_COUNT ? EventNames[type] : "<bad>";
}

EventClass::EventClass(void)
{
    memset(Data, 0, sizeof(Data));
}

// game.exe 0x004B5FD0
EventClass::EventClass(int house, EventType type)
{
    memset(Data, 0, sizeof(Data));
    if (house < 0) {
        Data[OFS_HOUSE] = 0xFF;
        Data[OFS_TYPE] = EVENT_EMPTY;
    } else {
        Data[OFS_HOUSE] = (unsigned char)house;
        Data[OFS_TYPE] = (unsigned char)type;
    }
    Set_Frame(Frame);
}

// game.exe 0x004B5EF0
EventClass::EventClass(int house, EventType type, TargetClass const &whom)
{
    memset(Data, 0, sizeof(Data));
    if (house < 0) {
        Data[OFS_HOUSE] = 0xFF;
        Data[OFS_TYPE] = EVENT_EMPTY;
    } else {
        Data[OFS_HOUSE] = (unsigned char)house;
        Data[OFS_TYPE] = (unsigned char)type;
        Put_Target(OFS_WHOM, whom);
    }
    Set_Frame(Frame);
}

// game.exe 0x004B6030
EventClass::EventClass(int house, EventType type, long value)
{
    memset(Data, 0, sizeof(Data));
    if (house < 0) {
        Data[OFS_HOUSE] = 0xFF;
        Data[OFS_TYPE] = EVENT_EMPTY;
    } else {
        Data[OFS_HOUSE] = (unsigned char)house;
        Data[OFS_TYPE] = (unsigned char)type;
        Put_Long(OFS_VALUE, value);
    }
    Set_Frame(Frame);
}

// game.exe 0x004B6170
EventClass::EventClass(int house, TargetClass const &whom, MissionType mission,
                       TargetClass const &target, TargetClass const &destination,
                       TargetClass const &follow)
{
    memset(Data, 0, sizeof(Data));
    if (house < 0) {
        Data[OFS_HOUSE] = 0xFF;
        Data[OFS_TYPE] = EVENT_EMPTY;
    } else {
        Data[OFS_HOUSE] = (unsigned char)house;
        Data[OFS_TYPE] = EVENT_MEGAMISSION;
        Data[OFS_PLANNING] = 0;
        Put_Target(OFS_WHOM, whom);
        Data[OFS_MISSION] = (unsigned char)mission;
        Put_Target(OFS_TARGET, target);
        Put_Target(OFS_DESTINATION, destination);
        Put_Target(OFS_FOLLOW, follow);
    }
    Set_Frame(Frame);
}

long EventClass::Get_Long(int offset) const
{
    return (long)(WWInt32)WW_Get_LE32(Data + offset);
}

void EventClass::Put_Long(int offset, long value)
{
    WW_Put_LE32(Data + offset, (WWUInt32)value);
}

short EventClass::Get_Short(int offset) const
{
    return (short)WW_Get_LE16(Data + offset);
}

void EventClass::Put_Short(int offset, short value)
{
    WW_Put_LE16(Data + offset, (unsigned short)value);
}

TargetClass EventClass::Get_Target(int offset) const
{
    TargetClass target;
    target.ID = Get_Long(offset);
    target.RTTI = Data[offset + 4];
    return target;
}

void EventClass::Put_Target(int offset, TargetClass const &target)
{
    Put_Long(offset, target.ID);
    Data[offset + 4] = target.RTTI;
}

void EventClass::Describe(char *buffer, int size) const
{
    EventType type = Type();
    int n = _snprintf(buffer, (size_t)size, "%s house %d frame %d", Event_Name(type), House_Index(),
                      Frame_Of());
    if (n < 0 || n >= size)
        return;
    switch (type) {
    case EVENT_MEGAMISSION:
    case EVENT_MEGAMISSION_F: {
        TargetClass whom = Get_Target(OFS_WHOM);
        TargetClass target = Get_Target(OFS_TARGET);
        TargetClass dest = Get_Target(OFS_DESTINATION);
        _snprintf(buffer + n, (size_t)(size - n), " whom %ld/%d mission %s target %ld/%d dest %ld/%d",
                  whom.ID, whom.RTTI, Mission_Name((signed char)Data[OFS_MISSION]), target.ID,
                  target.RTTI, dest.ID, dest.RTTI);
        break;
    }
    case EVENT_IDLE:
    case EVENT_SCATTER:
    case EVENT_DEPLOY:
    case EVENT_SELL: {
        TargetClass whom = Get_Target(OFS_WHOM);
        _snprintf(buffer + n, (size_t)(size - n), " whom %ld/%d", whom.ID, whom.RTTI);
        break;
    }
    default:
        break;
    }
    buffer[size - 1] = 0;
}

// game.exe 0x004B65C0 (EventClass::Execute). Ported: MEGAMISSION, IDLE,
// SCATTER, DEPLOY, SELL, GAMESPEED, OPTIONS, EXIT; PLACE, PRODUCE,
// SUSPEND and ABANDON are the factories' (m5.4: logged). The planning
// mode (0x00614BA0, 0x00615480), the alliance, power, repair, special
// weapon, message and network types are not ported (logged once each).
void EventClass::Execute(void)
{
    EventType type = Type();
    int index = House_Index();
    HouseClass *house = index >= 0 && index < Houses.Count() ? Houses[index] : 0;
    switch (type) {
    case EVENT_MEGAMISSION:
    case EVENT_MEGAMISSION_F: {
        TechnoClass *techno = Get_Target(OFS_WHOM).As_Techno();
        if (Data[OFS_PLANNING] == 1) {
            RA2Log("unported: MEGAMISSION in planning mode (0x00614BA0)");
            return;
        }
        if (!Is_Usable(techno))
            break;
        ObjectClass *target_object = 0;
        TargetClass target = Get_Target(OFS_TARGET);
        TargetClass destination = Get_Target(OFS_DESTINATION);
        if (target.RTTI != RTTI_NONE) {
            target_object = target.As_Object();
            if (!Is_Usable_Or_None(target_object))
                break;
        }
        if (destination.RTTI != RTTI_NONE && !Is_Usable_Or_None(destination.As_Object()))
            break;
        MissionType mission = (MissionType)(signed char)Data[OFS_MISSION];
        bool foot = Is_Foot(techno);
        // A foot object told to enter the building it already enters
        // (radio contact 0) keeps going.
        if (mission == MISSION_ENTER && techno->Mission == MISSION_ENTER && foot) {
            AbstractClass *into = target.As_Abstract();
            if (into != 0 && into->What_Am_I() == RTTI_BUILDING && techno->Contact(0) == into)
                return;
        }
        if (!techno->IsTethered) {
            techno->Transmit_Message(RADIO_OVER_OUT);
        } else {
            RadioClass *contact = techno->Contact(0);
            // A tethered object leaves a building of a type with +0x134D
            // (not read yet) only: the port keeps the tether.
            (void)contact;
        }
        // +0x3F8 = 0 (not kept by the port).
        // ---- m5.7-transport ----
        // QueueUpToEnter (+0x3F8; FootClass in the port: only feet set it).
        if (foot)
            static_cast<FootClass *>(techno)->QueueUpToEnter = 0;
        // ---- end ----
        if (foot && mission != MISSION_UNLOAD)
            techno->Liberate_From_Team();
        // An allied target (0x004E5580) gets vtable +0x13C(7): not ported.
        mission = techno->Mission_From_Event(*this);
        techno->Queue_Mission(mission, false);
        // Foot +0x498 = 0 (m5.2); +0x22C.
        techno->SuspendedTarCom = 0;
        if (mission == MISSION_AREA_GUARD && foot) {
            techno->Assign_Target(0);
            techno->Assign_Destination(target.As_Abstract(), true);
            techno->Set_Archive_Target(target.As_Abstract());
            return;
        }
        if (foot) {
            techno->Set_Archive_Target(0);
            techno->Clear_Navigation();
        }
        techno->Assign_Target(target.As_Abstract());
        techno->Assign_Destination(destination.As_Abstract(), true);
        TargetClass follow = Get_Target(OFS_FOLLOW);
        if (follow.RTTI != RTTI_NONE)
            techno->Assign_Follow(follow.As_Abstract());
        // Port: the result in the debug log (the autotests check it).
        RA2Log("MEGAMISSION: %s queued %s, target %s, destination %s", techno->Name(),
               Mission_Name(techno->MissionQueue), techno->TarCom != 0 ? "set" : "none",
               techno->Destination != 0 ? "set" : "none");
        return;
    }
    case EVENT_IDLE: {
        TechnoClass *techno = Get_Target(OFS_WHOM).As_Techno();
        if (techno == 0 || !techno->IsActive || techno->IsInLimbo || techno->IsTethered
            || techno->Mission == MISSION_CONSTRUCTION || techno->Mission == MISSION_SELLING)
            break;
        // The cell's +0x11C and vtable +0x290 test (off a bridge: an
        // object that must keep moving, m5.2) is not ported.
        if (Is_Foot(techno))
            techno->Stop_Driver();
        techno->Transmit_To_All(RADIO_OVER_OUT);
        techno->Assign_Destination(0, true);
        techno->Assign_Target(0);
        // A harvester in Harvest or Return goes back to Guard (the type's
        // +0xBA6 Harvester= is not read yet).
        return;
    }
    case EVENT_SCATTER: {
        TechnoClass *techno = Get_Target(OFS_WHOM).As_Techno();
        if (techno != 0 && Is_Foot(techno) && techno->IsActive && !techno->IsInLimbo
            && !techno->IsTethered) {
            // +0x59C = 1; vtable +0x15C(0x00855B60, 1, 0).
            // ---- m5.7-transport ----
            static_cast<FootClass *>(techno)->Unknown59C = true;
            // ---- end ----
            techno->Scatter(true);
            return;
        }
        break;
    }
    case EVENT_DEPLOY: {
        TechnoClass *techno = Get_Target(OFS_WHOM).As_Techno();
        if (techno == 0 || !techno->IsActive || techno->IsInLimbo || techno->IsTethered)
            break;
        // +0x3FC (a countdown) must be 0; the bridge test as in IDLE and
        // the refinery-cell test (a building of type +0x1357 under it)
        // are not ported.
        if (techno->Mission == MISSION_CONSTRUCTION || techno->Mission == MISSION_SELLING
            || techno->What_Am_I() == RTTI_AIRCRAFT)
            break;
        techno->Transmit_Message(RADIO_OVER_OUT);
        techno->Assign_Destination(0, true);
        techno->Assign_Target(0);
        techno->Queue_Mission(MISSION_UNLOAD, false);
        return;
    }
    case EVENT_SELL: {
        TechnoClass *techno = Get_Target(OFS_WHOM).As_Techno();
        if (techno != 0 && techno->IsActive && techno->What_Am_I() == RTTI_BUILDING) {
            // vtable +0x188(-1): m5.4.
            techno->Sell_Back(-1);
            return;
        }
        break;
    }
    case EVENT_PLACE: {
        // 0x004E6950 (HouseClass::Place_Object): m5.4.
        if (index < 0 || index >= Houses.Count())
            return;
        CellStruct cell = Make_Cell(Get_Short(OFS_CELL), Get_Short(OFS_CELL + 2));
        Houses[index]->Place_Object((int)Get_Long(OFS_RTTI), cell, Get_Long(OFS_ISNAVAL) != 0);
        return;
    }
    case EVENT_PRODUCE:
        // 0x004E5E30 (HouseClass::Begin_Production): m5.4.
        if (index >= 0 && index < Houses.Count())
            Houses[index]->Begin_Production((int)Get_Long(OFS_RTTI), (int)Get_Long(OFS_HEAPID),
                                            Get_Long(OFS_ISNAVAL) != 0, false);
        return;
    case EVENT_SUSPEND:
        // 0x004E63F0: m5.4.
        if (index >= 0 && index < Houses.Count())
            Houses[index]->Suspend_Production((int)Get_Long(OFS_RTTI), (int)Get_Long(OFS_HEAPID),
                                              Get_Long(OFS_ISNAVAL) != 0);
        return;
    case EVENT_ABANDON:
        // 0x004E64F0: m5.4.
        if (index >= 0 && index < Houses.Count())
            Houses[index]->Abandon_Production((int)Get_Long(OFS_RTTI), (int)Get_Long(OFS_HEAPID),
                                              Get_Long(OFS_ISNAVAL) != 0);
        return;
    case EVENT_SPECIAL_PLACE:
        // m5.9: 0x004E68D0 (HouseClass::Place_Special; id at +7, the cell
        // at +0xB/+0xD).
        if (index >= 0 && index < Houses.Count())
            House_Place_Special(Houses[index], (int)Get_Long(OFS_DATA),
                                Make_Cell(Get_Short(0x0B), Get_Short(0x0D)));
        return;
    case EVENT_OPTIONS:
        // Phase 5 finishing pass (ui): 0x00A40D48 = 1, the in-game menu
        // opens after the frame (Conquer.cpp Special_Dialog); not while a
        // recording plays back (0x00A3F600 & 2, not ported).
        SpecialDialog = SDLG_OPTIONS;
        return;
    case EVENT_DESTRUCT:
        // Phase 5 finishing pass (ui): HouseClass::Flag_To_Die (the
        // surrender of a network game's leave question).
        if (index >= 0 && index < Houses.Count())
            Houses[index]->Flag_To_Die();
        return;
    case EVENT_GAMESPEED:
        // 0x00A40B18; the message for another house's change is not
        // ported.
        Options.GameSpeed = (int)Get_Long(OFS_VALUE);
        RA2Log("GAMESPEED %ld (house %d)", Get_Long(OFS_VALUE), index);
        return;
    case EVENT_EXIT:
        // 0x00A35DB0 = 1: MainLoop stops counting frames, the game ends.
        RA2Log("Processing EXIT event on frame %d", Frame);
        ExitEventProcessed = true;
        return;
    default:
        break;
    }
    static unsigned logged[2] = {0, 0};
    if ((unsigned)type < 64 && (logged[type / 32] & (1u << (type % 32))) == 0) {
        logged[type / 32] |= 1u << (type % 32);
        RA2Log("unported or refused: event %s (house %d)", Event_Name(type), index);
    }
    (void)house;
}
