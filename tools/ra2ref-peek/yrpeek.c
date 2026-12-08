/* RA2 PPC, GNU General Public License version 3 (LICENSE).
 *
 * yrpeek OUTFILE [EVERY [SEED]]: watches a running gamemd.exe (Yuri's
 * Revenge 1.001) from outside, without breakpoints (OpenProcess +
 * ReadProcessMemory in the reference's prefix), and writes one block every
 * EVERY game frames (default 500):
 *
 *   FRAME F
 *   HOUSE i NAME side S human H defeated D money M units U inf I bld B
 *   TYPE i ID alive N limbo L
 *
 * (the counts of every unit, infantry and building type per house; limbo:
 * ObjectClass +0x81 set, e.g. a slave inside its miner). With SEED the
 * word at 0x00A8ED98 is set before the game starts: Init_Random
 * 0x0052FC20 then takes it instead of GetTickCount (the port's RA2_SEED).
 * It also logs every rise of a computer house's money ("MONEY F house
 * old -> new") so the slave unloads can be counted.
 * Layouts (gamemd.exe): frame 0x00A8ED84; DynamicVectorClass items +4,
 * count +0x10 of HouseClass 0x00A80228, UnitClass 0x008B4108,
 * InfantryClass 0x00A83DE8, BuildingClass 0x00A8EB40; HouseClass +0x34
 * type, +0x1E8 side, +0x1EC human, +0x1F5 defeated, +0x30C balance;
 * TechnoClass +0x21C owner; UnitClass +0x6C4, InfantryClass +0x6C0 type,
 * BuildingClass +0x520 type; AbstractTypeClass +0x24 ID.
 * Build: i686-w64-mingw32-gcc -O2 yrpeek.c -o yrpeek.exe */
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRAME 0x00A8ED84
#define SEEDWORD 0x00A8ED98
#define HOUSES 0x00A80228
#define UNITS 0x008B4108
#define INFANTRY 0x00A83DE8
#define BUILDINGS 0x00A8EB40

static HANDLE proc;

static unsigned rd(unsigned addr)
{
    unsigned v = 0;
    SIZE_T n;
    if (!ReadProcessMemory(proc, (void *)addr, &v, 4, &n))
        return 0;
    return v;
}

static unsigned char rdb(unsigned addr)
{
    unsigned char v = 0;
    SIZE_T n;
    ReadProcessMemory(proc, (void *)addr, &v, 1, &n);
    return v;
}

static void rds(unsigned addr, char *out, int size)
{
    SIZE_T n;
    memset(out, 0, size);
    if (!ReadProcessMemory(proc, (void *)addr, out, size - 1, &n))
        strcpy(out, "?");
    out[size - 1] = 0;
}

static DWORD find_pid(void)
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 pe;
    DWORD pid = 0;
    pe.dwSize = sizeof(pe);
    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, "gamemd.exe") == 0)
                pid = pe.th32ProcessID;
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

#define MAXT 256
struct tcount {
    unsigned type;
    int house;
    int alive;
    int limbo;
};
static struct tcount counts[MAXT];
static int ncounts;

static void add(unsigned type, int house, int limbo)
{
    for (int i = 0; i < ncounts; i++)
        if (counts[i].type == type && counts[i].house == house) {
            counts[i].alive++;
            counts[i].limbo += limbo;
            return;
        }
    if (ncounts < MAXT) {
        counts[ncounts].type = type;
        counts[ncounts].house = house;
        counts[ncounts].alive = 1;
        counts[ncounts].limbo = limbo;
        ncounts++;
    }
}

int main(int argc, char **argv)
{
    if (argc < 2)
        return 1;
    int every = argc > 2 ? atoi(argv[2]) : 500;
    unsigned seed = argc > 3 ? strtoul(argv[3], 0, 0) : 0;
    FILE *out = fopen(argv[1], "w");
    if (out == 0)
        return 1;
    DWORD pid = 0;
    for (int i = 0; i < 600 && pid == 0; i++) {
        pid = find_pid();
        if (pid == 0)
            Sleep(500);
    }
    if (pid == 0) {
        fprintf(out, "# no gamemd.exe\n");
        return 1;
    }
    proc = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION, FALSE,
                       pid);
    if (proc == 0) {
        fprintf(out, "# OpenProcess failed %lu\n", GetLastError());
        return 1;
    }
    if (seed != 0) {
        SIZE_T n;
        for (int i = 0; i < 200; i++) {
            WriteProcessMemory(proc, (void *)SEEDWORD, &seed, 4, &n);
            Sleep(50);
        }
        fprintf(out, "# seed word set to %08x\n", seed);
    }
    fflush(out);
    int last_money[16];
    for (int i = 0; i < 16; i++)
        last_money[i] = -1;
    unsigned last_block = 0xFFFFFFFF;
    unsigned last_frame = 0;
    for (;;) {
        DWORD code;
        if (!GetExitCodeProcess(proc, &code) || code != STILL_ACTIVE)
            break;
        if (seed != 0) {
            SIZE_T n;
            WriteProcessMemory(proc, (void *)SEEDWORD, &seed, 4, &n);
        }
        unsigned frame = rd(FRAME);
        int nh = (int)rd(HOUSES + 0x10);
        unsigned hitems = rd(HOUSES + 4);
        if (frame < last_frame) {
            /* a new game */
            for (int i = 0; i < 16; i++)
                last_money[i] = -1;
            last_block = 0xFFFFFFFF;
        }
        last_frame = frame;
        for (int h = 0; h < nh && h < 16; h++) {
            unsigned house = rd(hitems + h * 4);
            if (house == 0)
                continue;
            int money = (int)rd(house + 0x30C);
            if (!rdb(house + 0x1EC) && last_money[h] >= 0 && money > last_money[h]) {
                fprintf(out, "MONEY %u house %d %d -> %d\n", frame, h, last_money[h], money);
            }
            last_money[h] = money;
        }
        if (frame / every != last_block && frame > 0) {
            last_block = frame / every;
            fprintf(out, "FRAME %u seed %08x\n", frame, rd(SEEDWORD - 4));
            ncounts = 0;
            unsigned vecs[3] = {UNITS, INFANTRY, BUILDINGS};
            unsigned toff[3] = {0x6C4, 0x6C0, 0x520};
            int totals[3][16];
            memset(totals, 0, sizeof(totals));
            for (int v = 0; v < 3; v++) {
                int n = (int)rd(vecs[v] + 0x10);
                unsigned items = rd(vecs[v] + 4);
                for (int i = 0; i < n; i++) {
                    unsigned obj = rd(items + i * 4);
                    if (obj == 0)
                        continue;
                    unsigned owner = rd(obj + 0x21C);
                    int hi = -1;
                    for (int h = 0; h < nh && h < 16; h++)
                        if (rd(hitems + h * 4) == owner)
                            hi = h;
                    if (hi >= 0)
                        totals[v][hi]++;
                    /* The first house's objects (the passive player): type,
                     * strength (ObjectClass +0x6C) and cell (ObjectClass +0xAC
                     * Location, in leptons). */
                    if (hi == 0 && v < 2) {
                        char id[26];
                        rds(rd(obj + toff[v]) + 0x24, id, sizeof(id));
                        fprintf(out, "OBJ %s hp %d at %d,%d\n", id, (int)rd(obj + 0x6C), (int)rd(obj + 0xAC) / 256,
                                (int)rd(obj + 0xB0) / 256);
                    }
                    add(rd(obj + toff[v]), hi, rdb(obj + 0x81) ? 1 : 0);
                }
            }
            for (int h = 0; h < nh && h < 16; h++) {
                unsigned house = rd(hitems + h * 4);
                char name[26];
                rds(rd(house + 0x34) + 0x24, name, sizeof(name));
                fprintf(out, "HOUSE %d %s side %d human %d defeated %d money %d units %d inf %d bld %d\n", h, name,
                        (int)rd(house + 0x1E8), rdb(house + 0x1EC), rdb(house + 0x1F5), (int)rd(house + 0x30C),
                        totals[0][h], totals[1][h], totals[2][h]);
            }
            for (int i = 0; i < ncounts; i++) {
                char id[26];
                rds(counts[i].type + 0x24, id, sizeof(id));
                fprintf(out, "TYPE %d %s alive %d limbo %d\n", counts[i].house, id, counts[i].alive, counts[i].limbo);
            }
            fflush(out);
        }
        fflush(out);
        Sleep(30);
    }
    fprintf(out, "# exit at frame %u\n", last_frame);
    fclose(out);
    return 0;
}
