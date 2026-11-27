/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the logic trace (ra2_trace.h). */

#include "ra2_trace.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

int g_nRA2Trace;
unsigned int g_nRA2LogicTick;
static FILE *gTraceFile;
static char gTraceLast[256];
static unsigned int gTraceLines;

static void TraceWriteLast(void)
{
    if (gTraceLast[0] != 0)
        fputs(gTraceLast, gTraceFile);
    gTraceLast[0] = 0;
}

void RA2TracePrint(const char *format, ...)
{
    va_list args;

    if (gTraceFile == NULL)
        return;
    TraceWriteLast();
    va_start(args, format);
    vsnprintf(gTraceLast, sizeof(gTraceLast) - 1, format, args);
    va_end(args);
    strcat(gTraceLast, "\n");
    ++gTraceLines;
}

void RA2TraceDropLast(void)
{
    gTraceLast[0] = 0;
}

unsigned int RA2TraceLines(void)
{
    return gTraceLines;
}

void RA2TraceFlush(void)
{
    if (gTraceFile != NULL) {
        TraceWriteLast();
        fflush(gTraceFile);
    }
}

void RA2TraceOpen(void)
{
    if (gTraceFile == NULL)
        gTraceFile = fopen("RA2TRACE.txt", "w");
    g_nRA2Trace = gTraceFile != NULL;
}
