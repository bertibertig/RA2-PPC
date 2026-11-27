// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The few places where the Westwood library inside game.exe calls back into
// the game. In the exe these are direct calls into game code (the CD
// manager, Game::CallBack, the fatal exit); the WWLib here calls through
// these hooks instead, and the game installs them at startup (WinMain).
// Unset hooks behave like a machine with the data on the hard disk.

#ifndef WWLIB_WWHOOKS_H
#define WWLIB_WWHOOKS_H

// CD::Force_Available(RequiredCD) through the CD object's vtable
// (game.exe: `(*CD__vftable)(DAT_007d20e0)`). Called by MixFileClass's
// constructor 0x005952F0 and by CCFileClass::Error 0x00469000. Returns
// false when the user cancelled the "insert CD" dialog. NULL: true.
extern bool (*WWLib_Force_CD_Available)(int cd);

// RequiredCD (game.exe 0x007D20E0), the argument of the call above.
extern int WWLib_Required_CD;

// What MixFileClass's constructor does when the CD is refused
// (game.exe 0x00691320 then 0x00691310: Prog_End and exit). NULL: abort().
extern void (*WWLib_Fatal_Exit)(void);

// Game::CallBack (keeps the message loop and sound alive while
// MixFileClass::Cache loads a big archive). NULL: nothing.
extern void (*WWLib_Call_Back)(void);

// game.exe 0x00AB663C: when set, RawFileClass::Read stops at the first
// ReadFile failure instead of reporting it; Read clears it again.
extern bool WWLib_Read_Abort;

#endif
