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
    // Fully unrolled with a 16-word circular schedule (the variables
    // rotate by name instead of by moves): the G3 hashes the theater
    // archives, ~18 MB, at every theater change.
    WWUInt32 w[16];
    for (int i = 0; i < 16; i++) {
        w[i] = WW_Get_BE32(block + 4 * i);
    }
    WWUInt32 a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];
#define SHA_W(i) (w[(i) & 15] = Rol(w[((i) + 13) & 15] ^ w[((i) + 8) & 15] ^ w[((i) + 2) & 15] ^ w[(i) & 15], 1))
#define SHA_F1(b, c, d) (((c) ^ (d)) & (b)) ^ (d)
#define SHA_F2(b, c, d) ((b) ^ (c) ^ (d))
#define SHA_F3(b, c, d) (((b) & (c)) | (((b) | (c)) & (d)))
#define SHA_R(F, K, a, b, c, d, e, W)                  \
    {                                                  \
        e += Rol(a, 5) + (F(b, c, d)) + (K) + (W);     \
        b = Rol(b, 30);                                \
    }
#define SHA_5(F, K, i, WX)                             \
    SHA_R(F, K, a, b, c, d, e, WX(i))                  \
    SHA_R(F, K, e, a, b, c, d, WX(i + 1))              \
    SHA_R(F, K, d, e, a, b, c, WX(i + 2))              \
    SHA_R(F, K, c, d, e, a, b, WX(i + 3))              \
    SHA_R(F, K, b, c, d, e, a, WX(i + 4))
#define SHA_W0(i) w[i]
    SHA_5(SHA_F1, 0x5A827999UL, 0, SHA_W0)
    SHA_5(SHA_F1, 0x5A827999UL, 5, SHA_W0)
    SHA_5(SHA_F1, 0x5A827999UL, 10, SHA_W0)
    SHA_R(SHA_F1, 0x5A827999UL, a, b, c, d, e, w[15])
    SHA_R(SHA_F1, 0x5A827999UL, e, a, b, c, d, SHA_W(16))
    SHA_R(SHA_F1, 0x5A827999UL, d, e, a, b, c, SHA_W(17))
    SHA_R(SHA_F1, 0x5A827999UL, c, d, e, a, b, SHA_W(18))
    SHA_R(SHA_F1, 0x5A827999UL, b, c, d, e, a, SHA_W(19))
    SHA_5(SHA_F2, 0x6ED9EBA1UL, 20, SHA_W)
    SHA_5(SHA_F2, 0x6ED9EBA1UL, 25, SHA_W)
    SHA_5(SHA_F2, 0x6ED9EBA1UL, 30, SHA_W)
    SHA_5(SHA_F2, 0x6ED9EBA1UL, 35, SHA_W)
    SHA_5(SHA_F3, 0x8F1BBCDCUL, 40, SHA_W)
    SHA_5(SHA_F3, 0x8F1BBCDCUL, 45, SHA_W)
    SHA_5(SHA_F3, 0x8F1BBCDCUL, 50, SHA_W)
    SHA_5(SHA_F3, 0x8F1BBCDCUL, 55, SHA_W)
    SHA_5(SHA_F2, 0xCA62C1D6UL, 60, SHA_W)
    SHA_5(SHA_F2, 0xCA62C1D6UL, 65, SHA_W)
    SHA_5(SHA_F2, 0xCA62C1D6UL, 70, SHA_W)
    SHA_5(SHA_F2, 0xCA62C1D6UL, 75, SHA_W)
#undef SHA_W0
#undef SHA_5
#undef SHA_R
#undef SHA_F3
#undef SHA_F2
#undef SHA_F1
#undef SHA_W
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
