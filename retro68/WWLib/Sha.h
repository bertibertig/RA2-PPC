// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// SHA-1 (FIPS 180-1), the hash behind the MIX body digest and the INI
// "Digest" section (SHAEngine in game.exe 1.006: initial state set at
// 0x00595D10, block function 0x00674C90, Result 0x00674D10/0x006753B0).
// Written from the published standard; bytes are fed big-endian as the
// standard demands, independent of the host's byte order.

#ifndef WWLIB_SHA_H
#define WWLIB_SHA_H

#include "Wwendian.h"

class SHAEngine
{
public:
    enum { SRC_BLOCK_SIZE = 64, DIGEST_SIZE = 20 };

    SHAEngine(void) { Init(); }
    void Init(void);
    void Hash(void const *data, long length);
    // Writes the 20-byte digest of everything hashed so far; the engine
    // itself is unchanged (more data may follow). Returns 20.
    int Result(void *result) const;

private:
    WWUInt32 State[5];
    WWUInt32 LengthLow;     // bytes hashed (low/high word)
    WWUInt32 LengthHigh;
    unsigned char Partial[SRC_BLOCK_SIZE];
    int PartialCount;

    static void Process_Block(WWUInt32 state[5], unsigned char const *block);
};

#endif
