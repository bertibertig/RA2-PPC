/* RA2 PPC, GNU General Public License version 3 (LICENSE).
 *
 * ra2crc OUTFILE [FRAMES [DETAIL_FRAME]]: attaches to the running game.exe
 * (Alarmstufe Rot 2 1.006) as a debugger, sets a breakpoint at 0x00540676
 * (Game::MainLoop, just before Frame++ at 0x00540684: after LogicClass::AI
 * and Queue_AI of the frame) and writes one line per logic frame with the
 * port's sync hash (retro68/RA2/Queue.cpp Sync_Hash: ComputeFrameCRC
 * 0x00629FA0's sum without its two Random() draws and without the
 * short-lived kinds, anims, bullets, particles, particle systems, voxel
 * anims and waves) and the state of the scenario generator (Scen
 * 0x00A3D290 +0x218: Next1, Next2, Table[Next1]):
 *
 *   CRC frame N hash H rnd NEXT1 NEXT2 ENTRY objs N counts I U B L G
 *
 * the same line the port logs with RA2_CRC_LOG=1 (tools/compare_crc.py
 * compares both). The first line is "# seed S frame F" (0x00A40D3C, the
 * seed Init_Random took). With DETAIL_FRAME the objects of that frame
 * follow its line ("obj SECTION RTTI X Y Z FACING [TURRET]").
 * Detaches after FRAMES frames (default 600). Start it before the game
 * starts (at the menu): it waits for the first hit.
 * Build: i686-w64-mingw32-gcc -O2 ra2crc.c -o ra2crc.exe
 * Layouts: docs/findings.md "Logic loop, events and CRC (m5.1)". */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BREAK_AT 0x00540676
#define FRAME 0x00A40D2C
#define SEED 0x00A40D3C
#define SCEN_PTR 0x00A3D290
#define INFANTRY 0x00A35E4C /* DynamicVectorClass: +0 items, +0xC count */
#define UNITS 0x0086619C
#define BUILDINGS 0x00A40AFC
#define LAYERS 0x0085257C /* 5 vectors of 0x18 bytes: items, count +0xC */
#define LOGIC 0x00832474
#define PLAYER_PTR 0x00A35DB4 /* m5.4 */

static HANDLE proc;
static FILE *out;

static DWORD rd(DWORD address)
{
    DWORD value = 0;
    SIZE_T got;
    ReadProcessMemory(proc, (void *)address, &value, 4, &got);
    return value;
}

static short rds(DWORD address)
{
    short value = 0;
    SIZE_T got;
    ReadProcessMemory(proc, (void *)address, &value, 2, &got);
    return value;
}

/* What_Am_I: the vtable +0x2C function, "mov eax, imm32; ret" (B8 xx xx
 * xx xx C3) in every class the hash meets; cached per vtable. */
static int what_am_i(DWORD object)
{
    static DWORD keys[256];
    static int values[256];
    DWORD vtable = rd(object), fn;
    unsigned char code[6];
    SIZE_T got;
    int slot = (int)((vtable >> 2) & 255), i;
    for (i = 0; i < 256; i++, slot = (slot + 1) & 255) {
        if (keys[slot] == vtable)
            return values[slot];
        if (keys[slot] == 0)
            break;
    }
    fn = rd(vtable + 0x2C);
    memset(code, 0, sizeof code);
    ReadProcessMemory(proc, (void *)fn, code, 6, &got);
    if (code[0] == 0xB8 && code[5] == 0xC3)
        values[slot] = (int)(code[1] | code[2] << 8 | code[3] << 16 | (DWORD)code[4] << 24);
    else
        values[slot] = -1;
    keys[slot] = vtable;
    return values[slot];
}

/* FacingClass::Current 0x004B8BE0 (retro68/RA2/Facing.h) at `facing`. */
static unsigned facing8(DWORD facing, int frame)
{
    short desired = rds(facing), start = rds(facing + 4), rot = rds(facing + 0x14);
    int tstart = (int)rd(facing + 8), tleft = (int)rd(facing + 0x10), left;
    short current = desired;
    if (rot >= 1) {
        left = tleft;
        if (tstart != -1) {
            int passed = frame - tstart;
            left = passed < tleft ? tleft - passed : 0;
        }
        if (left != 0) {
            short diff = (short)(desired - start);
            int magnitude = diff < 0 ? -(int)diff : (int)diff;
            short steps = (short)(magnitude / (int)rot);
            if (steps >= 1)
                current = (short)(desired - (short)(diff / steps) * (short)left);
        }
    }
    return ((((unsigned)(unsigned short)current >> 7) + 1) >> 1) & 0xFF;
}

static unsigned add_crc(unsigned crc, unsigned value)
{
    return ((crc << 1) | (crc >> 31)) + value;
}

static unsigned coord_term(DWORD object)
{
    int x = (int)rd(object + 0x88), y = (int)rd(object + 0x8C);
    return (unsigned)(x / 10) + ((unsigned)(y / 10) << 16);
}

static int volatile_kind(int rtti)
{
    return rtti == 4 || rtti == 8 || rtti == 22 || rtti == 24 || rtti == 41 || rtti == 43;
}

static void detail(const char *section, DWORD object, int rtti, int frame, int turret)
{
    fprintf(out, "obj %s %d %ld %ld %ld %u", section, rtti, (long)(int)rd(object + 0x88),
            (long)(int)rd(object + 0x8C), (long)(int)rd(object + 0x90), facing8(object + 0x2E0, frame));
    if (turret)
        fprintf(out, " %u", facing8(object + 0x2F8, frame));
    fprintf(out, "\n");
}

static void frame_line(int detail_frame)
{
    int frame = (int)rd(FRAME), counts[5] = {0, 0, 0, 0, 0}, i, n, layer;
    int show = frame == detail_frame;
    unsigned crc = 0;
    DWORD items, object, scen;
    items = rd(INFANTRY);
    n = (int)rd(INFANTRY + 0xC);
    for (i = 0; i < n; i++) {
        object = rd(items + i * 4);
        crc = add_crc(crc, coord_term(object) + facing8(object + 0x2E0, frame));
        counts[0]++;
    }
    items = rd(UNITS);
    n = (int)rd(UNITS + 0xC);
    for (i = 0; i < n; i++) {
        object = rd(items + i * 4);
        crc = add_crc(crc, coord_term(object) + facing8(object + 0x2E0, frame) + facing8(object + 0x2F8, frame));
        counts[1]++;
    }
    items = rd(BUILDINGS);
    n = (int)rd(BUILDINGS + 0xC);
    for (i = 0; i < n; i++) {
        object = rd(items + i * 4);
        crc = add_crc(crc, coord_term(object) + facing8(object + 0x2E0, frame));
        counts[2]++;
    }
    for (layer = 0; layer < 5; layer++) {
        DWORD vector = LAYERS + layer * 0x18;
        items = rd(vector);
        n = (int)rd(vector + 0xC);
        for (i = 0; i < n; i++) {
            int rtti;
            object = rd(items + i * 4);
            rtti = what_am_i(object);
            if (volatile_kind(rtti))
                continue;
            crc = add_crc(crc, (unsigned)((int)rd(object + 0x88) / 10) + (unsigned)rtti
                                   + ((unsigned)((int)rd(object + 0x8C) / 10) << 16));
            counts[3]++;
        }
    }
    items = rd(LOGIC);
    n = (int)rd(LOGIC + 0xC);
    for (i = 0; i < n; i++) {
        int rtti;
        object = rd(items + i * 4);
        rtti = what_am_i(object);
        if (volatile_kind(rtti))
            continue;
        crc = add_crc(crc, (unsigned)((int)rd(object + 0x88) / 10) + (unsigned)rtti
                               + ((unsigned)((int)rd(object + 0x8C) / 10) << 16));
        counts[4]++;
    }
    scen = rd(SCEN_PTR);
    {
        int next1 = (int)rd(scen + 0x21C), next2 = (int)rd(scen + 0x220);
        DWORD entry = next1 >= 0 && next1 < 250 ? rd(scen + 0x224 + next1 * 4) : 0;
        fprintf(out, "CRC frame %d hash %08X rnd %d %d %08lX objs %d counts %d %d %d %d %d\n", frame, crc,
                next1, next2, entry, counts[0] + counts[1] + counts[2] + counts[3] + counts[4], counts[0],
                counts[1], counts[2], counts[3], counts[4]);
    }
    /* m5.4: the player's money (HouseClass +0x24C) and the stage
     * (FactoryClass +0x24, -1 without one) of its building (+0x52E8),
     * infantry (+0x52DC) and unit (+0x52E0) factories. */
    {
        DWORD player = rd(PLAYER_PTR);
        if (player != 0) {
            DWORD bf = rd(player + 0x52E8), inf = rd(player + 0x52DC), unit = rd(player + 0x52E0);
            fprintf(out, "PROD frame %d money %d build %d inf %d unit %d\n", frame,
                    (int)rd(player + 0x24C), bf ? (int)rd(bf + 0x24) : -1,
                    inf ? (int)rd(inf + 0x24) : -1, unit ? (int)rd(unit + 0x24) : -1);
            /* m5.8: the player's harvesters (UnitClass +0x5AC type with
             * Harvester +0xBA6, +0x1B4 house, +0x98 mission, +0xA8 status,
             * the four storage floats at +0x294; coordinates +0x88/+0x8C
             * in leptons). */
            items = rd(UNITS);
            n = (int)rd(UNITS + 0xC);
            for (i = 0; i < n; i++) {
                DWORD u = rd(items + i * 4), t = rd(u + 0x5AC);
                float load = 0;
                int k;
                if (t == 0 || rd(u + 0x1B4) != player || (rd(t + 0xBA4) >> 16 & 0xFF) == 0)
                    continue;
                for (k = 0; k < 4; k++) {
                    DWORD bits = rd(u + 0x294 + k * 4);
                    float f;
                    memcpy(&f, &bits, 4);
                    load += f;
                }
                fprintf(out, "HARV frame %d at %d,%d mission %d status %d load %.2f\n", frame,
                        (int)rd(u + 0x88) / 256, (int)rd(u + 0x8C) / 256, (int)rd(u + 0x98),
                        (int)rd(u + 0xA8), load);
            }
        }
    }
    if (show) {
        items = rd(INFANTRY);
        n = (int)rd(INFANTRY + 0xC);
        for (i = 0; i < n; i++)
            detail("inf", rd(items + i * 4), 15, frame, 0);
        items = rd(UNITS);
        n = (int)rd(UNITS + 0xC);
        for (i = 0; i < n; i++)
            detail("unit", rd(items + i * 4), 1, frame, 1);
        items = rd(BUILDINGS);
        n = (int)rd(BUILDINGS + 0xC);
        for (i = 0; i < n; i++)
            detail("bld", rd(items + i * 4), 6, frame, 0);
        items = rd(LOGIC);
        n = (int)rd(LOGIC + 0xC);
        for (i = 0; i < n; i++) {
            object = rd(items + i * 4);
            detail("logic", object, what_am_i(object), frame, 0);
        }
        for (layer = 0; layer < 5; layer++) {
            DWORD vector = LAYERS + layer * 0x18;
            items = rd(vector);
            n = (int)rd(vector + 0xC);
            for (i = 0; i < n; i++) {
                object = rd(items + i * 4);
                fprintf(out, "obj layer%d %d %ld %ld %ld\n", layer, what_am_i(object), (long)(int)rd(object + 0x88),
                        (long)(int)rd(object + 0x8C), (long)(int)rd(object + 0x90));
            }
        }
    }
    fflush(out);
}

int main(int argc, char **argv)
{
    DWORD pid = 0, address = BREAK_AT;
    int limit = argc > 2 ? atoi(argv[2]) : 600, detail_frame = argc > 3 ? atoi(argv[3]) : -1;
    int hits = 0, rearm = 0;
    unsigned char int3 = 0xCC, saved = 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 pe;
    SIZE_T got;
    DEBUG_EVENT ev;

    pe.dwSize = sizeof pe;
    for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe))
        if (_stricmp(pe.szExeFile, "game.exe") == 0)
            pid = pe.th32ProcessID;
    CloseHandle(snap);
    if (argc < 2 || pid == 0 || !DebugActiveProcess(pid)) {
        fprintf(stderr, "cannot attach (pid %lu, error %lu)\n", pid, GetLastError());
        return 1;
    }
    DebugSetProcessKillOnExit(FALSE);
    out = fopen(argv[1], "w");
    while (hits < limit && WaitForDebugEvent(&ev, 900000)) {
        DWORD status = DBG_CONTINUE;
        if (ev.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) {
            proc = ev.u.CreateProcessInfo.hProcess;
            ReadProcessMemory(proc, (void *)address, &saved, 1, &got);
            WriteProcessMemory(proc, (void *)address, &int3, 1, &got);
            FlushInstructionCache(proc, (void *)address, 1);
            fprintf(out, "# attached, frame %ld\n", (long)(int)rd(FRAME));
            fflush(out);
        } else if (ev.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) {
            break;
        } else if (ev.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            DWORD code = ev.u.Exception.ExceptionRecord.ExceptionCode;
            DWORD at = (DWORD)ev.u.Exception.ExceptionRecord.ExceptionAddress;
            HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, ev.dwThreadId);
            CONTEXT c;
            c.ContextFlags = CONTEXT_FULL;
            if (code == EXCEPTION_BREAKPOINT && at == address) {
                GetThreadContext(thread, &c);
                if (hits == 0) {
                    char name[0x104];
                    memset(name, 0, sizeof name);
                    ReadProcessMemory(proc, (void *)(rd(SCEN_PTR) + 0x83C), name, sizeof name - 1, &got);
                    fprintf(out, "# seed 0x%08lX frame %ld scenario %s\n", rd(SEED), (long)(int)rd(FRAME), name);
                }
                ++hits;
                frame_line(detail_frame);
                /* step over the original byte, then set the breakpoint again */
                WriteProcessMemory(proc, (void *)address, &saved, 1, &got);
                FlushInstructionCache(proc, (void *)address, 1);
                c.Eip = address;
                c.EFlags |= 0x100;
                SetThreadContext(thread, &c);
                rearm = 1;
            } else if (code == EXCEPTION_SINGLE_STEP && rearm) {
                WriteProcessMemory(proc, (void *)address, &int3, 1, &got);
                FlushInstructionCache(proc, (void *)address, 1);
                rearm = 0;
            } else if (code != EXCEPTION_BREAKPOINT)
                status = DBG_EXCEPTION_NOT_HANDLED;
            if (thread)
                CloseHandle(thread);
        }
        ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, status);
    }
    fprintf(out, "# detached after %d frames\n", hits);
    fclose(out);
    WriteProcessMemory(proc, (void *)address, &saved, 1, &got);
    FlushInstructionCache(proc, (void *)address, 1);
    DebugActiveProcessStop(pid);
    return 0;
}
