// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Port only: the draw rectangle recorder (Dirtyrec.h).

#include "Dirtyrec.h"

#include "ra2_platform.h"

#include <stdlib.h>

Surface const *Dirty_Target = 0;
DirtyList *Dirty_List = 0;
bool Dirty_Frame_Active = false;
bool Dirty_Present_All = true;
DirtyList Dirty_Prev = {0, true, {}}, Dirty_Restored = {0, false, {}}, Dirty_Cur = {0, false, {}};

// Set by the Mac shell from options.cfg render_dirty (sdl.c); the host
// build and scripts can use the environment variable RA2_RENDER_DIRTY.
extern "C" int RA2RenderDirtyOption;
int RA2RenderDirtyOption = -1;

int Dirty_Mode(void)
{
    if (RA2RenderDirtyOption >= 0)
        return RA2RenderDirtyOption;
    char const *env = getenv("RA2_RENDER_DIRTY");
    if (env == 0)
        return 0;
    return env[0] == 'c' ? 2 : atoi(env) != 0 ? 1 : 0;
}

static bool Touch(Rect const &a, Rect const &b)
{
    return a.X <= b.X + b.Width && b.X <= a.X + a.Width && a.Y <= b.Y + b.Height && b.Y <= a.Y + a.Height;
}

static Rect Union(Rect const &a, Rect const &b)
{
    int x0 = a.X < b.X ? a.X : b.X;
    int y0 = a.Y < b.Y ? a.Y : b.Y;
    int x1 = a.X + a.Width > b.X + b.Width ? a.X + a.Width : b.X + b.Width;
    int y1 = a.Y + a.Height > b.Y + b.Height ? a.Y + a.Height : b.Y + b.Height;
    return Make_Rect(x0, y0, x1 - x0, y1 - y0);
}

void DirtyList::Add(Rect const &r)
{
    if (All || r.Width <= 0 || r.Height <= 0)
        return;
    // Inside or touching the last one (the same object's parts come one
    // after another): grow it.
    if (Count > 0 && Touch(Rects[Count - 1], r)) {
        Rects[Count - 1] = Union(Rects[Count - 1], r);
        return;
    }
    if (Count == DIRTY_MAX_RECTS) {
        // Merge touching rectangles until there is room.
        int n = 0;
        for (int i = 0; i < Count; i++) {
            Rect cur = Rects[i];
            bool merged = true;
            while (merged) {
                merged = false;
                for (int j = 0; j < n; j++)
                    if (Touch(Rects[j], cur)) {
                        cur = Union(Rects[j], cur);
                        Rects[j] = Rects[--n];
                        merged = true;
                        break;
                    }
            }
            Rects[n++] = cur;
        }
        Count = n;
        if (Count == DIRTY_MAX_RECTS) {
            All = true;
            return;
        }
    }
    Rects[Count++] = r;
}

void Dirty_Note_Rect(int x, int y, int w, int h)
{
    if (Dirty_List == 0 || w <= 0 || h <= 0)
        return;
    Dirty_List->Add(Make_Rect(x, y, w, h));
}

static bool Inside(DirtyList const &list, int x, int y)
{
    for (int i = 0; i < list.Count; i++) {
        Rect const &r = list.Rects[i];
        if (x >= r.X && x < r.X + r.Width && y >= r.Y && y < r.Y + r.Height)
            return true;
    }
    return false;
}

// render_dirty=check: the pixels of `view` where the composite is not the
// terrain although nothing recorded a write there.
static void Check(Surface &composite, Surface &tile, Rect const &view)
{
    static int frames = 0, bad = 0, logged = 0;
    unsigned short const *c = (unsigned short const *)composite.Lock(0, 0);
    if (c == 0)
        return;
    unsigned short const *t = (unsigned short const *)tile.Lock(0, 0);
    if (t == 0) {
        composite.Unlock();
        return;
    }
    int cp = composite.Get_Pitch() / 2, tp = tile.Get_Pitch() / 2;
    long count = 0;
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    for (int y = view.Y; y < view.Y + view.Height; y++)
        for (int x = view.X; x < view.X + view.Width; x++)
            if (c[y * cp + x] != t[y * tp + x] && !Inside(Dirty_Prev, x, y) && !Inside(Dirty_Restored, x, y)) {
                if (count++ == 0)
                    x0 = x1 = x, y0 = y1 = y;
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y > y1) y1 = y;
            }
    tile.Unlock();
    composite.Unlock();
    frames++;
    if (count > 0) {
        bad++;
        if (logged < 40) {
            logged++;
            RA2Log("render_dirty check: frame %d: %ld pixels written outside the recorded rects, box %d,%d-%d,%d "
                   "(prev %d rects)", frames, count, x0, y0, x1, y1, Dirty_Prev.Count);
        }
    }
    if (frames % 300 == 0)
        RA2Log("render_dirty check: %d frames, %d with unrecorded writes", frames, bad);
}

bool Dirty_Restore(Surface &composite, Surface &tile, Rect const &view)
{
    if (!Dirty_Frame_Active || Dirty_Prev.All || Dirty_Restored.All)
        return false;
    if (Dirty_Mode() == 2)
        Check(composite, tile, view);
    DirtyList const *lists[2] = {&Dirty_Prev, &Dirty_Restored};
    for (int l = 0; l < 2; l++)
        for (int i = 0; i < lists[l]->Count; i++) {
            Rect r = Intersect(view, lists[l]->Rects[i]);
            if (r.Width > 0 && r.Height > 0)
                composite.Copy_From(r, tile, r, false, true);
        }
    return true;
}

void Dirty_Check_Present(Surface &primary, Surface &composite)
{
    static int frames = 0, bad = 0, logged = 0;
    if (primary.Get_Width() < composite.Get_Width() || primary.Get_Height() < composite.Get_Height()) {
        if (logged++ == 0)
            RA2Log("render_dirty check: primary %dx%d, composite %dx%d: not compared", primary.Get_Width(),
                   primary.Get_Height(), composite.Get_Width(), composite.Get_Height());
        return;
    }
    unsigned short const *p = (unsigned short const *)primary.Lock(0, 0);
    if (p == 0) {
        if (logged++ == 0)
            RA2Log("render_dirty check: the primary does not lock");
        return;
    }
    unsigned short const *c = (unsigned short const *)composite.Lock(0, 0);
    if (c == 0) {
        primary.Unlock();
        return;
    }
    int pp = primary.Get_Pitch() / 2, cp = composite.Get_Pitch() / 2;
    long count = 0;
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    for (int y = 0; y < composite.Get_Height(); y++)
        for (int x = 0; x < composite.Get_Width(); x++)
            if (p[y * pp + x] != c[y * cp + x]) {
                if (count++ == 0)
                    x0 = x1 = x, y0 = y1 = y;
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y > y1) y1 = y;
            }
    composite.Unlock();
    primary.Unlock();
    frames++;
    if (count > 0) {
        bad++;
        if (logged < 40) {
            logged++;
            RA2Log("render_dirty check: frame %d: primary differs from the composite in %ld pixels, box %d,%d-%d,%d",
                   frames, count, x0, y0, x1, y1);
        }
    }
    if (frames % 300 == 0)
        RA2Log("render_dirty check: %d presents, %d with a stale primary", frames, bad);
}
