// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The Randomizer of game.exe 1.006 (YRpp Randomizer; the exe's source
// file is not named by an assert, the code sits between File.cpp and
// Session.CPP). A 250-entry R250 table (taps 0 and 103) seeded by a
// four-round pseudo-DES hash of (seed, index) (the "psdes" of
// Numerical Recipes, with the exe's arithmetic shifts).
//
// The game's simulation draws from the scenario's generator (Scen +0x218,
// ScenarioClass::Random); 0x00839218 is a second one seeded with the same
// value (sounds, eye candy). Both start from the game seed (0x00A40D3C,
// Init_Random 0x00515710).

#ifndef RA2_RANDOM_H
#define RA2_RANDOM_H

class RandomClass
{
public:
    enum { TABLE_SIZE = 250, TAP = 103 };

    // game.exe 0x00638790
    explicit RandomClass(unsigned seed = 0);
    // The constructor on an existing object (the exe constructs the
    // scenario's generator in place when it seeds it).
    void Seed(unsigned seed);

    // game.exe 0x00638840: 0 while Disabled.
    int Random(void);
    // game.exe 0x006388A0: a value in [min(a, b), max(a, b)]; the draws
    // are masked to the bit width of the range and repeated until they
    // fit (Disabled gives the lower bound).
    int Random_Ranged(int a, int b);

    bool Disabled;            // +0x00 (Clear_Scenario sets it while it clears)
    int Next1;                // +0x04 (0)
    int Next2;                // +0x08 (103)
    int Table[TABLE_SIZE];    // +0x0C

    // Port: the draws since the last Seed (the check mode logs it).
    unsigned Draws;
};

// 0x00839218: the second generator (YRpp ScenarioClass::Random is the
// first; this one serves the non-critical code).
extern RandomClass NonCriticalRandom;

// 0x00A40D3C: the seed of the current game (Init_Random).
extern unsigned GameSeed;

// game.exe 0x00515710 (Init_Random, inferred name): the seed for a new
// game. The exe takes GetTickCount() for every game that is not a
// recording's playback (-ATTRACT reads it from the recording; the
// DAT_00A40D40 override has no writer in 1.006). Port: the environment
// variable RA2_SEED (decimal or 0x hex) fixes it, so a test can repeat the
// original's game (its seed read from 0x00A40D3C in the reference).
// Seeds the scenario's generator and NonCriticalRandom.
void Init_Random(void);

#endif
