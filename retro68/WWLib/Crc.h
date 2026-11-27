// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// CRC-32 of game.exe 1.006: the zlib-style update 0x00494190 (reflected
// polynomial 0xEDB88320, table at 0x007D5504, pre-/post-inverted) and the
// Tiberian Sun "CRCEngine" 0x00493FC0 built on it, which gives the MIX
// file IDs and the INI section/entry IDs. Written from the algorithm; the
// table is computed, not copied.

#ifndef WWLIB_CRC_H
#define WWLIB_CRC_H

#include "Wwendian.h"

// game.exe 0x00494190 (__fastcall data, length, previous CRC).
WWUInt32 CRC32_Update(void const *data, int length, WWUInt32 crc);

// Feeds bytes in groups of four. The value of a partial last group is
// computed by padding it with the byte (length % 4) and then with copies of
// the group's first byte (TS/RA2 "new" MIX IDs). Case is kept: the IDs of
// "rules.ini" and "RULES.INI" differ; MixFileClass upper-cases first,
// INIClass does not.
class CRCEngine
{
public:
    CRCEngine(WWUInt32 initial = 0) : CRC(initial), Index(0) { Staging[0] = Staging[1] = Staging[2] = Staging[3] = 0; }

    // game.exe 0x00493FC0: adds the bytes, returns Value().
    WWUInt32 operator()(void const *buffer, int length);
    WWUInt32 Value(void) const;
    operator WWUInt32(void) const { return Value(); }

private:
    WWUInt32 CRC;               // +0
    int Index;                  // +4
    unsigned char Staging[4];   // +8

    void Add_Group(void);
};

// The ID of a string as INIClass and MixFileClass compute it.
inline WWInt32 WW_String_CRC(char const *text, int length)
{
    CRCEngine engine;
    return (WWInt32)engine(text, length);
}

#endif
