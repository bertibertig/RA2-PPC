// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The map's movement zones of game.exe 1.006 (see MapZones.h). m5.2.
// Reconstructed from MapClass 0x0054EBD0 (areas and MovementZoneZone),
// 0x0054F250 (Fill_Area), 0x00563D80 (Build_Subzones), 0x00564290
// (Fill_Subzone), the readers 0x0054F8F0 / 0x0054F7C0 / 0x0054FAB0 and
// CellClass 0x00478F40. The fill order, the hash bucket order and the
// node numbering are the exe's: the hierarchical path finder's tie
// order depends on them.

#include "MapZones.h"
#include "MapBridge.h"  // campaign pass (bridges)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "AStar.h"
#include "Building.h"
#include "Cell.h"
#include "Map.h"
#include "Mouse.h"
#include "Object.h"
#include "Rules.h"
#include "Scenario.h"
#include "Terrain.h"
#include "Theater.h"
#include "Type.h"
#include "ra2_platform.h"

// ---------------------------------------------------------------------
// Constant tables (program logic of game.exe; see the brief's note on
// constant tables).

// 0x007E00C4 int[12][8] (MovementZone x PassabilityType).
int const MovementAdjust[MOVEMENT_ZONE_COUNT][8] = {
    {1, 2, 2, 2, 2, 2, 2, 3},   // 0 Normal
    {1, 1, 2, 2, 2, 2, 2, 3},   // 1 Crusher
    {1, 1, 1, 2, 2, 2, 2, 3},   // 2 Destroyer
    {1, 1, 1, 1, 1, 1, 2, 3},   // 3 AmphibiousDestroyer
    {1, 1, 2, 1, 1, 2, 2, 3},   // 4 AmphibiousCrusher
    {1, 2, 2, 1, 1, 2, 2, 3},   // 5 Amphibious
    {1, 1, 1, 2, 2, 2, 1, 3},   // 6 Subterrannean
    {1, 2, 2, 2, 2, 1, 2, 3},   // 7 Infantry
    {1, 1, 1, 2, 2, 1, 2, 3},   // 8 InfantryDestroyer
    {1, 1, 1, 1, 1, 1, 1, 3},   // 9 Fly
    {2, 2, 2, 2, 1, 2, 2, 3},   // 10 Water
    {2, 2, 2, 1, 1, 2, 2, 3}    // 11 WaterBeach
};

// ---------------------------------------------------------------------
// The tables.

namespace {

// Cell4 (map+0x64, 4 bytes per cell number).
struct Cell4
{
    unsigned char Type;     // +0 PassabilityType
    unsigned char Level;    // +1
    unsigned short Area;    // +2 the fine area (0 none)
};

// The 256-bucket hash tables (map+0x14 areas, map+0x7C + L * 4
// subzones): entries {key, value = key, flag}; a key is inserted once.
struct HashEntry
{
    unsigned Key;
    unsigned char Flag;
};

struct HashBucket
{
    HashEntry *Items;
    int Count;
    int Max;
};

struct LinkHash
{
    HashBucket Buckets[256];
};

Cell4 *LevelAndPassability;     // map+0x64
unsigned short *MovementZoneZone[MOVEMENT_ZONE_COUNT];  // map+0x18
int AreaCount;                  // map+0x48
LinkHash AreaLinkHash;          // map+0x14
LinkHash SubzoneLinkHash[SUBZONE_LEVELS];   // map+0x7C
int SubzoneMax[SUBZONE_LEVELS]; // port: the node storage
int RowLength;                  // R = width + height + 1
unsigned LastLinked;            // 0x00A6FC34 (g_LastLinked)
bool ZonesBuilt;

void Hash_Clear(LinkHash &hash)
{
    for (int i = 0; i < 256; i++)
        hash.Buckets[i].Count = 0;
}

// The bucket formula the builders inline (1.1).
int Hash_Bucket(unsigned key)
{
    return (int)((((key >> 16) & 0xF) << 4) | (key & 0xF));
}

// The dedup insert (0x0056BC00 and the inlined 8-byte version).
void Hash_Insert(LinkHash &hash, unsigned key, unsigned char flag)
{
    HashBucket &bucket = hash.Buckets[Hash_Bucket(key)];
    for (int i = bucket.Count - 1; i >= 0; i--)
        if (bucket.Items[i].Key == key)
            return;
    if (bucket.Count >= bucket.Max) {
        int max = bucket.Max + 0x14;
        HashEntry *items = (HashEntry *)realloc(bucket.Items, sizeof(HashEntry) * (size_t)max);
        if (items == 0)
            return;
        bucket.Items = items;
        bucket.Max = max;
    }
    bucket.Items[bucket.Count].Key = key;
    bucket.Items[bucket.Count].Flag = flag;
    bucket.Count++;
}

void Node_Add_Connection(SubzoneNode &node, int target, unsigned char flag)
{
    if (node.ConnCount >= node.ConnMax) {
        int max = node.ConnMax + 0x10;
        SubzoneConnection *conns =
            (SubzoneConnection *)realloc(node.Conns, sizeof(SubzoneConnection) * (size_t)max);
        if (conns == 0)
            return;
        node.Conns = conns;
        node.ConnMax = max;
    }
    node.Conns[node.ConnCount].Target = target;
    node.Conns[node.ConnCount].Diagonal = flag;
    node.ConnCount++;
}

// SubzoneTracking[L].Add of an empty node; returns its index.
int Node_Append(int level)
{
    int index = SubzoneCount[level];
    if (index >= SubzoneMax[level]) {
        int max = SubzoneMax[level] < 256 ? 256 : SubzoneMax[level] * 2;
        SubzoneNode *nodes = (SubzoneNode *)realloc(SubzoneNodes[level], sizeof(SubzoneNode) * (size_t)max);
        if (nodes == 0)
            return -1;
        memset(nodes + SubzoneMax[level], 0, sizeof(SubzoneNode) * (size_t)(max - SubzoneMax[level]));
        SubzoneNodes[level] = nodes;
        SubzoneMax[level] = max;
    }
    SubzoneNode &node = SubzoneNodes[level][index];
    node.ConnCount = 0;
    node.Parent = 0;
    node.Type = 0;
    node.Pos = 0;
    SubzoneCount[level] = index + 1;
    return index;
}

// SubzoneTracking[L].Clear (the nodes' connection storage is kept for
// reuse).
void Nodes_Clear(int level)
{
    SubzoneCount[level] = 0;
}

int Abs_Int(int value)
{
    return value < 0 ? -value : value;
}

bool Usable(int x, int y)
{
    return Map.Is_Within_Usable_Area(Make_Cell(x, y), true);
}

// game.exe 0x0054F250 (Fill_Area, inferred name; thiscall map, recursive):
// the fine area `id` from `p`: the run of the row with the same
// passability (level steps < 2 to the left, < 4 to the right of the
// left end's level, as the exe), then the rows above and below from one
// cell left of the run to one cell right of it. Neighbouring areas are
// linked in AreaLinkHash. Returns the cells filled; `len` = the cells
// right of `p` in the run less one.
int Fill_Area(Cell4 *p, unsigned short id, int *len)
{
    int const R = RowLength;
    int type = p->Type;
    bool impassable = type == PASSABLE_IMPASSABLE;
    int prevh = p->Level;
    // To the left.
    Cell4 *l = p;
    for (;;) {
        if (Abs_Int((int)l->Level - prevh) >= 2)
            break;
        l->Area = id;
        prevh = l->Level;
        int next = (l - 1)->Type;
        l--;
        if (next != type)
            break;
    }
    unsigned z = l->Area;
    if (z != 0 && (Abs_Int((int)l->Level - prevh) < 2 || impassable) && z != LastLinked && z != id) {
        Hash_Insert(AreaLinkHash, z << 16 | id, 0);
        LastLinked = z;
    }
    // To the right; the level carries on from the left end (tolerance 4).
    Cell4 *r = p;
    if (p->Type == type) {
        do {
            if (Abs_Int((int)r->Level - prevh) >= 4)
                break;
            r->Area = id;
            prevh = r->Level;
            r++;
        } while (r->Type == type);
    }
    z = r->Area;
    if (z != 0 && (Abs_Int((int)r->Level - prevh) < 2 || impassable) && z != LastLinked && z != id) {
        Hash_Insert(AreaLinkHash, z << 16 | id, 0);
        LastLinked = z;
    }
    int count = (int)(r - l) - 1;
    *len = (int)(r - p) - 1;
    Cell4 *first = l + 1;
    Cell4 *last = r - 1;
    // The row above, x from the run's left end - 1 to its right end + 1;
    // the level reference is the cell right-below (the run's last cell at
    // the two right ends).
    Cell4 *end = last - R + 1;
    for (Cell4 *a = first - R - 1; a <= end;) {
        Cell4 *ref = a < end - 1 ? a + R + 1 : a == end - 1 ? a + R : a + R - 1;
        z = a->Area;
        if (z == 0) {
            if (a->Type == type && Abs_Int((int)a->Level - (int)ref->Level) < 2) {
                int sub = 0;
                count += Fill_Area(a, id, &sub);
                a += sub;   // the run's last cell: skipped next as filled
            } else {
                a++;
            }
        } else {
            if (z != id && z != LastLinked && (Abs_Int((int)a->Level - (int)ref->Level) < 2 || impassable)) {
                Hash_Insert(AreaLinkHash, z << 16 | id, 0);
                LastLinked = z;
            }
            a++;
        }
    }
    // The row below, the same with the reference right-above.
    end = last + R + 1;
    for (Cell4 *b = first + R - 1; b <= end;) {
        Cell4 *ref = b < end - 1 ? b - R + 1 : b == end - 1 ? b - R : b - R - 1;
        z = b->Area;
        if (z == 0) {
            if (b->Type == type && Abs_Int((int)b->Level - (int)ref->Level) < 2) {
                int sub = 0;
                count += Fill_Area(b, id, &sub);
                b += sub;
            } else {
                b++;
            }
        } else {
            if (z != id && z != LastLinked && (Abs_Int((int)b->Level - (int)ref->Level) < 2 || impassable)) {
                Hash_Insert(AreaLinkHash, z << 16 | id, 0);
                LastLinked = z;
            }
            b++;
        }
    }
    return count;
}

// game.exe 0x0054EBD0 (Update_Pathfinding_1, inferred name): the fine
// areas and, per MovementZone, the connected components of its passable
// areas (MovementZoneZone: 0xFFFF area 0, 1 blocked, >= 2 a component
// numbered in the order of its smallest area). Returns the largest area
// (unused by the callers).
int Build_Areas(void)
{
    for (int i = 0; i < 256; i++)
        AreaLinkHash.Buckets[i].Count = 0;
    for (int i = 0; i < MOVEMENT_ZONE_COUNT; i++) {
        free(MovementZoneZone[i]);
        MovementZoneZone[i] = 0;
    }
    Cell4 *lp = LevelAndPassability;
    for (int i = 0; i < ZoneCellCount; i++)
        lp[i].Area = 0;
    // The areas' passability (a DVC<int> growing by 300 in the exe).
    int typemax = 300;
    int typecount = 0;
    int *types = (int *)malloc(sizeof(int) * (size_t)typemax);
    if (types == 0)
        return -1;
    types[typecount++] = PASSABLE_OUTSIDE;  // area 0
    unsigned id = 1;
    int best = -1;
    int bestid = -1;
    for (Cell4 *p = lp; p < lp + ZoneCellCount;) {
        if (p->Type == PASSABLE_OUTSIDE || p->Area != 0) {
            p++;
            continue;
        }
        LastLinked = 0;
        int len = 0;
        int count = Fill_Area(p, (unsigned short)id, &len);
        if (best < count) {
            bestid = (int)(id & 0xFFFF);
            best = count;
        }
        if (typecount >= typemax) {
            typemax += 300;
            int *grown = (int *)realloc(types, sizeof(int) * (size_t)typemax);
            if (grown == 0)
                break;
            types = grown;
        }
        types[typecount++] = p->Type;
        id++;
        p += len;   // the run's last cell: skipped next as filled
    }
    AreaCount = (int)(id & 0xFFFF);
    // ---- campaign pass: the bridges' area links (0x0054EBD0's end): the
    // intact ZoneConnections in reverse order, the two ramps' areas
    // (lower << 16 | higher) when they differ. Tunnels are not ported.
    for (int i = ZoneConnectionCount - 1; i >= 0; i--) {
        ZoneConnection const &z = ZoneConnections[i];
        if (!z.Intact)
            continue;
        unsigned a = lp[Map_Cell_Number(z.From)].Area;
        unsigned b = lp[Map_Cell_Number(z.To)].Area;
        if (a == b)
            continue;
        unsigned lo = a < b ? a : b;
        unsigned hi = a < b ? b : a;
        Hash_Insert(AreaLinkHash, lo << 16 | hi, 0);
    }
    // ---- end ----

    // The adjacency lists from the hash, buckets 0..255 in insertion order.
    int n = AreaCount;
    unsigned short *deg = (unsigned short *)calloc((size_t)n, sizeof(unsigned short));
    unsigned short **adj = (unsigned short **)calloc((size_t)n, sizeof(unsigned short *));
    unsigned char *atype = (unsigned char *)malloc((size_t)n);
    unsigned short *stack = (unsigned short *)malloc(sizeof(unsigned short) * (size_t)n);
    if (deg == 0 || adj == 0 || atype == 0 || stack == 0) {
        free(deg);
        free(adj);
        free(atype);
        free(stack);
        free(types);
        return -1;
    }
    for (int b = 0; b < 256; b++) {
        HashBucket &bucket = AreaLinkHash.Buckets[b];
        for (int e = 0; e < bucket.Count; e++) {
            deg[bucket.Items[e].Key & 0xFFFF]++;
            deg[bucket.Items[e].Key >> 16]++;
        }
    }
    for (int i = 0; i < n; i++) {
        adj[i] = (unsigned short *)malloc(sizeof(unsigned short) * (size_t)(deg[i] + 1));
        deg[i] = 0;
    }
    for (int b = 0; b < 256; b++) {
        HashBucket &bucket = AreaLinkHash.Buckets[b];
        for (int e = 0; e < bucket.Count; e++) {
            unsigned lo = bucket.Items[e].Key & 0xFFFF;
            unsigned hi = bucket.Items[e].Key >> 16;
            adj[lo][deg[lo]] = (unsigned short)hi;
            adj[hi][deg[hi]] = (unsigned short)lo;
            deg[lo]++;
            deg[hi]++;
        }
    }
    for (int i = 0; i < n; i++)
        atype[i] = (unsigned char)(i < typecount ? types[i] : PASSABLE_OUTSIDE);
    for (int mz = 0; mz < MOVEMENT_ZONE_COUNT; mz++) {
        int const *row = MovementAdjust[mz];
        unsigned short *z = (unsigned short *)malloc(sizeof(unsigned short) * (size_t)(n > 0 ? n : 1));
        MovementZoneZone[mz] = z;
        if (z == 0)
            continue;
        for (int i = 0; i < n; i++)
            z[i] = (unsigned short)(row[atype[i]] != 1);
        unsigned short next = 2;
        for (int i = 0; i < n; i++) {
            if (z[i] != 0)
                continue;
            stack[0] = (unsigned short)i;
            z[i] = next;
            int t = row[atype[i]];
            int sp = 1;
            do {
                int a = stack[--sp];
                for (int j = deg[a] - 1; j >= 0; j--) {
                    int nb = adj[a][j];
                    if (row[atype[nb]] == t && z[nb] == 0) {
                        stack[sp++] = (unsigned short)nb;
                        z[nb] = next;
                    }
                }
            } while (sp != 0);
            next++;
        }
        z[0] = 0xFFFF;
    }
    for (int i = 0; i < n; i++)
        free(adj[i]);
    free(adj);
    free(atype);
    free(deg);
    free(stack);
    free(types);
    return bestid;
}

// game.exe 0x00564290 (Fill_Subzone, inferred name; thiscall map,
// recursive): the subzone node `id` of level `level` from `r` (cell
// `x`, `y`) inside the block [bx, bx + size) x [by, by + size): the run
// of the row with the same fine area and level steps < 2, then the rows
// above and below (inside the block); every neighbouring node (in or
// out of the block) is linked in SubzoneLinkHash[level], flag 1 for
// the diagonal corner links. Returns the cells right of `r` in the run
// less one.
int Fill_Subzone(ZoneCellRecord *r, int level, int id, int bx, int by, int size, int x, int y)
{
    int const R = RowLength;
    LinkHash &hash = SubzoneLinkHash[level];
    unsigned short sid = (unsigned short)id;
    int last = -1;
    int area = r->Area;
    int x0 = bx;
    int y0 = by;
    int x1 = bx + size - 1;
    int y1 = by + size - 1;
    // To the left.
    ZoneCellRecord *l = r;
    int lx = x;
    int prevh = r->Level;
    int nextarea = 0;
    do {
        if (lx < x0)
            break;
        if (Abs_Int((int)l->Level - prevh) >= 2)
            break;
        l->Zone[level] = (short)sid;
        prevh = l->Level;
        nextarea = (l - 1)->Area;
        l--;
        lx--;
    } while (nextarea == area);
    int z = l->Zone[level];
    if (z > 0 && Abs_Int((int)l->Level - prevh) < 2 && z != -1 && Usable(lx, y) && Usable(lx + 1, y)) {
        Hash_Insert(hash, (unsigned)z << 16 | sid, 0);
        last = z;
    }
    // To the right (the level restarts at the first cell).
    ZoneCellRecord *rr = r;
    int rx = x;
    prevh = r->Level;
    while (rr->Area == area && rx <= x1 && Abs_Int((int)rr->Level - prevh) < 2) {
        rr->Zone[level] = (short)sid;
        prevh = rr->Level;
        rr++;
        rx++;
    }
    z = rr->Zone[level];
    if (z > 0 && Abs_Int((int)rr->Level - prevh) < 2 && z != last && Usable(rx, y) && Usable(rx - 1, y)) {
        Hash_Insert(hash, (unsigned)z << 16 | sid, 0);
        last = z;
    }
    int result = rx - x - 1;
    // The row above, x from lx to rx (both first unfilled cells).
    ZoneCellRecord *a = l - R;
    for (int cx = lx; cx <= rx;) {
        ZoneCellRecord *ref;
        int rcx;
        if (cx == lx) {
            ref = a + R + 1;
            rcx = cx + 1;
        } else if (cx < rx) {
            ref = a + R;
            rcx = cx;
        } else {
            ref = a + R - 1;
            rcx = cx - 1;
        }
        z = a->Zone[level];
        if (z == 0 && y > y0 && cx >= x0 && cx <= x1) {
            if (a->Area != area || Abs_Int((int)ref->Level - (int)a->Level) >= 2) {
                a++;
                cx++;
                continue;
            }
            Fill_Subzone(a, level, id, bx, by, size, cx, y - 1);
            continue;   // the same cell again: now in this node
        }
        if (z != (int)sid && z != last && z != 0 && Abs_Int((int)ref->Level - (int)a->Level) < 2 &&
            Usable(rcx, y) && Usable(cx, y - 1)) {
            Hash_Insert(hash, (unsigned)z << 16 | sid, (cx < x0 || cx > x1) ? 1 : 0);
            last = z;
        }
        a++;
        cx++;
    }
    // The row below.
    ZoneCellRecord *b = l + R;
    for (int cx = lx; cx <= rx;) {
        ZoneCellRecord *ref;
        int rcx;
        if (cx == lx) {
            ref = b - R + 1;
            rcx = cx + 1;
        } else if (cx < rx) {
            ref = b - R;
            rcx = cx;
        } else {
            ref = b - R - 1;
            rcx = cx - 1;
        }
        z = b->Zone[level];
        if (z == 0 && y < y1 && cx >= x0 && cx <= x1) {
            if (b->Area != area || Abs_Int((int)b->Level - (int)ref->Level) >= 2) {
                b++;
                cx++;
                continue;
            }
            Fill_Subzone(b, level, id, bx, by, size, cx, y + 1);
            continue;
        }
        if (z != (int)sid && z != last && z != 0 && Abs_Int((int)b->Level - (int)ref->Level) < 2 &&
            Usable(rcx, y) && Usable(cx, y + 1)) {
            Hash_Insert(hash, (unsigned)z << 16 | sid, (cx < x0 || cx > x1) ? 1 : 0);
            last = z;
        }
        b++;
        cx++;
    }
    return result;
}

// game.exe 0x00563D80 (Build_Subzones, inferred name; thiscall map, int
// level): the subzone nodes of `level` in raster order of their first
// cell, then their connections from the hash (buckets 0..255, insertion
// order, both directions). The caller clears the nodes first.
void Build_Subzones(int level)
{
    LinkHash &hash = SubzoneLinkHash[level];
    Hash_Clear(hash);
    Cell4 *lp = LevelAndPassability;
    ZoneCellRecord *rec = ZoneCells;
    for (int k = 0; k < ZoneCellCount; k++) {
        rec[k].Zone[level] = 0;
        rec[k].Area = (short)lp[k].Area;
        rec[k].Level = lp[k].Level;
    }
    // Node 0: the dummy.
    int zero = Node_Append(level);
    if (zero < 0)
        return;
    SubzoneNodes[level][0].Parent = 0;
    SubzoneNodes[level][0].Type = PASSABLE_OUTSIDE;
    int size = 1 << (level + 1);
    int mask = size - 1;
    int rowend = RowLength;
    unsigned id = 1;
    int col = 0;
    int row = 0;
    int bx = 0;
    int by = 0;
    ZoneCellRecord *r = rec;
    Cell4 *p = lp;
    while (r < rec + ZoneCellCount) {
        int type = p->Type;
        int parent = level + 1 < SUBZONE_LEVELS ? r->Zone[level + 1] : 0;
        if (type == PASSABLE_OUTSIDE || r->Zone[level] != 0) {
            r++;
            p++;
            col++;
        } else {
            int len = Fill_Subzone(r, level, (int)id, bx, by, size, (short)col, (short)row);
            int index = Node_Append(level);   // == id
            if (index < 0)
                return;
            SubzoneNode &node = SubzoneNodes[level][id & 0xFFFF];
            node.Type = type;
            node.Parent = (unsigned short)parent;
            node.Pos = ((short)row / 4) * 0x82 + ((short)col / 4) + 0x83;
            id++;
            p += len;
            r += len;
            col += len;
        }
        if (col == rowend) {
            row++;
            col = 0;
            bx = 0;
            by = row - (row & mask);
        } else if ((col & mask) == 0) {
            bx = col;
        }
    }
    SubzoneCount[level] = (int)(id & 0xFFFF);
    // ---- campaign pass: the bridges' links (0x00564B60 per intact
    // ZoneConnection, forward order): the two ramps' subzones and those of
    // the cells beside them on the lane direction both ways (From's zone
    // << 16 | To's, as the exe, no ordering). Tunnels are not ported.
    for (int i = 0; i < ZoneConnectionCount; i++) {
        ZoneConnection const &z = ZoneConnections[i];
        if (!z.Intact || z.IsTunnel != 0)
            continue;
        int lane = Bridge_Lane_Direction(z);
        if (lane < 0)
            continue;
        static short const ax[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        static short const ay[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
        int d1 = lane & 7;
        int d2 = (lane - 4) & 7;
        CellStruct from[3] = {z.From, Make_Cell(z.From.X + ax[d1], z.From.Y + ay[d1]),
                              Make_Cell(z.From.X + ax[d2], z.From.Y + ay[d2])};
        CellStruct to[3] = {z.To, Make_Cell(z.To.X + ax[d1], z.To.Y + ay[d1]),
                            Make_Cell(z.To.X + ax[d2], z.To.Y + ay[d2])};
        for (int k = 0; k < 3; k++) {
            unsigned za = (unsigned)(unsigned short)rec[Map_Cell_Number(from[k])].Zone[level];
            unsigned zb = (unsigned)(unsigned short)rec[Map_Cell_Number(to[k])].Zone[level];
            Hash_Insert(hash, za << 16 | zb, 0);
        }
    }
    // ---- end ----
    for (int b = 0; b < 256; b++) {
        HashBucket &bucket = hash.Buckets[b];
        for (int e = 0; e < bucket.Count; e++) {
            int lo = (int)(bucket.Items[e].Key & 0xFFFF);
            int hi = (int)(bucket.Items[e].Key >> 16);
            unsigned char flag = bucket.Items[e].Flag;
            Node_Add_Connection(SubzoneNodes[level][lo], hi, flag);
            Node_Add_Connection(SubzoneNodes[level][hi], lo, flag);
        }
    }
}

}  // namespace

ZoneCellRecord *ZoneCells;
int ZoneCellCount;
int SubzoneCount[SUBZONE_LEVELS];
SubzoneNode *SubzoneNodes[SUBZONE_LEVELS];

// game.exe 0x00478F40
void Cell_Setup_Passability(CellClass *cell)
{
    if (!Map.Is_Within_Usable_Area(cell->MapCoords, true)) {
        cell->Passability = PASSABLE_OUTSIDE;
        return;
    }
    if (cell->OverlayTypeIndex != -1 && cell->OverlayTypeIndex < OverlayTypeClass::Array.Count()) {
        OverlayTypeClass const *overlay = OverlayTypeClass::Array[cell->OverlayTypeIndex];
        if (overlay->Crushable) {
            cell->Passability = PASSABLE_CRUSHABLE;
            return;
        }
        if (overlay->Wall) {
            cell->Passability = PASSABLE_DESTROYABLE;
            return;
        }
        // LandSpeed[land][Wheel] == 0.0f (float equality).
        if (overlay->Land >= 0 && overlay->Land < RulesClass::LAND_TYPES &&
            Rule.LandSpeed[overlay->Land][2] == 0.0f) {
            cell->Passability = PASSABLE_IMPASSABLE;
            return;
        }
        if (overlay->IsARock) {
            cell->Passability = PASSABLE_IMPASSABLE;
            return;
        }
        if (overlay->IsRubble) {
            cell->Passability = PASSABLE;
            return;
        }
    }
    int land = cell->LandType;
    if (land == LAND_WATER) {
        cell->Passability = PASSABLE_WATER;
        return;
    }
    if (land == LAND_BEACH) {
        cell->Passability = PASSABLE_BEACH;
        return;
    }
    // x87: the float against the double 0.01 (0x0079C518).
    if (land >= 0 && land < RulesClass::LAND_TYPES && (double)Rule.LandSpeed[land][2] <= 0.01) {
        cell->Passability = PASSABLE_IMPASSABLE;
        return;
    }
    for (ObjectClass *object = cell->OccupierPtr; object != 0; object = object->Next) {
        RTTIType rtti = object->What_Am_I();
        if (rtti == RTTI_BUILDING) {
            // The firestorm wall of a house with an active firestorm
            // (BuildingType +0x135A, House +0x142) is impassable; a laser
            // fence (+0x1359) sets 6 but the loop goes on and the end
            // overwrites it. Neither exists in the port yet.
        } else if (rtti == RTTI_TERRAIN) {
            TerrainTypeClass const *type = static_cast<TerrainClass *>(object)->Type;
            int bits = 0;
            if (type != 0)
                bits = Scen.Theater == THEATER_SNOW ? type->SnowOccupationBits
                                                    : type->TemperateOccupationBits;
            cell->Passability = bits == 7 ? PASSABLE_DESTROYABLE : PASSABLE_FREE_SPOTS;
            return;
        }
    }
    cell->Passability = PASSABLE;
}

// game.exe 0x0054FAB0
int Map_Cell_Number(CellStruct const &cell)
{
    int n = RowLength * cell.Y + cell.X;
    if (n < 0)
        return 0;
    if (n >= ZoneCellCount)
        return ZoneCellCount - 1;
    return n;
}

// game.exe 0x0054F8F0. The deck branch (alt and cell flag 0x100: the
// bridge's ZoneConnection decides between its two ends): campaign pass.
unsigned Map_Movement_Zone_Type(CellStruct const &where, int mz, bool alt)
{
    if (!ZonesBuilt || mz < 0 || mz >= MOVEMENT_ZONE_COUNT || MovementZoneZone[mz] == 0)
        return 0xFFFF;
    CellStruct cell = where;
    // ---- campaign pass: the deck branch. On an intact bridge the zone of
    // its From ramp; on a broken one the ramp on the deck's side (the
    // deck walked along the bridge's axis to a ramp tile that is no rock).
    CellClass *c = Map[where];
    if (alt && (c->Flags & CELL_BRIDGE_DECK) != 0) {
        int i = Find_Bridge_Connection(where, 1, 0);
        if (i == -1)
            return 0xFFFFFFFFu;
        ZoneConnection const &z = ZoneConnections[i];
        cell = z.From;
        if (!z.Intact) {
            int dir = z.From.X != z.To.X ? 2 : 4;
            for (int guard = 0; guard < 64 && (c->Flags & CELL_BRIDGE_DECK) != 0; guard++)
                c = c->Adjacent_Cell(dir);
            if (Cell_Is_Bridge_Ramp(c) && c->LandType != 3)
                cell = z.To;
        }
    }
    // ---- end ----
    int area = LevelAndPassability[Map_Cell_Number(cell)].Area;
    if (area >= AreaCount)
        return 0xFFFF;
    return MovementZoneZone[mz][area];
}

// The map diamond test of 0x0054F7C0 (W, H = map+0xF0 / +0xF4).
static bool In_Map_Diamond(CellStruct const &c)
{
    int w = Map.MapSize.Width;
    int h = Map.MapSize.Height;
    int x = c.X;
    int y = c.Y;
    return x + y > w && x - y < w && y - x < w && x + y <= w + 2 * h;
}

// game.exe 0x0054F7C0
bool Map_Is_Same_Zone(CellStruct const &a, CellStruct const &b, int mz, bool alta, bool altb,
                      bool outside)
{
    if (mz == -1)
        return true;
    bool usablea = Map.Is_Within_Usable_Area(a, true);
    bool ina = In_Map_Diamond(a);
    if (!usablea && ina)
        return true;
    bool usableb = Map.Is_Within_Usable_Area(b, true);
    bool inb = In_Map_Diamond(b);
    if (outside && usablea && !usableb && inb)
        return true;
    return Map_Movement_Zone_Type(a, mz, alta) == Map_Movement_Zone_Type(b, mz, altb);
}

// game.exe 0x0056A900 (ecx = the type's zone, edx = the group's so far)
int Combine_Movement_Zones(int type_mz, int group_mz)
{
    // Port only: the exe indexes the table with -1 (a type without
    // MovementZone=, a group that fitted nothing) and reads the bytes
    // before it; here such a group has no zone (-1, every zone test true).
    if (type_mz < 0 || type_mz >= MOVEMENT_ZONE_COUNT || group_mz < 0 || group_mz >= MOVEMENT_ZONE_COUNT)
        return -1;
    int best = 0;
    int result = -1;
    for (int i = 0; i < MOVEMENT_ZONE_COUNT; i++) {
        bool fits = true;
        int common = 0;
        for (int j = 0; j < 8; j++) {
            int a = MovementAdjust[type_mz][j];
            int b = MovementAdjust[group_mz][j];
            int c = MovementAdjust[i][j];
            if ((a == 2 || b == 2) && c == 1)
                fits = false;
            if (a == c && b == c && c == 1)
                common++;
        }
        if (fits && common > best) {
            best = common;
            result = i;
        }
    }
    return result;
}

// Port only (debugging aid): RA2_ZONE_DUMP=x0,y0,x1,y1[,mz] logs per cell
// of the rectangle "level passability area zone" (mz default 7, Infantry).
static void Zone_Dump(void)
{
    char const *value = RA2GetEnv("RA2_ZONE_DUMP");
    int x0, y0, x1, y1, mz = 7;
    if (value == 0 || sscanf(value, "%d,%d,%d,%d,%d", &x0, &y0, &x1, &y1, &mz) < 4)
        return;
    for (int y = y0; y <= y1; y++) {
        char line[2048];
        int n = snprintf(line, sizeof(line), "ZONEDUMP y %d:", y);
        for (int x = x0; x <= x1 && n < (int)sizeof(line) - 32; x++) {
            CellStruct c = Make_Cell(x, y);
            Cell4 const &e = LevelAndPassability[Map_Cell_Number(c)];
            n += snprintf(line + n, sizeof(line) - (size_t)n, " %d:%d/%d/%u/%u%s", x, e.Level, e.Type, e.Area,
                          Map_Movement_Zone_Type(c, mz, false), (Map[c]->Flags & 0x100) != 0 ? "B" : "");
        }
        RA2Log("%s", line);
    }
}

void Map_Init_Zones(void)
{
    int w = Map.MapSize.Width;
    int h = Map.MapSize.Height;
    RowLength = w + 1 + h;
    int count = RowLength * RowLength;
    // 0x005499C0: the per-cell tables (byte 0 = 7, byte 1 = 0).
    free(LevelAndPassability);
    free(ZoneCells);
    ZoneCellCount = count;
    LevelAndPassability = (Cell4 *)calloc((size_t)count, sizeof(Cell4));
    ZoneCells = (ZoneCellRecord *)calloc((size_t)count, sizeof(ZoneCellRecord));
    ZonesBuilt = false;
    if (LevelAndPassability == 0 || ZoneCells == 0) {
        RA2Log("Map_Init_Zones: out of memory (%d cells)", count);
        return;
    }
    for (int i = 0; i < count; i++) {
        LevelAndPassability[i].Type = PASSABLE_OUTSIDE;
        LevelAndPassability[i].Level = 0;
    }
    AStar.Set_Map_Size(w, h);
    // RecalcAttributes' end for every cell: the passability and level
    // into the tables (port: only that part; the rest ran when the map
    // was read).
    int types[8] = {0};
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
        Cell_Setup_Passability(cell);
        int n = Map_Cell_Number(cell->MapCoords);
        LevelAndPassability[n].Type = (unsigned char)cell->Passability;
        LevelAndPassability[n].Level = (unsigned char)cell->Level;
        ZoneCells[n].Level = (unsigned char)cell->Level;
        if (cell->Passability >= 0 && cell->Passability < 8)
            types[cell->Passability]++;
    }
    // 0x0054FDA0: the bridges (campaign pass, MapBridge.cpp; the tunnels
    // are not ported).
    Map_Build_Zone_Connections();
    Map_Forget_Fallen_Bridges();  // campaign pass 2
    Build_Areas();
    // 0x00563D40: the subzones, levels 2, 1, 0.
    for (int level = SUBZONE_LEVELS - 1; level >= 0; level--) {
        Nodes_Clear(level);
        Build_Subzones(level);
    }
    ZonesBuilt = true;
    AStar.Alloc_Level_Markers();
    Zone_Dump();  // port only (RA2_ZONE_DUMP)
    RA2Log("Map zones: %d cells, passability 0..7: %d %d %d %d %d %d %d %d, %d areas, subzones %d %d %d",
           count, types[0], types[1], types[2], types[3], types[4], types[5], types[6], types[7],
           AreaCount, SubzoneCount[0], SubzoneCount[1], SubzoneCount[2]);
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: the ZoneConnections of tunnels (0x0054FDA0), the zone updaters "
               "(ResetZones 0x0054FB20, RecalculateSubZones 0x00566340)");
    }
}

// ---- campaign pass 2: a bridge destroyed ----
namespace {

// The exe's DynamicVectorClass::Remove: the first link to `target`, the
// rest moved down (order kept).
void Node_Remove_Connection(SubzoneNode &node, int target)
{
    for (int i = 0; i < node.ConnCount; i++) {
        if (node.Conns[i].Target != target)
            continue;
        for (int j = i + 1; j < node.ConnCount; j++)
            node.Conns[j - 1] = node.Conns[j];
        node.ConnCount--;
        return;
    }
}

}  // namespace

// game.exe 0x00566C30
void Map_Unlink_Bridge_Subzones(ZoneConnection const &z)
{
    if (ZoneCells == 0)
        return;
    int lane = Bridge_Lane_Direction(z);
    static short const ax[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static short const ay[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    if (lane < 0)
        return;  // 0x00564B60 links none for such a connection
    int lanes = 3;
    int d1 = lane & 7;
    int d2 = (lane - 4) & 7;
    CellStruct from[3] = {z.From, Make_Cell(z.From.X + ax[d1], z.From.Y + ay[d1]),
                          Make_Cell(z.From.X + ax[d2], z.From.Y + ay[d2])};
    CellStruct to[3] = {z.To, Make_Cell(z.To.X + ax[d1], z.To.Y + ay[d1]),
                        Make_Cell(z.To.X + ax[d2], z.To.Y + ay[d2])};
    for (int level = 0; level < SUBZONE_LEVELS; level++) {
        for (int k = 0; k < lanes; k++) {
            int za = ZoneCells[Map_Cell_Number(from[k])].Zone[level];
            int zb = ZoneCells[Map_Cell_Number(to[k])].Zone[level];
            if (za < 0 || za >= SubzoneCount[level] || zb < 0 || zb >= SubzoneCount[level])
                continue;
            Node_Remove_Connection(SubzoneNodes[level][za], zb);
            Node_Remove_Connection(SubzoneNodes[level][zb], za);
        }
    }
}

// game.exe 0x00566F90: the inverse of 0x00566C30 (port: a link that is
// there already is not added twice).
void Map_Link_Bridge_Subzones(ZoneConnection const &z)
{
    if (ZoneCells == 0)
        return;
    int lane = Bridge_Lane_Direction(z);
    if (lane < 0)
        return;
    static short const ax[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    static short const ay[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    int d1 = lane & 7;
    int d2 = (lane - 4) & 7;
    CellStruct from[3] = {z.From, Make_Cell(z.From.X + ax[d1], z.From.Y + ay[d1]),
                          Make_Cell(z.From.X + ax[d2], z.From.Y + ay[d2])};
    CellStruct to[3] = {z.To, Make_Cell(z.To.X + ax[d1], z.To.Y + ay[d1]),
                        Make_Cell(z.To.X + ax[d2], z.To.Y + ay[d2])};
    for (int level = 0; level < SUBZONE_LEVELS; level++) {
        for (int k = 0; k < 3; k++) {
            int za = ZoneCells[Map_Cell_Number(from[k])].Zone[level];
            int zb = ZoneCells[Map_Cell_Number(to[k])].Zone[level];
            if (za < 0 || za >= SubzoneCount[level] || zb < 0 || zb >= SubzoneCount[level] || za == zb)
                continue;
            SubzoneNode &a = SubzoneNodes[level][za];
            bool there = false;
            for (int i = 0; i < a.ConnCount && !there; i++)
                there = a.Conns[i].Target == zb;
            if (there)
                continue;
            Node_Add_Connection(a, zb, 0);
            Node_Add_Connection(SubzoneNodes[level][zb], za, 0);
        }
    }
}

// game.exe 0x0054EBD0 again (the areas; the subzones keep their numbers).
void Map_Rebuild_Areas(void)
{
    if (!ZonesBuilt)
        return;
    Build_Areas();
    for (int k = 0; k < ZoneCellCount; k++)
        ZoneCells[k].Area = (short)LevelAndPassability[k].Area;
}
// ---- end ----
