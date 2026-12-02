// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RadioClass of game.exe 1.006 (Radio.cpp; between MissionClass and
// TechnoClass): the radio contacts of an object (a helipad and its
// aircraft, a refinery and its harvester, a transport and its
// passengers). The exe keeps them in a VectorClass at +0xC8 (data +0xCC,
// count +0xD0). Phase 5 m5.1: the contacts, Transmit_Message and the
// basic Receive_Message; the docking conversations follow with the
// milestones that use them.

#ifndef RA2_RADIO_H
#define RA2_RADIO_H

#include "Mission.h"

// The radio messages (RA1's RadioMessageType numbering, which the exe's
// calls match: 3 is the one Execute sends before a new order).
enum RadioMessageType {
    RADIO_STATIC = 0,
    RADIO_ROGER = 1,
    RADIO_HELLO = 2,
    RADIO_OVER_OUT = 3,
    RADIO_PICK_UP = 4,
    RADIO_ATTACH = 5,
    RADIO_DELIVERY = 6,
    RADIO_HOLD_STILL = 7,
    RADIO_UNLOADED = 8,
    RADIO_UNLOAD = 9,
    RADIO_NEGATIVE = 10,
    RADIO_BUILDING = 11,
    RADIO_COMPLETE = 12,
    RADIO_REDRAW = 13,
    RADIO_DOCKING = 14,
    RADIO_CAN_LOAD = 15,
    RADIO_ARRIVING = 16,
    RADIO_IM_IN = 0x13,
    RADIO_BACKUP_NOW = 0x1D,
    // --- m5.8: the dock messages (the exe's numbers; RADIO_IM_IN and
    // RADIO_BACKUP_NOW above are not the exe's and are unused) ---
    RADIO_ARE_REFINERY = 0x10,
    RADIO_TRYING_TO_LOAD = 0x11,
    RADIO_MOVE_HERE = 0x12,
    RADIO_NEED_TO_MOVE = 0x13,
    RADIO_YEA_NOW_WHAT = 0x14,
    RADIO_IM_IN_M58 = 0x15,
    RADIO_BACKUP_NOW_M58 = 0x16,
    RADIO_RUN_AWAY = 0x17,
    RADIO_TETHER = 0x18,
    RADIO_UNTETHER = 0x19,
    RADIO_REPAIR = 0x1C,
    RADIO_ON_BUILDING = 0x23,
    // ---- m5.7-transport: the same numbers as the transport
    // conversation names them (FootCargo.cpp, Unit.cpp) ----
    RADIO_ENTERING = 0x11,      // = TRYING_TO_LOAD: the contact is (queued to) entering
    RADIO_COME_HERE = 0x12,     // = MOVE_HERE: param = the transport: move to it
    RADIO_ARE_YOU_FREE = 0x13,  // = NEED_TO_MOVE: param <- NavCom; NEGATIVE while driving
    RADIO_IN_PLACE = 0x14       // = YEA_NOW_WHAT: the answer to COME_HERE in the cell
    // ---- end ----
    // --- end m5.8 ---
};

class RadioClass : public MissionClass
{
public:
    enum { MAX_CONTACTS = 8 };

    // The exe's RadioClass part of the techno constructors: one contact
    // slot, empty.
    RadioClass(void);

    // ---- Phase 7 (m7.2): save games (Persist.h, TechnoPersist.h) ----
    explicit RadioClass(NoInitClass const &);
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    // ---- end Phase 7 ----

    // vtable +0x28 (game.exe 0x00636BA0): ObjectClass::Detach, then the
    // contact slots that hold `target` (with `all`).
    virtual void Detach(AbstractClass *target, bool all);

    // vtable +0x17C (Receive_Message): `from` talks to this object.
    // OVER_OUT drops `from` from the contacts (ROGER); the rest is
    // STATIC here.
    virtual RadioMessageType Receive_Message(RadioClass *from, RadioMessageType message, long &param);
    // vtable +0x25C (game.exe 0x00636A50): a message to `to` (contact 0
    // without one; STATIC without either). OVER_OUT drops `to` from the
    // contacts first; HELLO takes it into a free slot, or ends contact 0
    // first when every slot is taken.
    virtual RadioMessageType Transmit_Message(RadioMessageType message, long &param, RadioClass *to);
    // vtable +0x254 (game.exe 0x00636D90): to contact 0 (STATIC without).
    RadioMessageType Transmit_Message(RadioMessageType message);
    // vtable +0x258 (game.exe 0x00636B80): to `to`.
    RadioMessageType Transmit_Message(RadioMessageType message, RadioClass *to);
    // vtable +0x260 (game.exe 0x00636DC0): to every contact.
    void Transmit_To_All(RadioMessageType message);

    // game.exe 0x00636E10 / 0x00636E20: contact `index`.
    RadioClass *Contact(int index) const
    {
        return index >= 0 && index < ContactCount ? Contacts[index] : 0;
    }
    // RadioClass::HasAnyLink (inferred name).
    bool Has_Any_Link(void) const;

    RadioClass *Contacts[MAX_CONTACTS];  // +0xCC (a VectorClass in the exe)
    int ContactCount;                    // +0xD0
};

#endif
