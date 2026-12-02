// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TiberiumClass of game.exe 1.006 (Tiberium.cpp; an AbstractTypeClass,
// 0x128 bytes, the list 0x00AC0B30: items 0x00AC0B34, count 0x00AC0B40).
// The [Tiberiums] list, each one's overlay images (Image=) and (m5.4)
// the growth and spread: two min-heaps of cells per tiberium keyed by
// frame, worked off by LogicClass::AI. Value, power, colour and debris
// (0x006E8D30) follow with the economy.

#ifndef RA2_TIBERIUM_H
#define RA2_TIBERIUM_H

#include "Abstract.h"
#include "Cell.h"
#include "Ftimer.h"
#include "Typelist.h"

class CCINIClass;
class OverlayTypeClass;

// ---- m5.4: Tiberium growth and spread ----
// A heap node (8 bytes in the exe): the cell and the frame it is due at
// as a float key (0 for the cells a rebuild registers).
struct TiberiumNode
{
    CellStruct Cell;
    float Time;
};

// The min-heap of the growth and of the spread (0x14 bytes in the exe,
// allocated by 0x006E9FE0 / 0x006E9520): Count, Size (the map's cell
// count, TiberiumClass::Map_Cell_Count) and the 1-based node pointer
// array (Size + 1 entries). The exe also keeps the highest and lowest
// node pointer ever inserted (+0x0C, +0x10; never read, not ported).
struct TiberiumHeap
{
    int Count;
    int Size;
    TiberiumNode **Nodes;

    // The inlined insert: nothing when Count + 1 reaches Size; else the
    // node moves up past every parent with a greater key.
    void Insert(TiberiumNode *node);
    // The inlined pop: the first node, the last one moved to the top and
    // sifted down (0x0058F090 from index 1: the smaller child when it is
    // smaller, the left one first); 0 when empty.
    TiberiumNode *Pop(void);
    // The rebuilds' clear: pointers 0..Count zeroed, Count 0.
    void Clear(void);
};
// ---- end m5.4 ----

// Phase 7: an AbstractTypeClass as in the exe (the save games persist
// the tiberiums; RTTI_TIBERIUM, Size_Of 0x128).
class TiberiumClass : public AbstractTypeClass
{
public:
    // game.exe 0x006E89A0 (the constructor; m5.4: the growth and spread
    // fields, both timers running from the current frame with 0 left).
    explicit TiberiumClass(char const *name);
    // ---- Phase 7: save games (Persist.h) ----
    virtual RTTIType What_Am_I(void) const { return RTTI_TIBERIUM; }
    virtual int Size_Of(void) const { return 0x128; }
    // The load constructor (a scratch object for a save's tiberium the
    // port has no match for): no heaps, in no list.
    explicit TiberiumClass(NoInitClass const &x);
    // Load 0x006E9160 / Save 0x006E93B0: the timers (the run-time state;
    // the heaps are rebuilt by Init_Growth/Init_Spread after the load, as
    // LoadGame 0x00656890 does) and the Debris vector (+0xC4).
    virtual void Persist(PersistImage &image);
    virtual bool Persist_Extra(PersistStream &stream);
    // ---- end Phase 7 ----
    // game.exe 0x006E8D30 (vf19, Read_INI; Spread=, SpreadPercentage=,
    // Growth=, GrowthPercentage= (m5.4) and Image=): Image= picks the
    // first overlay type of the images (OverlayTypes index 102 for 0/1
    // and unknown values, 27 for 2, 127 for 3, 147 for 4) and the counts:
    // 12 flat images, then 8 ramp images (none for Image=2). Image=-1
    // (the default) leaves no images.
    bool Read_INI(CCINIClass &ini);
    // game.exe 0x006E8FF0 (inferred name Read_All): the [Tiberiums]
    // entries; a key number past the list's end makes a new one, in
    // order.
    static void Read_All(CCINIClass &ini);
    // The list's index of the tiberium whose images hold the overlay type
    // index `overlay` (OverlayClass::GetTiberiumType 0x005DC0B0: -1 for no
    // overlay or one that is not tiberium, 0 for a tiberium overlay of no
    // tiberium).
    static int From_Overlay(int overlay);

    // ---- m5.4: Tiberium growth and spread ----
    // game.exe 0x006E9FE0 / 0x006E9520 (inferred names Init_Growth /
    // Init_Spread): every tiberium's heap, node pool and cell flags made
    // for the map's cell count and filled by the rebuild. Read_Scenario_Data
    // calls both after the [Terrain] objects (no random draws).
    static void Init_Growth(void);
    static void Init_Spread(void);
    // game.exe 0x006EA680 / 0x006E9B90 (inferred names Rebuild_Growth /
    // Rebuild_Spread): pool and heap emptied, every cell flag cleared,
    // then every cell of this tiberium that can grow (spread) registered
    // with key 0, in the map iterator's order.
    void Rebuild_Growth(void);
    void Rebuild_Spread(void);
    // game.exe 0x006EA1E0 (inferred name Growth_AI): one draw picks how
    // many cells (1..clamp(heap count * GrowthPercentage, 5, 50)) are
    // popped; each still of this tiberium grows by one and, below stage
    // 11, goes back in at a random frame (a draw) and is offered to the
    // spread.
    void Growth_AI(void);
    // game.exe 0x006E9720 (inferred name Spread_AI): one draw picks how
    // many cells (1..clamp(heap count * SpreadPercentage, 5, 25)) spread
    // into a neighbour; a cell with more than one free neighbour goes
    // back in with key 0, one with none leaves the heap.
    void Spread_AI(void);
    // game.exe 0x006EA880 (inferred name Register_Growth): a cell below
    // stage 11 into the growth heap at a random frame (one draw).
    void Register_Growth(CellStruct const &cell);
    // game.exe 0x006E9DD0 (inferred name Register_Spread): a cell that
    // can spread and is not in the heap yet into the spread heap at a
    // random frame (one draw).
    void Register_Spread(CellStruct const &cell);
    // game.exe 0x00428AC0 (inferred name): the size of the heaps, pools
    // and flag arrays, (MapSize.Height + 4) * MapSize.Width * 2.
    static int Map_Cell_Count(void);
    // game.exe 0x00428A90 (inferred name): a cell's index into the flag
    // arrays.
    static int Map_Cell_Index(CellStruct const &cell);
    // ---- end m5.4 ----

    // ID +0x24: AbstractTypeClass (Phase 7; was a char[0x18] here).
    int ArrayIndex;            // +0x98
    OverlayTypeClass *Image;   // +0xE0 the first overlay type of the images
    int ImageCount;            // +0xE4 (12) the stages (OverlayData 0..11)
    int FlatCount;             // +0xE8 the flat images (12)
    int SlopeCount;            // +0xEC the ramp images (8: 2 per ramp direction)

    // ---- m5.4: Tiberium growth and spread ----
    int Spread;                // +0x9C Spread= (frames between spread passes; 0)
    double SpreadPercentage;   // +0xA0 SpreadPercentage= (0.1)
    int Growth;                // +0xA8 Growth= (frames between growth passes; 0)
    double GrowthPercentage;   // +0xB0 GrowthPercentage= (0.1)
    int SpreadPoolCount;       // +0xF0 the spread nodes used
    TiberiumHeap *SpreadHeap;  // +0xF4
    unsigned char *SpreadFlags;  // +0xF8 per cell index: in the spread heap
    TiberiumNode *SpreadPool;  // +0xFC Map_Cell_Count nodes
    CDTimerClass SpreadTimer;  // +0x100
    int GrowthPoolCount;       // +0x10C the growth nodes used
    TiberiumHeap *GrowthHeap;  // +0x110
    unsigned char *GrowthFlags;  // +0x114 per cell index: in the growth heap
    TiberiumNode *GrowthPool;  // +0x118
    CDTimerClass GrowthTimer;  // +0x11C
    int GrowthAllocated;       // port: the size the growth arrays were made with
    int SpreadAllocated;       // port: the size the spread arrays were made with
    // ---- end m5.4 ----
    int Value;                 // +0xB8 Value= (credits per bale; m5.8)
    // m5.8: game.exe 0x006E9D90 (inferred name): the cell out of every
    // tiberium's spread flags (ReduceTiberium's emptied cell).
    static void Clear_Spread_Flags(CellStruct const &cell);
    // m5.8: the cell's spread flag (+0xF8) of this tiberium.
    bool Spread_Flag(CellStruct const &cell) const;

    static TypeList<TiberiumClass *> Array;  // 0x00AC0B30
};

#endif
