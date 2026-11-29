// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The Randomizer of game.exe 1.006 (see Random.h).

#include "Random.h"

#include <stdlib.h>

#include <windows.h>

#include "Scenario.h"
#include "ra2_platform.h"

RandomClass NonCriticalRandom;
unsigned GameSeed;

namespace {

// 0x007EE4AC / 0x007EE4FC: the hash's round constants (Numerical
// Recipes' psdes).
unsigned const kC1[4] = {0xBAA96887u, 0x1E17D32Cu, 0x03BCDC3Cu, 0x0F33D1B2u};
unsigned const kC2[4] = {0x4B0F3B58u, 0xE874F0C3u, 0x6955C5A6u, 0x55A7CA46u};

// The exe shifts with sar: the upper half of (ib >> 16) is the sign of ib.
int Sar(int value, int bits)
{
    return value < 0 ? ~(~value >> bits) : value >> bits;
}

}  // namespace

// game.exe 0x00638790
RandomClass::RandomClass(unsigned seed)
{
    Seed(seed);
}

void RandomClass::Seed(unsigned seed)
{
    Next1 = 0;
    Next2 = TAP;
    for (int i = 0; i < TABLE_SIZE; i++) {
        unsigned lword = seed;
        unsigned irword = (unsigned)i;
        for (int round = 0; round < 4; round++) {
            unsigned iswap = irword;
            unsigned ia = iswap ^ kC1[round];
            unsigned itmpl = ia & 0xFFFF;
            unsigned itmph = (unsigned)Sar((int)ia, 16);
            unsigned ib = itmpl * itmpl + ~(itmph * itmph);
            unsigned mixed = (unsigned)Sar((int)ib, 16) | (ib << 16);
            irword = lword ^ ((mixed ^ kC2[round]) + itmpl * itmph);
            lword = iswap;
        }
        Table[i] = (int)irword;
    }
    Disabled = false;
    Draws = 0;
}

// game.exe 0x00638840
int RandomClass::Random(void)
{
    if (Disabled)
        return 0;
    Table[Next1] ^= Table[Next2];
    int value = Table[Next1];
    Draws++;
    if (++Next1 >= TABLE_SIZE)
        Next1 = 0;
    if (++Next2 >= TABLE_SIZE)
        Next2 = 0;
    return value;
}

// game.exe 0x006388A0
int RandomClass::Random_Ranged(int a, int b)
{
    if (a == b)
        return a;
    int low = a;
    int high = b;
    if (low > high) {
        low = b;
        high = a;
    }
    int range = high - low;
    // The bit width of the range (bit 31 set: 32 bits, the mask 0 of the
    // exe's shl by 32; not reached by the game's ranges).
    int bits = 31;
    if (range >= 0) {
        while (bits > 0) {
            bits--;
            if ((range & (1 << bits)) != 0)
                break;
        }
    }
    bits++;
    unsigned mask = bits >= 32 ? 0u : ~(0xFFFFFFFFu << bits);
    int value = range + 1;
    if (range + 1 > range) {
        do {
            value = (int)((unsigned)Random() & mask);
        } while (value > range);
    }
    return value + low;
}

// game.exe 0x00515710 (the seed part; the RandomStraw is fed with the
// time as well, which the port does not need yet).
void Init_Random(void)
{
    unsigned seed = (unsigned)GetTickCount();
    char const *fixed = RA2GetEnv("RA2_SEED");
    if (fixed != 0 && *fixed != 0)
        seed = (unsigned)strtoul(fixed, 0, 0);
    GameSeed = seed;
    Scen.Random.Seed(seed);
    NonCriticalRandom.Seed(seed);
    RA2Log("Init_Random: seed 0x%08X%s", seed, fixed != 0 && *fixed != 0 ? " (RA2_SEED)" : "");
}
