// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// RSA as PKey does it: c^e mod n on little-endian blocks. Numbers are
// arrays of 32-bit words, least significant first. The modular product
// uses schoolbook multiplication and bitwise reduction: slow in general,
// but a MIX archive needs two 320-bit blocks with exponent 65537.

#include "Pk.h"

#include <string.h>

namespace {

typedef WWUInt32 Word;
const int N = PKey::MAX_WORDS;

int Bit_Count(Word const *a, int words)
{
    for (int i = words - 1; i >= 0; i--) {
        if (a[i] != 0) {
            int bits = 32;
            while ((a[i] & (1UL << (bits - 1))) == 0) {
                bits--;
            }
            return i * 32 + bits;
        }
    }
    return 0;
}

int Compare(Word const *a, Word const *b, int words)
{
    for (int i = words - 1; i >= 0; i--) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }
    return 0;
}

void Subtract(Word *a, Word const *b, int words)
{
    Word borrow = 0;
    for (int i = 0; i < words; i++) {
        Word bi = b[i] + borrow;
        Word carry = (bi < borrow) || (a[i] < bi);
        a[i] -= bi;
        borrow = carry;
    }
}

// r = (a * b) mod m, all `words` long; a, b < m.
void Mod_Mul(Word *r, Word const *a, Word const *b, Word const *m, int words)
{
    Word prod[2 * N];
    memset(prod, 0, sizeof(Word) * 2 * words);
    for (int i = 0; i < words; i++) {
        unsigned long long carry = 0;
        for (int j = 0; j < words; j++) {
            unsigned long long t = (unsigned long long)a[i] * b[j] + prod[i + j] + carry;
            prod[i + j] = (Word)t;
            carry = t >> 32;
        }
        prod[i + words] = (Word)carry;
    }
    // Bitwise long division: shift the product in from the top.
    Word rem[N + 1];
    memset(rem, 0, sizeof(Word) * (words + 1));
    Word mm[N + 1];
    memcpy(mm, m, sizeof(Word) * words);
    mm[words] = 0;
    for (int bit = 2 * words * 32 - 1; bit >= 0; bit--) {
        for (int i = words; i > 0; i--) {
            rem[i] = (rem[i] << 1) | (rem[i - 1] >> 31);
        }
        rem[0] = (rem[0] << 1) | ((prod[bit / 32] >> (bit % 32)) & 1);
        if (Compare(rem, mm, words + 1) >= 0) {
            Subtract(rem, mm, words + 1);
        }
    }
    memcpy(r, rem, sizeof(Word) * words);
}

void Mod_Exp(Word *r, Word const *base, Word const *exp, Word const *m, int words)
{
    Word result[N];
    Word b[N];
    memset(result, 0, sizeof(result));
    result[0] = 1;
    memcpy(b, base, sizeof(Word) * words);
    int bits = Bit_Count(exp, words);
    for (int i = bits - 1; i >= 0; i--) {
        Mod_Mul(result, result, result, m, words);
        if ((exp[i / 32] >> (i % 32)) & 1) {
            Mod_Mul(result, result, b, m, words);
        }
    }
    memcpy(r, result, sizeof(Word) * words);
}

// DER INTEGER (tag 2, short or long length, big-endian magnitude).
void DER_Decode(Word *value, unsigned char const *der)
{
    memset(value, 0, sizeof(Word) * N);
    if (der == 0 || der[0] != 0x02) {
        return;
    }
    int length = der[1];
    int pos = 2;
    if (length & 0x80) {
        int n = length & 0x7F;
        length = 0;
        for (int i = 0; i < n; i++) {
            length = (length << 8) | der[2 + i];
        }
        pos += n;
    }
    for (int i = 0; i < length; i++) {
        int byte = length - 1 - i;      // significance of der[pos + i]
        if (byte < N * 4) {
            value[byte / 4] |= (Word)der[pos + i] << (8 * (byte % 4));
        }
    }
}

int DER_Encode(Word const *value, unsigned char *der)
{
    int bytes = (Bit_Count(value, N) + 7) / 8;
    unsigned char mag[N * 4 + 1];
    int n = 0;
    for (int i = bytes - 1; i >= 0; i--) {
        mag[n++] = (unsigned char)(value[i / 4] >> (8 * (i % 4)));
    }
    if (n == 0 || (mag[0] & 0x80)) {
        memmove(mag + 1, mag, n);
        mag[0] = 0;
        n++;
    }
    int pos = 0;
    der[pos++] = 0x02;
    if (n < 0x80) {
        der[pos++] = (unsigned char)n;
    } else if (n < 0x100) {
        der[pos++] = 0x81;
        der[pos++] = (unsigned char)n;
    } else {
        der[pos++] = 0x82;
        der[pos++] = (unsigned char)(n >> 8);
        der[pos++] = (unsigned char)n;
    }
    memcpy(der + pos, mag, n);
    return pos + n;
}

}

PKey::PKey(void) :
    BitPrecision(0)
{
    memset(Modulus, 0, sizeof(Modulus));
    memset(Exponent, 0, sizeof(Exponent));
}

PKey::PKey(void const *exponent, void const *modulus)
{
    DER_Decode(Modulus, (unsigned char const *)modulus);
    DER_Decode(Exponent, (unsigned char const *)exponent);
    BitPrecision = Bit_Count(Modulus, N) - 1;
}

int PKey::Encode_Modulus(void *buffer) const
{
    if (buffer == 0) {
        return 0;
    }
    return DER_Encode(Modulus, (unsigned char *)buffer);
}

int PKey::Encode_Exponent(void *buffer) const
{
    if (buffer == 0) {
        return 0;
    }
    return DER_Encode(Exponent, (unsigned char *)buffer);
}

// game.exe 0x0060EDE0
void PKey::Decode_Modulus(void *buffer)
{
    DER_Decode(Modulus, (unsigned char const *)buffer);
    BitPrecision = Bit_Count(Modulus, N) - 1;
}

// game.exe 0x0060EE10
void PKey::Decode_Exponent(void *buffer)
{
    DER_Decode(Exponent, (unsigned char const *)buffer);
}

// One block: little-endian `in_bytes` -> value^Exponent mod Modulus ->
// little-endian `out_bytes`.
void PKey::Process(void const *source, int in_bytes, void *dest, int out_bytes) const
{
    int words = (Bit_Count(Modulus, N) + 31) / 32;
    if (words == 0) {
        return;
    }
    Word value[N];
    memset(value, 0, sizeof(value));
    unsigned char const *s = (unsigned char const *)source;
    for (int i = 0; i < in_bytes && i < N * 4; i++) {
        value[i / 4] |= (Word)s[i] << (8 * (i % 4));
    }
    // EA's exp_b_mod_c reduces the base first.
    Word base[N];
    memset(base, 0, sizeof(base));
    Word one[N];
    memset(one, 0, sizeof(one));
    one[0] = 1;
    Mod_Mul(base, value, one, Modulus, words);
    Word result[N];
    Mod_Exp(result, base, Exponent, Modulus, words);
    unsigned char *d = (unsigned char *)dest;
    for (int i = 0; i < out_bytes; i++) {
        d[i] = (i < words * 4) ? (unsigned char)(result[i / 4] >> (8 * (i % 4))) : 0;
    }
}

// game.exe 0x0060F520
int PKey::Encrypt(void const *source, int slen, void *dest) const
{
    int total = 0;
    while (slen >= Plain_Block_Size()) {
        Process(source, Plain_Block_Size(), dest, Crypt_Block_Size());
        slen -= Plain_Block_Size();
        source = (char const *)source + Plain_Block_Size();
        dest = (char *)dest + Crypt_Block_Size();
        total += Crypt_Block_Size();
    }
    return total;
}

// game.exe 0x0060F650
int PKey::Decrypt(void const *source, int slen, void *dest) const
{
    int total = 0;
    while (slen >= Crypt_Block_Size()) {
        Process(source, Crypt_Block_Size(), dest, Plain_Block_Size());
        slen -= Crypt_Block_Size();
        source = (char const *)source + Crypt_Block_Size();
        dest = (char *)dest + Plain_Block_Size();
        total += Plain_Block_Size();
    }
    return total;
}
