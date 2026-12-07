/* RA2 PPC: graphics micro-benchmarks for the Phase 8 hardware-acceleration
 * spike (docs/findings.md "Hardware acceleration on the PowerBook (Phase
 * 8 spike)"). options.cfg gfx_bench=1 runs them once, right after the
 * shell switched the display to the game's size (sdl.c SetMode), and logs
 * the results ("gfxbench:" lines in RA2PPC-Debug.log); the screen shows
 * garbage meanwhile and the game redraws it afterwards. Nothing here is
 * game behaviour.
 *
 * Measured: RAM copies and compares at the game's size, CopyBits RAM to
 * screen, CPU writes and reads across the bus, QuickDraw blits inside
 * video memory (screen to screen, an offscreen GWorld in video memory to
 * the screen), and QuickDraw 3D RAVE: the engines, textured quads (opaque
 * and blended), texture uploads, QADrawBitMap and draw buffer access. */

#ifdef macintosh

#include <Quickdraw.h>
#include <QDOffscreen.h>
#include <Timer.h>
#include <Memory.h>
#include <RAVE.h>
#include <QD3DAcceleration.h>
#include <stdlib.h>
#include <string.h>

#include "ra2_platform.h"
#include "ra2_copy.h"

extern __typeof(QADeviceGetFirstEngine) QADeviceGetFirstEngine __attribute__((weak));

static double Now(void)
{
    UnsignedWide t;
    Microseconds(&t);
    return (double)t.hi * 4294967296.0 + (double)t.lo;
}

static void BenchRect(Rect *r, short left, short top, short right, short bottom)
{
    r->left = left, r->top = top, r->right = right, r->bottom = bottom;
}

static void Pix(PixMap *map, void *base, long rowBytes, int w, int h, CTabHandle table)
{
    memset(map, 0, sizeof(*map));
    map->baseAddr = (Ptr)base;
    map->rowBytes = (short)(rowBytes | 0x8000);
    map->bounds.right = (short)w;
    map->bounds.bottom = (short)h;
    map->hRes = map->vRes = 72L << 16;
    map->pixelType = RGBDirect;
    map->pixelSize = 16;
    map->cmpCount = 3;
    map->cmpSize = 5;
    map->pmTable = table;
}

static void RowFPU(unsigned char *to, const unsigned char *from, long bytes)
{
    for (; bytes >= 32; to += 32, from += 32, bytes -= 32) {
        double a = ((const double *)from)[0], b = ((const double *)from)[1];
        double c = ((const double *)from)[2], d = ((const double *)from)[3];
        ((double *)to)[0] = a;
        ((double *)to)[1] = b;
        ((double *)to)[2] = c;
        ((double *)to)[3] = d;
    }
    for (; bytes >= 8; to += 8, from += 8, bytes -= 8)
        *(double *)to = *(const double *)from;
}

#define MBS(bytes, us) ((us) > 0 ? (double)(bytes) / (us) : 0.0)

static void LogTime(const char *what, double us, int reps, long bytes)
{
    RA2Log("gfxbench: %-34s %8.2f ms  %6.1f MB/s", what, us / reps / 1000.0, MBS((double)bytes * reps, us));
}

static void BenchRave(GDHandle device, int w, int h, unsigned short *ram)
{
    TQADevice dev;
    TQAEngine *engine, *hw = NULL;
    TQADrawContext *ctx = NULL;
    TQATexture *tex = NULL, *alpha = NULL;
    TQABitmap *bitmap = NULL;
    TQAImage image;
    double t;
    int i, rep;

    if (QADeviceGetFirstEngine == NULL) {
        RA2Log("gfxbench: RAVE not installed");
        return;
    }
    dev.deviceType = kQADeviceGDevice;
    dev.device.gDevice = device;
    for (engine = QADeviceGetFirstEngine(&dev); engine != NULL; engine = QADeviceGetNextEngine(&dev, engine)) {
        long vendor = -1, id = -1, length = 0, texmem = 0, version = 0;
        unsigned long optional = 0, fast = 0, optional2 = 0;
        char name[256] = "";
        QAEngineGestalt(engine, kQAGestalt_VendorID, &vendor);
        QAEngineGestalt(engine, kQAGestalt_EngineID, &id);
        QAEngineGestalt(engine, kQAGestalt_OptionalFeatures, &optional);
        QAEngineGestalt(engine, kQAGestalt_OptionalFeatures2, &optional2);
        QAEngineGestalt(engine, kQAGestalt_FastFeatures, &fast);
        QAEngineGestalt(engine, kQAGestalt_TextureMemory, &texmem);
        QAEngineGestalt(engine, kQAGestalt_Revision, &version);
        if (QAEngineGestalt(engine, kQAGestalt_ASCIINameLength, &length) == kQANoErr && length > 0 &&
            length < (long)sizeof(name))
            QAEngineGestalt(engine, kQAGestalt_ASCIIName, name);
        RA2Log("gfxbench: RAVE engine \"%s\" vendor %ld id %ld rev %ld optional 0x%08lX/0x%08lX fast 0x%08lX "
               "texture memory %ld KB (CL8 %s/%s, bitmaps %s)",
               name, vendor, id, version, optional, optional2, fast, texmem / 1024,
               (optional & kQAOptional_CL8) ? "yes" : "no", (fast & kQAFast_CL8) ? "fast" : "slow",
               (optional & kQAOptional_AccessBitmap) ? "access" : "no access");
        if (hw == NULL && !(vendor == kQAVendor_Apple && id == kQAEngine_AppleSW) && (fast & kQAFast_Texture))
            hw = engine;
    }
    if (hw == NULL) {
        RA2Log("gfxbench: no hardware RAVE engine");
        return;
    }
    {
        TQARect rect = {0, w, 0, h};
        if (QADrawContextNew(&dev, &rect, NULL, hw, kQAContext_NoZBuffer | kQAContext_DoubleBuffer | kQAContext_NoDither,
                             &ctx) != kQANoErr || ctx == NULL) {
            RA2Log("gfxbench: QADrawContextNew failed");
            return;
        }
    }
    QASetInt(ctx, kQATag_ZFunction, kQAZFunction_None);
    QASetInt(ctx, kQATag_PerspectiveZ, kQAPerspectiveZ_Off);
    QASetInt(ctx, kQATag_TextureFilter, kQATextureFilter_Fast);
    QASetInt(ctx, kQATag_TextureOp, kQATextureOp_None);
    QASetInt(ctx, kQATag_DontSwap, 1);

    /* Texture uploads: 256x256 RGB16 (a terrain page), 64x64 ARGB16 (a
       sprite frame). */
    for (i = 0; i < 256 * 256; ++i)
        ram[i] = (unsigned short)(i * 7);
    image.width = 256;
    image.height = 256;
    image.rowBytes = 512;
    image.pixmap = ram;
    t = Now();
    for (rep = 0; rep < 10; ++rep) {
        TQATexture *t2 = NULL;
        if (QATextureNew(hw, kQATexture_NoCompression, kQAPixel_RGB16, &image, &t2) != kQANoErr ||
            QATextureDetach(hw, t2) != kQANoErr) {
            RA2Log("gfxbench: QATextureNew 256 failed");
            break;
        }
        if (rep < 9)
            QATextureDelete(hw, t2);
        else
            tex = t2;
    }
    LogTime("RAVE texture new+detach 256x256x16", Now() - t, 10, 256 * 256 * 2);
    for (i = 0; i < 64 * 64; ++i)
        ram[i] = (unsigned short)((i & 1) ? 0x8000 | (i * 13) : 0);
    image.width = 64;
    image.height = 64;
    image.rowBytes = 128;
    t = Now();
    for (rep = 0; rep < 50; ++rep) {
        TQATexture *t2 = NULL;
        if (QATextureNew(hw, kQATexture_NoCompression, kQAPixel_ARGB16, &image, &t2) != kQANoErr ||
            QATextureDetach(hw, t2) != kQANoErr) {
            RA2Log("gfxbench: QATextureNew 64 failed");
            break;
        }
        if (rep < 49)
            QATextureDelete(hw, t2);
        else
            alpha = t2;
    }
    LogTime("RAVE texture new+detach 64x64 ARGB16", Now() - t, 50, 64 * 64 * 2);
    if (QABitmapNew(hw, kQABitmap_NoCompression, kQAPixel_ARGB16, &image, &bitmap) == kQANoErr &&
        QABitmapDetach(hw, bitmap) == kQANoErr)
        RA2Log("gfxbench: RAVE bitmap 64x64 ok");
    else
        bitmap = NULL;

    /* Full-screen opaque textured quads: 64x64 cells (the size of a few
       terrain tiles), one triangle pair each. */
    if (tex != NULL) {
        int cells = 0;
        QASetPtr(ctx, kQATag_Texture, tex);
        t = Now();
        for (rep = 0; rep < 20; ++rep) {
            int x, y;
            QARenderStart(ctx, NULL, NULL);
            cells = 0;
            for (y = 0; y < h; y += 64)
                for (x = 0; x < w; x += 64) {
                    TQAVTexture v[4];
                    float x1 = (float)(x + 64 > w ? w : x + 64), y1 = (float)(y + 64 > h ? h : y + 64);
                    memset(v, 0, sizeof(v));
                    v[0].x = (float)x, v[0].y = (float)y;
                    v[1].x = x1, v[1].y = (float)y, v[1].uOverW = 0.25f;
                    v[2].x = x1, v[2].y = y1, v[2].uOverW = 0.25f, v[2].vOverW = 0.25f;
                    v[3].x = (float)x, v[3].y = y1, v[3].vOverW = 0.25f;
                    for (i = 0; i < 4; ++i)
                        v[i].invW = 1.0f, v[i].a = v[i].r = v[i].g = v[i].b = 1.0f;
                    QADrawTriTexture(ctx, &v[0], &v[1], &v[2], 0);
                    QADrawTriTexture(ctx, &v[0], &v[2], &v[3], 0);
                    ++cells;
                }
            QASync(ctx);
            QARenderEnd(ctx, NULL);
        }
        LogTime("RAVE full screen opaque quads", Now() - t, 20, (long)w * h * 2);
        RA2Log("gfxbench:   (%d quads of 64x64 per picture)", cells);
    }
    /* Blended 64x64 sprites, 300 per picture (a busy battle's objects). */
    if (alpha != NULL) {
        QASetPtr(ctx, kQATag_Texture, alpha);
        QASetInt(ctx, kQATag_Blend, kQABlend_Interpolate);
        QASetInt(ctx, kQATag_TextureOp, kQATextureOp_None);
        t = Now();
        for (rep = 0; rep < 20; ++rep) {
            QARenderStart(ctx, NULL, NULL);
            for (i = 0; i < 300; ++i) {
                TQAVTexture v[4];
                float x = (float)((i * 97) % (w - 64)), y = (float)((i * 61) % (h - 64));
                int k;
                memset(v, 0, sizeof(v));
                v[0].x = x, v[0].y = y;
                v[1].x = x + 64, v[1].y = y, v[1].uOverW = 1.0f;
                v[2].x = x + 64, v[2].y = y + 64, v[2].uOverW = 1.0f, v[2].vOverW = 1.0f;
                v[3].x = x, v[3].y = y + 64, v[3].vOverW = 1.0f;
                for (k = 0; k < 4; ++k)
                    v[k].invW = 1.0f, v[k].a = v[k].r = v[k].g = v[k].b = 1.0f;
                QADrawTriTexture(ctx, &v[0], &v[1], &v[2], 0);
                QADrawTriTexture(ctx, &v[0], &v[2], &v[3], 0);
            }
            QASync(ctx);
            QARenderEnd(ctx, NULL);
        }
        LogTime("RAVE 300 blended 64x64 quads", Now() - t, 20, 300L * 64 * 64 * 2);
    }
    if (bitmap != NULL) {
        t = Now();
        for (rep = 0; rep < 20; ++rep) {
            QARenderStart(ctx, NULL, NULL);
            for (i = 0; i < 300; ++i) {
                TQAVGouraud v;
                memset(&v, 0, sizeof(v));
                v.x = (float)((i * 97) % (w - 64));
                v.y = (float)((i * 61) % (h - 64));
                QADrawBitmap(ctx, &v, bitmap);
            }
            QASync(ctx);
            QARenderEnd(ctx, NULL);
        }
        LogTime("RAVE 300 bitmaps 64x64", Now() - t, 20, 300L * 64 * 64 * 2);
    }
    /* Swap cost (back buffer to the screen) and draw buffer access. */
    QASetInt(ctx, kQATag_DontSwap, 0);
    t = Now();
    for (rep = 0; rep < 20; ++rep) {
        QARenderStart(ctx, NULL, NULL);
        QARenderEnd(ctx, NULL);
    }
    LogTime("RAVE empty frame with swap", Now() - t, 20, (long)w * h * 2);
    {
        TQAPixelBuffer buffer;
        QASetInt(ctx, kQATag_DontSwap, 1);
        QARenderStart(ctx, NULL, NULL);
        if (QAAccessDrawBuffer(ctx, &buffer) == kQANoErr) {
            int y;
            t = Now();
            for (y = 0; y < h && y < buffer.height; ++y)
                RowFPU((unsigned char *)buffer.baseAddr + y * buffer.rowBytes, (unsigned char *)ram + y * w * 2,
                       (long)w * 2);
            LogTime("RAVE draw buffer CPU write (FPU)", Now() - t, 1, (long)w * h * 2);
            t = Now();
            for (y = 0; y < h && y < buffer.height; ++y)
                RowFPU((unsigned char *)ram + y * w * 2, (const unsigned char *)buffer.baseAddr + y * buffer.rowBytes,
                       (long)w * 2);
            LogTime("RAVE draw buffer CPU read (FPU)", Now() - t, 1, (long)w * h * 2);
            QAAccessDrawBufferEnd(ctx, NULL);
        } else {
            RA2Log("gfxbench: QAAccessDrawBuffer failed");
        }
        QARenderEnd(ctx, NULL);
    }
    if (bitmap != NULL)
        QABitmapDelete(hw, bitmap);
    if (alpha != NULL)
        QATextureDelete(hw, alpha);
    if (tex != NULL)
        QATextureDelete(hw, tex);
    QADrawContextDelete(ctx);
}

void RA2GfxBench(int w, int h)
{
    GDHandle device = GetMainDevice();
    PixMapHandle screen = (**device).gdPMap;
    unsigned char *base = (unsigned char *)(**screen).baseAddr;
    long screenRow = (**screen).rowBytes & 0x3FFF;
    long frame = (long)w * h * 2;
    unsigned short *a = (unsigned short *)NewPtr(frame + 64), *b = (unsigned short *)NewPtr(frame + 64);
    CGrafPtr port, savedPort;
    GDHandle savedDevice;
    PixMap src;
    Rect all;
    double t;
    int rep, y;

    if (a == NULL || b == NULL || (**screen).pixelSize != 16) {
        RA2Log("gfxbench: no memory or screen not 16 bits");
        return;
    }
    RA2Log("gfxbench: %dx%d, screen base %p row bytes %ld", w, h, base, screenRow);
    for (y = 0; y < w * h; ++y)
        a[y] = (unsigned short)(y * 3), b[y] = a[y];
    BenchRect(&all, 0, 0, (short)w, (short)h);
    GetGWorld(&savedPort, &savedDevice);
    port = (CGrafPtr)NewPtrClear(sizeof(CGrafPort));
    OpenCPort(port);
    SetGWorld(savedPort, savedDevice);

    /* RAM -> RAM */
    t = Now();
    for (rep = 0; rep < 20; ++rep)
        RA2CopyPixels(b, a, (size_t)frame);
    LogTime("RAM copy (RA2CopyPixels)", Now() - t, 20, frame);
    t = Now();
    for (rep = 0; rep < 20; ++rep)
        memcpy(b, a, (size_t)frame);
    LogTime("RAM copy (memcpy)", Now() - t, 20, frame);
    {
        unsigned long sum = 0;
        t = Now();
        for (rep = 0; rep < 20; ++rep) {
            const unsigned long *p = (const unsigned long *)a, *q = (const unsigned long *)b;
            long n = frame / 4, i;
            for (i = 0; i < n && p[i] == q[i]; ++i)
                ;
            sum += (unsigned long)i;
        }
        LogTime("RAM compare two equal frames", Now() - t, 20, frame);
        RA2Log("gfxbench:   (compared %lu words)", sum);
    }

    /* RAM -> screen */
    Pix(&src, a, (long)w * 2, w, h, (**screen).pmTable);
    t = Now();
    for (rep = 0; rep < 20; ++rep)
        CopyBits((BitMap *)&src, (BitMap *)&port->portPixMap[0][0], &all, &all, srcCopy, NULL);
    LogTime("CopyBits RAM -> screen", Now() - t, 20, frame);
    t = Now();
    for (rep = 0; rep < 20; ++rep)
        for (y = 0; y < h; ++y)
            RowFPU(base + y * screenRow, (unsigned char *)a + y * w * 2, (long)w * 2);
    LogTime("CPU write RAM -> screen (FPU)", Now() - t, 20, frame);
    t = Now();
    for (rep = 0; rep < 3; ++rep)
        for (y = 0; y < h; ++y)
            RowFPU((unsigned char *)b + y * w * 2, base + y * screenRow, (long)w * 2);
    LogTime("CPU read screen -> RAM (FPU)", Now() - t, 3, frame);
    t = Now();
    for (rep = 0; rep < 3; ++rep)
        for (y = 0; y < h; ++y)
            memcpy((unsigned char *)b + y * w * 2, base + y * screenRow, (size_t)w * 2);
    LogTime("CPU read screen -> RAM (memcpy)", Now() - t, 3, frame);
    t = Now();
    for (rep = 0; rep < 3; ++rep)
        for (y = 0; y < h; ++y)
            CopyBits((BitMap *)&port->portPixMap[0][0], (BitMap *)&src, &all, &all, srcCopy, NULL);
    LogTime("CopyBits screen -> RAM (1 frame)", (Now() - t) / h, 3, frame);

    /* Inside video memory: the screen onto itself (a scroll by 8 rows and
       8 columns), an offscreen GWorld in video memory to the screen. */
    {
        Rect from, to;
        BenchRect(&from, 0, 8, (short)(w - 8), (short)h);
        BenchRect(&to, 8, 0, (short)w, (short)(h - 8));
        t = Now();
        for (rep = 0; rep < 20; ++rep)
            CopyBits((BitMap *)&port->portPixMap[0][0], (BitMap *)&port->portPixMap[0][0], &from, &to, srcCopy, NULL);
        LogTime("CopyBits screen -> screen (scroll)", Now() - t, 20, frame);
    }
    {
        GWorldPtr world = NULL;
        QDErr err = NewGWorld(&world, 16, &all, NULL, NULL, useDistantHdwrMem);
        if (err == noErr && world != NULL) {
            PixMapHandle map = GetGWorldPixMap(world);
            unsigned char *wb;
            long wrow;
            LockPixels(map);
            wb = (unsigned char *)GetPixBaseAddr(map);
            wrow = (**map).rowBytes & 0x3FFF;
            RA2Log("gfxbench: GWorld useDistantHdwrMem at %p row bytes %ld (%s video memory)", wb, wrow,
                   (wb >= base && wb < base + 8L * 1024 * 1024) ? "in" : "NOT in");
            t = Now();
            for (rep = 0; rep < 20; ++rep)
                CopyBits((BitMap *)&src, (BitMap *)*map, &all, &all, srcCopy, NULL);
            LogTime("CopyBits RAM -> GWorld", Now() - t, 20, frame);
            t = Now();
            for (rep = 0; rep < 20; ++rep)
                CopyBits((BitMap *)*map, (BitMap *)&port->portPixMap[0][0], &all, &all, srcCopy, NULL);
            LogTime("CopyBits GWorld -> screen", Now() - t, 20, frame);
            {
                Rect part;
                BenchRect(&part, 0, 0, 64, 64);
                t = Now();
                for (rep = 0; rep < 500; ++rep)
                    CopyBits((BitMap *)*map, (BitMap *)&port->portPixMap[0][0], &part, &part, srcCopy, NULL);
                LogTime("CopyBits GWorld -> screen 64x64", Now() - t, 500, 64 * 64 * 2);
                t = Now();
                for (rep = 0; rep < 500; ++rep)
                    CopyBits((BitMap *)&src, (BitMap *)&port->portPixMap[0][0], &part, &part, srcCopy, NULL);
                LogTime("CopyBits RAM -> screen 64x64", Now() - t, 500, 64 * 64 * 2);
            }
            UnlockPixels(map);
            DisposeGWorld(world);
        } else {
            RA2Log("gfxbench: NewGWorld useDistantHdwrMem failed (%d)", (int)err);
        }
    }
    BenchRave(device, w, h, b);
    CloseCPort(port);
    DisposePtr((Ptr)port);
    DisposePtr((Ptr)a);
    DisposePtr((Ptr)b);
    RA2Log("gfxbench: done");
}

#else

void RA2GfxBench(int w, int h)
{
    (void)w;
    (void)h;
}

#endif
