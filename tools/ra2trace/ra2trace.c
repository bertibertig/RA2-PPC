/*
 * ra2trace: per-frame trace of the units and infantry of a running game.exe
 * (Alarmstufe Rot 2 1.006) for the RA2 PPC reference (ra2ref). Runs inside
 * the reference's Wine prefix next to the game, reads its memory with
 * ReadProcessMemory (no debugger attach, the game keeps running) and writes
 * one CSV row per object and frame whenever the game's frame counter
 * changes. Addresses: docs/findings.md and tools/ra2trace/README.md.
 *
 * Build: i686-w64-mingw32-gcc -O2 -Wall -static -o ra2trace.exe ra2trace.c
 *        (no extra libraries; run it as README.md says)
 *
 * Copyright (C) 2026 the RA2 PPC authors. GPL-3 (LICENSE).
 */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* game.exe 1.006 */
#define ADDR_FRAME      0x00A40D2C  /* game frame counter */
#define ADDR_SEED       0x00A40D3C  /* Init_Random seed (GetTickCount) */
#define ADDR_UNITS      0x00866198  /* DynamicVectorClass<UnitClass*> (vtbl) */
#define ADDR_INFANTRY   0x00A35E48  /* DynamicVectorClass<InfantryClass*> */
#define ADDR_AIRCRAFT   0x00A40398  /* DynamicVectorClass<AircraftClass*> (m5.7; ctor 0x00413A40) */
/* DynamicVectorClass: +0 vtbl, +4 Items, +8 Capacity, +0xC flags, +0x10 Count */
#define VEC_ITEMS   0x04
#define VEC_COUNT   0x10

/* ObjectClass / TechnoClass / FootClass members */
#define O_COORD     0x88    /* CoordStruct X,Y,Z (leptons, 256 per cell) */
#define O_MISSION   0x98
#define O_HOUSE     0x1B4
/* FacingClass (0x18 bytes, from the trace): +0 desired (short), +4 initial
 * (short), +8 rotation timer start frame, +0x10 its length in frames,
 * +0x14 ROT (short, type ROT * 256). The current facing is interpolated
 * from initial to desired while the timer runs. */
#define O_FACING    0x2E0   /* body */
#define O_TURRET    0x2F8   /* turret (infantry: unused) */
#define O_DEST      0x494   /* FootClass destination (AbstractClass*) */
#define O_PATH      0x4D0   /* FootClass PathDirections[] (int) */
#define O_TYPE_UNIT 0x5AC
#define O_TYPE_INF  0x5A8
#define O_TYPE_AIR  0x5AC   /* AircraftClass (IFlyControl at +0x5A8) */
#define OBJ_READ    0x5B0
#define T_ID        0x24    /* AbstractTypeClass ID (char[0x19]) */

#define MAX_OBJ     4096
#define MAX_TYPES   512

static HANDLE proc;

static int rd(DWORD addr, void *buf, DWORD len)
{
    SIZE_T got = 0;
    return ReadProcessMemory(proc, (LPCVOID)(ULONG_PTR)addr, buf, len, &got) && got == len;
}

static DWORD rd32(DWORD addr, int *ok)
{
    DWORD v = 0;
    if (!rd(addr, &v, 4) && ok) *ok = 0;
    return v;
}

#define U32(p, o) (*(DWORD *)((BYTE *)(p) + (o)))
#define I32(p, o) (*(int *)((BYTE *)(p) + (o)))
#define U16(p, o) (*(WORD *)((BYTE *)(p) + (o)))

static struct { DWORD ptr; char id[32]; } types[MAX_TYPES];
static int ntypes;

static const char *type_id(DWORD t)
{
    int i;
    for (i = 0; i < ntypes; i++)
        if (types[i].ptr == t) return types[i].id;
    if (ntypes == MAX_TYPES) return "?";
    types[ntypes].ptr = t;
    memset(types[ntypes].id, 0, sizeof types[ntypes].id);
    if (!t || !rd(t + T_ID, types[ntypes].id, 0x19)) strcpy(types[ntypes].id, "?");
    types[ntypes].id[0x19] = 0;
    for (i = 0; types[ntypes].id[i]; i++)
        if (types[ntypes].id[i] == ',' || types[ntypes].id[i] < ' ') types[ntypes].id[i] = '_';
    return types[ntypes++].id;
}

/* Last facing bytes per object, to print the 0x18-byte dump only on change. */
static struct { DWORD obj; BYTE face[0x18]; BYTE turret[0x18]; DWORD dest; } last[MAX_OBJ];
static int nlast;

static int last_slot(DWORD obj)
{
    int i;
    for (i = 0; i < nlast; i++)
        if (last[i].obj == obj) return i;
    if (nlast == MAX_OBJ) return -1;
    memset(&last[nlast], 0xFF, sizeof last[nlast]);
    last[nlast].obj = obj;
    return nlast++;
}

static void hex(char *out, const BYTE *p, int n)
{
    int i;
    for (i = 0; i < n; i++) sprintf(out + 2 * i, "%02x", p[i]);
    out[2 * n] = 0;
}

static DWORD find_game(const char *name)
{
    PROCESSENTRY32 pe;
    DWORD pid = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    pe.dwSize = sizeof pe;
    if (Process32First(snap, &pe)) {
        do {
            if (!lstrcmpiA(pe.szExeFile, name)) pid = pe.th32ProcessID;
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

static int match_type(const char *id, const char *list)
{
    /* list: comma-separated IDs, NULL = all */
    size_t n = strlen(id);
    const char *p = list;
    if (!list) return 1;
    while (*p) {
        const char *e = strchr(p, ',');
        size_t len = e ? (size_t)(e - p) : strlen(p);
        if (len == n && !strncmp(p, id, n)) return 1;
        if (!e) break;
        p = e + 1;
    }
    return 0;
}

static void usage(void)
{
    fprintf(stderr,
        "usage: ra2trace [--exe game.exe] [--objects N] [--frames N] [--seconds S]\n"
        "                [--types MTNK,E1] [--wait] [--stopfile PATH] [--layout] OUT.csv\n"
        "  OUT.csv        output (Windows path, e.g. Z:\\tmp\\trace.csv; '-' = stdout)\n"
        "  --objects N    only the first N units+infantry (vector order) per frame\n"
        "  --types LIST   only these type IDs\n"
        "  --frames N     stop after N traced frames; --seconds S after S seconds\n"
        "  --wait         wait for game.exe to appear (else exit 2 if absent)\n"
        "  --stopfile P   stop when file P exists\n"
        "  --layout       print the vector headers and the seed, then exit\n");
}

int main(int argc, char **argv)
{
    const char *exe = "game.exe", *outpath = NULL, *typelist = NULL, *stopfile = NULL;
    int maxobj = MAX_OBJ, waitgame = 0, layout = 0, i;
    long maxframes = -1, nframes = 0, skipped = 0;
    double maxsecs = -1;
    DWORD pid, lastframe = 0xFFFFFFFF, start;
    FILE *out;
    static BYTE obj[OBJ_READ];
    static DWORD ptrs[MAX_OBJ];

    for (i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--exe") && i + 1 < argc) exe = argv[++i];
        else if (!strcmp(argv[i], "--objects") && i + 1 < argc) maxobj = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) maxframes = atol(argv[++i]);
        else if (!strcmp(argv[i], "--seconds") && i + 1 < argc) maxsecs = atof(argv[++i]);
        else if (!strcmp(argv[i], "--types") && i + 1 < argc) typelist = argv[++i];
        else if (!strcmp(argv[i], "--stopfile") && i + 1 < argc) stopfile = argv[++i];
        else if (!strcmp(argv[i], "--wait")) waitgame = 1;
        else if (!strcmp(argv[i], "--layout")) layout = 1;
        else if (argv[i][0] == '-' && argv[i][1]) { usage(); return 1; }
        else outpath = argv[i];
    }
    if (!outpath && !layout) { usage(); return 1; }
    if (maxobj > MAX_OBJ) maxobj = MAX_OBJ;

    while (!(pid = find_game(exe))) {
        if (!waitgame) { fprintf(stderr, "ra2trace: %s not running\n", exe); return 2; }
        Sleep(200);
    }
    proc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!proc) { fprintf(stderr, "ra2trace: OpenProcess(%lu) failed: %lu\n", pid, GetLastError()); return 3; }

    {
        DWORD v[8];
        int ok = 1;
        DWORD seed = rd32(ADDR_SEED, &ok), frame = rd32(ADDR_FRAME, &ok);
        fprintf(stderr, "ra2trace: %s pid %lu, frame %lu, seed 0x%08lX%s\n",
                exe, pid, frame, seed, ok ? "" : " (read failed)");
        if (rd(ADDR_UNITS, v, sizeof v))
            fprintf(stderr, "ra2trace: units    @%08X: %08lX %08lX %08lX %08lX %08lX %08lX\n",
                    ADDR_UNITS, v[0], v[1], v[2], v[3], v[4], v[5]);
        if (rd(ADDR_INFANTRY, v, sizeof v))
            fprintf(stderr, "ra2trace: infantry @%08X: %08lX %08lX %08lX %08lX %08lX %08lX\n",
                    ADDR_INFANTRY, v[0], v[1], v[2], v[3], v[4], v[5]);
        if (rd(ADDR_AIRCRAFT, v, sizeof v))
            fprintf(stderr, "ra2trace: aircraft @%08X: %08lX %08lX %08lX %08lX %08lX %08lX\n",
                    ADDR_AIRCRAFT, v[0], v[1], v[2], v[3], v[4], v[5]);
        if (layout) return 0;
        out = strcmp(outpath, "-") ? fopen(outpath, "w") : stdout;
        if (!out) { fprintf(stderr, "ra2trace: cannot write %s\n", outpath); return 4; }
        fprintf(out, "# game %s pid %lu seed 0x%08lX start_frame %lu\n", exe, pid, seed, frame);
    }
    fprintf(out, "frame,ms,kind,idx,obj,type,id,house,x,y,z,cell_x,cell_y,"
                 "face_des,face_init,face_t0,face_tleft,tur_des,tur_init,tur_t0,tur_tleft,mission,dest,dest_vtbl,dest_w24,"
                 "path0,path1,path2,path3,facing_hex,turret_hex\n");

    start = GetTickCount();
    for (;;) {
        int ok = 1, k, n = 0;
        DWORD frame = rd32(ADDR_FRAME, &ok), now;
        if (!ok) { fprintf(stderr, "ra2trace: game gone\n"); break; }
        now = GetTickCount() - start;
        if (maxsecs >= 0 && now >= maxsecs * 1000) break;
        if (stopfile && GetFileAttributesA(stopfile) != INVALID_FILE_ATTRIBUTES) break;
        if (frame == lastframe) { Sleep(0); continue; }
        if (lastframe != 0xFFFFFFFF && frame != lastframe + 1) skipped += (long)(frame - lastframe - 1);
        lastframe = frame;

        for (k = 0; k < 3; k++) {
            static const DWORD vecs[3] = {ADDR_UNITS, ADDR_INFANTRY, ADDR_AIRCRAFT};
            static const DWORD toff[3] = {O_TYPE_UNIT, O_TYPE_INF, O_TYPE_AIR};
            DWORD vec = vecs[k];
            DWORD items = rd32(vec + VEC_ITEMS, &ok);
            int count = (int)rd32(vec + VEC_COUNT, &ok), j;
            if (!ok || count < 0 || count > MAX_OBJ) continue;
            if (!rd(items, ptrs, count * 4)) continue;
            for (j = 0; j < count && n < maxobj; j++) {
                char fh[0x31] = "", th[0x31] = "";
                DWORD o = ptrs[j], t, dest, dvt = 0, dw = 0;
                const char *id;
                int s;
                if (!rd(o, obj, OBJ_READ)) continue;
                t = U32(obj, toff[k]);
                id = type_id(t);
                if (!match_type(id, typelist)) continue;
                n++;
                dest = U32(obj, O_DEST);
                if (dest) { dvt = rd32(dest, NULL); dw = rd32(dest + 0x24, NULL); }
                s = last_slot(o);
                if (s >= 0) {
                    if (memcmp(last[s].face, obj + O_FACING, 0x18)) {
                        hex(fh, obj + O_FACING, 0x18);
                        memcpy(last[s].face, obj + O_FACING, 0x18);
                    }
                    if (memcmp(last[s].turret, obj + O_TURRET, 0x18)) {
                        hex(th, obj + O_TURRET, 0x18);
                        memcpy(last[s].turret, obj + O_TURRET, 0x18);
                    }
                }
                fprintf(out, "%lu,%lu,%c,%d,%08lX,%08lX,%s,%08lX,%d,%d,%d,%d,%d,"
                             "%u,%u,%d,%d,%u,%u,%d,%d,%d,%08lX,%08lX,%08lX,%d,%d,%d,%d,%s,%s\n",
                        frame, now, "UIA"[k], j, o, t, id, U32(obj, O_HOUSE),
                        I32(obj, O_COORD), I32(obj, O_COORD + 4), I32(obj, O_COORD + 8),
                        I32(obj, O_COORD) >> 8, I32(obj, O_COORD + 4) >> 8,
                        U16(obj, O_FACING), U16(obj, O_FACING + 4),
                        I32(obj, O_FACING + 8), I32(obj, O_FACING + 0x10),
                        U16(obj, O_TURRET), U16(obj, O_TURRET + 4),
                        I32(obj, O_TURRET + 8), I32(obj, O_TURRET + 0x10),
                        I32(obj, O_MISSION), dest, dvt, dw,
                        I32(obj, O_PATH), I32(obj, O_PATH + 4), I32(obj, O_PATH + 8),
                        I32(obj, O_PATH + 12), fh, th);
            }
        }
        fflush(out);
        nframes++;
        if (maxframes >= 0 && nframes >= maxframes) break;
    }
    fprintf(stderr, "ra2trace: %ld frames traced, %ld frames skipped (frame %lu)\n",
            nframes, skipped, lastframe);
    if (out != stdout) fclose(out);
    CloseHandle(proc);
    return 0;
}
