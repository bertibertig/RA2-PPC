// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// PKey, Westwood's RSA key (game.exe 1.006: FastKey 0x00839010, 516 bytes
// with BitPrecision at +0x200; Encrypt 0x0060F520, Decrypt 0x0060F650).
// The exe uses EA's MP library (BigInt of 64 32-bit words); the port has
// a small big-number core of its own (Pk.cpp) that only does what PKey
// needs: DER decode/encode, modular exponentiation. Blocks are
// little-endian integers as in the exe (Plain_Block_Size bytes of plain
// text become Crypt_Block_Size bytes of cypher text).

#ifndef WWLIB_PK_H
#define WWLIB_PK_H

#include "Wwendian.h"

class PKey
{
public:
    enum { MAX_WORDS = 64 };   // 2048 bits, the size of EA's BigInt

    PKey(void);
    PKey(void const *exponent, void const *modulus);

    int Encrypt(void const *source, int slen, void *dest) const;
    int Decrypt(void const *source, int slen, void *dest) const;

    int Encode_Modulus(void *buffer) const;
    int Encode_Exponent(void *buffer) const;
    void Decode_Modulus(void *buffer);
    void Decode_Exponent(void *buffer);

    // 65537, the exponent of every "fast" (public) key.
    static long Fast_Exponent(void) { return 65537L; }

    int Plain_Block_Size(void) const { return (BitPrecision - 1) / 8; }
    int Crypt_Block_Size(void) const { return Plain_Block_Size() + 1; }
    int Block_Count(int plaintext_length) const
    {
        return ((plaintext_length - 1) / Plain_Block_Size()) + 1;
    }

private:
    WWUInt32 Modulus[MAX_WORDS];
    WWUInt32 Exponent[MAX_WORDS];
    int BitPrecision;

    void Process(void const *source, int in_bytes, void *dest, int out_bytes) const;
};

#endif
