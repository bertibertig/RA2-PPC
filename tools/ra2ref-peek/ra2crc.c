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
 * m5.5: with RA2CRC_TRACE=N in the environment every draw of the scenario
 * generator (Randomizer::Random 0x00638840 and RandomRanged 0x006388A0
 * with ECX = Scen +0x218) from the attach (the load) up to frame N is
 * logged: "RND frame F ranged|plain [MIN MAX] chain A B C ..." (the
 * return address, then the code addresses found on the stack);
 * RA2CRC_TRACE_FROM=M starts the trace at frame M instead (the Random
 * breakpoints trap every generator's draws: the game runs slowly while
 * they are set).
 * Campaign pass: with RA2CRC_INPUT=FILE (a Windows path) the in-game
 * input of a port autotest script is sent frame-exactly: "tick N" makes
 * the following commands (click X Y [right], down/up X Y [right], move X
 * Y, key NAME) wait for the breakpoint of frame N - 1, where they are
 * posted to the game's window (SetCursorPos, WM_MOUSEMOVE, the button or
 * key messages) while the game is stopped; the game reads them in frame
 * N's input, as the port does after its Frame++ (g_nRA2LogicTick).
 * Lines before the first "tick" (the menu path) are ignored.
 * Phase 5 combat (finishing pass): RA2CRC_SEED=S writes S to 0x00A40D40
 * at the attach: Init_Random 0x00515710 takes it instead of GetTickCount
 * (its "fixed seed" word), so the reference plays a chosen seed and a
 * scripted fight meets the same start positions as the port's RA2_SEED.
 * RA2CRC_EVENTS=1 sets a breakpoint at EventClass::Execute 0x004B65C0
 * ("EVT frame F type T house H": the frame an order ran, for the port
 * script's "tick"). RA2CRC_VOL=1 adds one line per frame with the counts
 * of the short-lived kinds and a hash of every techno's strength:
 * "VOL frame F anims A bullets B parts P psys S vanims V waves W ebolts E
 * hp H" (the port's RA2_CRC_LOG writes the same line), and
 * RA2CRC_HP_EVERY=N every N frames one "HP frame F kind index type
 * strength x y" line per techno with less than its type's strength.
 * Campaign pass 2: with RA2CRC_TRIGGERS=1 a fifth breakpoint at
 * 0x006ED841 (TriggerClass::FireActions past its enabled/destroyed test,
 * EDI the trigger, +0x24 its type: ID +0x24, Name +0x64) logs every fired
 * trigger: "TRIGGER frame F ID NAME" (the port's "Trigger fired" line).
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
/* Phase 5 combat: the short-lived kinds' vectors (items, count at +0xC). */
#define ANIMS 0x00A40964
#define BULLETS 0x00A40CEC
#define PARTICLES 0x00A35E2C
#define PSYSTEMS 0x00AC0D64
#define VANIMS 0x008399D4
#define WAVES 0x00A40BEC
#define EBOLTS 0x00853054
#define FIXED_SEED 0x00A40D40
#define EXECUTE_FN 0x004B65C0
static int vol_lines, hp_every;
#define RANDOM_FN 0x00638840
#define RANGED_FN 0x006388A0
#define TRIGGER_FN 0x006ED841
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

/* Phase 5 combat: VOL and HP lines (header). Strength +0x6C; the type
 * (+0x418 building, +0x5AC unit, +0x5A8 infantry) has its Strength at
 * +0xA0 and its ID at +0x24. */
static void vol_line(int frame)
{
    static const DWORD vectors[3] = {0x00A35E4C, 0x0086619C, 0x00A40AFC};
    static const DWORD types[3] = {0x5A8, 0x5AC, 0x418};
    static const char *kinds[3] = {"inf", "unit", "bld"};
    unsigned hp = 0;
    int k, i, n;
    for (k = 0; k < 3; k++) {
        DWORD items = rd(vectors[k]);
        n = (int)rd(vectors[k] + 0xC);
        for (i = 0; i < n; i++) {
            DWORD object = rd(items + i * 4), type = rd(object + types[k]);
            int strength = (int)rd(object + 0x6C);
            hp = add_crc(hp, (unsigned)strength);
            if (hp_every > 0 && frame % hp_every == 0 && strength < (int)rd(type + 0xA0)) {
                char id[0x19];
                SIZE_T got;
                memset(id, 0, sizeof id);
                ReadProcessMemory(proc, (void *)(type + 0x24), id, 0x18, &got);
                fprintf(out, "HP frame %d %s %d %s %d %ld %ld\n", frame, kinds[k], i, id, strength,
                        (long)(int)rd(object + 0x88), (long)(int)rd(object + 0x8C));
            }
        }
    }
    fprintf(out, "VOL frame %d anims %d bullets %d parts %d psys %d vanims %d waves %d ebolts %d hp %08X\n", frame,
            (int)rd(ANIMS + 0xC), (int)rd(BULLETS + 0xC), (int)rd(PARTICLES + 0xC), (int)rd(PSYSTEMS + 0xC),
            (int)rd(VANIMS + 0xC), (int)rd(WAVES + 0xC), (int)rd(EBOLTS + 0xC), hp);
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
    if (vol_lines)
        vol_line(frame);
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

/* m5.5: new buildings, units and infantry ("NEW frame F KIND TYPEID house
 * H x y"; the type at +0x418 / +0x5AC / +0x5A8, its ID at +0x24, the
 * owner +0x1B4, its ArrayIndex +0x30) and every 30 frames each house's
 * money ("HOUSE frame F index I money M buildings B units U infantry N";
 * Houses 0x00A3229C, count +0xC; +0x24C, +0x230, +0x228, +0x234). */
#define HOUSES 0x00A3229C
static DWORD seen[8192];
static int nseen;

static int was_seen(DWORD object)
{
    int i;
    for (i = 0; i < nseen; i++)
        if (seen[i] == object)
            return 1;
    if (nseen < 8192)
        seen[nseen++] = object;
    return 0;
}

static void new_objects(int frame)
{
    static const struct { DWORD vector; DWORD type; const char *kind; } kinds[3] = {
        {BUILDINGS, 0x418, "bld"}, {UNITS, 0x5AC, "unit"}, {INFANTRY, 0x5A8, "inf"}};
    int k, i, n;
    for (k = 0; k < 3; k++) {
        DWORD items = rd(kinds[k].vector);
        n = (int)rd(kinds[k].vector + 0xC);
        for (i = 0; i < n; i++) {
            DWORD object = rd(items + i * 4);
            char id[0x19];
            SIZE_T got;
            if (was_seen(object))
                continue;
            memset(id, 0, sizeof id);
            ReadProcessMemory(proc, (void *)(rd(object + kinds[k].type) + 0x24), id, 0x18, &got);
            fprintf(out, "NEW frame %d %s %s house %ld x %ld y %ld\n", frame, kinds[k].kind, id,
                    (long)(int)rd(rd(object + 0x1B4) + 0x30), (long)((int)rd(object + 0x88) / 256),
                    (long)((int)rd(object + 0x8C) / 256));
        }
    }
    /* finishing pass (skirmish-ai): every techno's mission when it
     * changes ("MIS frame F KIND TYPEID house H cell X,Y mission M queue
     * Q status S"; +0x98 mission, +0xA0 queue, +0xA8 status), and every
     * 30 frames the computer houses' harvesters ("AIHARV frame F house H
     * cell X,Y mission M status S load L"). */
    {
        static DWORD mis_obj[4096];
        static int mis_val[4096];
        DWORD player = rd(PLAYER_PTR);
        for (k = 0; k < 3; k++) {
            DWORD items = rd(kinds[k].vector);
            n = (int)rd(kinds[k].vector + 0xC);
            for (i = 0; i < n; i++) {
                DWORD object = rd(items + i * 4);
                int mission = (int)rd(object + 0x98), slot = (int)((object >> 4) & 4095), tries;
                for (tries = 0; tries < 4096; tries++, slot = (slot + 1) & 4095)
                    if (mis_obj[slot] == object || mis_obj[slot] == 0)
                        break;
                if (tries == 4096)
                    continue;
                if (mis_obj[slot] == object && mis_val[slot] == mission)
                    continue;
                mis_obj[slot] = object;
                mis_val[slot] = mission;
                {
                    char id[0x19];
                    SIZE_T got;
                    memset(id, 0, sizeof id);
                    ReadProcessMemory(proc, (void *)(rd(object + kinds[k].type) + 0x24), id, 0x18, &got);
                    fprintf(out, "MIS frame %d %s %s house %ld cell %ld,%ld mission %d queue %ld status %ld\n", frame,
                            kinds[k].kind, id, (long)(int)rd(rd(object + 0x1B4) + 0x30),
                            (long)((int)rd(object + 0x88) / 256), (long)((int)rd(object + 0x8C) / 256), mission,
                            (long)(int)rd(object + 0xA0), (long)(int)rd(object + 0xA8));
                }
            }
        }
        if (frame % 30 == 0) {
            DWORD items = rd(UNITS);
            n = (int)rd(UNITS + 0xC);
            for (i = 0; i < n; i++) {
                DWORD u = rd(items + i * 4), t = rd(u + 0x5AC);
                float load = 0;
                int j;
                if (t == 0 || rd(u + 0x1B4) == player || (rd(t + 0xBA4) >> 16 & 0xFF) == 0)
                    continue;
                for (j = 0; j < 4; j++) {
                    DWORD bits = rd(u + 0x294 + j * 4);
                    float f;
                    memcpy(&f, &bits, 4);
                    load += f;
                }
                fprintf(out, "AIHARV frame %d house %ld cell %d,%d mission %d status %d load %.2f\n", frame,
                        (long)(int)rd(rd(u + 0x1B4) + 0x30), (int)rd(u + 0x88) / 256, (int)rd(u + 0x8C) / 256,
                        (int)rd(u + 0x98), (int)rd(u + 0xA8), load);
            }
        }
    }
    if (frame % 30 == 0) {
        DWORD items = rd(HOUSES);
        n = (int)rd(HOUSES + 0xC);
        for (i = 0; i < n; i++) {
            DWORD h = rd(items + i * 4);
            fprintf(out, "HOUSE frame %d index %d money %ld buildings %ld units %ld infantry %ld\n", frame, i,
                    (long)(int)rd(h + 0x24C), (long)(int)rd(h + 0x230), (long)(int)rd(h + 0x228),
                    (long)(int)rd(h + 0x234));
        }
    }
}

/* Campaign pass: frame-exact input (RA2CRC_INPUT). */
struct input_cmd {
    int tick;
    char what; /* c click, d down, u up, m move, k key */
    int x, y, right;
    unsigned key;
};
static struct input_cmd inputs[4096];
static int ninputs, next_input;
static DWORD game_pid;
static HWND game_window;

static unsigned key_code(const char *name)
{
    if (strcmp(name, "Escape") == 0) return VK_ESCAPE;
    if (strcmp(name, "Return") == 0) return VK_RETURN;
    if (strcmp(name, "Space") == 0) return VK_SPACE;
    if (strcmp(name, "Left") == 0) return VK_LEFT;
    if (strcmp(name, "Right") == 0) return VK_RIGHT;
    if (strcmp(name, "Up") == 0) return VK_UP;
    if (strcmp(name, "Down") == 0) return VK_DOWN;
    if (strcmp(name, "Backspace") == 0) return VK_BACK;
    if (strcmp(name, "F12") == 0) return VK_F12;
    if (strncmp(name, "Keypad ", 7) == 0) return (unsigned)(VK_NUMPAD0 + name[7] - '0');
    return (unsigned)(unsigned char)name[0];
}

static void read_inputs(const char *path)
{
    FILE *f = fopen(path, "r");
    char line[512], command[16], argument[480], extra[16];
    int tick = -1;
    if (f == NULL) {
        fprintf(stderr, "ra2crc: input %s not found\n", path);
        return;
    }
    while (fgets(line, sizeof line, f) && ninputs < 4096) {
        struct input_cmd *c = &inputs[ninputs];
        if (line[0] == '#' || sscanf(line, "%15s %479[^\r\n]", command, argument) < 1)
            continue;
        if (strcmp(command, "tick") == 0) {
            tick = atoi(argument);
            continue;
        }
        if (tick < 0)
            continue;
        memset(c, 0, sizeof *c);
        c->tick = tick;
        extra[0] = 0;
        if ((strcmp(command, "click") == 0 || strcmp(command, "down") == 0 || strcmp(command, "up") == 0
             || strcmp(command, "move") == 0) && sscanf(argument, "%d %d %15s", &c->x, &c->y, extra) >= 2) {
            c->what = command[0] == 'c' ? 'c' : command[0] == 'd' ? 'd' : command[0] == 'u' ? 'u' : 'm';
            c->right = strcmp(extra, "right") == 0;
            ninputs++;
        } else if (strcmp(command, "key") == 0) {
            c->what = 'k';
            c->key = key_code(argument);
            ninputs++;
        }
    }
    fclose(f);
}

static BOOL CALLBACK find_window(HWND hwnd, LPARAM unused)
{
    DWORD pid = 0;
    (void)unused;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == game_pid && IsWindowVisible(hwnd) && GetParent(hwnd) == NULL) {
        game_window = hwnd;
        return FALSE;
    }
    return TRUE;
}

static void send_inputs(int frame)
{
    while (next_input < ninputs && inputs[next_input].tick - 1 <= frame) {
        struct input_cmd *c = &inputs[next_input++];
        LPARAM xy = (LPARAM)((c->y << 16) | (c->x & 0xFFFF));
        if (game_window == NULL)
            EnumWindows(find_window, 0);
        if (game_window == NULL) {
            fprintf(out, "# input at frame %d: no game window\n", frame);
            continue;
        }
        if (c->what != 'k') {
            SetCursorPos(c->x, c->y);
            PostMessageA(game_window, WM_MOUSEMOVE, 0, xy);
        }
        switch (c->what) {
        case 'c':
            PostMessageA(game_window, c->right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, c->right ? MK_RBUTTON : MK_LBUTTON, xy);
            PostMessageA(game_window, c->right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, xy);
            break;
        case 'd':
            PostMessageA(game_window, c->right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, c->right ? MK_RBUTTON : MK_LBUTTON, xy);
            break;
        case 'u':
            PostMessageA(game_window, c->right ? WM_RBUTTONUP : WM_LBUTTONUP, 0, xy);
            break;
        case 'k':
            PostMessageA(game_window, WM_KEYDOWN, c->key, 0x00000001);
            PostMessageA(game_window, WM_KEYUP, c->key, 0xC0000001);
            break;
        default:
            break;
        }
        fprintf(out, "# input at frame %d (tick %d): %c %d %d%s key %u\n", frame, c->tick, c->what, c->x, c->y,
                c->right ? " right" : "", c->key);
    }
}

/* m5.5 trace: one line per scenario draw. */
static void trace_draw(DWORD fn, CONTEXT *c, int frame, int loaded)
{
    DWORD scen = rd(SCEN_PTR), esp = c->Esp;
    DWORD stack[48];
    SIZE_T got;
    int i, shown = 0;
    if (scen == 0 || c->Ecx != scen + 0x218)
        return;
    memset(stack, 0, sizeof stack);
    ReadProcessMemory(proc, (void *)esp, stack, sizeof stack, &got);
    if (fn == RANGED_FN)
        fprintf(out, "RND %s %d ranged %ld %ld chain", loaded ? "frame" : "load", frame, (long)(int)stack[1],
                (long)(int)stack[2]);
    else
        fprintf(out, "RND %s %d plain chain", loaded ? "frame" : "load", frame);
    for (i = 0; i < 48 && shown < 8; i++)
        if (stack[i] >= 0x00401000 && stack[i] < 0x007A0000) {
            fprintf(out, " %08lX", stack[i]);
            shown++;
        }
    fprintf(out, "\n");
}

int main(int argc, char **argv)
{
    DWORD pid = 0;
    DWORD bp[5] = {BREAK_AT, RANDOM_FN, RANGED_FN, EXECUTE_FN, TRIGGER_FN};
    unsigned char saved[5] = {0, 0, 0, 0, 0};
    int nbp = 1;
    DWORD pending[5] = {0, 0, 0, 0, 0}; /* the thread that steps over bp[b] (0 none) */
    int events = getenv("RA2CRC_EVENTS") ? atoi(getenv("RA2CRC_EVENTS")) : 0;
    DWORD fixed_seed = getenv("RA2CRC_SEED") ? strtoul(getenv("RA2CRC_SEED"), 0, 0) : 0;
    int limit = argc > 2 ? atoi(argv[2]) : 600, detail_frame = argc > 3 ? atoi(argv[3]) : -1;
    int trace_to = getenv("RA2CRC_TRACE") ? atoi(getenv("RA2CRC_TRACE")) : -1;
    int trace_from = getenv("RA2CRC_TRACE_FROM") ? atoi(getenv("RA2CRC_TRACE_FROM")) : 0;
    int armed[5] = {1, 0, 0, 0, 0};
    int triggers = getenv("RA2CRC_TRIGGERS") != 0;
    int hits = 0, b;
    unsigned char int3 = 0xCC;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32 pe;
    SIZE_T got;
    DEBUG_EVENT ev;

    if (trace_to >= 0 || events)
        nbp = events ? 4 : 3;
    if (triggers)
        nbp = 5;
    vol_lines = getenv("RA2CRC_VOL") ? atoi(getenv("RA2CRC_VOL")) : 0;
    hp_every = getenv("RA2CRC_HP_EVERY") ? atoi(getenv("RA2CRC_HP_EVERY")) : 0;
    if (getenv("RA2CRC_INPUT"))
        read_inputs(getenv("RA2CRC_INPUT"));
    pe.dwSize = sizeof pe;
    for (BOOL ok = Process32First(snap, &pe); ok; ok = Process32Next(snap, &pe))
        if (_stricmp(pe.szExeFile, "game.exe") == 0)
            pid = pe.th32ProcessID;
    CloseHandle(snap);
    if (argc < 2 || pid == 0 || !DebugActiveProcess(pid)) {
        fprintf(stderr, "cannot attach (pid %lu, error %lu)\n", pid, GetLastError());
        return 1;
    }
    game_pid = pid;
    DebugSetProcessKillOnExit(FALSE);
    out = fopen(argv[1], "w");
    while (hits < limit && WaitForDebugEvent(&ev, 900000)) {
        DWORD status = DBG_CONTINUE;
        if (ev.dwDebugEventCode == CREATE_PROCESS_DEBUG_EVENT) {
            proc = ev.u.CreateProcessInfo.hProcess;
            for (b = 0; b < nbp; b++) {
                ReadProcessMemory(proc, (void *)bp[b], &saved[b], 1, &got);
                armed[b] = b == 0 || (b == 4 ? triggers : b == 3 ? events : trace_to >= 0 && trace_from <= 0);
                if (armed[b]) {
                    WriteProcessMemory(proc, (void *)bp[b], &int3, 1, &got);
                    FlushInstructionCache(proc, (void *)bp[b], 1);
                }
            }
            if (fixed_seed != 0) {
                WriteProcessMemory(proc, (void *)FIXED_SEED, &fixed_seed, 4, &got);
                fprintf(out, "# fixed seed 0x%08lX written to 0x%08X\n", fixed_seed, FIXED_SEED);
            }
            fprintf(out, "# attached, frame %ld\n", (long)(int)rd(FRAME));
            fflush(out);
        } else if (ev.dwDebugEventCode == EXIT_PROCESS_DEBUG_EVENT) {
            break;
        } else if (ev.dwDebugEventCode == EXCEPTION_DEBUG_EVENT) {
            DWORD code = ev.u.Exception.ExceptionRecord.ExceptionCode;
            DWORD at = (DWORD)ev.u.Exception.ExceptionRecord.ExceptionAddress;
            HANDLE thread = OpenThread(THREAD_ALL_ACCESS, FALSE, ev.dwThreadId);
            CONTEXT c;
            int which = -1;
            c.ContextFlags = CONTEXT_FULL;
            for (b = 0; b < nbp; b++)
                if (at == bp[b])
                    which = b;
            if (code == EXCEPTION_BREAKPOINT && which >= 0) {
                GetThreadContext(thread, &c);
                if (which == 0) {
                    if (hits == 0) {
                        char name[0x104];
                        memset(name, 0, sizeof name);
                        ReadProcessMemory(proc, (void *)(rd(SCEN_PTR) + 0x83C), name, sizeof name - 1, &got);
                        fprintf(out, "# seed 0x%08lX frame %ld scenario %s\n", rd(SEED), (long)(int)rd(FRAME), name);
                    }
                    ++hits;
                    frame_line(detail_frame);
                    new_objects((int)rd(FRAME));
                    send_inputs((int)rd(FRAME));
                    /* the draw trace's window [RA2CRC_TRACE_FROM, RA2CRC_TRACE]
                     * for the next frame (the Random breakpoints trap every
                     * caller, the non-critical generator too: slow) */
                    for (b = 1; b < nbp && b < 3; b++) {
                        int next = (int)rd(FRAME) + 1;
                        int want = next >= trace_from && next <= trace_to;
                        if (want != armed[b]) {
                            armed[b] = want;
                            if (pending[b] == 0) {
                                WriteProcessMemory(proc, (void *)bp[b], want ? &int3 : &saved[b], 1, &got);
                                FlushInstructionCache(proc, (void *)bp[b], 1);
                            }
                        }
                    }
                } else if (which == 3) {
                    /* EventClass::Execute (ecx = the event: +0 type, +2 house) */
                    unsigned char head[4] = {0, 0, 0, 0};
                    ReadProcessMemory(proc, (void *)c.Ecx, head, 4, &got);
                    fprintf(out, "EVT frame %d type %d house %d\n", (int)rd(FRAME), head[0], head[2]);
                    fflush(out);
                } else if (which == 4) {
                    char id[0x19], name[0x31];
                    DWORD type = rd(c.Edi + 0x24);
                    memset(id, 0, sizeof id);
                    memset(name, 0, sizeof name);
                    ReadProcessMemory(proc, (void *)(type + 0x24), id, sizeof id - 1, &got);
                    ReadProcessMemory(proc, (void *)(type + 0x64), name, sizeof name - 1, &got);
                    fprintf(out, "TRIGGER frame %ld %s %s\n", (long)(int)rd(FRAME), id, name);
                    fflush(out);
                } else {
                    int frame = (int)rd(FRAME);
                    if (frame <= trace_to)
                        trace_draw(bp[which], &c, frame, hits > 0);
                }
                /* step over the original byte, then set the breakpoint again */
                WriteProcessMemory(proc, (void *)bp[which], &saved[which], 1, &got);
                FlushInstructionCache(proc, (void *)bp[which], 1);
                c.Eip = bp[which];
                c.EFlags |= 0x100;
                SetThreadContext(thread, &c);
                pending[which] = ev.dwThreadId;
            } else if (code == EXCEPTION_SINGLE_STEP) {
                /* every breakpoint this thread stepped over (another
                 * thread may hit one meanwhile: one flag per breakpoint) */
                int any = 0;
                for (b = 0; b < nbp; b++)
                    if (pending[b] == ev.dwThreadId) {
                        if (armed[b]) {
                            WriteProcessMemory(proc, (void *)bp[b], &int3, 1, &got);
                            FlushInstructionCache(proc, (void *)bp[b], 1);
                        }
                        pending[b] = 0;
                        any = 1;
                    }
                if (!any)
                    status = DBG_EXCEPTION_NOT_HANDLED;
            } else if (code != EXCEPTION_BREAKPOINT)
                status = DBG_EXCEPTION_NOT_HANDLED;
            if (thread)
                CloseHandle(thread);
        }
        ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, status);
    }
    fprintf(out, "# detached after %d frames\n", hits);
    fclose(out);
    for (b = 0; b < nbp; b++) {
        WriteProcessMemory(proc, (void *)bp[b], &saved[b], 1, &got);
        FlushInstructionCache(proc, (void *)bp[b], 1);
    }
    DebugActiveProcessStop(pid);
    return 0;
}
