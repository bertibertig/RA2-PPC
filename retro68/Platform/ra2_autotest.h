/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_AUTOTEST_H
#define RA2_AUTOTEST_H

/* PPC-only scripted input for unattended tests on the real Mac and in
   emulators, taken over from Siedler 4 PPC and JA2 PPC (ja2_autotest.c). There is no
   original counterpart. When options.cfg names a script (autotest=<file>),
   the shell runs it from its event pump: it pushes SDL input events,
   saves the game picture as BMP files and logs results to
   RA2AUTOTEST.log beside the app (tools/machw.py autotest collects them).
   Without a script every entry point returns at once. */

#ifdef __cplusplus
extern "C" {
#endif

void RA2AutotestInit(const char *script);
/* From the shell's event pump, before it takes the SDL events. */
void RA2AutotestStep(void);
/* After every picture shown (counts frames, takes pending shots). */
void RA2AutotestPresented(void);
void RA2AutotestShutdown(void);
/* Every log line, for the script's wait_log. */
void RA2AutotestLogLine(const char *line);
int RA2AutotestActive(void);
int RA2AutotestShouldQuit(void);
/* Playtests (options.cfg record_input=1): the player's input to
   RA2INPUT.txt as an autotest script; after RA2AutotestInit, does nothing
   while a script plays. Positions in game picture coordinates. */
void RA2RecordInit(void);
void RA2RecordButton(int down, int x, int y, int right);
void RA2RecordKey(int key);


#ifdef __cplusplus
}
#endif

#endif
