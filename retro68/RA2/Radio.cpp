// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RadioClass of game.exe 1.006 (Radio.cpp; see Radio.h). Phase 5 m5.1.

#include "Radio.h"

RadioClass::RadioClass(void) :
    ContactCount(1)
{
    for (int i = 0; i < MAX_CONTACTS; i++)
        Contacts[i] = 0;
}

// game.exe 0x00636BA0
void RadioClass::Detach(AbstractClass *target, bool all)
{
    MissionClass::Detach(target, all);
    for (int i = 0; i < ContactCount; i++)
        if (all && Contacts[i] == (RadioClass *)target)
            Contacts[i] = 0;
}

bool RadioClass::Has_Any_Link(void) const
{
    for (int i = 0; i < ContactCount; i++)
        if (Contacts[i] != 0)
            return true;
    return false;
}

// vtable +0x17C: the base answer (the techno classes' docking replies
// follow with the milestones that dock).
RadioMessageType RadioClass::Receive_Message(RadioClass *from, RadioMessageType message, long &param)
{
    (void)param;
    if (message == RADIO_OVER_OUT) {
        for (int i = 0; i < ContactCount; i++)
            if (Contacts[i] == from)
                Contacts[i] = 0;
        return RADIO_ROGER;
    }
    if (message == RADIO_HELLO) {
        for (int i = 0; i < ContactCount; i++)
            if (Contacts[i] == from)
                return RADIO_ROGER;
        for (int i = 0; i < ContactCount; i++) {
            if (Contacts[i] == 0) {
                Contacts[i] = from;
                return RADIO_ROGER;
            }
        }
        return RADIO_NEGATIVE;
    }
    return RADIO_STATIC;
}

// game.exe 0x00636A50
RadioMessageType RadioClass::Transmit_Message(RadioMessageType message, long &param, RadioClass *to)
{
    if (to == 0) {
        to = Contacts[0];
        if (to == 0)
            return RADIO_STATIC;
    }
    if (message == RADIO_OVER_OUT) {
        for (int i = 0; i < ContactCount; i++)
            if (Contacts[i] == to)
                Contacts[i] = 0;
        return to->Receive_Message(this, message, param);
    }
    if (message != RADIO_HELLO)
        return to->Receive_Message(this, message, param);
    int free = -1;
    for (int i = 0; i < ContactCount; i++) {
        if (free == -1 && Contacts[i] == 0)
            free = i;
        if (Contacts[i] == to)
            return RADIO_ROGER;
    }
    // finishing pass (skirmish-ai): the busy case. With every slot taken
    // the exe ends contact 0 (OVER_OUT through vtable +0x258) and offers
    // that slot. Without it a harvester that left the war factory kept
    // the factory as contact 0 and never got a refinery's ROGER (the AI's
    // second harvester stood at the queueing cell for good).
    if (free == -1) {
        if (ContactCount <= 0)
            return RADIO_NEGATIVE;
        Transmit_Message(RADIO_OVER_OUT, Contacts[0]);
        free = 0;
    }
    RadioMessageType answer = to->Receive_Message(this, message, param);
    if (answer == RADIO_ROGER) {
        Contacts[free] = to;
        return RADIO_ROGER;
    }
    return RADIO_NEGATIVE;
}

// game.exe 0x00636D90 (param 0x00A40BE0, the exe's scratch long)
RadioMessageType RadioClass::Transmit_Message(RadioMessageType message)
{
    if (Contacts[0] == 0)
        return RADIO_STATIC;
    long param = 0;
    return Transmit_Message(message, param, Contacts[0]);
}

// game.exe 0x00636B80
RadioMessageType RadioClass::Transmit_Message(RadioMessageType message, RadioClass *to)
{
    long param = 0;
    return Transmit_Message(message, param, to);
}

// game.exe 0x00636DC0
void RadioClass::Transmit_To_All(RadioMessageType message)
{
    for (int i = 0; i < ContactCount; i++) {
        if (Contacts[i] != 0) {
            long param = 0;
            Transmit_Message(message, param, Contacts[i]);
        }
    }
}

// ---------------------------------------------------------------------
// Phase 7 (m7.2): save games. RadioClass::Load (game.exe 0x00636C60) /
// Save (0x00636D20): after the image the contact vector (a VectorClass
// at +0xC8: data +0xCC, size +0xD0) as u32 size and one u32 pointer per
// slot; the slots get fix-up requests.

#include "Persist.h"

RadioClass::RadioClass(NoInitClass const &x) :
    MissionClass(x),
    ContactCount(1)
{
    for (int i = 0; i < MAX_CONTACTS; i++)
        Contacts[i] = 0;
}

void RadioClass::Persist(PersistImage &image)
{
    MissionClass::Persist(image);
    // +0xD0: the vector's size (the extras repeat it; Load takes those).
    if (!image.Loading)
        image.Put32(0xD0, (unsigned)ContactCount);
}

bool RadioClass::Persist_Extra(PersistStream &stream)
{
    int count = ContactCount;
    if (!stream.I32(count))
        return false;
    if (stream.Loading) {
        if (count < 0 || count > 0x100) {
            Persist_Log("RadioClass: %d contact slots", count);
            stream.Failed = true;
            return false;
        }
        ContactCount = count < MAX_CONTACTS ? count : (int)MAX_CONTACTS;
        for (int i = 0; i < count; i++) {
            if (i < MAX_CONTACTS) {
                if (!stream.Ptr(Contacts[i]))
                    return false;
            } else {
                // More slots than the port keeps (the exe grows the vector
                // for transports): read and dropped.
                unsigned id = 0;
                if (!stream.U32(id))
                    return false;
                if (id != 0)
                    Persist_Log("RadioClass: contact %d dropped", i);
            }
        }
        return true;
    }
    for (int i = 0; i < count; i++)
        if (!stream.Ptr(Contacts[i]))
            return false;
    return true;
}
