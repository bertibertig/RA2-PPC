/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the frame profiler (see ra2_prof.h), taken over from JA2
   PPC's ja2_prof.c with Mana's zones; a frame ends at every picture
   shown instead of at the end of a main-loop iteration. */

#include "ra2_prof.h"

#if defined(RA2_PROFILE) && defined(macintosh)

#include "ra2_platform.h"

#include <Gestalt.h>
#include <Memory.h>
#include <Timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Timing uses the PowerPC time base (mftb), which costs a few cycles and
   does not trap into the Toolbox. Its frequency is bus-dependent, so it is
   calibrated once against Microseconds(). The 601 has no time base; it
   falls back to Microseconds() for every sample. */

#define RA2_PROF_COLUMNS (RA2_PROF_ZONE_COUNT + 1)
#define RA2_PROF_FRAME_COLUMN RA2_PROF_ZONE_COUNT
#define RA2_PROF_HISTORY 16384
#define RA2_PROF_BUCKET_US 250
#define RA2_PROF_BUCKETS 400
#define RA2_PROF_MARKERS 64
#define RA2_PROF_MEMORY_INTERVAL 30
#define RA2_PROF_CALIBRATION_US 200000UL

typedef unsigned long long RA2ProfTicks;

typedef struct {
    unsigned long frames;
    unsigned long calls;
    RA2ProfTicks sumUs;
    unsigned long maxUs;
    unsigned long buckets[RA2_PROF_BUCKETS + 1];
} RA2ProfStats;

typedef struct {
    unsigned long frame;
    char label[32];
} RA2ProfMarker;

static const char *gZoneNames[RA2_PROF_COLUMNS] = {
    "events", "logic", "audio", "video", "render", "blit", "present",
    "decode", "file", "idle", "tactical", "voxel", "shapes", "sidebar", "yield",
    "tiles", "shroud", "overlay", "terrain", "layers", "scroll", "tcopy", "drawit", "doblit", "move", "path",
    "triggers", "tiberium", "objects", "combat", "factory", "houses", "log", "frame"
};

static int gProfActive;
static int gProfUseTimeBase;
static unsigned long gProfTimeBaseHz;
static RA2ProfTicks gProfUsScale; /* microseconds per tick, 16.16 */
static RA2ProfTicks gProfFrameStart;
static RA2ProfTicks gProfZoneStart[RA2_PROF_ZONE_COUNT];
static short gProfZoneDepth[RA2_PROF_ZONE_COUNT];
static RA2ProfTicks gProfZoneTicks[RA2_PROF_ZONE_COUNT];
static unsigned long gProfZoneCalls[RA2_PROF_ZONE_COUNT];
static unsigned long gProfFrameCount;
static unsigned long gProfFrameLimit;
static unsigned long *gProfHistory;
static unsigned long *gProfHistoryFreeKB;
static RA2ProfStats *gProfStats;
static RA2ProfMarker gProfMarkers[RA2_PROF_MARKERS];
static short gProfMarkerCount;
static unsigned long gProfFreeKB;
static unsigned long gProfMinFreeKB = 0xffffffffUL;
static char gProfLabel[32];

static RA2ProfTicks ReadMicroseconds(void)
{
    UnsignedWide now;

    Microseconds(&now);
    return ((RA2ProfTicks)now.hi << 32) | now.lo;
}

static RA2ProfTicks ReadTimeBase(void)
{
    unsigned long upper;
    unsigned long lower;
    unsigned long upperCheck;

    do {
        __asm__ volatile("mftbu %0" : "=r"(upper));
        __asm__ volatile("mftb %0" : "=r"(lower));
        __asm__ volatile("mftbu %0" : "=r"(upperCheck));
    } while (upper != upperCheck);
    return ((RA2ProfTicks)upper << 32) | lower;
}

static RA2ProfTicks ReadTicks(void)
{
    return gProfUseTimeBase ? ReadTimeBase() : ReadMicroseconds();
}

static unsigned long TicksToUs(RA2ProfTicks ticks)
{
    return (unsigned long)((ticks * gProfUsScale) >> 16);
}

static void CalibrateTimeBase(void)
{
    long cpuType = 0;
    RA2ProfTicks startUs;
    RA2ProfTicks endUs;
    RA2ProfTicks startTb;
    RA2ProfTicks endTb;

    if (Gestalt(gestaltNativeCPUtype, &cpuType) == noErr &&
        cpuType == gestaltCPU601) {
        gProfUseTimeBase = 0;
        gProfTimeBaseHz = 1000000UL;
        gProfUsScale = 1ULL << 16;
        RA2Log("Profiler: PPC 601 detected; using Microseconds()");
        return;
    }
    startUs = ReadMicroseconds();
    startTb = ReadTimeBase();
    do {
        endUs = ReadMicroseconds();
    } while (endUs - startUs < RA2_PROF_CALIBRATION_US);
    endTb = ReadTimeBase();
    gProfTimeBaseHz = (unsigned long)(((endTb - startTb) * 1000000ULL) /
                                      (endUs - startUs));
    gProfUseTimeBase = gProfTimeBaseHz != 0;
    if (!gProfUseTimeBase) {
        gProfTimeBaseHz = 1000000UL;
    }
    gProfUsScale = (1000000ULL << 16) / gProfTimeBaseHz;
    RA2Log("Profiler: cpu=0x%lx timebase=%lu Hz", cpuType, gProfTimeBaseHz);
}

static void SampleFreeMemory(void)
{
    gProfFreeKB = (unsigned long)FreeMem() / 1024UL;
    if (gProfFreeKB < gProfMinFreeKB) {
        gProfMinFreeKB = gProfFreeKB;
    }
}

void RA2ProfInit(unsigned long frameLimit, const char *label)
{
    gProfHistory = (unsigned long *)calloc(
        (size_t)RA2_PROF_HISTORY * RA2_PROF_COLUMNS, sizeof(unsigned long));
    gProfHistoryFreeKB = (unsigned long *)calloc(RA2_PROF_HISTORY,
                                                 sizeof(unsigned long));
    gProfStats = (RA2ProfStats *)calloc(RA2_PROF_COLUMNS, sizeof(RA2ProfStats));
    if (gProfHistory == NULL || gProfHistoryFreeKB == NULL || gProfStats == NULL) {
        RA2Log("Profiler: allocation failed; profiling disabled");
        free(gProfHistory);
        free(gProfHistoryFreeKB);
        free(gProfStats);
        gProfHistory = NULL;
        gProfHistoryFreeKB = NULL;
        gProfStats = NULL;
        return;
    }
    CalibrateTimeBase();
    gProfFrameLimit = frameLimit;
    strncpy(gProfLabel, label, sizeof(gProfLabel) - 1);
    gProfLabel[sizeof(gProfLabel) - 1] = 0;
    SampleFreeMemory();
    gProfActive = 1;
    gProfFrameStart = ReadTicks();
    RA2Log("Profiler: active label=%s frames=%lu", gProfLabel, gProfFrameLimit);
}

void RA2ProfBegin(int zone)
{
    if (!gProfActive || zone < 0 || zone >= RA2_PROF_ZONE_COUNT) {
        return;
    }
    if (gProfZoneDepth[zone]++ == 0) {
        gProfZoneStart[zone] = ReadTicks();
    }
    ++gProfZoneCalls[zone];
}

void RA2ProfEnd(int zone)
{
    if (!gProfActive || zone < 0 || zone >= RA2_PROF_ZONE_COUNT ||
        gProfZoneDepth[zone] == 0) {
        return;
    }
    if (--gProfZoneDepth[zone] == 0) {
        gProfZoneTicks[zone] += ReadTicks() - gProfZoneStart[zone];
    }
}

static void AddSample(int column, unsigned long us, unsigned long calls)
{
    RA2ProfStats *stats = &gProfStats[column];
    unsigned long bucket = us / RA2_PROF_BUCKET_US;

    if (calls == 0) {
        return;
    }
    ++stats->frames;
    stats->calls += calls;
    stats->sumUs += us;
    if (us > stats->maxUs) {
        stats->maxUs = us;
    }
    if (bucket > RA2_PROF_BUCKETS) {
        bucket = RA2_PROF_BUCKETS;
    }
    ++stats->buckets[bucket];
}

/* Ends the current frame and starts the next (at every picture shown). */
void RA2ProfFrame(void)
{
    RA2ProfTicks now;

    unsigned long *row;
    unsigned long frameUs;
    int zone;

    if (!gProfActive) {
        return;
    }
    now = ReadTicks();
    frameUs = TicksToUs(now - gProfFrameStart);
    gProfFrameStart = now;
    if (gProfFrameCount % RA2_PROF_MEMORY_INTERVAL == 0) {
        SampleFreeMemory();
    }
    row = &gProfHistory[(gProfFrameCount % RA2_PROF_HISTORY) * RA2_PROF_COLUMNS];
    for (zone = 0; zone < RA2_PROF_ZONE_COUNT; ++zone) {
        unsigned long us = TicksToUs(gProfZoneTicks[zone]);
        row[zone] = us;
        AddSample(zone, us, gProfZoneCalls[zone]);
        gProfZoneTicks[zone] = 0;
        gProfZoneCalls[zone] = 0;
    }
    row[RA2_PROF_FRAME_COLUMN] = frameUs;
    AddSample(RA2_PROF_FRAME_COLUMN, frameUs, 1);
    gProfHistoryFreeKB[gProfFrameCount % RA2_PROF_HISTORY] = gProfFreeKB;
    ++gProfFrameCount;
}

void RA2ProfMark(const char *label)
{
    RA2ProfMarker *marker;

    if (!gProfActive || gProfMarkerCount >= RA2_PROF_MARKERS) {
        return;
    }
    marker = &gProfMarkers[gProfMarkerCount++];
    marker->frame = gProfFrameCount;
    strncpy(marker->label, label, sizeof(marker->label) - 1);
    marker->label[sizeof(marker->label) - 1] = 0;
}

int RA2ProfShouldQuit(void)
{
    return gProfActive && gProfFrameLimit != 0 &&
           gProfFrameCount >= gProfFrameLimit;
}

static unsigned long Percentile(const RA2ProfStats *stats, unsigned long permille)
{
    unsigned long target;
    unsigned long seen = 0;
    int bucket;

    if (stats->frames == 0) {
        return 0;
    }
    target = (stats->frames * permille + 999) / 1000;
    for (bucket = 0; bucket <= RA2_PROF_BUCKETS; ++bucket) {
        seen += stats->buckets[bucket];
        if (seen >= target) {
            /* Report the upper edge of the bucket; the overflow bucket
               reports the observed maximum. */
            if (bucket == RA2_PROF_BUCKETS) {
                return stats->maxUs;
            }
            return (unsigned long)(bucket + 1) * RA2_PROF_BUCKET_US;
        }
    }
    return stats->maxUs;
}

static FILE *OpenProfileFile(void)
{
    FILE *file = fopen("RA2PROF.csv", "w");

    if (file == NULL) {
        file = fopen(":RA2PROF.csv", "w");
    }
    return file;
}

void RA2ProfShutdown(void)
{
    FILE *file;
    unsigned long first;
    unsigned long index;
    int column;

    if (!gProfActive) {
        return;
    }
    gProfActive = 0;
    file = OpenProfileFile();
    if (file == NULL) {
        RA2Log("Profiler: cannot write RA2PROF.csv");
    } else {
        fprintf(file, "meta,version,1\n");
        fprintf(file, "meta,label,%s\n", gProfLabel);
        fprintf(file, "meta,timebase_hz,%lu\n", gProfTimeBaseHz);
        fprintf(file, "meta,uses_timebase,%d\n", gProfUseTimeBase);
        fprintf(file, "meta,frames,%lu\n", gProfFrameCount);
        fprintf(file, "meta,min_free_kb,%lu\n", gProfMinFreeKB);
        fprintf(file, "summary,zone,frames,calls,mean_us,p50_us,p95_us,p99_us,max_us\n");
        for (column = 0; column < RA2_PROF_COLUMNS; ++column) {
            const RA2ProfStats *stats = &gProfStats[column];
            fprintf(file, "summary,%s,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
                    gZoneNames[column], stats->frames, stats->calls,
                    stats->frames ? (unsigned long)(stats->sumUs / stats->frames) : 0,
                    Percentile(stats, 500), Percentile(stats, 950),
                    Percentile(stats, 990), stats->maxUs);
        }
        for (index = 0; index < (unsigned long)gProfMarkerCount; ++index) {
            fprintf(file, "marker,%lu,%s\n", gProfMarkers[index].frame,
                    gProfMarkers[index].label);
        }
        fprintf(file, "frame,index,free_kb");
        for (column = 0; column < RA2_PROF_COLUMNS; ++column) {
            fprintf(file, ",%s_us", gZoneNames[column]);
        }
        fprintf(file, "\n");
        first = gProfFrameCount > RA2_PROF_HISTORY ?
                gProfFrameCount - RA2_PROF_HISTORY : 0;
        for (index = first; index < gProfFrameCount; ++index) {
            const unsigned long *row =
                &gProfHistory[(index % RA2_PROF_HISTORY) * RA2_PROF_COLUMNS];
            fprintf(file, "frame,%lu,%lu", index,
                    gProfHistoryFreeKB[index % RA2_PROF_HISTORY]);
            for (column = 0; column < RA2_PROF_COLUMNS; ++column) {
                fprintf(file, ",%lu", row[column]);
            }
            fprintf(file, "\n");
        }
        fclose(file);
        RA2Log("Profiler: wrote RA2PROF.csv frames=%lu", gProfFrameCount);
    }
    free(gProfHistory);
    free(gProfHistoryFreeKB);
    free(gProfStats);
    gProfHistory = NULL;
    gProfHistoryFreeKB = NULL;
    gProfStats = NULL;
}

#endif
