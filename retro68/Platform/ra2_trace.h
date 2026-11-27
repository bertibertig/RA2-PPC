/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_TRACE_H
#define RA2_TRACE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The logic trace (taken over from Siedler 4 PPC): lines the
   reconstructed game code prints at chosen points of its logic, written
   to RA2TRACE.txt after the autotest script's "trace" command, to be
   compared with the same lines taken from the original under ra2ref
   (the reference side follows with the first traced code). */
extern int g_nRA2Trace;
void RA2TraceOpen(void);
void RA2TracePrint(const char *format, ...);
/* Takes back the last line (a line the original overwrites). */
void RA2TraceDropLast(void);
/* The lines so far (to know whether a line is still the last one). */
unsigned int RA2TraceLines(void);
void RA2TraceFlush(void);
#define RA2TRACE(...) \
    do { \
        if (g_nRA2Trace) \
            RA2TracePrint(__VA_ARGS__); \
    } while (0)
/* The logic frame the script's "tick" command waits for; the game sets it
   (Frame in the reconstructed main loop). */
extern unsigned int g_nRA2LogicTick;

#ifdef __cplusplus
}
#endif

#endif
