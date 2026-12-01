// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Port only (Phase 8 spike, docs/findings.md "Hardware acceleration on the
// PowerBook"): records the rectangles software draws write into one
// surface (the CompositeSurface while GScreenClass::Render draws the
// objects, the sidebar and the pointer), so that the next frame restores
// only those rectangles of the tactical view from the TileSurface and the
// copy to the primary compares only them, instead of two whole-frame
// passes over memory (tcopy and doblit). Off unless options.cfg says
// render_dirty=1 (or =check, which also verifies the recording).
// The pixels drawn are the same either way; nothing here is game state.

#ifndef DIRTYREC_H
#define DIRTYREC_H

#include "Surface.h"

enum { DIRTY_MAX_RECTS = 96 };

struct DirtyList {
    int Count;
    bool All;                      // overflow or a write without a rectangle
    Rect Rects[DIRTY_MAX_RECTS];
    void Clear(void) { Count = 0; All = false; }
    void Add(Rect const &r);       // clipped by the caller; merges when full
};

// The surface being recorded (0: off) and the list it goes to.
extern Surface const *Dirty_Target;
extern DirtyList *Dirty_List;

void Dirty_Note_Rect(int x, int y, int w, int h);

// A software draw wrote [x, x + w) x [y, y + h) of surface s.
inline void Dirty_Note(Surface const *s, int x, int y, int w, int h)
{
    if (s == Dirty_Target && s != 0)
        Dirty_Note_Rect(x, y, w, h);
}

// options.cfg render_dirty: 0 off, 1 on, 2 on with the check.
int Dirty_Mode(void);

// The frame (GScreenClass::Render with render_dirty on):
//   Dirty_Prev     what the previous frame drew into the composite after its
//                  restore (objects, sidebar, pointer); All when unknown
//   Dirty_Restored the strips this frame copied from the tile surface
//   Dirty_Cur      what this frame draws (recorded after mode 1)
//   Dirty_Present_All  the tactical view was copied whole (scroll, redraw)
extern bool Dirty_Frame_Active;
extern bool Dirty_Present_All;
extern DirtyList Dirty_Prev, Dirty_Restored, Dirty_Cur;

class DSurface;
// Mode 1 (Tactical.cpp): `view` of `composite` back to the terrain of
// `tile` where the previous frame drew and in this frame's strips; with
// render_dirty=check first counts the pixels that differ outside them
// (unrecorded writes) and logs them. False: copy the whole view instead.
bool Dirty_Restore(Surface &composite, Surface &tile, Rect const &view);

// render_dirty=check after Blit_Display: the primary must equal the
// composite everywhere (logs the pixels that differ).
void Dirty_Check_Present(Surface &primary, Surface &composite);

#endif
