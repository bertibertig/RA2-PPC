/* Start-up check of the screen's colour depth (Mac OS only).
 *
 * The game draws 16 bit ("thousands of colors"). On a screen in millions
 * (32 bit) every picture is converted and scaled, which makes the game
 * several times slower (benchmark 2026-12-07, docs/requirements.md). The
 * check runs before the game opens its window and asks the player:
 *
 *   - the display can show thousands: "Switch" (the screen goes to
 *     thousands at its size for the game and back afterwards), "Continue"
 *     (stay in millions) or "Quit";
 *   - the driver has no thousands at all (e.g. a Mac whose graphics chip
 *     the installed driver does not know): "Continue" or "Quit".
 *
 * No question when the game will run in thousands anyway: the screen is
 * in thousands, or display_mode=switch finds a thousands mode of the
 * game's size. options.cfg color_check=0 turns the check off,
 * color_check=no_thousands tries the second question; autotests skip it.
 * The same file is used by every PPC port (keep them equal). */
#ifndef PPC_COLORCHECK_H
#define PPC_COLORCHECK_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ColorCheckLog)(const char *format, ...);
typedef void (*ColorCheckSwitch)(unsigned long width, unsigned long height);

/* gameWidth/gameHeight: the size the game shows first; switchMode: the
   shell switches the display to the game's mode (display_mode=switch);
   german: German texts; switchDisplay: the shell's switch to WxH in
   thousands (it remembers the desktop's mode and restores it on exit).
   testNoThousands (options.cfg color_check=no_thousands): act as if the
   driver offered no thousands, to try the second question on any Mac.
   Returns 1 to go on, 0 when the player chose to quit. */
int ColorCheck(unsigned long gameWidth, unsigned long gameHeight, int switchMode, int german,
               int testNoThousands, ColorCheckSwitch switchDisplay, ColorCheckLog log);

#ifdef __cplusplus
}
#endif

#endif
