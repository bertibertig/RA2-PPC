// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TiberiumClass of game.exe 1.006 (Tiberium.cpp; see Tiberium.h).

#include "Tiberium.h"

#include <stdlib.h>
#include <string.h>

#include "Ccini.h"
#include "Persist.h"  // Phase 7
#include "PersistList.h"
#include "Type.h"
#include "ra2_platform.h"
// m5.4: Tiberium growth and spread.
#include "Combat.h"
#include "Coord.h"
#include "Logic.h"
#include "Map.h"
#include "Mouse.h"
#include "Scenario.h"
#include "Terrain.h"

TypeList<TiberiumClass *> TiberiumClass::Array;  // 0x00AC0B30

namespace {

// The OverlayTypes slot a TiberiumClass's images start at (0x006E8D30's
// switch on Image= + 1).
int Image_Slot(int image)
{
    switch (image) {
    case 2:
        return 27;
    case 3:
        return 127;
    case 4:
        return 147;
    default:
        return 102;
    }
}

// ---- m5.4: Tiberium growth and spread ----

// 0x0079C520: the smallest percentage that grows or spreads.
double const TIBERIUM_MIN_PERCENTAGE = 1e-5;

// The x87 idiom cdq / xor / sub: the absolute value, 0x80000000 stays.
int Abs_Int(int value)
{
    return value < 0 ? (int)(0u - (unsigned)value) : value;
}

// The (re)allocation of 0x006E9FE0 / 0x006E9520 for one tiberium: the
// port keeps the arrays and makes them anew only for a bigger map.
void Make_Heap(TiberiumHeap *&heap, TiberiumNode *&pool, unsigned char *&flags, int &allocated,
               int size)
{
    if (heap == 0) {
        heap = new TiberiumHeap;
        heap->Count = 0;
        heap->Size = 0;
        heap->Nodes = 0;
    }
    if (size > allocated) {
        delete[] heap->Nodes;
        delete[] pool;
        delete[] flags;
        heap->Nodes = new TiberiumNode *[size + 1];
        pool = new TiberiumNode[size];
        flags = new unsigned char[size];
        allocated = size;
    }
    heap->Count = 0;
    heap->Size = size;
    memset(heap->Nodes, 0, sizeof(TiberiumNode *) * (size + 1));
    memset(pool, 0, sizeof(TiberiumNode) * size);
    memset(flags, 0, size);
}

// The flag of a cell (the exe writes unchecked; the port ignores an index
// outside the array).
void Set_Flag(unsigned char *flags, int size, CellStruct const &cell, unsigned char value)
{
    int index = TiberiumClass::Map_Cell_Index(cell);
    if (index >= 0 && index < size)
        flags[index] = value;
}

bool Get_Flag(unsigned char const *flags, int size, CellStruct const &cell)
{
    int index = TiberiumClass::Map_Cell_Index(cell);
    return index >= 0 && index < size && flags[index] != 0;
}

// The pool slot the next node goes to: the exe writes past the pool when
// it is full (the growth and spread passes add without a check); the port
// reuses the last slot instead and logs it once.
TiberiumNode *Next_Node(TiberiumNode *pool, int &count, int size)
{
    if (count >= size) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            RA2Log("Tiberium: node pool full (%d), the exe would write past it", size);
        }
        count = size - 1;
    }
    return &pool[count];
}

} // namespace

// ---- m5.4: the heap ----

void TiberiumHeap::Insert(TiberiumNode *node)
{
    unsigned index = (unsigned)Count + 1;
    unsigned parent = index >> 1;
    if (index >= (unsigned)Size)
        return;
    float key = node->Time;
    while (index > 1) {
        TiberiumNode *up = Nodes[parent];
        if (!(up->Time > key))
            break;
        Nodes[index] = up;
        index = parent;
        parent >>= 1;
    }
    Nodes[index] = node;
    Count++;
}

// game.exe 0x0058F090 (from index 1)
TiberiumNode *TiberiumHeap::Pop(void)
{
    if (Count == 0)
        return 0;
    TiberiumNode *top = Nodes[1];
    Nodes[1] = Nodes[Count];
    Nodes[Count] = 0;
    Count--;
    int at = 1;
    for (;;) {
        int smallest = at;
        int left = at * 2;
        int right = at * 2 + 1;
        if (left <= Count && Nodes[smallest]->Time > Nodes[left]->Time)
            smallest = left;
        if (right <= Count && Nodes[smallest]->Time > Nodes[right]->Time)
            smallest = right;
        if (smallest == at)
            break;
        TiberiumNode *swap = Nodes[at];
        Nodes[at] = Nodes[smallest];
        Nodes[smallest] = swap;
        at = smallest;
    }
    return top;
}

void TiberiumHeap::Clear(void)
{
    for (int i = 0; i <= Count; i++)
        Nodes[i] = 0;
    Count = 0;
}

// ---- end m5.4 ----

// game.exe 0x006E89A0
TiberiumClass::TiberiumClass(char const *name) :
    AbstractTypeClass(name),
    ArrayIndex(Array.Count()),
    Image(0),
    ImageCount(0),
    FlatCount(0),
    SlopeCount(0),
    Spread(0),
    SpreadPercentage(0.1),
    Growth(0),
    GrowthPercentage(0.1),
    SpreadPoolCount(0),
    SpreadHeap(0),
    SpreadFlags(0),
    SpreadPool(0),
    GrowthPoolCount(0),
    GrowthHeap(0),
    GrowthFlags(0),
    GrowthPool(0),
    GrowthAllocated(0),
    SpreadAllocated(0),
    Value(0)  // m5.8
{
    // Both timers run from now with 0 left: the first logic frame grows
    // and spreads.
    SpreadTimer.Set(0);
    GrowthTimer.Set(0);
    Array.Add(this);
}

// ---- Phase 7: save games (Persist.h) ----
TiberiumClass::TiberiumClass(NoInitClass const &x) :
    AbstractTypeClass(x),
    SpreadHeap(0),
    SpreadFlags(0),
    SpreadPool(0),
    GrowthHeap(0),
    GrowthFlags(0),
    GrowthPool(0),
    GrowthAllocated(0),
    SpreadAllocated(0)
{
}

// A save's tiberium is matched by its ID in the port's list.
PERSIST_TYPE_FACTORY(TiberiumClass, RTTI_TIBERIUM, TiberiumClass::Array);

// Load 0x006E9160 / Save 0x006E93B0. The rules fields come from the INI
// files (written on save only, the image pointer as its swizzle ID); the
// timers are the run-time state. The heap pointers +0xF4..+0x118 are
// zeroed by the exe's load and rebuilt by Init_Growth 0x006E9FE0 /
// Init_Spread 0x006E9520, which LoadGame calls after Get_All.
void TiberiumClass::Persist(PersistImage &image)
{
    AbstractTypeClass::Persist(image);
    if (!image.Loading) {
        image.I32(0x98, ArrayIndex);
        image.I32(0x9C, Spread);
        image.Double(0xA0, SpreadPercentage);
        image.I32(0xA8, Growth);
        image.Double(0xB0, GrowthPercentage);
        image.I32(0xB8, Value);
        image.Ptr(0xE0, Image);
        image.I32(0xE4, ImageCount);
        image.I32(0xE8, FlatCount);
        image.I32(0xEC, SlopeCount);
    }
    Persist_Timer(image, 0x100, SpreadTimer);
    Persist_Timer(image, 0x11C, GrowthTimer);
}

// The Debris vector (+0xC4, anim types; not read by the port yet): u32
// count and 4-byte items.
bool TiberiumClass::Persist_Extra(PersistStream &stream)
{
    return Persist_Unkept_List(stream, 4);
}
// ---- end Phase 7 ----

// game.exe 0x006E8D30 (Spread, SpreadPercentage, Growth, GrowthPercentage
// and Image=)
bool TiberiumClass::Read_INI(CCINIClass &ini)
{
    if (ini.Find_Section(ID) == 0)
        return false;
    // m5.4
    Spread = ini.Get_Int(ID, "Spread", Spread);
    SpreadPercentage = ini.Get_Double(ID, "SpreadPercentage", SpreadPercentage);
    Growth = ini.Get_Int(ID, "Growth", Growth);
    GrowthPercentage = ini.Get_Double(ID, "GrowthPercentage", GrowthPercentage);
    Value = ini.Get_Int(ID, "Value", Value);  // m5.8 (+0xB8)
    int image = ini.Get_Int(ID, "Image", -1);
    if (image == -1)
        return true;
    int slot = Image_Slot(image);
    // The exe reads the slot unchecked; the port leaves a short list alone.
    Image = slot < OverlayTypeClass::Array.Count() ? OverlayTypeClass::Array[slot] : 0;
    ImageCount = 12;
    FlatCount = 12;
    if (image != 2)
        SlopeCount = 8;
    return true;
}

// game.exe 0x006E8FF0
void TiberiumClass::Read_All(CCINIClass &ini)
{
    int count = ini.Entry_Count("Tiberiums");
    for (int i = 0; i < count; i++) {
        char const *key = ini.Get_Entry("Tiberiums", i);
        char name[0x18];
        if (key == 0 || ini.Get_String("Tiberiums", key, "", name, sizeof(name)) <= 0)
            continue;
        int index = atoi(key);
        TiberiumClass *tiberium = index < Array.Count() ? Array[index] : new TiberiumClass(name);
        tiberium->Read_INI(ini);
    }
}

// game.exe 0x005DC0B0 (OverlayClass::GetTiberiumType)
int TiberiumClass::From_Overlay(int overlay)
{
    if (overlay < 0 || overlay >= OverlayTypeClass::Array.Count()
        || !OverlayTypeClass::Array[overlay]->Tiberium) {
        return -1;
    }
    for (int i = 0; i < Array.Count(); i++) {
        TiberiumClass const *tiberium = Array[i];
        if (tiberium->Image == 0)
            continue;
        int first = tiberium->Image->ArrayIndex;
        if (overlay >= first && overlay < first + tiberium->FlatCount + tiberium->SlopeCount)
            return tiberium->ArrayIndex;
    }
    RA2Log("Overlay %s not really tiberium", OverlayTypeClass::Array[overlay]->ID);
    return 0;
}

// ---------------------------------------------------------------------
// m5.4: Tiberium growth and spread. Every pass draws from Scen.Random in
// the exe's order; the keys are floats (frame numbers converted by fild /
// fstp, exact below 2^24).

// game.exe 0x00428AC0
int TiberiumClass::Map_Cell_Count(void)
{
    return (Map.MapSize.Height + 4) * Map.MapSize.Width * 2;
}

// game.exe 0x00428A90
int TiberiumClass::Map_Cell_Index(CellStruct const &cell)
{
    int x = cell.X;
    int y = cell.Y;
    int width = Map.MapSize.Width;
    return (x + y - width - 1) * width + ((x - y + width - 1) >> 1);
}

// game.exe 0x006E9FE0
void TiberiumClass::Init_Growth(void)
{
    int size = Map_Cell_Count();
    for (int i = 0; i < Array.Count(); i++) {
        TiberiumClass *tiberium = Array[i];
        Make_Heap(tiberium->GrowthHeap, tiberium->GrowthPool, tiberium->GrowthFlags,
                  tiberium->GrowthAllocated, size);
        tiberium->GrowthPoolCount = 0;
        tiberium->Rebuild_Growth();
    }
}

// game.exe 0x006E9520
void TiberiumClass::Init_Spread(void)
{
    int size = Map_Cell_Count();
    for (int i = 0; i < Array.Count(); i++) {
        TiberiumClass *tiberium = Array[i];
        Make_Heap(tiberium->SpreadHeap, tiberium->SpreadPool, tiberium->SpreadFlags,
                  tiberium->SpreadAllocated, size);
        tiberium->SpreadPoolCount = 0;
        tiberium->Rebuild_Spread();
    }
}

// game.exe 0x006EA680
void TiberiumClass::Rebuild_Growth(void)
{
    GrowthPoolCount = 0;
    GrowthHeap->Clear();
    memset(GrowthFlags, 0, GrowthHeap->Size);
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
        if (cell->Tiberium_Type() != ArrayIndex || !cell->Can_Tiberium_Grow())
            continue;
        TiberiumNode *node = Next_Node(GrowthPool, GrowthPoolCount, GrowthHeap->Size);
        node->Cell = cell->MapCoords;
        node->Time = 0.0f;
        GrowthPoolCount++;
        GrowthHeap->Insert(node);
        Set_Flag(GrowthFlags, GrowthHeap->Size, cell->MapCoords, 1);
    }
}

// game.exe 0x006E9B90
void TiberiumClass::Rebuild_Spread(void)
{
    SpreadPoolCount = 0;
    SpreadHeap->Clear();
    memset(SpreadFlags, 0, SpreadHeap->Size);
    Map.Iterator_Reset();
    for (CellClass *cell = Map.Iterator_Next(); cell != 0; cell = Map.Iterator_Next()) {
        if (cell->Tiberium_Type() != ArrayIndex || !cell->Can_Tiberium_Spread())
            continue;
        TiberiumNode *node = Next_Node(SpreadPool, SpreadPoolCount, SpreadHeap->Size);
        node->Cell = cell->MapCoords;
        node->Time = 0.0f;
        SpreadPoolCount++;
        SpreadHeap->Insert(node);
        Set_Flag(SpreadFlags, SpreadHeap->Size, cell->MapCoords, 1);
    }
}

// game.exe 0x006EA1E0
void TiberiumClass::Growth_AI(void)
{
    if (GrowthHeap == 0 || GrowthHeap->Count == 0)
        return;
    if (GrowthPercentage <= TIBERIUM_MIN_PERCENTAGE)
        return;
    int most = Ftol_Int((double)GrowthHeap->Count * GrowthPercentage);
    if (most < 5)
        most = 5;
    else if (most > 50)
        most = 50;
    int count = Abs_Int(Scen.Random.Random()) % most + 1;
    if (GrowthHeap->Count > Map_Cell_Count() - count * 2)
        Rebuild_Growth();
    TiberiumNode *node = GrowthHeap->Pop();
    if (count <= 0)
        return;
    for (int done = 0; node != 0;) {
        CellClass *cell = Map[node->Cell];
        if (cell->Tiberium_Type() == ArrayIndex) {
            cell->Grow_Tiberium();
            if (cell->OverlayData < 11) {
                TiberiumNode *again = Next_Node(GrowthPool, GrowthPoolCount, GrowthHeap->Size);
                again->Cell = node->Cell;
                // abs of the remainder here (Register_Growth: of the draw).
                int frame = Abs_Int(Scen.Random.Random() % 50) + Frame;
                again->Time = (float)frame;
                Set_Flag(GrowthFlags, GrowthHeap->Size, node->Cell, 1);
                GrowthPoolCount++;
                GrowthHeap->Insert(again);
                Register_Spread(node->Cell);
            } else {
                Set_Flag(GrowthFlags, GrowthHeap->Size, node->Cell, 0);
            }
        }
        if (++done >= count)
            return;
        node = GrowthHeap->Pop();
    }
}

// game.exe 0x006E9720
void TiberiumClass::Spread_AI(void)
{
    if (SpreadHeap == 0 || SpreadHeap->Count == 0)
        return;
    if (SpreadPercentage <= TIBERIUM_MIN_PERCENTAGE)
        return;
    int most = Ftol_Int((double)SpreadHeap->Count * SpreadPercentage);
    if (most < 5)
        most = 5;
    else if (most > 25)
        most = 25;
    int count = Abs_Int(Scen.Random.Random()) % most + 1;
    if (SpreadHeap->Count > Map_Cell_Count() - 20)
        Rebuild_Spread();
    int done = 0;
    TiberiumNode *node = SpreadHeap->Pop();
    if (count <= 0)
        return;
    while (node != 0) {
        CellClass *cell = Map[node->Cell];
        int free = 0;
        for (int dir = 0; dir < 8; dir++)
            if (cell->Adjacent_Cell(dir)->Can_Tiberium_Be_Placed(0))
                free++;
        if (free == 0) {
            Set_Flag(SpreadFlags, SpreadHeap->Size, cell->MapCoords, 0);
        } else {
            cell->Spread_Tiberium(false);
            done++;
            if (free > 1) {
                TiberiumNode *again = Next_Node(SpreadPool, SpreadPoolCount, SpreadHeap->Size);
                again->Cell = cell->MapCoords;
                again->Time = 0.0f;
                SpreadPoolCount++;
                SpreadHeap->Insert(again);
                Set_Flag(SpreadFlags, SpreadHeap->Size, cell->MapCoords, 1);
            }
        }
        if (done >= count)
            return;
        node = SpreadHeap->Pop();
    }
}

// game.exe 0x006EA880
void TiberiumClass::Register_Growth(CellStruct const &where)
{
    if (GrowthHeap == 0)
        return;
    CellStruct cell = where;
    if (Map[cell]->OverlayData >= 11)
        return;
    if (GrowthPoolCount > Map_Cell_Count() - 10)
        Rebuild_Growth();
    TiberiumNode *node = Next_Node(GrowthPool, GrowthPoolCount, GrowthHeap->Size);
    node->Cell = cell;
    int frame = Abs_Int(Scen.Random.Random()) % 50 + Frame;
    node->Time = (float)frame;
    GrowthPoolCount++;
    GrowthHeap->Insert(node);
    Set_Flag(GrowthFlags, GrowthHeap->Size, cell, 1);
}

// game.exe 0x006E9DD0. The flag is not checked again after a rebuild (as
// in the exe: the cell can go in twice).
void TiberiumClass::Register_Spread(CellStruct const &where)
{
    if (SpreadHeap == 0)
        return;
    CellStruct cell = where;
    if (!Map[cell]->Can_Tiberium_Spread() || Get_Flag(SpreadFlags, SpreadHeap->Size, cell))
        return;
    if (SpreadPoolCount >= Map_Cell_Count() - 20)
        Rebuild_Spread();
    TiberiumNode *node = Next_Node(SpreadPool, SpreadPoolCount, SpreadHeap->Size);
    node->Cell = cell;
    int frame = Abs_Int(Scen.Random.Random()) % 50 + Frame;
    node->Time = (float)frame;
    SpreadPoolCount++;
    SpreadHeap->Insert(node);
    Set_Flag(SpreadFlags, SpreadHeap->Size, cell, 1);
}

// game.exe 0x006E9F20 and 0x006E9490 (inferred names): LogicClass::AI's
// Tiberium step. With growth on (Scen +0x222A) every tiberium whose growth
// timer ran out grows and restarts it with Growth frames (times 0.3 with
// Scen.Special IsTGrowth, chopped); then every one whose spread timer ran
// out spreads and restarts it with Spread frames.
void Logic_Tiberium_AI(void)
{
    if (Scen.TiberiumGrowthEnabled) {
        for (int i = 0; i < TiberiumClass::Array.Count(); i++) {
            TiberiumClass *tiberium = TiberiumClass::Array[i];
            if (tiberium->GrowthTimer.Remaining() != 0)
                continue;
            tiberium->Growth_AI();
            double scale = (Scen.Special & SPECIAL_TGROWTH) != 0 ? 0.3 : 1.0;
            tiberium->GrowthTimer.Set(Ftol_Int((double)tiberium->Growth * scale));
        }
    }
    if (Scen.TiberiumGrowthEnabled) {
        for (int i = 0; i < TiberiumClass::Array.Count(); i++) {
            TiberiumClass *tiberium = TiberiumClass::Array[i];
            if (tiberium->SpreadTimer.Remaining() != 0)
                continue;
            tiberium->Spread_AI();
            tiberium->SpreadTimer.Set(tiberium->Spread);
        }
    }
}

// game.exe 0x006E406A..0x006E40B6 (TerrainClass::AI): an ore mine halfway
// through its animation spreads ore from its cell (SpreadTiberium(true)).
void Terrain_Spread_Tiberium(TerrainClass *terrain)
{
    CellStruct cell = Coord_Cell(terrain->Coord);
    Map[cell]->Spread_Tiberium(true);
}
// ---- end m5.4 ----

// --- m5.8 economy ---

// game.exe 0x006E9D90
void TiberiumClass::Clear_Spread_Flags(CellStruct const &cell)
{
    for (int i = 0; i < Array.Count(); i++) {
        TiberiumClass *t = Array[i];
        if (t->SpreadHeap != 0 && t->SpreadFlags != 0)
            Set_Flag(t->SpreadFlags, t->SpreadHeap->Size, cell, 0);
    }
}

bool TiberiumClass::Spread_Flag(CellStruct const &cell) const
{
    if (SpreadHeap == 0 || SpreadFlags == 0)
        return false;
    return Get_Flag(SpreadFlags, SpreadHeap->Size, cell);
}
// --- end m5.8 ---
