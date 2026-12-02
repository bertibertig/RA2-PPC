// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The path finder of game.exe 1.006 (AStarClass, 0x00427060..0x0042ADD0;
// assert-less, file name inferred: the module lies between Anim and Base;
// the one instance 0x008315C8, 0xC80 bytes). A cell A* (Find_Path_Regular
// 0x00427370) restricted to a corridor that a hierarchical A* over the
// map's subzone graph (MapZones.h) finds first (Find_Hierarchical
// 0x00429B60), then two smoothing passes over the directions. Costs are
// IEEE single floats as in the exe; the heuristic is Fast_Sqrt of the
// squared cell distance (greedy, not admissible). No random draws.
// m5.2 (movement).

#ifndef RA2_ASTAR_H
#define RA2_ASTAR_H

#include "Coord.h"
#include "Typelist.h"

class FootClass;
class CellClass;
struct AStarNode;

// PathFinderData (0x20 bytes; the static result 0x0084C810, overwritten
// by every successful search).
struct PathType
{
    CellStruct Start;   // +0x00
    int Cost;           // +0x04 ftol(goal f); 0 becomes 1
    int Length;         // +0x08 the directions + 1 (counts the -1)
    int *Command;       // +0x0C the directions (FacingType 0..7, 8 tube, -1 end)
    int Unknown10;      // +0x10 (0)
    int *Levels;        // +0x14 the level of the cell before each step
    CellStruct Unknown18;  // +0x18 ({0, 0})
    int Unknown1C;      // +0x1C (not written)
};

class AStarClass
{
public:
    // game.exe 0x00427FB0 (the constructor; the pools are allocated on
    // the first Set_Map_Size).
    AStarClass(void);

    // game.exe 0x004284E0 (Set_Map_Size, inferred name): the visit and
    // distance arrays for a map of width x height ((w + h + 1)^2 each;
    // not cleared, the search id tells old entries apart).
    void Set_Map_Size(int width, int height);
    // game.exe 0x00429A90 (inferred name): the per-subzone markers of the
    // three levels, sized by the map's node counts, zero-filled.
    void Alloc_Level_Markers(void);

    // game.exe 0x0042A1D0 (FindPath): the path from `start` to `end` for
    // `foot` into `dirs` (2000 ints); `maxsteps` -1 for no limit (and up
    // to five corridor retries), `mz` -1 for the type's MovementZone,
    // `mode` 0 normally. 0 when there is none.
    PathType *Find_Path(CellStruct const *start, CellStruct const *end, FootClass *foot, int *dirs,
                        int maxsteps, int mz, int mode);
    // game.exe 0x0042AA30 (AttemptPath): an estimate of the path length
    // (cells) from the hierarchical search only; 0x7FFFFFFF without one.
    int Attempt_Path(CellStruct const *from, CellStruct const *to, FootClass *foot, bool fromalt,
                     bool toalt, int mz);

    // The exe's fields (offsets of the instance).
    bool FindBridgeDir;     // +0x01 (always 0)
    bool CanFindPath;       // +0x03 (1)
    float PathCostFactor;   // +0x04 (1.0)
    bool IsAlt;             // +0x08 Can_Enter_Cell's fifth argument (1)
    int SearchID;           // +0x28 (-1; ++ per search)
    int SpeedType;          // +0x2C (written, never read)
    int CurLevel;           // +0x30 the level of the node being expanded
    int EndLevel;           // +0x34 the goal's level
    bool IsSearching;       // +0x38 0 when the corridor retries give up
    int FindMode;           // +0x3C the `mode` of Find_Path
    int HierProgress;       // +0x6C how far the cell search got along Passability[0]
    CellStruct HierProgressCell;  // +0x70 the cell where it last advanced
    TypeList<unsigned> BlockedEdges[3];  // +0x74 (minZone << 16 | maxZone)
    unsigned short Passability[3][500];  // +0xBC the corridor per level, start .. goal
    int PassCount[3];       // +0xC74

private:
    // perf (combat): Find_Path's body; Find_Path adds the RA2_PATH_STATS
    // frame statistics (port only, AStar.cpp).
    PathType *Find_Path_Search(CellStruct const *start, CellStruct const *end, FootClass *foot, int *dirs,
                               int maxsteps, int mz, int mode);
    // game.exe 0x00427E90 (Clear_Data, inferred name).
    void Clear_Data(void);
    // m5.8 (port only, AStar.cpp): one search without the hierarchy,
    // the last answer when the hierarchy's retries fail.
    PathType *Find_Path_Unconfined(CellStruct const *start, CellStruct const *end, FootClass *foot, int *dirs,
                                   int maxsteps);
    // game.exe 0x00427370 (Find_Path_Regular, inferred name).
    PathType *Find_Path_Regular(CellStruct const *start, CellStruct const *goal, FootClass *foot,
                                int *dirs, int maxsteps, bool usehier);
    // game.exe 0x00427D40 (inferred name New_Node).
    AStarNode *New_Node(AStarNode *parent, CellClass **cellptr, CellStruct const *goal, float step);
    // game.exe 0x00427110 (inferred name Step_Cost).
    float Step_Cost(CellClass **from, CellClass **to, bool todeck, int movecode, FootClass *foot);
    // game.exe 0x00428370 (inferred name Build_Path).
    PathType *Build_Path(AStarNode *goal, int *dirs);
    // game.exe 0x00428AE0 (inferred name Optimize_Zigzags).
    void Optimize_Zigzags(PathType *path, FootClass *foot);
    // game.exe 0x004290C0 (inferred name Straighten).
    void Straighten(PathType *path, FootClass *foot);
    // game.exe 0x00429B60 (inferred name Find_Hierarchical).
    bool Find_Hierarchical(CellStruct const *zcstart, CellStruct const *zcend, int mz, FootClass *foot);
    // game.exe 0x0042A590 / 0x0042A840 (inferred names): block the failed
    // corridor's edge for the next try.
    void Adjust_Hierarchy(FootClass *foot);
    void Block_Next_Edge(int zone, int level);
    // game.exe 0x004285D0 (inferred name Mark_Mode_Cells; mode != 0 only).
    void Mark_Mode_Cells(FootClass *foot);
    void Ensure_Pools(void);

    int Stride;             // 0x0084E804 (map width + height + 1)
    // perf (combat, G3): the exe's VisitCounts (+0x18) and Distances
    // (+0x24) per cell, and AltVisitCounts (+0x1C) / AltDistances (+0x20)
    // for the bridge decks, kept as {count, distance} pairs so a visited
    // test reads one cache line; the same values as the exe's arrays.
    struct Visit
    {
        int Count;
        float Distance;
    };
    Visit *Visits;
    Visit *AltVisits;
    int VisitSize;
    int *LevelVisited[3];   // +0x40
    int *OpenSet[3];        // +0x4C
    float *GCost[3];        // +0x58
    int LevelSize[3];
};

// 0x008315C8: the path finder.
extern AStarClass AStar;

// game.exe 0x00427060 (Walk_Path, inferred name): the cell reached from
// `start` by the first `count` directions (8: the cell's tube exit, the
// empty cell without one).
CellStruct Walk_Path(CellStruct start, int count, int const *dirs);

// The zone test of FootClass vtable +0x2AC (game.exe 0x004C2EF0 calls
// Is_Same_Zone 0x0054F7C0, MapZones.h): `to` can be reached from `from`
// in the movement zone `zone`; `bridge`: `from` on a bridge deck.
bool Map_Zone_Reachable(CellStruct const &from, CellStruct const &to, int zone, bool bridge);

#endif
