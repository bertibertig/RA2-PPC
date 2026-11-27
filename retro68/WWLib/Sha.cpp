// RA2 PPC, GNU General Public License version 3 (LICENSE).

#include "Sha.h"

#include <string.h>

static inline WWUInt32 Rol(WWUInt32 x, int n)
{
    return (x << n) | (x >> (32 - n));
}

// game.exe 0x00595D10 (SHAEngine state initialisation, inlined in RA2)
void SHAEngine::Init(void)
{
    State[0] = 0x67452301UL;
    State[1] = 0xEFCDAB89UL;
    State[2] = 0x98BADCFEUL;
    State[3] = 0x10325476UL;
    State[4] = 0xC3D2E1F0UL;
    LengthLow = 0;
    LengthHigh = 0;
    PartialCount = 0;
}

// game.exe 0x00674C90
void SHAEngine::Process_Block(WWUInt32 state[5], unsigned char const *block)
{
    WWUInt32 w[80];
    for (int i = 0; i < 16; i++) {
        w[i] = WW_Get_BE32(block + 4 * i);
    }
    for (int i = 16; i < 80; i++) {
        w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    WWUInt32 a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
    for (int i = 0; i < 80; i++) {
        WWUInt32 f, k;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5A827999UL;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1UL;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDCUL;
        } else {
            f = b ^ c ^ d;
            k = 0xCA62C1D6UL;
        }
        WWUInt32 t = Rol(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = Rol(b, 30);
        b = a;
        a = t;
    }
    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

void SHAEngine::Hash(void const *data, long length)
{
    unsigned char const *src = (unsigned char const *)data;
    if (src == 0 || length <= 0) {
        return;
    }
    WWUInt32 old = LengthLow;
    LengthLow += (WWUInt32)length;
    if (LengthLow < old) {
        LengthHigh++;
    }
    while (length > 0) {
        int take = SRC_BLOCK_SIZE - PartialCount;
        if (take > length) {
            take = (int)length;
        }
        if (PartialCount == 0 && take == SRC_BLOCK_SIZE) {
            Process_Block(State, src);
        } else {
            memcpy(Partial + PartialCount, src, take);
            PartialCount += take;
            if (PartialCount == SRC_BLOCK_SIZE) {
                Process_Block(State, Partial);
                PartialCount = 0;
            }
        }
        src += take;
        length -= take;
    }
}

// game.exe 0x00674D10
int SHAEngine::Result(void *result) const
{
    WWUInt32 state[5];
    unsigned char block[SRC_BLOCK_SIZE * 2];
    memcpy(state, State, sizeof(state));
    memcpy(block, Partial, PartialCount);
    int n = PartialCount;
    block[n++] = 0x80;
    int total = (n + 8 <= SRC_BLOCK_SIZE) ? SRC_BLOCK_SIZE : 2 * SRC_BLOCK_SIZE;
    memset(block + n, 0, total - n);
    WWUInt32 bits_high = (LengthHigh << 3) | (LengthLow >> 29);
    WWUInt32 bits_low = LengthLow << 3;
    WW_Put_BE32(block + total - 8, bits_high);
    WW_Put_BE32(block + total - 4, bits_low);
    for (int off = 0; off < total; off += SRC_BLOCK_SIZE) {
        Process_Block(state, block + off);
    }
    unsigned char *out = (unsigned char *)result;
    for (int i = 0; i < 5; i++) {
        WW_Put_BE32(out + 4 * i, state[i]);
    }
    return DIGEST_SIZE;
}
