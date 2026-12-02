// RA2 PPC, GNU General Public License version 3 (LICENSE).
// RA2 PPC: software DirectDraw (see ddraw.h), taken over from Siedler 4
// PPC. One DirectDraw object; all surfaces in memory as RGB565 or RGB555
// (the Mac screen's format). Semantics follow DirectX 6 as Siedler 4
// used it (to be checked against game.exe's DSurface): Blt with colour
// fill, source colour key and (nearest) stretch, BltFast, Lock/Unlock, colour keys, clippers, palettes (kept, not used
// for 16-bit surfaces). Destination rectangles are clipped to the surface;
// DirectDraw would refuse them without a clipper, but the game's Blt
// wrappers retry until success, so an error would hang where the original
// never got one.

#include <stdlib.h>
#include <stddef.h>
#include <string.h>

#include "fps.h"
#include "ddraw.h"
#include "ra2_platform.h"
#include "ra2_prof.h"
#include "ra2_copy.h"

extern "C" void RA2SetScreenSize(unsigned int width, unsigned int height);

const IID IID_IDirectDraw = {0x6C14DB80, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
const IID IID_IDirectDraw2 = {0xB3A6F3E0, 0x2B43, 0x11CF, {0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56}};
const IID IID_IDirectDraw4 = {0x9C59509A, 0x39BD, 0x11D1, {0x8C, 0x4A, 0x00, 0xC0, 0x4F, 0xD9, 0x30, 0xC5}};
const IID IID_IDirectDrawSurface = {0x6C14DB81, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}};
const IID IID_IDirectDrawSurface2 = {0x57805885, 0x6EEC, 0x11CF, {0x94, 0x41, 0xA8, 0x23, 0x03, 0xC1, 0x0E, 0x27}};

RA2DDPresentProc gpRA2DDPresent;
RA2DDModeProc gpRA2DDSetMode;
RA2DDPrimaryMemoryProc gpRA2DDPrimaryMemory;
static bool s_bRGB555;

extern "C" void RA2DDrawSetRGB555(int rgb555)
{
    s_bRGB555 = rgb555 != 0;
}

extern "C" int RA2DDrawIsRGB555(void)
{
    return s_bRGB555;
}

static bool SameIID(REFIID a, const IID &b)
{
    return memcmp(a, &b, sizeof(IID)) == 0;
}

#define LOG_ONCE(text)                       \
    do {                                     \
        static int logged;                   \
        if (!logged) {                       \
            logged = 1;                      \
            RA2Log("ddraw: %s", text);      \
        }                                    \
    } while (0)

// ---------------------------------------------------------------------------
// Primary surface bookkeeping

#define MAX_DIRTY 64

class DDrawSurfaceImpl;
static DDrawSurfaceImpl *s_pPrimary;
static RECT s_aDirty[MAX_DIRTY];
static unsigned s_nDirty;
static bool s_bAllDirty;
/* A picture was copied into the primary (RA2DDrawCopyChanged) since the
   last present, even if nothing in it changed: it still counts as a
   picture shown (profiler frame, autotest frames), with the pointer. */
static bool s_bPictureMade;

static void AddDirty(const RECT &rect)
{
    if (s_bAllDirty || rect.right <= rect.left || rect.bottom <= rect.top)
        return;
    if (s_nDirty == MAX_DIRTY) {
        s_bAllDirty = true;
        return;
    }
    s_aDirty[s_nDirty++] = rect;
}

// ---------------------------------------------------------------------------
// Palette and clipper

class Palette : public IDirectDrawPalette
{
public:
    // Virtual destructors go after the interface methods in the vtable,
    // so the COM layout stays intact.
    Palette() : m_nRefs(1) { memset(m_aEntries, 0, sizeof(m_aEntries)); }
    virtual ~Palette() {}
    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT GetCaps(LPDWORD caps) { *caps = DDPCAPS_8BIT | DDPCAPS_ALLOW256; return DD_OK; }
    HRESULT GetEntries(DWORD, DWORD base, DWORD count, LPPALETTEENTRY entries)
    {
        if (base + count > 256)
            return DDERR_INVALIDPARAMS;
        memcpy(entries, m_aEntries + base, count * sizeof(PALETTEENTRY));
        return DD_OK;
    }
    HRESULT Initialize(IDirectDraw2 *, DWORD, LPPALETTEENTRY) { return DD_OK; }
    HRESULT SetEntries(DWORD, DWORD start, DWORD count, LPPALETTEENTRY entries)
    {
        if (start + count > 256)
            return DDERR_INVALIDPARAMS;
        memcpy(m_aEntries + start, entries, count * sizeof(PALETTEENTRY));
        return DD_OK;
    }

    ULONG m_nRefs;
    PALETTEENTRY m_aEntries[256];
};

class Clipper : public IDirectDrawClipper
{
public:
    Clipper() : m_nRefs(1), m_hWnd(NULL) {}
    virtual ~Clipper() {}
    HRESULT QueryInterface(REFIID, void **object) { *object = NULL; return E_NOINTERFACE; }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT GetClipList(LPRECT, LPRGNDATA, LPDWORD) { return DDERR_UNSUPPORTED; }
    HRESULT GetHWnd(HWND *window) { *window = m_hWnd; return DD_OK; }
    HRESULT Initialize(IDirectDraw2 *, DWORD) { return DD_OK; }
    HRESULT IsClipListChanged(BOOL *changed) { *changed = FALSE; return DD_OK; }
    HRESULT SetClipList(LPRGNDATA, DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT SetHWnd(DWORD, HWND window) { m_hWnd = window; return DD_OK; }

    ULONG m_nRefs;
    HWND m_hWnd;
};

// ---------------------------------------------------------------------------
// Surfaces

class DDrawSurfaceImpl : public IDirectDrawSurface
{
public:
    DDrawSurfaceImpl(DWORD width, DWORD height, DWORD caps)
        : m_nRefs(1), m_nWidth(width), m_nHeight(height), m_nCaps(caps), m_bHasKey(false),
          m_bExternal(false), m_pClipper(NULL), m_pPalette(NULL), m_pBack(NULL)
    {
        unsigned int pitch;
        // A plain primary draws straight into the shell's window buffer;
        // the primary of a flip chain (DDSCAPS_FLIP) swaps its memory with
        // the back buffer at every Flip, so it keeps memory of its own.
        void *shared = (caps & DDSCAPS_PRIMARYSURFACE) && !(caps & DDSCAPS_FLIP) && gpRA2DDPrimaryMemory
                           ? gpRA2DDPrimaryMemory(width, height, &pitch)
                           : NULL;
        if (shared != NULL) {
            // The shell's window buffer (see ddraw.h); a new primary is
            // cleared as calloc would.
            m_nPitch = pitch;
            m_pPixels = (unsigned char *)shared;
            m_bExternal = true;
            memset(m_pPixels, 0, (size_t)m_nPitch * height);
        } else {
            m_nPitch = (width * 2 + 3) & ~3UL;
            m_pPixels = (unsigned char *)calloc(m_nPitch, height ? height : 1);
        }
        m_Key.dwColorSpaceLowValue = m_Key.dwColorSpaceHighValue = 0;
    }
    virtual ~DDrawSurfaceImpl();

    bool IsPrimary() const { return (m_nCaps & DDSCAPS_PRIMARYSURFACE) != 0; }
    unsigned short *Row(LONG y) { return (unsigned short *)(m_pPixels + (DWORD)y * m_nPitch); }

    HRESULT QueryInterface(REFIID iid, void **object)
    {
        if (SameIID(iid, IID_IDirectDrawSurface) || SameIID(iid, IID_IDirectDrawSurface2)) {
            AddRef();
            *object = this;
            return DD_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    // DirectDraw counts references per interface; the game releases the
    // IDirectDrawSurface and the IDirectDrawSurface2 pointer each until 0
    // (DDSurface_Release). Both are this object here, so the pixels go at
    // the first 0 and the object stays as an inert shell for the second.
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        if (m_nRefs == 0)
            return 0;
        ULONG refs = --m_nRefs;
        if (refs == 0)
            Destroy();
        return refs;
    }
    void Destroy()
    {
        if (s_pPrimary == this)
            s_pPrimary = NULL;
        if (m_pClipper)
            m_pClipper->Release();
        if (m_pPalette)
            m_pPalette->Release();
        if (m_pBack)
            m_pBack->Release();
        m_pBack = NULL;
        if (!m_bExternal)
            free(m_pPixels);
        m_pClipper = NULL;
        m_pPalette = NULL;
        m_pPixels = NULL;
    }

    HRESULT AddAttachedSurface(IDirectDrawSurface2 *) { return DDERR_UNSUPPORTED; }
    HRESULT AddOverlayDirtyRect(LPRECT) { return DDERR_UNSUPPORTED; }
    HRESULT Blt(LPRECT destRect, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags, LPDDBLTFX fx);
    HRESULT BltBatch(void *, DWORD, DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT BltFast(DWORD x, DWORD y, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags);
    HRESULT DeleteAttachedSurface(DWORD, IDirectDrawSurface2 *) { return DDERR_UNSUPPORTED; }
    HRESULT EnumAttachedSurfaces(LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT EnumOverlayZOrders(DWORD, LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT Flip(IDirectDrawSurface2 *, DWORD);
    HRESULT GetAttachedSurface(LPDDSCAPS caps, IDirectDrawSurface2 **surface)
    {
        if (m_pBack != NULL && caps != NULL && (caps->dwCaps & DDSCAPS_BACKBUFFER)) {
            m_pBack->AddRef();
            *surface = m_pBack;
            return DD_OK;
        }
        *surface = NULL;
        return DDERR_NOTFOUND;
    }
    HRESULT GetBltStatus(DWORD) { return DD_OK; }
    HRESULT GetCaps(LPDDSCAPS caps) { caps->dwCaps = m_nCaps; return DD_OK; }
    HRESULT GetClipper(IDirectDrawClipper **clipper)
    {
        *clipper = m_pClipper;
        if (m_pClipper == NULL)
            return DDERR_NOCLIPPERATTACHED;
        m_pClipper->AddRef();
        return DD_OK;
    }
    HRESULT GetColorKey(DWORD flags, LPDDCOLORKEY key)
    {
        if (!(flags & DDCKEY_SRCBLT) || !m_bHasKey)
            return DDERR_INVALIDPARAMS;
        *key = m_Key;
        return DD_OK;
    }
    // GDI on the surface's pixels (gdi_text.c); the DC lives until
    // ReleaseDC.
    HRESULT GetDC(HDC *dc)
    {
        *dc = RA2GdiCreateSurfaceDC(m_pPixels, (LONG)m_nPitch, (LONG)m_nWidth, (LONG)m_nHeight);
        if (*dc == NULL)
            return DDERR_OUTOFMEMORY;
        if (IsPrimary())
            s_bAllDirty = true;
        return DD_OK;
    }
    HRESULT GetFlipStatus(DWORD) { return DD_OK; }
    HRESULT GetOverlayPosition(LPLONG, LPLONG) { return DDERR_UNSUPPORTED; }
    HRESULT GetPalette(IDirectDrawPalette **palette)
    {
        *palette = m_pPalette;
        if (m_pPalette == NULL)
            return DDERR_NOPALETTEATTACHED;
        m_pPalette->AddRef();
        return DD_OK;
    }
    HRESULT GetPixelFormat(LPDDPIXELFORMAT format)
    {
        memset(format, 0, sizeof(*format));
        format->dwSize = sizeof(*format);
        format->dwFlags = DDPF_RGB;
        format->dwRGBBitCount = 16;
        format->dwRBitMask = s_bRGB555 ? 0x7C00 : 0xF800;
        format->dwGBitMask = s_bRGB555 ? 0x03E0 : 0x07E0;
        format->dwBBitMask = 0x001F;
        return DD_OK;
    }
    HRESULT GetSurfaceDesc(LPDDSURFACEDESC desc)
    {
        Describe(desc);
        return DD_OK;
    }
    HRESULT Initialize(IDirectDraw2 *, LPDDSURFACEDESC) { return DD_OK; }
    HRESULT IsLost() { return DD_OK; }
    HRESULT Lock(LPRECT rect, LPDDSURFACEDESC desc, DWORD, HANDLE)
    {
        Describe(desc);
        if (rect != NULL)
            desc->lpSurface = (unsigned char *)Row(rect->top) + rect->left * 2;
        if (IsPrimary()) {
            if (rect)
                AddDirty(*rect);
            else
                s_bAllDirty = true;
        }
        return DD_OK;
    }
    HRESULT ReleaseDC(HDC dc)
    {
        RA2GdiDeleteSurfaceDC(dc);
        return DD_OK;
    }
    HRESULT Restore() { return DD_OK; }
    HRESULT SetClipper(IDirectDrawClipper *clipper)
    {
        if (clipper)
            clipper->AddRef();
        if (m_pClipper)
            m_pClipper->Release();
        m_pClipper = clipper;
        return DD_OK;
    }
    HRESULT SetColorKey(DWORD flags, LPDDCOLORKEY key)
    {
        if (!(flags & DDCKEY_SRCBLT)) {
            LOG_ONCE("only source colour keys are supported");
            return DDERR_UNSUPPORTED;
        }
        m_bHasKey = key != NULL;
        if (key)
            m_Key = *key;
        return DD_OK;
    }
    HRESULT SetOverlayPosition(LONG, LONG) { return DDERR_UNSUPPORTED; }
    HRESULT SetPalette(IDirectDrawPalette *palette)
    {
        if (palette)
            palette->AddRef();
        if (m_pPalette)
            m_pPalette->Release();
        m_pPalette = palette;
        return DD_OK;
    }
    HRESULT Unlock(LPVOID) { return DD_OK; }
    HRESULT UpdateOverlay(LPRECT, IDirectDrawSurface2 *, LPRECT, DWORD, void *) { return DDERR_UNSUPPORTED; }
    HRESULT UpdateOverlayDisplay(DWORD) { return DDERR_UNSUPPORTED; }
    HRESULT UpdateOverlayZOrder(DWORD, IDirectDrawSurface2 *) { return DDERR_UNSUPPORTED; }
    HRESULT GetDDInterface(LPVOID *) { return DDERR_UNSUPPORTED; }
    HRESULT PageLock(DWORD) { return DD_OK; }
    HRESULT PageUnlock(DWORD) { return DD_OK; }

    void Describe(LPDDSURFACEDESC desc)
    {
        memset(desc, 0, sizeof(*desc));
        desc->dwSize = sizeof(*desc);
        desc->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT |
                        (m_bHasKey ? DDSD_CKSRCBLT : 0);
        desc->dwWidth = m_nWidth;
        desc->dwHeight = m_nHeight;
        desc->lPitch = (LONG)m_nPitch;
        desc->lpSurface = m_pPixels;
        desc->ddckCKSrcBlt = m_Key;
        GetPixelFormat(&desc->ddpfPixelFormat);
        desc->ddsCaps.dwCaps = m_nCaps;
    }

    ULONG m_nRefs;
    DWORD m_nWidth, m_nHeight, m_nPitch, m_nCaps;
    unsigned char *m_pPixels;
    bool m_bHasKey;
    bool m_bExternal;     // m_pPixels belong to someone else (shell, primary)
    DDCOLORKEY m_Key;
    IDirectDrawClipper *m_pClipper;
    IDirectDrawPalette *m_pPalette;
    DDrawSurfaceImpl *m_pBack;     // flip chain: the back buffer of a primary
};

// A flip chain's Flip exchanges front and back buffer, as DirectDraw does,
// so the game finds the previous front picture in the back buffer
// afterwards. Only the pointers change (no pixel is copied; the primary of
// a flip chain has memory of its own, see the constructor); presenting then
// copies the changed areas of the new front buffer into the window.
HRESULT DDrawSurfaceImpl::Flip(IDirectDrawSurface2 *, DWORD)
{
    unsigned char *pixels;
    DWORD pitch;

    if (m_pBack == NULL) {
        LOG_ONCE("Flip without back buffer");
        return DDERR_NOTFLIPPABLE;
    }
    pixels = m_pPixels;
    pitch = m_nPitch;
    m_pPixels = m_pBack->m_pPixels;
    m_nPitch = m_pBack->m_nPitch;
    m_pBack->m_pPixels = pixels;
    m_pBack->m_nPitch = pitch;
    if (IsPrimary())
        s_bAllDirty = true;
    return DD_OK;
}

// Clips dest (and the matching part of an unscaled source) to the surface.
static bool ClipCopy(DDrawSurfaceImpl *dest, RECT &d, RECT &s, bool scaled)
{
    LONG w = (LONG)dest->m_nWidth, h = (LONG)dest->m_nHeight;

    if (d.left >= d.right || d.top >= d.bottom)
        return false;
    if (d.left < 0 || d.top < 0 || d.right > w || d.bottom > h) {
        LOG_ONCE("destination clipped to the surface");
        if (scaled) {
            // Nearest scaling: keep the mapping by moving the source edges.
            LONG dw = d.right - d.left, dh = d.bottom - d.top, sw = s.right - s.left, sh = s.bottom - s.top;
            if (d.left < 0) { s.left += (-d.left) * sw / dw; d.left = 0; }
            if (d.top < 0) { s.top += (-d.top) * sh / dh; d.top = 0; }
            if (d.right > w) { s.right -= (d.right - w) * sw / dw; d.right = w; }
            if (d.bottom > h) { s.bottom -= (d.bottom - h) * sh / dh; d.bottom = h; }
        } else {
            if (d.left < 0) { s.left -= d.left; d.left = 0; }
            if (d.top < 0) { s.top -= d.top; d.top = 0; }
            if (d.right > w) { s.right -= d.right - w; d.right = w; }
            if (d.bottom > h) { s.bottom -= d.bottom - h; d.bottom = h; }
        }
    }
    return d.left < d.right && d.top < d.bottom && s.left < s.right && s.top < s.bottom;
}

/* A row through the colour key. Two pixels at a time where both rows
   share their alignment: a word without the key is copied whole (the GUI
   layers are mostly opaque). */
static void CopyKeyedRow(unsigned short *to, const unsigned short *from, LONG width, unsigned short key)
{
    LONG x = 0;

    if ((((size_t)to ^ (size_t)from) & 3) == 0) {
        if (((size_t)to & 3) != 0 && width > 0) {
            if (from[0] != key)
                to[0] = from[0];
            x = 1;
        }
        const unsigned int *from2 = (const unsigned int *)(from + x);
        unsigned int *to2 = (unsigned int *)(to + x);
        LONG pairs = (width - x) / 2;

        for (LONG i = 0; i < pairs; i++) {
            unsigned int pair = from2[i];
            unsigned short first = (unsigned short)(pair >> 16), second = (unsigned short)pair;

            if (first != key && second != key) {
                to2[i] = pair;
            } else {
                const unsigned short *f = (const unsigned short *)&from2[i];
                unsigned short *t = (unsigned short *)&to2[i];

                if (f[0] != key)
                    t[0] = f[0];
                if (f[1] != key)
                    t[1] = f[1];
            }
        }
        x += pairs * 2;
    }
    for (; x < width; x++)
        if (from[x] != key)
            to[x] = from[x];
}

static void Copy(DDrawSurfaceImpl *dest, const RECT &d, DDrawSurfaceImpl *source, const RECT &s, bool key)
{
    LONG width = d.right - d.left, height = d.bottom - d.top;
    unsigned short keyValue = (unsigned short)source->m_Key.dwColorSpaceLowValue;
    bool sameScale = width == s.right - s.left && height == s.bottom - s.top;
    // Overlapping copies inside one surface go bottom-up where needed.
    bool upward = dest == source && d.top > s.top;

    for (LONG i = 0; i < height; i++) {
        LONG row = upward ? height - 1 - i : i;
        unsigned short *to = dest->Row(d.top + row) + d.left;
        if (sameScale) {
            const unsigned short *from = source->Row(s.top + row) + s.left;
            if (!key && dest != source) {
                RA2CopyPixels(to, from, (size_t)width * 2);
            } else if (!key) {
                memmove(to, from, (size_t)width * 2);
            } else {
                CopyKeyedRow(to, from, width, keyValue);
            }
        } else {
            LONG sy = s.top + row * (s.bottom - s.top) / height;
            const unsigned short *from = source->Row(sy);
            for (LONG x = 0; x < width; x++) {
                unsigned short pixel = from[s.left + x * (s.right - s.left) / width];
                if (!key || pixel != keyValue)
                    to[x] = pixel;
            }
        }
    }
}

/* The first and one past the last 32-bit word in which two rows differ
   (first == count when they are equal). */
static void DiffSpan(const unsigned int *a, const unsigned int *b, LONG count, LONG &first, LONG &last)
{
    LONG i = 0;
    while (i + 4 <= count && a[i] == b[i] && a[i + 1] == b[i + 1] && a[i + 2] == b[i + 2] && a[i + 3] == b[i + 3])
        i += 4;
    while (i < count && a[i] == b[i])
        ++i;
    first = i;
    if (i == count) {
        last = count;
        return;
    }
    LONG j = count;
    while (j > i + 4 && a[j - 1] == b[j - 1] && a[j - 2] == b[j - 2] && a[j - 3] == b[j - 3] && a[j - 4] == b[j - 4])
        j -= 4;
    while (j > i && a[j - 1] == b[j - 1])
        --j;
    last = j;
}

/* Port-only fast path of the game's software copies into the primary
   (DSurface::Copy_From, WWLib): the same pixels end up in the primary,
   but each row is compared first and only the changed part is written and
   reported dirty, so a picture where little changed is presented with
   little more than that (the present's CopyBits into screen memory is the
   G3's dearest copy). Rows of changes that lie close together share one
   dirty rectangle. */
extern "C" int RA2DDrawCopyChanged(IDirectDrawSurface *destSurface, const RECT *dr, IDirectDrawSurface *sourceSurface,
                                   LONG sx, LONG sy)
{
    DDrawSurfaceImpl *dest = static_cast<DDrawSurfaceImpl *>(destSurface);
    DDrawSurfaceImpl *source = static_cast<DDrawSurfaceImpl *>(sourceSurface);

    if (dest == NULL || source == NULL || dest == source || !dest->IsPrimary() || dest->m_pBack != NULL)
        return 0;
    LONG width = dr->right - dr->left, height = dr->bottom - dr->top;
    if (width <= 0 || height <= 0)
        return 1;
    if (dr->left < 0 || dr->top < 0 || dr->right > (LONG)dest->m_nWidth || dr->bottom > (LONG)dest->m_nHeight ||
        sx < 0 || sy < 0 || sx + width > (LONG)source->m_nWidth || sy + height > (LONG)source->m_nHeight)
        return 0;
    /* Words need the same 4-byte alignment in both rows. */
    if (((dr->left ^ sx) & 1) != 0 || ((dest->m_nPitch | source->m_nPitch) & 3) != 0)
        return 0;
    RA2ProfScope zone(RA2_PROF_BLIT);
    s_bPictureMade = true;
    LONG lead = dr->left & 1;            /* a pixel before the first word */
    LONG words = (width - lead) / 2;
    LONG tail = (width - lead) & 1;      /* a pixel after the last word */
    /* The open band of changed rows: [top, bottom) x [left, right). */
    LONG top = -1, bottom = 0, left = 0, right = 0;
    for (LONG y = 0; y < height; ++y) {
        unsigned short *to = dest->Row(dr->top + y) + dr->left;
        const unsigned short *from = source->Row(sy + y) + sx;
        LONG lo = width, hi = 0;
        if (lead && to[0] != from[0]) {
            to[0] = from[0];
            lo = 0;
            hi = 1;
        }
        LONG first, last;
        DiffSpan((const unsigned int *)(to + lead), (const unsigned int *)(from + lead), words, first, last);
        if (first < words) {
            LONG a = lead + first * 2, b = lead + last * 2;
            RA2CopyPixels(to + a, from + a, (size_t)(b - a) * 2);
            if (a < lo)
                lo = a;
            if (b > hi)
                hi = b;
        }
        if (tail && to[width - 1] != from[width - 1]) {
            to[width - 1] = from[width - 1];
            if (width - 1 < lo)
                lo = width - 1;
            hi = width;
        }
        if (lo < hi) {
            if (top >= 0 && y - bottom >= 16) {
                RECT band = {dr->left + left, dr->top + top, dr->left + right, dr->top + bottom};
                AddDirty(band);
                top = -1;
            }
            if (top < 0) {
                top = y;
                left = lo;
                right = hi;
            }
            if (lo < left)
                left = lo;
            if (hi > right)
                right = hi;
            bottom = y + 1;
        }
    }
    if (top >= 0) {
        RECT band = {dr->left + left, dr->top + top, dr->left + right, dr->top + bottom};
        AddDirty(band);
    }
    return 1;
}

/* A window clipper's clip list leaves out the visible child windows of its
   window (the dialogs of RA2's front end). Seen in the reference under
   Wine: game.exe's GScreenClass::DoBlit (0x004E0C90) blits the hidden
   surface through DirectDraw while dialogs are open (0x00A40D34), and the
   open dialogs stay on the screen. Only plain unscaled blits use it; the
   game's other copies to the primary are software copies. Returns the
   number of child rectangles in the dest's coordinates (the main window
   sits at the screen's origin). */
#define RA2_CLIP_CHILDREN 32
static int ChildRects(IDirectDrawClipper *clipper, RECT *rects)
{
    HWND window = NULL, child;
    RECT outer;
    int count = 0;

    if (clipper == NULL || clipper->GetHWnd(&window) != DD_OK || window == NULL)
        return 0;
    if (!GetWindowRect(window, &outer))
        return 0;
    for (child = GetWindow(window, GW_CHILD); child != NULL && count < RA2_CLIP_CHILDREN;
         child = GetWindow(child, GW_HWNDNEXT)) {
        RECT r;
        if (!IsWindowVisible(child) || !GetWindowRect(child, &r))
            continue;
        OffsetRect(&r, -outer.left, -outer.top);
        if (r.left < r.right && r.top < r.bottom)
            rects[count++] = r;
    }
    return count;
}

/* Copy() row by row, leaving out the parts of each row the rectangles
   cover. */
static void CopyAround(DDrawSurfaceImpl *dest, const RECT &d, DDrawSurfaceImpl *source, const RECT &s, bool key,
                       const RECT *rects, int count)
{
    for (LONG y = d.top; y < d.bottom; y++) {
        LONG x = d.left;
        while (x < d.right) {
            /* The next covered pixel at or after x, and where its cover ends. */
            LONG covered = d.right, until = d.right;
            for (int i = 0; i < count; i++) {
                if (y < rects[i].top || y >= rects[i].bottom || rects[i].right <= x || rects[i].left >= d.right)
                    continue;
                LONG left = rects[i].left > x ? rects[i].left : x;
                if (left < covered || (left == covered && rects[i].right > until)) {
                    covered = left;
                    until = rects[i].right;
                }
            }
            if (covered > x) {
                RECT dd = {x, y, covered, y + 1};
                RECT ss = {s.left + (x - d.left), s.top + (y - d.top), s.left + (covered - d.left), s.top + (y - d.top) + 1};
                Copy(dest, dd, source, ss, key);
            }
            x = until > covered ? until : covered + 1;
        }
    }
}

HRESULT DDrawSurfaceImpl::Blt(LPRECT destRect, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags, LPDDBLTFX fx)
{
    RA2ProfScope zone(RA2_PROF_BLIT);
    RECT d, s;

    if (destRect) {
        d = *destRect;
    } else {
        d.left = d.top = 0;
        d.right = (LONG)m_nWidth;
        d.bottom = (LONG)m_nHeight;
    }
    if (flags & DDBLT_COLORFILL) {
        if (fx == NULL)
            return DDERR_INVALIDPARAMS;
        s = d;
        if (!ClipCopy(this, d, s, false))
            return DD_OK;
        unsigned short color = (unsigned short)fx->dwFillColor;
        for (LONG y = d.top; y < d.bottom; y++) {
            unsigned short *to = Row(y) + d.left;
            for (LONG x = d.left; x < d.right; x++)
                *to++ = color;
        }
    } else {
        DDrawSurfaceImpl *from = static_cast<DDrawSurfaceImpl *>(source);
        if (from == NULL)
            return DDERR_INVALIDPARAMS;
        if (flags & ~(DDBLT_WAIT | DDBLT_KEYSRC))
            LOG_ONCE("Blt flags beyond WAIT/KEYSRC/COLORFILL ignored");
        if (sourceRect) {
            s = *sourceRect;
        } else {
            s.left = s.top = 0;
            s.right = (LONG)from->m_nWidth;
            s.bottom = (LONG)from->m_nHeight;
        }
        if (s.left < 0 || s.top < 0 || s.right > (LONG)from->m_nWidth || s.bottom > (LONG)from->m_nHeight)
            return DDERR_INVALIDRECT;
        bool scaled = d.right - d.left != s.right - s.left || d.bottom - d.top != s.bottom - s.top;
        if (!ClipCopy(this, d, s, scaled))
            return DD_OK;
        RECT children[RA2_CLIP_CHILDREN];
        int count = scaled ? 0 : ChildRects(m_pClipper, children);
        if (count > 0)
            CopyAround(this, d, from, s, (flags & DDBLT_KEYSRC) && from->m_bHasKey, children, count);
        else
            Copy(this, d, from, s, (flags & DDBLT_KEYSRC) && from->m_bHasKey);
    }
    if (IsPrimary())
        AddDirty(d);
    return DD_OK;
}

HRESULT DDrawSurfaceImpl::BltFast(DWORD x, DWORD y, IDirectDrawSurface2 *source, LPRECT sourceRect, DWORD flags)
{
    RA2ProfScope zone(RA2_PROF_BLIT);
    DDrawSurfaceImpl *from = static_cast<DDrawSurfaceImpl *>(source);
    RECT d, s;

    if (from == NULL)
        return DDERR_INVALIDPARAMS;
    if (sourceRect) {
        s = *sourceRect;
    } else {
        s.left = s.top = 0;
        s.right = (LONG)from->m_nWidth;
        s.bottom = (LONG)from->m_nHeight;
    }
    if (s.left < 0 || s.top < 0 || s.right > (LONG)from->m_nWidth || s.bottom > (LONG)from->m_nHeight)
        return DDERR_INVALIDRECT;
    if (flags & DDBLTFAST_DESTCOLORKEY)
        LOG_ONCE("BltFast destination colour key not supported");
    d.left = (LONG)x;
    d.top = (LONG)y;
    d.right = d.left + (s.right - s.left);
    d.bottom = d.top + (s.bottom - s.top);
    if (!ClipCopy(this, d, s, false))
        return DD_OK;
    Copy(this, d, from, s, (flags & DDBLTFAST_SRCCOLORKEY) && from->m_bHasKey);
    if (IsPrimary())
        AddDirty(d);
    return DD_OK;
}

// ---------------------------------------------------------------------------
// DirectDraw

class DirectDraw : public IDirectDraw2
{
public:
    DirectDraw() : m_nRefs(1), m_nWidth(640), m_nHeight(480), m_nCooperation(0) {}
    virtual ~DirectDraw();

    HRESULT QueryInterface(REFIID iid, void **object)
    {
        // IDirectDraw4 has another vtable; the game only releases it.
        if (SameIID(iid, IID_IDirectDraw) || SameIID(iid, IID_IDirectDraw2) || SameIID(iid, IID_IDirectDraw4)) {
            AddRef();
            *object = this;
            return DD_OK;
        }
        *object = NULL;
        return E_NOINTERFACE;
    }
    ULONG AddRef() { return ++m_nRefs; }
    ULONG Release()
    {
        ULONG refs = --m_nRefs;
        if (refs == 0)
            delete this;
        return refs;
    }
    HRESULT Compact() { return DD_OK; }
    HRESULT CreateClipper(DWORD, IDirectDrawClipper **clipper, IUnknown *)
    {
        *clipper = new Clipper;
        return DD_OK;
    }
    HRESULT CreatePalette(DWORD, LPPALETTEENTRY entries, IDirectDrawPalette **palette, IUnknown *)
    {
        Palette *created = new Palette;
        if (entries)
            created->SetEntries(0, 0, 256, entries);
        *palette = created;
        return DD_OK;
    }
    HRESULT CreateSurface(LPDDSURFACEDESC desc, IDirectDrawSurface **surface, IUnknown *)
    {
        DWORD caps = (desc->dwFlags & DDSD_CAPS) ? desc->ddsCaps.dwCaps : 0;
        DWORD width, height;

        if (caps & DDSCAPS_PRIMARYSURFACE) {
            if (s_pPrimary != NULL)
                return DDERR_GENERIC;
            width = m_nWidth;
            height = m_nHeight;
            if ((desc->dwFlags & DDSD_BACKBUFFERCOUNT) && desc->dwBackBufferCount > 1)
                LOG_ONCE("flip chains with more than one back buffer are reduced to one");
        } else {
            if ((desc->dwFlags & (DDSD_WIDTH | DDSD_HEIGHT)) != (DDSD_WIDTH | DDSD_HEIGHT))
                return DDERR_INVALIDPARAMS;
            width = desc->dwWidth;
            height = desc->dwHeight;
            if (!(caps & DDSCAPS_VIDEOMEMORY))
                caps |= DDSCAPS_SYSTEMMEMORY;
        }
        DDrawSurfaceImpl *created = new DDrawSurfaceImpl(width, height, caps);
        if (created->m_pPixels == NULL) {
            delete created;
            return DDERR_OUTOFMEMORY;
        }
        if (desc->dwFlags & DDSD_CKSRCBLT)
            created->SetColorKey(DDCKEY_SRCBLT, &desc->ddckCKSrcBlt);
        if (caps & DDSCAPS_PRIMARYSURFACE) {
            s_pPrimary = created;
            s_bAllDirty = true;
            if ((desc->dwFlags & DDSD_BACKBUFFERCOUNT) && desc->dwBackBufferCount > 0) {
                created->m_pBack = new DDrawSurfaceImpl(width, height, DDSCAPS_BACKBUFFER | DDSCAPS_FLIP | DDSCAPS_COMPLEX |
                                                                  DDSCAPS_SYSTEMMEMORY);
                if (created->m_pBack->m_pPixels == NULL) {
                    created->Release();
                    return DDERR_OUTOFMEMORY;
                }
            }
        }
        RA2Log("ddraw: surface %lux%lu caps 0x%lx", (unsigned long)width, (unsigned long)height,
                (unsigned long)caps);
        *surface = created;
        return DD_OK;
    }
    HRESULT DuplicateSurface(IDirectDrawSurface *, IDirectDrawSurface **) { return DDERR_UNSUPPORTED; }
    // The modes the options dialog offers (game.exe 0x00542590 lists the
    // 16-bit ones): the three the port runs at, 16 bits per pixel. The
    // PowerBook's panel is 1024x768; smaller modes are shown centred or
    // switched to (options.cfg display_mode), m2.5.
    HRESULT EnumDisplayModes(DWORD, LPDDSURFACEDESC filter, LPVOID context, void *callback)
    {
        typedef HRESULT (*EnumModesCallback)(LPDDSURFACEDESC, LPVOID);
        static const DWORD modes[][2] = {{640, 480}, {800, 600}, {1024, 768}};
        EnumModesCallback report = (EnumModesCallback)callback;
        if (report == NULL)
            return DDERR_INVALIDPARAMS;
        for (unsigned i = 0; i < sizeof(modes) / sizeof(modes[0]); i++) {
            if (filter != NULL && (filter->dwFlags & DDSD_WIDTH) && filter->dwWidth != modes[i][0])
                continue;
            if (filter != NULL && (filter->dwFlags & DDSD_HEIGHT) && filter->dwHeight != modes[i][1])
                continue;
            if (filter != NULL && (filter->dwFlags & DDSD_PIXELFORMAT)
                && filter->ddpfPixelFormat.dwRGBBitCount != 16)
                continue;
            DDrawSurfaceImpl mode(0, 0, 0);
            DDSURFACEDESC desc;
            mode.Describe(&desc);
            desc.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
            desc.dwWidth = modes[i][0];
            desc.dwHeight = modes[i][1];
            desc.lPitch = (LONG)modes[i][0] * 2;
            desc.lpSurface = NULL;
            desc.ddsCaps.dwCaps = 0;
            desc.dwRefreshRate = 60;
            if (report(&desc, context) == DDENUMRET_CANCEL)
                break;
        }
        return DD_OK;
    }
    HRESULT EnumSurfaces(DWORD, LPDDSURFACEDESC, LPVOID, void *) { return DDERR_UNSUPPORTED; }
    HRESULT FlipToGDISurface() { return DD_OK; }
    HRESULT GetCaps(LPDDCAPS driverCaps, LPDDCAPS emulatedCaps)
    {
        if (driverCaps) {
            DWORD size = driverCaps->dwSize;
            memset(driverCaps, 0, size);
            driverCaps->dwSize = size;
        }
        if (emulatedCaps) {
            DWORD size = emulatedCaps->dwSize;
            memset(emulatedCaps, 0, size);
            emulatedCaps->dwSize = size;
        }
        return DD_OK;
    }
    HRESULT GetDisplayMode(LPDDSURFACEDESC desc)
    {
        DDrawSurfaceImpl mode(0, 0, 0);
        mode.Describe(desc);
        desc->dwWidth = m_nWidth;
        desc->dwHeight = m_nHeight;
        desc->lPitch = (LONG)m_nWidth * 2;
        desc->lpSurface = NULL;
        return DD_OK;
    }
    HRESULT GetFourCCCodes(LPDWORD count, LPDWORD) { *count = 0; return DD_OK; }
    HRESULT GetGDISurface(IDirectDrawSurface **surface) { *surface = NULL; return DDERR_UNSUPPORTED; }
    HRESULT GetMonitorFrequency(LPDWORD frequency) { *frequency = 60; return DD_OK; }
    HRESULT GetScanLine(LPDWORD line) { *line = 0; return DD_OK; }
    HRESULT GetVerticalBlankStatus(BOOL *inBlank) { *inBlank = FALSE; return DD_OK; }
    HRESULT Initialize(GUID *) { return DD_OK; }
    HRESULT RestoreDisplayMode() { return DD_OK; }
    HRESULT SetCooperativeLevel(HWND, DWORD flags)
    {
        m_nCooperation = flags;
        return DD_OK;
    }
    HRESULT SetDisplayMode(DWORD width, DWORD height, DWORD bpp, DWORD, DWORD)
    {
        if (bpp != 16) {
            RA2LogAlways("ddraw: SetDisplayMode %lux%lux%lu refused (16 bits only)", (unsigned long)width,
                          (unsigned long)height, (unsigned long)bpp);
            return DDERR_UNSUPPORTED;
        }
        m_nWidth = width;
        m_nHeight = height;
        RA2Log("ddraw: display mode %lux%lu", (unsigned long)width, (unsigned long)height);
        RA2SetScreenSize(width, height);
        if (gpRA2DDSetMode)
            gpRA2DDSetMode(width, height);
        return DD_OK;
    }
    HRESULT WaitForVerticalBlank(DWORD, HANDLE) { return DD_OK; }
    HRESULT GetAvailableVidMem(LPDDSCAPS, LPDWORD total, LPDWORD free)
    {
        if (total)
            *total = 4 * 1024 * 1024;
        if (free)
            *free = 4 * 1024 * 1024;
        return DD_OK;
    }

    ULONG m_nRefs;
    DWORD m_nWidth, m_nHeight, m_nCooperation;
};

DDrawSurfaceImpl::~DDrawSurfaceImpl()
{
    Destroy();
}

DirectDraw::~DirectDraw()
{
}

extern "C" HRESULT WINAPI DirectDrawCreate(GUID *guid, IDirectDraw **directDraw, void *outer)
{
    (void)guid;
    (void)outer;
    *directDraw = new DirectDraw;
    return DD_OK;
}

extern "C" void RA2DDrawInvalidate(void)
{
    s_bAllDirty = true;
}

extern "C" void RA2DDrawPresent(void)
{
    RECT fpsBox, fpsErase;
    bool erase = RA2FpsTakeErase(&fpsErase) != 0;

    bool fps = RA2FpsNeeded(s_bAllDirty, s_aDirty, s_nDirty) != 0;

    if (s_pPrimary == NULL || (!s_bAllDirty && s_nDirty == 0 && !s_bPictureMade && !erase && !fps))
        return;
    /* The frame counter (fps.c, port only) goes into this picture and out
       again right after it, like the pointer. */
    unsigned short *pixels = (unsigned short *)s_pPrimary->m_pPixels;
    if (erase)
        AddDirty(fpsErase);
    if (fps && RA2FpsDraw(pixels, s_pPrimary->m_nPitch, s_pPrimary->m_nWidth, s_pPrimary->m_nHeight, &fpsBox))
        AddDirty(fpsBox);
    /* An unchanged picture goes out as an empty list (only the pointer). */
    if (gpRA2DDPresent)
        gpRA2DDPresent((const unsigned short *)s_pPrimary->m_pPixels, s_pPrimary->m_nPitch, s_pPrimary->m_nWidth,
                        s_pPrimary->m_nHeight, s_bAllDirty ? NULL : s_aDirty, s_bAllDirty ? 0 : s_nDirty);
    RA2FpsUndraw(pixels, s_pPrimary->m_nPitch);
    RA2FpsPicture();
    s_nDirty = 0;
    s_bAllDirty = false;
    s_bPictureMade = false;
}

extern "C" const unsigned short *RA2DDrawPrimary(unsigned int *width, unsigned int *height, unsigned int *pitch)
{
    if (s_pPrimary == NULL)
        return NULL;
    *width = s_pPrimary->m_nWidth;
    *height = s_pPrimary->m_nHeight;
    *pitch = s_pPrimary->m_nPitch;
    return (const unsigned short *)s_pPrimary->m_pPixels;
}
