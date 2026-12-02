// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The path finder of game.exe 1.006 (see AStar.h). Reconstructed from
// 0x00427060..0x0042ADD0. Float rules (the exe's x87 at 53 bits, which
// the movement AI runs rounding toward zero, Combat_Chop): every cost is
// a float; sums the exe forms in a register from float and double
// operands are formed in double here and rounded to float where the exe
// stores them (fstp dword).

#include "AStar.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "Cell.h"
#include "Foot.h"
#include "House.h"
#include "Infantry.h"
#include "Map.h"
#include "MapZones.h"
#include "MapBridge.h"  // campaign pass (bridges)
#include "Matrix3d.h"
#include "Mouse.h"
#include "Type.h"
#include "Unit.h"
#include "ra2_platform.h"
#include "Externs.h"  // perf (combat): Frame (RA2_PATH_STATS)

extern unsigned long AStarStatNodes;  // perf (combat): RA2_PATH_STATS

AStarClass AStar;

// ---------------------------------------------------------------------
// Constant tables (program logic of game.exe).

namespace {

// 0x00851A70 (Adjacent, filled at run time by 0x00491620): the cell
// offsets of the directions 0..7 (0 = -Y, clockwise).
struct Offset
{
    short X;
    short Y;
};
Offset const Adjacent[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};

// 0x0079C484: the same in the 512-wide cell pointer array.
int const CellOffset[8] = {-0x200, -0x1FF, 1, 0x201, 0x200, 0x1FF, -1, -0x201};

// 0x007CF0DC: the per-direction tie-break added to every step (straight
// steps cheapest, then the diagonals).
float const DirectionEpsilon[8] = {0.001f, 0.005f, 0.002f, 0.006f, 0.003f, 0.007f, 0.004f, 0.008f};

// 0x007CF0BC: the step cost of a Can_Enter_Cell answer (MOVE_OK ..
// MOVE_NO; MOVE_NO is never entered).
float const MoveCost[8] = {1.0f, 1000.0f, 1.0f, 1.0f, 60.0f, 20.0f, 8.0f, 10000.0f};

// 0x0079C4A4: the hierarchical node cost by the node's passability.
float const HierTypeCost[8] = {1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f};

// 0x007CF100: the direction from parent to child, indexed by
// (dy * 3 + dx) + 4 with d = parent - child.
int const DirFromDelta[9] = {3, 4, 5, 2, -1, 6, 1, 0, 7};

double const Revisit = 1.009;           // 0x0079C4D0
double const ThreatAware = 1e-5;        // 0x0079C520
double const DiagonalLinkExtra = 0.001; // 0x0079C528
float const CostMoving = 4.0f;          // 0x0079C4CC
float const CostModeMoving = 1000.0f;   // FindMode 2
float const CostModeMarked = 4.0f;      // 0x0079C4CC (cell flag 0x40000)

enum {
    CELL_POOL = 0x20000,
    NODE_POOL = 0x10000,
    OPEN_CAPACITY = 0x10000,
    HIER_POOL = 10000,
    HIER_CAPACITY = 10000,
    LEVELS_SIZE = 2004,
    PASS_SIZE = 500,
    FLAG_DECK = 0x100,      // CellClass +0x140: a bridge deck
    FLAG_MODE = 0x40000     // CellClass +0x140: marked by Mark_Mode_Cells
};

int Abs_Int(int value)
{
    return value < 0 ? -value : value;
}

int Cheb(CellStruct const &a, CellStruct const &b)
{
    int dx = Abs_Int(a.X - b.X);
    int dy = Abs_Int(a.Y - b.Y);
    return dx > dy ? dx : dy;
}

CellStruct Add_Dir(CellStruct const &cell, int dir)
{
    CellStruct c;
    c.X = (short)(cell.X + Adjacent[dir & 7].X);
    c.Y = (short)(cell.Y + Adjacent[dir & 7].Y);
    return c;
}

CellStruct Sub_Cell(CellStruct const &a, CellStruct const &b)
{
    return Make_Cell(a.X - b.X, a.Y - b.Y);
}

bool Is_Empty(CellStruct const &cell)
{
    return cell.X == 0 && cell.Y == 0;
}

bool Is_Foot_Object(ObjectClass *object)
{
    RTTIType rtti = object->What_Am_I();
    return rtti == RTTI_UNIT || rtti == RTTI_INFANTRY || rtti == RTTI_AIRCRAFT;
}

// The eighth of a facing (FacingClass::Current 0x004B8BE0).
int Facing8(FacingClass const &facing)
{
    return ((((unsigned short)facing.Current() >> 12) + 1) >> 1) & 7;
}

// game.exe 0x004CAFB0 (inferred name Threat_Avoidance): the team type's
// flag +0xEA gives 1.0 (teams are not ported), else the foot's
// coefficient (+0x428).
double Threat_Avoidance(FootClass *foot)
{
    return foot->ThreatAvoidanceCoefficient;
}

// game.exe 0x0054E3A0 (MapClass::GetThreatPosed) and 0x00567D20 (the
// zone threat): the threat map is not ported (0). Only reached when the
// threat avoidance coefficient is set.
int Threat_Posed(CellStruct const &cell, HouseClass *house)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: MapClass::GetThreatPosed 0x0054E3A0 / zone threat 0x00567D20 (0)");
    }
    return 0;
}

// ---- campaign pass: the bridges (MapBridge.cpp's ZoneConnections) ----
// The deck walk of 0x00564F70 / 0x00565610: from a deck cell along the
// connection's axis (south for a north-south bridge, east otherwise) to
// the first cell without the deck bit.
CellClass *Deck_End(CellClass *cell, int dir)
{
    for (int guard = 0; guard < 64 && cell != 0 && (cell->Flags & CELL_BRIDGE_DECK) != 0; guard++)
        cell = cell->Adjacent_Cell(dir);
    return cell;
}

// The integer distance of 0x00564F70 (sqrt, then the exe's ftol).
int Ftol_Distance(int dx, int dy)
{
    return (int)sqrt((double)dy * (double)dy + (double)dx * (double)dx);
}

// game.exe 0x00564F70 (MapClass::Zone_Cell, inferred name): the cell the
// zone tables are read at; on a bridge deck (`alt`) the matching lane cell
// at the nearer ramp (intact) or at the ramp on the deck's side (broken).
// The fallback without a connection within two cells (0x005653C0) is not
// ported: the cell itself.
CellStruct Zone_Cell(CellClass *cell, bool alt)
{
    if (!alt || (cell->Flags & CELL_BRIDGE_DECK) == 0)
        return cell->MapCoords;
    int i = Find_Bridge_Connection(cell->MapCoords, 2, 0);
    if (i == -1)
        return cell->MapCoords;
    ZoneConnection const &z = ZoneConnections[i];
    short offx = 0;
    short offy = 0;
    if ((cell->Flags & CELL_BRIDGE_EAST_WEST) == 0)
        offx = (short)(cell->MapCoords.X - z.From.X);
    else
        offy = (short)(cell->MapCoords.Y - z.From.Y);
    CellStruct a = Make_Cell(z.From.X + offx, z.From.Y + offy);
    CellStruct b = Make_Cell(z.To.X + offx, z.To.Y + offy);
    if (z.Intact) {
        int da = Ftol_Distance(a.X - cell->MapCoords.X, a.Y - cell->MapCoords.Y);
        int db = Ftol_Distance(b.X - cell->MapCoords.X, b.Y - cell->MapCoords.Y);
        return da < db ? a : b;
    }
    CellClass *end = Deck_End(cell, z.From.X != z.To.X ? 2 : 4);
    if (end == 0 || !Cell_Is_Bridge_Ramp(end) || end->LandType == LAND_ROCK)
        return a;
    return b;
}

// game.exe 0x00565610 (Bridge_Exit_Cell, inferred name): off a deck the
// cell itself; on one, the ramps at both ends of the deck (walked along
// its axis both ways) and their side neighbours, the first in the usable
// area whose subzone at `level` is `zone`; the empty cell without one.
CellStruct Bridge_Exit_Cell(CellStruct const &where, int level, int zone)
{
    CellClass *cell = Map[where];
    if ((cell->Flags & CELL_BRIDGE_DECK) == 0)
        return cell->MapCoords;
    bool eastwest = (cell->Flags & CELL_BRIDGE_EAST_WEST) != 0;
    int fwd = eastwest ? 2 : 4;     // (0x800 ? -2 : 0) + 4
    int back = eastwest ? 6 : 0;    // (0x800 ? -1 : 0) & 6
    CellStruct ends[2] = {Make_Cell(0, 0), Make_Cell(0, 0)};
    CellClass *a = cell;
    CellClass *b = cell;
    for (int guard = 0; guard < 64; guard++) {
        if ((a->Flags & CELL_BRIDGE_DECK) != 0) {
            a = a->Adjacent_Cell(fwd);
            if ((a->Flags & CELL_BRIDGE_DECK) == 0 && Cell_Is_Bridge_Ramp(a) && a->LandType != LAND_ROCK)
                ends[0] = a->MapCoords;
        }
        if ((b->Flags & CELL_BRIDGE_DECK) != 0) {
            b = b->Adjacent_Cell(back);
            if ((b->Flags & CELL_BRIDGE_DECK) == 0 && Cell_Is_Bridge_Ramp(b) && b->LandType != LAND_ROCK)
                ends[1] = b->MapCoords;
        }
        if ((a->Flags & CELL_BRIDGE_DECK) == 0 && (b->Flags & CELL_BRIDGE_DECK) == 0)
            break;
    }
    int side1 = ((eastwest ? -2 : 0) + 6) & 7;
    int side2 = ((eastwest ? -2 : 0) + 2) & 7;
    CellStruct cand[6];
    for (int e = 0; e < 2; e++) {
        cand[e * 3] = ends[e];
        cand[e * 3 + 1] = Make_Cell(ends[e].X + Adjacent[side1].X, ends[e].Y + Adjacent[side1].Y);
        cand[e * 3 + 2] = Make_Cell(ends[e].X + Adjacent[side2].X, ends[e].Y + Adjacent[side2].Y);
    }
    for (int k = 0; k < 6; k++) {
        if (!Map.Is_Within_Usable_Area(cand[k], true))
            continue;
        if (ZoneCells[Map_Cell_Number(cand[k])].Zone[level] == zone)
            return cand[k];
    }
    return Make_Cell(0, 0);
}
// ---- end ----

// The tube exit of a cell (tubes are not ported: the empty cell).
CellStruct Tube_Exit(CellStruct const &cell)
{
    return Make_Cell(0, 0);
}

// FootClass vtable +0x2F4 (game.exe 0x004C8CA0, inferred name
// Ignores_Usable_Area): within the usable area and a train, the byte
// +0x32C (unknown, 0 here), retreating or a team's flag (teams not
// ported).
bool Foot_Vt2F4(FootClass *foot)
{
    if (!foot->IsWithinUsableArea)
        return false;
    TechnoTypeClass const *type = foot->Techno_Type_Class();
    if (type != 0 && type->IsTrain)
        return true;
    return foot->Mission == MISSION_RETREAT;
}

CellClass *NullCellPtr = 0;    // 0x0084E808

}  // namespace

// game.exe 0x00427060
CellStruct Walk_Path(CellStruct start, int count, int const *dirs)
{
    CellStruct cell = start;
    for (int i = 0; i < count; i++) {
        int d = dirs[i];
        if (d == 8) {
            CellClass *ptr = Map[cell];
            cell = ptr->TubeIndex == -1 ? Make_Cell(0, 0) : Tube_Exit(cell);
        } else {
            cell = Add_Dir(cell, d);
        }
    }
    return cell;
}

bool Map_Zone_Reachable(CellStruct const &from, CellStruct const &to, int zone, bool bridge)
{
    return Map_Is_Same_Zone(from, to, zone, bridge, false, false);
}

// ---------------------------------------------------------------------
// The pools and heaps.

// CellRec (12 bytes).
struct AStarCellRec
{
    CellClass **CellPtr;    // +0 into the map's cell pointer array
    int Level;              // +4 (+4 on a bridge deck)
    AStarCellRec *Parent;   // +8
};

// QNode (16 bytes).
struct AStarNode
{
    AStarCellRec *Rec;      // +0
    float G;                // +4
    float F;                // +8 the heap key
    int Depth;              // +0xC (start 1)
};

namespace {

// HNode (16 bytes).
struct HierNode
{
    int Parent;             // +0 index into the pool, -1 the root
    int Zone;               // +4
    float G;                // +8 the heap key
    int Depth;              // +0xC (root 0)
};

inline float Key(AStarNode const *node) { return node->F; }
inline float Key(HierNode const *node) { return node->G; }

// The binary heap (0x14 bytes in the exe; 1-based, the top at a[1];
// strict comparisons, ties stay in place; a push into a full heap is
// dropped). The exe's min/max address bookkeeping (+0xC/+0x10) is never
// read.
// ---- campaign pass 2: the frame-4409 path stall ----
// The port keeps each entry's key (a node's F or G, never changed once
// pushed) beside the pointer in K, so the sifts compare without loading
// the scattered nodes: the same comparisons on the same float values,
// the same order as the exe's heap.
template<class T>
struct Heap
{
    int Count;
    int Capacity;
    T **A;      // Capacity + 1 entries
    float *K;   // the keys of A (port)

    void Clear(void)
    {
        for (int i = 1; i <= Count; i++)
            A[i] = 0;
        Count = 0;
    }

    void Push(T *node)
    {
        int i = Count + 1;
        if ((unsigned)i >= (unsigned)Capacity)
            return;
        float key = Key(node);
        while (i > 1 && K[i >> 1] > key) {
            A[i] = A[i >> 1];
            K[i] = K[i >> 1];
            i >>= 1;
        }
        A[i] = node;
        K[i] = key;
        Count++;
    }

    // 0x0042B560 (Sift_Down).
    void Sift_Down(int i)
    {
        T *t = A[i];
        float key = K[i];
        for (;;) {
            int c = i;
            float ck = key;
            int l = 2 * i;
            if (l <= Count && ck > K[l]) {
                c = l;
                ck = K[l];
            }
            if (l + 1 <= Count && ck > K[l + 1]) {
                c = l + 1;
                ck = K[l + 1];
            }
            if (c == i)
                break;
            A[i] = A[c];
            K[i] = ck;
            i = c;
        }
        A[i] = t;
        K[i] = key;
    }

    // The top replaced by `node` and sifted down (Find_Path_Regular's
    // held child).
    void Replace_Top(T *node)
    {
        A[1] = node;
        K[1] = Key(node);
        Sift_Down(1);
    }

    T *Pop(void)
    {
        if (Count == 0)
            return 0;
        T *top = A[1];
        A[1] = A[Count];
        K[1] = K[Count];
        A[Count] = 0;
        Count--;
        Sift_Down(1);
        return top;
    }
};
// ---- end ----

AStarCellRec *CellRecPool;  // +0x0C (count at +0x180000)
int CellRecCount;
AStarNode *NodePool;        // +0x10 (count at +0x100000)
int NodeCount;
Heap<AStarNode> Open;       // +0x14
HierNode *HierPool;         // +0x64
Heap<HierNode> HierOpen;    // +0x68
PathType PathData;          // 0x0084C810
int PathLevels[LEVELS_SIZE];    // 0x0084C858
int VisitOffset[8];         // 0x0084C838
bool PoolsFailed;

}  // namespace

// ---------------------------------------------------------------------

// game.exe 0x00427FB0
AStarClass::AStarClass(void) :
    FindBridgeDir(false),
    CanFindPath(true),
    PathCostFactor(1.0f),
    IsAlt(true),
    SearchID(-1),
    SpeedType(-1),
    CurLevel(0),
    EndLevel(0),
    IsSearching(true),
    FindMode(0),
    HierProgress(0),
    Stride(0),
    Visits(0),
    AltVisits(0),
    VisitSize(0)
{
    HierProgressCell = Make_Cell(0, 0);
    for (int l = 0; l < 3; l++) {
        LevelVisited[l] = 0;
        OpenSet[l] = 0;
        GCost[l] = 0;
        LevelSize[l] = 0;
        PassCount[l] = 0;
        for (int i = 0; i < PASS_SIZE; i++)
            Passability[l][i] = 0;
    }
}

// The exe allocates the pools in the constructor (2.5 MB); the port on
// the first map.
void AStarClass::Ensure_Pools(void)
{
    if (CellRecPool != 0 || PoolsFailed)
        return;
    CellRecPool = (AStarCellRec *)malloc(sizeof(AStarCellRec) * CELL_POOL);
    NodePool = (AStarNode *)calloc(NODE_POOL, sizeof(AStarNode));
    Open.A = (AStarNode **)calloc(OPEN_CAPACITY + 1, sizeof(AStarNode *));
    Open.K = (float *)calloc(OPEN_CAPACITY + 1, sizeof(float));  // campaign pass 2
    Open.Capacity = OPEN_CAPACITY;
    Open.Count = 0;
    HierPool = (HierNode *)malloc(sizeof(HierNode) * HIER_POOL);
    HierOpen.A = (HierNode **)calloc(HIER_CAPACITY + 1, sizeof(HierNode *));
    HierOpen.K = (float *)calloc(HIER_CAPACITY + 1, sizeof(float));  // campaign pass 2
    HierOpen.Capacity = HIER_CAPACITY;
    HierOpen.Count = 0;
    if (CellRecPool == 0 || NodePool == 0 || Open.A == 0 || HierPool == 0 || HierOpen.A == 0 ||
        Open.K == 0 || HierOpen.K == 0) {
        RA2Log("AStar: out of memory for the pools");
        free(CellRecPool);
        free(NodePool);
        free(Open.A);
        free(HierPool);
        free(HierOpen.A);
        free(Open.K);
        free(HierOpen.K);
        Open.K = 0;
        HierOpen.K = 0;
        CellRecPool = 0;
        NodePool = 0;
        Open.A = 0;
        HierPool = 0;
        HierOpen.A = 0;
        PoolsFailed = true;
    }
}

// game.exe 0x004284E0
void AStarClass::Set_Map_Size(int width, int height)
{
    Ensure_Pools();
    int s = width + height + 1;
    free(Visits);
    free(AltVisits);
    VisitSize = s * s;
    // perf (combat): the four arrays as two {count, distance} tables.
    Visits = (Visit *)malloc(sizeof(Visit) * (size_t)VisitSize);
    AltVisits = (Visit *)malloc(sizeof(Visit) * (size_t)VisitSize);
    // The exe leaves them uncleared (the search id tells entries apart);
    // the port clears them once so no garbage equals a search id.
    if (Visits != 0)
        memset(Visits, 0, sizeof(Visit) * (size_t)VisitSize);
    if (AltVisits != 0)
        memset(AltVisits, 0, sizeof(Visit) * (size_t)VisitSize);
    Stride = s;
    VisitOffset[0] = -s;
    VisitOffset[1] = 1 - s;
    VisitOffset[2] = 1;
    VisitOffset[3] = s + 1;
    VisitOffset[4] = s;
    VisitOffset[5] = s - 1;
    VisitOffset[6] = -1;
    VisitOffset[7] = -1 - s;
}

// game.exe 0x00429A90
void AStarClass::Alloc_Level_Markers(void)
{
    for (int l = 0; l < 3; l++) {
        free(LevelVisited[l]);
        free(OpenSet[l]);
        free(GCost[l]);
        int n = SubzoneCount[l] > 0 ? SubzoneCount[l] : 1;
        LevelSize[l] = n;
        LevelVisited[l] = (int *)calloc((size_t)n, sizeof(int));
        OpenSet[l] = (int *)calloc((size_t)n, sizeof(int));
        GCost[l] = (float *)calloc((size_t)n, sizeof(float));
    }
}

// game.exe 0x00427E90
void AStarClass::Clear_Data(void)
{
    CellRecCount = 0;
    NodeCount = 0;
    Open.Clear();
    HierOpen.Clear();
    if (++SearchID == 0) {
        if (Visits != 0)
            memset(Visits, 0, sizeof(Visit) * (size_t)VisitSize);
        if (AltVisits != 0)
            memset(AltVisits, 0, sizeof(Visit) * (size_t)VisitSize);
        for (int l = 0; l < 3; l++) {
            if (LevelVisited[l] != 0)
                memset(LevelVisited[l], 0, sizeof(int) * (size_t)LevelSize[l]);
            if (OpenSet[l] != 0)
                memset(OpenSet[l], 0, sizeof(int) * (size_t)LevelSize[l]);
            if (GCost[l] != 0)
                memset(GCost[l], 0, sizeof(float) * (size_t)LevelSize[l]);
        }
        SearchID++;
    }
}

// game.exe 0x00427D40
AStarNode *AStarClass::New_Node(AStarNode *parent, CellClass **cellptr, CellStruct const *goal, float step)
{
    // The exe never checks the pool counts; the port stops at the end
    // (the search then fails like a full heap).
    if (NodeCount >= NODE_POOL || CellRecCount >= CELL_POOL)
        return 0;
    AStarStatNodes++;  // perf (combat): RA2_PATH_STATS
    AStarNode *q = &NodePool[NodeCount++];
    AStarCellRec *r = &CellRecPool[CellRecCount++];
    r->CellPtr = cellptr;
    CellClass *c = *cellptr;
    if (parent != 0) {
        r->Parent = parent->Rec;
        CellClass *pc = *parent->Rec->CellPtr;
        r->Level = c->Level;
        if (c->Flags & FLAG_DECK) {
            if (pc->Flags & FLAG_DECK) {
                if (parent->Rec->Level == pc->Level + 4)
                    r->Level = c->Level + 4;
            } else if (Abs_Int(c->Level - parent->Rec->Level + 3) <= 1) {
                r->Level += 4;
            }
        }
    } else {
        r->Parent = 0;
        r->Level = CurLevel;
    }
    q->Rec = r;
    if (parent != 0) {
        q->G = (float)((double)step + (double)parent->G);
        q->Depth = parent->Depth + 1;
    } else {
        q->G = 0.0f;
        q->Depth = 1;
    }
    int dx = Abs_Int(c->MapCoords.X - goal->X);
    int dy = Abs_Int(c->MapCoords.Y - goal->Y);
    q->F = (float)((double)Fast_Sqrt((double)(dy * dy + dx * dx)) + (double)q->G);
    return q;
}

// game.exe 0x00427110. Terrain speed is no part of the cost: only the
// Can_Enter_Cell answer, a chain of moving objects and the mode mark.
float AStarClass::Step_Cost(CellClass **from, CellClass **to, bool todeck, int movecode, FootClass *foot)
{
    float cost = MoveCost[movecode & 7];
    if (movecode == MOVE_MOVING_BLOCK) {
        ObjectClass *object = todeck ? (*to)->AltOccupierPtr : (*to)->OccupierPtr;
        if (FindMode != 0) {
            cost = CostMoving;
        } else {
            // Follow the chain of moving feet along their next cells: a
            // chain ending in a free cell costs 1, else 4 (10 links at
            // most).
            for (int n = 0;; n++) {
                if (object == 0)
                    break;
                if (!Is_Foot_Object(object)) {
                    cost = CostMoving;
                    break;
                }
                FootClass *other = static_cast<FootClass *>(object);
                int dir;
                if (other->SpeedPercentage == 0.0) {
                    dir = other->PathDirections[0];
                    if (dir == -1)
                        break;
                } else {
                    dir = Facing8(other->PrimaryFacing);
                }
                CellClass *c = Map[Add_Dir(other->Get_Cell(), dir)];
                bool deck = (c->Flags & FLAG_DECK) &&
                            (other->OnBridge || Map[other->Get_Cell()]->Level - c->Level > 2);
                object = deck ? c->AltOccupierPtr : c->OccupierPtr;
                if (n + 1 >= 10) {
                    cost = CostMoving;
                    break;
                }
            }
        }
        if (FindMode == 2)
            cost = CostModeMoving;
    }
    if ((*to)->Flags & FLAG_MODE)
        cost = (float)((double)cost * (double)CostModeMarked);
    // FindBridgeDir is always 0: the exe's bridge side-cell branch after
    // this point is dead.
    return cost;
}

// game.exe 0x004285D0 / 0x00428950 (FindMode != 0 only: the cell flag
// 0x40000 around the foot's next cell and along lower-ranked friendly
// paths). Not ported: mode 0 is the only one the movement uses so far.
void AStarClass::Mark_Mode_Cells(FootClass *foot)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: AStar Mark_Mode_Cells 0x004285D0 (path mode %d)", FindMode);
    }
}

// game.exe 0x00428370
PathType *AStarClass::Build_Path(AStarNode *goal, int *dirs)
{
    PathData.Cost = (int)goal->F;
    PathData.Length = goal->Depth;
    PathData.Unknown10 = 0;
    PathData.Unknown18 = Make_Cell(0, 0);
    PathData.Command = dirs;
    PathData.Levels = PathLevels;
    AStarCellRec *child = goal->Rec;
    AStarCellRec *par = child->Parent;
    for (int i = goal->Depth - 2; i >= 0; i--) {
        if (par != 0) {
            if (i < LEVELS_SIZE)
                PathLevels[i] = par->Level;
            CellStruct p = (*par->CellPtr)->MapCoords;
            CellStruct c = (*child->CellPtr)->MapCoords;
            int dy = p.Y - c.Y;
            int dx = p.X - c.X;
            dirs[i] = (Abs_Int(dy) <= 1 && Abs_Int(dx) <= 1) ? DirFromDelta[dy * 3 + dx + 4] : 8;
        }
        child = child->Parent;
        par = par != 0 ? par->Parent : 0;
    }
    dirs[goal->Depth - 1] = -1;
    PathData.Start = (*child->CellPtr)->MapCoords;
    if (PathData.Cost == 0)
        PathData.Cost = 1;
    return &PathData;
}

namespace {

// game.exe 0x00428CF0 (inferred name Cut_Corner): a run of `a`
// directions d[0] followed by `b` of a direction 90 degrees off is
// replaced by the direction between them from the corner on, as long as
// the cells are free (the largest such cut first). Returns how far the
// run's start moved; `cell` (the run's first cell) moves with it.
int Cut_Corner(FootClass *foot, int *d, int *lv, int a, int b, CellStruct *cell)
{
    int d1 = d[0];
    int d2 = d[a];
    int mid = (d1 + d2) >> 1;
    if (mid + 1 != d2 && mid + 1 != d1)
        mid = 0;
    if (d1 == 8 || d2 == 8) {
        *cell = Walk_Path(*cell, a + b, d);
        return a + b;
    }
    CellStruct start = *cell;
    if (a < b)
        b = a;
    else if (b < a)
        start = Walk_Path(start, a - b, d);
    double coef = Threat_Avoidance(foot);
    HouseClass *house = foot->House;
    for (int k = 2 * b; b > 0;) {
        CellStruct p = Add_Dir(start, mid);
        int level = lv[a + b - k];
        int count = k;
        CellClass *c = Map[p];
        for (;;) {
            if (count < 1) {
                int s = a - b;
                for (int j = 0; j < 2 * b; j++)
                    d[s + j] = mid;
                *cell = Walk_Path(*cell, s, d);
                return s;
            }
            // The threat is read at the cut's start cell (the exe's).
            bool blocked = foot->Can_Enter_Cell(c, mid, level, 0, true) != MOVE_OK ||
                           (c->Flags & FLAG_MODE) != 0 ||
                           (double)Threat_Posed(start, house) * coef >= 1.0;
            count--;
            p = Add_Dir(p, mid);
            c = Map[p];
            level = (level - c->Level == 4 && (c->Flags & FLAG_DECK)) ? c->Level + 4 : c->Level;
            if (blocked)
                break;
        }
        k -= 2;
        start = Add_Dir(start, d1);
        b--;
    }
    *cell = Walk_Path(*cell, a, d);
    return a;
}

// game.exe 0x00429570 (inferred name Find_Straight_Start): back from
// entry `i` to `lo`, the entry where the Chebyshev distance from the
// cell after `i` stopped growing; `c` in: the cell after step i, out:
// the cell before step *k.
void Find_Straight_Start(int const *d, int i, int lo, int *k, CellStruct *c)
{
    CellStruct pos = *c;
    int sx = 0;
    int sy = 0;
    int best = 0;
    bool dropped = false;
    for (int j = i; j >= lo; j--) {
        if (d[j] == -2)
            continue;
        int r = (d[j] - 4) & 7;
        sx += Adjacent[r].X;
        sy += Adjacent[r].Y;
        pos = Add_Dir(pos, r);
        int ax = Abs_Int(sx);
        int ay = Abs_Int(sy);
        int cb = ax > ay ? ax : ay;
        if (best < cb) {
            if (dropped) {
                *k = j + 1;
                *c = Add_Dir(pos, (r - 4) & 7);
                return;
            }
            best = cb;
        } else {
            dropped = true;
        }
    }
    *k = lo;
    *c = pos;
}

// game.exe 0x004296F0 (inferred name Try_Straighten): the `len`
// directions from `start` replaced by a diagonal leg and a straight leg
// (or the other order) to `start + delta` when every cell can be
// entered; the rest becomes -2 (deleted).
bool Try_Straighten(int *d, int len, CellStruct const *start, CellStruct const *delta, FootClass *foot,
                    int level, bool lenient)
{
    int dx = delta->X;
    int dy = delta->Y;
    int a = dx < 0 ? (dy < 0 ? 7 : 5) : (dy < 0 ? 1 : 3);
    int b = (dx - dy < 1) ? ((dx + dy < 1) ? 6 : 4) : ((dx + dy < 1) ? 0 : 2);
    int adx = Abs_Int(dx);
    int ady = Abs_Int(dy);
    int na = adx < ady ? adx : ady;
    int nb = (adx > ady ? adx : ady) - na;
    double coef = Threat_Avoidance(foot);
    HouseClass *house = foot->House;
    bool aware = coef > ThreatAware;
    for (int attempt = 0; attempt < 2; attempt++) {
        int threat = 0;
        if (na != 0) {
            CellStruct p = *start;
            int lvl = level;
            bool blocked = false;
            for (int leg = 0; leg < 2 && !blocked; leg++) {
                int dir = leg == 0 ? a : b;
                for (int c = leg == 0 ? na : nb; c > 0 && !blocked; c--) {
                    p = Add_Dir(p, dir);
                    CellClass *cell = Map[p];
                    if (aware && (double)Threat_Posed(p, house) * coef >= 0.01)
                        threat++;
                    MoveType mc = foot->Can_Enter_Cell(cell, dir, lvl, 0, true);
                    blocked = !(mc == MOVE_OK && !(cell->Flags & FLAG_MODE) && threat < 4 &&
                                (lenient || threat < 1));
                    lvl = (lvl - cell->Level == 4 && (cell->Flags & FLAG_DECK)) ? cell->Level + 4
                                                                                 : cell->Level;
                }
            }
            if (!blocked) {
                int j = 0;
                for (int c = 0; c < na; c++)
                    d[j++] = a;
                for (int c = 0; c < nb; c++)
                    d[j++] = b;
                for (; j < len; j++)
                    d[j] = -2;
                return true;
            }
        }
        int t = a;
        a = b;
        b = t;
        t = na;
        na = nb;
        nb = t;
    }
    return false;
}

}  // namespace

// game.exe 0x00428AE0: "a diagonal run, then a 90 degree diagonal turn"
// becomes straight steps where the cells allow (Cut_Corner).
void AStarClass::Optimize_Zigzags(PathType *path, FootClass *foot)
{
    int *lv = path->Levels;
    int *d = path->Command;
    CellStruct cell = path->Start;
    int n = path->Length - 1;
    int rundir = -1;
    int runlen = 0;
    int runstart = 0;
    int zigdir = -1;
    int zigstart = 0;
    int ziglen = 0;
    bool inzig = false;
    CellStruct runcell = cell;
    if (n <= 0)
        return;
    do {
        if (n <= zigstart + ziglen)
            break;
        if (inzig) {
            if (d[zigstart + ziglen] != zigdir) {
                int adv = Cut_Corner(foot, &d[runstart], &lv[runstart], runlen, ziglen, &runcell);
                runstart += adv;
                runlen = 1;
                inzig = false;
                cell = Add_Dir(runcell, d[runstart]);
                rundir = d[runstart];
            } else {
                ziglen++;
            }
        } else {
            int i = runstart + runlen;
            int x = d[i];
            int diff = (x - rundir) & 7;
            if (x == rundir) {
                runlen++;
            } else if ((diff == 2 || diff == 6) && rundir != -1 && rundir != 8 && x != 8) {
                inzig = true;
                ziglen = 1;
                zigstart = i;
                zigdir = x;
            } else {
                runlen = 1;
                rundir = (x & 1) ? x : -1;
                runcell = cell;
                runstart = i;
            }
            cell = x == 8 ? Tube_Exit(cell) : Add_Dir(cell, x);
        }
    } while (runstart + runlen < n);
    if (inzig)
        Cut_Corner(foot, &d[runstart], &lv[runstart], runlen, ziglen, &runcell);
}

// game.exe 0x004290C0: within the first 20 directions, a detour (the
// Chebyshev distance from an anchor stops growing) is replaced by a
// diagonal and a straight leg where the cells allow; then the deleted
// entries (-2) are removed.
void AStarClass::Straighten(PathType *path, FootClass *foot)
{
    int *d = path->Command;
    int *lv = path->Levels;
    int n = path->Length - 1;
    CellStruct cur = path->Start;
    int i = 0;
    int segstart = 0;
    int anchoridx = 0;
    int maxcheb = 0;
    CellStruct anchor = Make_Cell(0, 0);
    CellStruct A = Make_Cell(0, 0);
    CellStruct B = Make_Cell(0, 0);
    int ax = 0;
    int ay = 0;
    while (i < n) {
        if (i >= 20)
            break;
        int x = d[i];
        if (x == 8) {
            cur = Add_Dir(cur, 0);  // the exe's: a tube counts as north
            i++;
            anchor = Make_Cell(0, 0);
            A = Make_Cell(0, 0);
            B = Make_Cell(0, 0);
            maxcheb = 0;
            ax = 0;
            ay = 0;
            segstart = i;
            anchoridx = i;
        } else if (x == -2) {
            i++;
        } else {
            CellStruct A2 = Add_Dir(A, x);
            CellStruct B2 = Add_Dir(B, x);
            if (Abs_Int(A2.X) < ax || Abs_Int(A2.Y) < ay) {
                // Moving back: a new anchor, the same entry again.
                if (Is_Empty(anchor)) {
                    ax = 0;
                    ay = 0;
                    A = Make_Cell(0, 0);
                    anchor = cur;
                    anchoridx = i;
                } else {
                    segstart = anchoridx;
                    B = Sub_Cell(anchor, cur);
                    ax = 0;
                    ay = 0;
                    A = Make_Cell(0, 0);
                    int bx = Abs_Int(B.X);
                    int by = Abs_Int(B.Y);
                    maxcheb = bx > by ? bx : by;
                    anchor = cur;
                    anchoridx = i;
                }
                continue;
            }
            ay = Abs_Int(A2.Y);
            A = A2;
            ax = Abs_Int(A2.X);
            int bx = Abs_Int(B2.X);
            int by = Abs_Int(B2.Y);
            int cb = bx > by ? bx : by;
            cur = Add_Dir(cur, x);
            if (maxcheb < cb) {
                maxcheb = cb;
            } else {
                CellStruct c = cur;
                int k = 0;
                Find_Straight_Start(d, i, segstart, &k, &c);
                CellStruct delta = Sub_Cell(cur, c);
                Try_Straighten(&d[k], i - k + 1, &c, &delta, foot, lv[k], false);
            }
            B = B2;
            i++;
        }
    }
    if (!Is_Empty(anchor) && (i - anchoridx - 1) > Cheb(cur, anchor)) {
        CellStruct c = cur;
        int k = 0;
        Find_Straight_Start(d, i - 1, anchoridx, &k, &c);
        CellStruct delta = Sub_Cell(cur, c);
        Try_Straighten(&d[k], (i - 1) - k + 1, &c, &delta, foot, lv[k], true);
    }
    // Drop the deleted entries.
    int j = 0;
    for (int t = 0; d[t] != -1 && t < n; t++)
        if (d[t] != -2)
            d[j++] = d[t];
    for (int t = j; t < path->Length + 1; t++)
        d[t] = -1;
    path->Length = j + 1;
}

// game.exe 0x00427370: the cell A* from `start` to `goal`, with
// `usehier` only through the hierarchical corridor (LevelVisited[0])
// unless a neighbour cell touches a terrain object.
PathType *AStarClass::Find_Path_Regular(CellStruct const *start, CellStruct const *goal, FootClass *foot,
                                        int *dirs, int maxsteps, bool usehier)
{
    CellClass **cells = Map.Cells;
    if (cells == 0 || Visits == 0 || NodePool == 0)
        return 0;
    CellClass **goalptr = &cells[goal->Y * MAP_CELL_W + goal->X];
    CellClass *goalcell = *goalptr;
    CellClass **startptr = &cells[start->Y * MAP_CELL_W + start->X];
    CellClass *startcell = *startptr;
    int steps = 0;
    if (startcell == 0 || goalcell == 0)
        return 0;
    TechnoTypeClass const *type = foot->Techno_Type_Class();
    RTTIType rtti = foot->What_Am_I();
    EndLevel = (rtti != RTTI_AIRCRAFT && (goalcell->Flags & FLAG_DECK)) ? goalcell->Level + 4 : goalcell->Level;
    CurLevel = (rtti != RTTI_AIRCRAFT && foot->OnBridge) ? startcell->Level + 4 : startcell->Level;
    if (type->IsTrain && (startcell->Flags & FLAG_DECK) &&
        Abs_Int(foot->Coord.Z / CELL_HEIGHT - CurLevel) > 2)
        CurLevel += 4;
    SpeedType = type->SpeedType;
    int *zonevisited = LevelVisited[0];
    HierProgress = 0;
    HierProgressCell = *start;
    AStarNode *cur = New_Node(0, startptr, goal, 0.0f);
    if (start->X == goal->X && start->Y == goal->Y && CurLevel == EndLevel)
        return 0;
    if (FindMode != 0)
        Mark_Mode_Cells(foot);
    int s = Stride;
    int i0 = startcell->MapCoords.Y * s + startcell->MapCoords.X;
    if (CurLevel > startcell->Level) {
        AltVisits[i0].Count = SearchID;
        AltVisits[i0].Distance = 0.0f;
    } else {
        Visits[i0].Count = SearchID;
        Visits[i0].Distance = 0.0f;
    }
    bool istrain = type->IsTrain;
    if (istrain) {
        // A train may not reverse: the cells behind it count as visited.
        for (int d = 0; d <= 8; d++) {
            int face = Facing8(foot->PrimaryFacing);
            int diff = Abs_Int(face - d);
            if (diff > 2 && diff < 6 && d != 8) {
                CellClass *c = startptr[CellOffset[d]];
                if (c == 0)
                    continue;
                int i = c->MapCoords.Y * s + c->MapCoords.X;
                if (CurLevel > c->Level + 1) {
                    AltVisits[i].Count = SearchID;
                    AltVisits[i].Distance = 0.0f;
                } else {
                    Visits[i].Count = SearchID;
                    Visits[i].Distance = 0.0f;
                }
            }
        }
    }
    bool noblockedstop = rtti == RTTI_UNIT && static_cast<UnitClass *>(foot)->Type != 0 &&
                         static_cast<UnitClass *>(foot)->Type->Passive;
    if (maxsteps < 0)
        maxsteps = 0xFFF7;
    while (cur != 0) {
        if (steps >= maxsteps)
            break;
        CellClass **curptr = cur->Rec->CellPtr;
        if (curptr == goalptr && cur->Rec->Level == EndLevel)
            break;
        AStarNode *held = 0;
        CellClass *curcell = *curptr;
        int curidx = curcell->MapCoords.Y * s + curcell->MapCoords.X;
        for (int d = 0; d <= 8; d++) {
            CellClass **nbrptr;
            if (d == 8) {
                // A tube's exit (tubes are not ported: none).
                nbrptr = &NullCellPtr;
            } else {
                nbrptr = curptr + CellOffset[d];
            }
            CellClass *nbr = *nbrptr;
            if (nbr == 0)
                continue;
            int idx = d == 8 ? nbr->MapCoords.Y * s + nbr->MapCoords.X : curidx + VisitOffset[d];
            bool ground = !(nbr->Flags & FLAG_DECK) || Abs_Int(CurLevel - nbr->Level) <= 1;
            // Campaign pass 2 (the frame-4409 path stall): the exe tests
            // the corridor first; both tests only skip the cell, so the
            // cheaper visited test goes first (same result).
            Visit *vis = ground ? &Visits[idx] : &AltVisits[idx];
            bool visited = vis->Count == SearchID;
            if (visited && (double)vis->Distance < (double)cur->G + Revisit)
                continue;
            // perf (combat, G3): a visited cell is only of use as the
            // blocked goal below (an entered visited cell is skipped, a
            // blocked one only ends the search when it is the goal), and
            // the step cost only for a cell that can be entered;
            // Can_Enter_Cell, Step_Cost and the zone lookup have no side
            // effects, so skipping them leaves the search as the exe's.
            if (visited && nbrptr != goalptr)
                continue;
            // perf (combat): idx is the cell's Map_Cell_Number (Stride ==
            // the zone tables' row length); the clamped call stays for an
            // index out of range.
            int zone0 = ZoneCells == 0 ? 0
                        : (unsigned)idx < (unsigned)ZoneCellCount ? ZoneCells[idx].Zone[0]
                                                                  : ZoneCells[Map_Cell_Number(nbr->MapCoords)].Zone[0];
            if (zonevisited == 0 || zonevisited[zone0] != SearchID) {
                // Off the corridor: only cells next to terrain objects.
                if (ground && nbr->TerrainAround == 0 && usehier)
                    continue;
            }
            int mc = foot->Can_Enter_Cell(nbr, d, CurLevel, curcell, IsAlt);
            if (istrain && mc < MOVE_NO)
                mc = MOVE_OK;
            if (mc < MOVE_NO) {
                if (visited)
                    continue;
                float step;
                if (d != 8) {
                    step = (float)((double)Step_Cost(curptr, nbrptr, !ground, mc, foot) * (double)PathCostFactor +
                                   (double)DirectionEpsilon[d]);
                } else {
                    step = (float)Cheb(curcell->MapCoords, nbr->MapCoords);
                }
                AStarNode *n = New_Node(cur, nbrptr, goal, step);
                if (n == 0)
                    continue;
                if (held == 0) {
                    held = n;
                } else if (n->F < held->F) {
                    Open.Push(held);
                    held = n;
                } else {
                    Open.Push(n);
                }
                vis->Count = SearchID;
                vis->Distance = n->G;
                if (HierProgress + 1 < PASS_SIZE && (unsigned short)zone0 == Passability[0][HierProgress + 1]) {
                    HierProgress++;
                    HierProgressCell = nbr->MapCoords;
                }
            } else if (nbrptr == goalptr && !noblockedstop && Abs_Int(CurLevel - EndLevel) <= 1) {
                // A blocked goal next to us: the path ends here.
                goto done;
            }
        }
        // The next node: the best new child against the heap's top.
        AStarNode *next;
        if (held != 0) {
            if (Open.Count == 0 || Open.K[1] > held->F) {
                next = held;
            } else {
                next = Open.A[1];
                Open.Replace_Top(held);
            }
        } else {
            next = Open.Pop();
        }
        if (next != 0)
            CurLevel = next->Rec->Level;
        steps++;
        cur = next;
    }
done:
    if (steps != 10000 && cur != 0 && steps != maxsteps && cur->Depth >= 2) {
        PathType *path = Build_Path(cur, dirs);
        Optimize_Zigzags(path, foot);
        Straighten(path, foot);
        if (FindMode != 0)
            Mark_Mode_Cells(foot);
        return path;
    }
    if (FindMode != 0)
        Mark_Mode_Cells(foot);
    return 0;
}

// game.exe 0x00429B60: the corridor, level 2 (8x8 blocks) down to 0
// (2x2): a Dijkstra over the subzone nodes from the start's node to the
// goal's, each level restricted to the nodes inside the coarser level's
// corridor (LevelVisited[L + 1]) except nodes of passability 1, and to
// the nodes the MovementZone can pass. No closed set.
bool AStarClass::Find_Hierarchical(CellStruct const *zcstart, CellStruct const *zcend, int mz, FootClass *foot)
{
    if (ZoneCells == 0 || HierPool == 0 || LevelVisited[0] == 0)
        return false;
    if (mz < 0 || mz >= MOVEMENT_ZONE_COUNT)
        mz = 0;     // the exe reads before the table for -1
    int const *pass = MovementAdjust[mz];
    double coef;
    HouseClass *house;
    bool aware;
    if (foot != 0) {
        coef = Threat_Avoidance(foot);
        house = foot->House;
        aware = coef > ThreatAware;
    } else {
        coef = 0.0;
        house = 0;
        aware = false;
    }
    for (int level = 2; level >= 0; level--) {
        HierOpen.Clear();
        int zs = ZoneCells[Map_Cell_Number(*zcstart)].Zone[level];
        int ze = ZoneCells[Map_Cell_Number(*zcend)].Zone[level];
        int *upvisited = level == 2 ? 0 : LevelVisited[level + 1];
        int *open = OpenSet[level];
        int *vis = LevelVisited[level];
        float *gc = GCost[level];
        vis[zs] = SearchID;
        vis[ze] = SearchID;
        if (zs == ze) {
            if (level == 0) {
                HierPool[0].Depth = 0;
                HierPool[0].Zone = zs;
            }
            Passability[level][0] = (unsigned short)zs;
            PassCount[level] = 1;
            continue;
        }
        HierPool[0].Parent = -1;
        HierPool[0].Zone = zs;
        HierPool[0].G = 0.0f;
        HierPool[0].Depth = 0;
        HierOpen.Push(&HierPool[0]);
        int used = 1;
        open[zs] = SearchID;
        gc[zs] = 0.0f;
        HierNode *cur = HierOpen.Pop();
        bool noblocked = BlockedEdges[level].Count() == 0;
        if (cur == 0)
            return false;
        SubzoneNode *nodes = SubzoneNodes[level];
        while (cur->Zone != ze) {
            SubzoneNode &node = nodes[cur->Zone];
            for (int e = 0; e < node.ConnCount; e++) {
                int t = node.Conns[e].Target;
                unsigned char flag = node.Conns[e].Diagonal;
                SubzoneNode &tn = nodes[t];
                unsigned short up = tn.Parent;
                int type = tn.Type;
                int threat = 0;
                if (aware)
                    threat = (int)((double)Threat_Posed(Make_Cell(0, 0), house) * coef);
                // fld extra; fld typecost; fadd g; fiadd threat; fadd; fstp.
                float g = (float)((((double)HierTypeCost[type & 7] + (double)cur->G) + (double)threat) +
                                  (flag ? DiagonalLinkExtra : 0.0));
                if (open[t] == SearchID && gc[t] <= g)
                    continue;
                if (level != 2 && upvisited[up] != SearchID && type != 1)
                    continue;
                if (pass[type & 7] != 1)
                    continue;
                if (!noblocked) {
                    unsigned a = (unsigned short)cur->Zone;
                    unsigned b = (unsigned short)t;
                    unsigned key = a <= b ? (a << 16 | b) : (b << 16 | a);
                    bool found = false;
                    for (int k = BlockedEdges[level].Count() - 1; k >= 0; k--)
                        if (BlockedEdges[level][k] == key) {
                            found = true;
                            break;
                        }
                    if (found)
                        continue;
                }
                if (used >= HIER_POOL)
                    continue;   // the exe has no bound (10000 nodes)
                HierNode *h = &HierPool[used++];
                h->Parent = (int)(cur - HierPool);
                h->Zone = t;
                h->G = g;
                h->Depth = cur->Depth + 1;
                HierOpen.Push(h);
                open[t] = SearchID;
                gc[t] = g;
            }
            cur = HierOpen.Pop();
            if (cur == 0)
                return false;
        }
        // Found: mark the corridor and keep the zones, start .. goal.
        for (HierNode *h = cur; h->Parent != -1; h = &HierPool[h->Parent])
            vis[h->Zone] = SearchID;
        PassCount[level] = cur->Depth + 1;
        HierNode *h = cur;
        for (int j = cur->Depth; j > 0; j--) {
            if (j < PASS_SIZE)
                Passability[level][j] = (unsigned short)h->Zone;
            h = &HierPool[h->Parent];
        }
        Passability[level][0] = (unsigned short)h->Zone;
    }
    return true;
}

// game.exe 0x0042A840 (inferred name Block_Next_Edge).
void AStarClass::Block_Next_Edge(int zone, int level)
{
    int count = PassCount[level];
    if (count < 2) {
        IsSearching = false;
        return;
    }
    int idx = -1;
    for (int i = 0; i < count && i < PASS_SIZE; i++)
        if (Passability[level][i] == (unsigned short)zone) {
            idx = i;
            break;
        }
    if (idx < 0) {
        IsSearching = false;
        return;
    }
    int from;
    int to;
    if (idx == count - 1) {
        to = Passability[level][idx];
        from = Passability[level][idx - 1];
    } else {
        from = Passability[level][idx];
        to = Passability[level][idx + 1];
    }
    if (from != to) {
        unsigned a = (unsigned)from;
        unsigned b = (unsigned)to;
        BlockedEdges[level].Add(a <= b ? (a << 16 | b) : (b << 16 | a));
    }
    SubzoneNode *nodes = SubzoneNodes[level];
    if (nodes == 0)
        return;
    for (int e = nodes[to].ConnCount - 1; e >= 0; e--) {
        unsigned t = (unsigned short)nodes[to].Conns[e].Target;
        if ((int)t == from)
            continue;
        for (int f = nodes[from].ConnCount - 1; f >= 0; f--)
            if ((unsigned)nodes[from].Conns[f].Target == t && (int)t != from) {
                unsigned a = (unsigned)from;
                BlockedEdges[level].Add(a <= t ? (a << 16 | t) : (t << 16 | a));
            }
    }
}

// game.exe 0x0042A590 (inferred name Adjust_Hierarchy). The exe first
// floods the progress cell's subzone with the foot's Can_Enter_Cell
// (0x00565EB0) and blocks the links to the zones found when the flood
// fails; that flood is not ported: the corridor's next edge is blocked
// (the exe's other branch).
void AStarClass::Adjust_Hierarchy(FootClass *foot)
{
    static bool logged = false;
    if (!logged) {
        logged = true;
        RA2Log("unported: MapClass 0x00565EB0 (the subzone flood of a path retry)");
    }
    if (ZoneCells == 0)
        return;
    ZoneCellRecord const &z = ZoneCells[Map_Cell_Number(HierProgressCell)];
    for (int level = 0; level < 3; level++)
        Block_Next_Edge(z.Zone[level], level);
}

// ---- perf (combat, Phase 5 finishing): the path statistics ----
// Port only. RA2_PATH_STATS=1 logs one line per frame with searches:
// "Path stats: frame F searches S nodes N us T sum C" (C: a checksum of
// the answers, lengths and directions, to show a speed change keeps the
// searches' results). Off, it costs one test per search.
namespace {
int StatsOn = -1;
int StatsFrame = -1;
unsigned long StatsSearches = 0;
unsigned long StatsNodes = 0;
unsigned long StatsMicros = 0;
unsigned long StatsSum = 0;

void Stats_Flush(void)
{
    if (StatsSearches != 0)
        RA2Log("Path stats: frame %d searches %lu nodes %lu us %lu sum %08lX", StatsFrame, StatsSearches,
               StatsNodes, StatsMicros, StatsSum);
    StatsSearches = 0;
    StatsNodes = 0;
    StatsMicros = 0;
    StatsSum = 0;
}
}  // namespace
unsigned long AStarStatNodes = 0;  // New_Node's count (all searches)

PathType *AStarClass::Find_Path(CellStruct const *start, CellStruct const *end, FootClass *foot, int *dirs,
                                int maxsteps, int mz, int mode)
{
    if (StatsOn < 0) {
        char const *value = RA2GetEnv("RA2_PATH_STATS");
        StatsOn = value != 0 && *value != 0 && *value != '0' ? 1 : 0;
    }
    if (StatsOn == 0)
        return Find_Path_Search(start, end, foot, dirs, maxsteps, mz, mode);
    if (Frame != StatsFrame) {
        Stats_Flush();
        StatsFrame = Frame;
    }
    unsigned long nodes = AStarStatNodes;
    unsigned long t0 = RA2Microseconds();
    PathType *path = Find_Path_Search(start, end, foot, dirs, maxsteps, mz, mode);
    StatsMicros += RA2Microseconds() - t0;
    StatsNodes += AStarStatNodes - nodes;
    StatsSearches++;
    unsigned long sum = StatsSum * 31u + 7u;
    if (path != 0) {
        sum = sum * 31u + (unsigned long)path->Length;
        for (int i = 0; i < path->Length && path->Command != 0; i++)
            sum = sum * 31u + (unsigned long)(path->Command[i] + 2);
    }
    StatsSum = sum;
    return path;
}
// ---- end ----

// game.exe 0x0042A1D0
PathType *AStarClass::Find_Path_Search(CellStruct const *start, CellStruct const *end, FootClass *foot,
                                       int *dirs, int maxsteps, int mz, int mode)
{
    IsSearching = true;
    Clear_Data();
    for (int l = 0; l < 3; l++)
        BlockedEdges[l].Clear();
    FindMode = mode;
    CellClass *sc = Map[*start];
    CellClass *ec = Map[*end];
    TechnoTypeClass const *type = foot->Techno_Type_Class();
    int m = mz != -1 ? mz : type->MovementZone;
    bool enddeck = (ec->Flags >> 8) & 1;
    unsigned za = Map_Movement_Zone_Type(*start, m, foot->OnBridge);
    unsigned zb = Map_Movement_Zone_Type(*end, m, enddeck);
    CellStruct zcs = Zone_Cell(sc, foot->OnBridge);
    CellStruct zce = Zone_Cell(ec, enddeck);
    if (foot->What_Am_I() == RTTI_INFANTRY && static_cast<InfantryClass *>(foot)->Type != 0 &&
        static_cast<InfantryClass *>(foot)->Type->JumpJet) {
        // (and the locomotor's IPersist::GetClassID, unused)
        m = 7;  // MZ_INFANTRY
    }
    bool usehier = !type->IsTrain && foot->IsWithinUsableArea && !Foot_Vt2F4(foot) &&
                   Map.Is_Within_Usable_Area(zcs, true) && Map.Is_Within_Usable_Area(zce, true);
    if (za != zb) {
        if (usehier)
            return 0;
    } else if (usehier && !Find_Hierarchical(&zcs, &zce, m, foot)) {
        usehier = false;
    }
    int tries = 0;
    int maxtries = maxsteps != -1 ? 1 : 5;
    for (;;) {
        PathType *path = Find_Path_Regular(start, end, foot, dirs, maxsteps, usehier);
        if (path != 0)
            return path;
        if (!usehier)
            return 0;
        tries++;
        Adjust_Hierarchy(foot);
        Clear_Data();
        usehier = IsSearching;
        if (tries >= maxtries)
            return Find_Path_Unconfined(start, end, foot, dirs, maxsteps);  // m5.8
        if (usehier && !Find_Hierarchical(&zcs, &zce, m, foot))
            return Find_Path_Unconfined(start, end, foot, dirs, maxsteps);  // m5.8
    }
}

// m5.8 (port only): the subzones are not updated when a building is
// placed (ResetZones 0x0054FB20, RecalculateSubZones 0x00566340 and the
// retry's subzone flood 0x00565EB0 are not ported), so a corridor of the
// hierarchy can run through a new building and every retry fails where
// the exe finds the way (a harvester's way back to its refinery). The
// last answer is then one search without the hierarchy.
PathType *AStarClass::Find_Path_Unconfined(CellStruct const *start, CellStruct const *end, FootClass *foot,
                                           int *dirs, int maxsteps)
{
    Clear_Data();
    return Find_Path_Regular(start, end, foot, dirs, maxsteps, false);
}

// game.exe 0x0042AA30
int AStarClass::Attempt_Path(CellStruct const *from, CellStruct const *to, FootClass *foot, bool fromalt,
                             bool toalt, int mz)
{
    IsSearching = true;
    Clear_Data();
    for (int l = 0; l < 3; l++)
        BlockedEdges[l].Clear();
    CellStruct zcf = Zone_Cell(Map[*from], fromalt);
    CellStruct zct = Zone_Cell(Map[*to], toalt);
    int m = mz;
    if (m == -1)
        m = foot != 0 ? foot->Techno_Type_Class()->MovementZone : 0;
    if (!Find_Hierarchical(&zcf, &zct, m, foot))
        return 0x7FFFFFFF;
    int cheb = Cheb(*from, *to);
    int cnt = PassCount[0];
    int est = 2 * cnt - 2;
    if (toalt) {
        if (fromalt) {
            int a = Find_Bridge_Connection(*to, 3, 0);
            int b = Find_Bridge_Connection(*from, 3, 0);
            if (a == b && a != -1)
                return cheb;
        }
        CellStruct p = Bridge_Exit_Cell(*to, 0, Passability[0][cnt >= 4 ? cnt - 2 : cnt - 1]);
        if (Is_Empty(p) && cnt >= 4)
            p = Bridge_Exit_Cell(*to, 0, Passability[0][cnt - 1]);
        if (Is_Empty(p))
            p = zct;
        if (!Is_Empty(p))
            est += Cheb(*to, p);
    }
    if (fromalt) {
        CellStruct p = Bridge_Exit_Cell(*from, 0, Passability[0][cnt >= 4 ? 1 : 0]);
        if (Is_Empty(p) && cnt >= 4)
            p = Bridge_Exit_Cell(*from, 0, Passability[0][0]);
        if (Is_Empty(p))
            p = zcf;
        if (!Is_Empty(p))
            est += Cheb(*from, p);
    }
    return cheb > est ? cheb : est;
}
