/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
#ifndef RA2_PROF_H
#define RA2_PROF_H

/* PPC-only frame profiler, taken over from JA2 PPC (ja2_prof.c). There is
   no original counterpart. Everything compiles to nothing unless
   RA2_PROFILE is defined (cmake -DRA2_PROFILE=ON, Mac build only), so
   the zone calls stay in the code. A frame is the time between two
   pictures shown (sdl.c Present). Zones are inclusive: a nested zone's
   time also counts in its caller. Results: RA2PROF.csv beside the app,
   read by tools/ra2prof_report.py. */

#ifdef __cplusplus
extern "C" {
#endif

enum {
    RA2_PROF_EVENTS,   /* SDL event pump (sdl.c) */
    RA2_PROF_LOGIC,    /* the game's logic pass (MainLoop) */
    RA2_PROF_AUDIO,    /* DirectSound mixing / Sound Manager feeding */
    RA2_PROF_VIDEO,    /* Bink frame decode */
    RA2_PROF_RENDER,   /* scaling/converting the picture into the window surface */
    RA2_PROF_BLIT,     /* DirectDraw Blt/BltFast (ddraw.cpp) */
    RA2_PROF_PRESENT,  /* whole present: render + SDL update (CopyBits) */
    RA2_PROF_DECODE,   /* LCW/LZO and other unpacking */
    RA2_PROF_FILE,     /* data reads */
    RA2_PROF_IDLE,     /* waiting for the next frame / timers */
    RA2_PROF_TACTICAL, /* the tactical view (terrain, objects) */
    RA2_PROF_VOXEL,    /* voxel rendering */
    RA2_PROF_SHAPES,   /* SHP blitters */
    RA2_PROF_SIDEBAR,  /* sidebar and radar */
    RA2_PROF_YIELD,    /* WaitNextEvent that hands the CPU to other processes (SDL hook) */
    RA2_PROF_ZONE_COUNT
};

#if defined(RA2_PROFILE) && defined(macintosh)

void RA2ProfBegin(int zone);
void RA2ProfEnd(int zone);
void RA2ProfInit(unsigned long frameLimit, const char *label);
void RA2ProfShutdown(void);
void RA2ProfFrame(void);
void RA2ProfMark(const char *label);
int RA2ProfShouldQuit(void);

#define RA2_PROF_BEGIN(zone) RA2ProfBegin(zone)
#define RA2_PROF_END(zone) RA2ProfEnd(zone)
#define RA2_PROF_MARK(label) RA2ProfMark(label)

#else

#define RA2ProfInit(frameLimit, label) ((void)0)
#define RA2ProfShutdown() ((void)0)
#define RA2ProfFrame() ((void)0)
#define RA2ProfShouldQuit() 0
#define RA2_PROF_BEGIN(zone) ((void)0)
#define RA2_PROF_END(zone) ((void)0)
#define RA2_PROF_MARK(label) ((void)0)

#endif

#ifdef __cplusplus
}

/* C++: a zone for the rest of the scope. */
struct RA2ProfScope {
    int m_nZone;
    explicit RA2ProfScope(int zone) : m_nZone(zone) { RA2_PROF_BEGIN(zone); }
    ~RA2ProfScope() { RA2_PROF_END(m_nZone); }
};
#endif

#endif
