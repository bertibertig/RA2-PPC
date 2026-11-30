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
    /* Parts of the tactical view and the frame's surface copies (inside
       tactical / the frame): */
    RA2_PROF_TILES,    /* TacticalClass::Draw_Tiles */
    RA2_PROF_SHROUD,   /* TacticalClass::Draw_Shroud_Alpha */
    RA2_PROF_OVERLAY,  /* TacticalClass::Draw_Overlays */
    RA2_PROF_TERRAIN,  /* TacticalClass::Draw_Terrain_Objects */
    RA2_PROF_LAYERS,   /* the object layers (Draw_Object_Layers) */
    RA2_PROF_SCROLL,   /* the shifted copy and Z/alpha buffer shifts of a scroll */
    RA2_PROF_TCOPY,    /* tile surface -> composite surface (Render mode 1) */
    RA2_PROF_DRAWIT,   /* GScreen Draw_It (sidebar, power, tabs, radar) */
    RA2_PROF_DOBLIT,   /* composite surface -> primary (GScreenClass::DoBlit) */
    RA2_PROF_MOVE,     /* m5.2: the locomotors' Process (FootClass::Movement_AI) */
    RA2_PROF_PATH,     /* m5.2: the path finder (FootClass::Update_Pathfinding) */
    /* Phase 5 frame rate: the parts of LogicClass::AI (Logic.cpp) and the
       debug log's file writes (sdl.c). */
    RA2_PROF_TRIGGERS, /* Triggers_AI, Teams_AI, the houses' trigger part */
    RA2_PROF_TIBERIUM, /* Logic_Tiberium_AI */
    RA2_PROF_OBJECTS,  /* every object's AI (the loop over Logic) */
    RA2_PROF_COMBAT,   /* Logic_Combat_AI (deferred deletes, combat test) */
    RA2_PROF_FACTORY,  /* Logic_Factories_AI */
    RA2_PROF_HOUSES,   /* Logic_Houses_AI */
    RA2_PROF_LOG,      /* RA2PPC-Debug.log file writes */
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
