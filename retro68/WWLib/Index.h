// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// IndexClass<T>: the ID -> value table INIClass keeps for its sections and
// for each section's entries (game.exe 1.006, INISection* instance 0x00510FF0
// Is_Present, 0x00511090 Fetch, 0x00511280 Search, 0x005113B0 search core;
// INIEntry* instance 0x00510D00 Add_Index, 0x00510DD0 Is_Present, 0x00510E70
// Fetch, 0x00510F10 Remove, 0x00511150 Search, 0x005111D0 Set_Size,
// 0x00511330 search core; compare 0x00511300/0x00511380). Same behaviour as
// in the exe: duplicates are allowed, the table is sorted lazily with the
// exe's qsort, the last hit is cached ("Archive") and checked before
// sorting, and the binary search returns whichever equal entry it meets.

#ifndef WWLIB_INDEX_H
#define WWLIB_INDEX_H

#include "Wwqsort.h"

#include <string.h>

template <class T>
class IndexClass
{
public:
    struct NodeElement {
        int ID;
        T Data;
    };

    IndexClass(void) : IndexTable(0), IndexCount(0), IndexSize(0), IsSorted(false), Archive(0) {}
    ~IndexClass(void) { Clear(); }

    bool Add_Index(int id, T data);
    bool Remove_Index(int id);
    bool Is_Present(int id);
    T Fetch_Index(int id);
    int Count(void) const { return IndexCount; }
    void Clear(void);
    bool Set_Size(int newsize);
    // The binary search alone (sorts first if needed), no cache.
    NodeElement *Search_For_Node(int id);

private:
    NodeElement *IndexTable;    // +0x00
    int IndexCount;             // +0x04
    int IndexSize;              // +0x08
    bool IsSorted;              // +0x0C
    NodeElement *Archive;       // +0x10

    void Sort(void);
    static int Compare(void const *a, void const *b);
    static NodeElement *Binary_Search(NodeElement *base, int n, int id);

    IndexClass(IndexClass const &);
    IndexClass &operator=(IndexClass const &);
};

template <class T>
void IndexClass<T>::Clear(void)
{
    delete[] IndexTable;
    IndexTable = 0;
    IndexCount = 0;
    IndexSize = 0;
    IsSorted = false;
    Archive = 0;
}

// game.exe 0x005111D0
template <class T>
bool IndexClass<T>::Set_Size(int newsize)
{
    if (newsize < 0) {
        return false;
    }
    NodeElement *table = new NodeElement[IndexSize + newsize];
    for (int i = 0; i < IndexCount; i++) {
        table[i] = IndexTable[i];
    }
    delete[] IndexTable;
    IndexTable = table;
    IndexSize += newsize;
    Archive = 0;
    return true;
}

// game.exe 0x00510D00
template <class T>
bool IndexClass<T>::Add_Index(int id, T data)
{
    if (IndexSize < IndexCount + 1) {
        int grow = (IndexSize == 0) ? 10 : IndexSize;
        if (!Set_Size(grow)) {
            return false;
        }
    }
    IndexTable[IndexCount].ID = id;
    IndexTable[IndexCount].Data = data;
    IsSorted = false;
    IndexCount++;
    return true;
}

// game.exe 0x00511300 / 0x00511380
template <class T>
int IndexClass<T>::Compare(void const *a, void const *b)
{
    int ia = ((NodeElement const *)a)->ID;
    int ib = ((NodeElement const *)b)->ID;
    if (ia == ib) {
        return 0;
    }
    return (ia > ib) ? 1 : -1;
}

template <class T>
void IndexClass<T>::Sort(void)
{
    WW_qsort(IndexTable, IndexCount, sizeof(NodeElement), Compare);
    Archive = 0;
    IsSorted = true;
}

// game.exe 0x00511330 / 0x005113B0
template <class T>
typename IndexClass<T>::NodeElement *IndexClass<T>::Binary_Search(NodeElement *base, int n, int id)
{
    while (n > 0) {
        int half = n / 2;
        NodeElement *mid = base + half;
        if (mid->ID <= id) {
            if (mid->ID == id) {
                return mid;
            }
            base = mid + 1;
            n = n - 1 - half;
        } else {
            n = half;
        }
    }
    return 0;
}

// game.exe 0x00511150 / 0x00511280
template <class T>
typename IndexClass<T>::NodeElement *IndexClass<T>::Search_For_Node(int id)
{
    if (IndexCount == 0) {
        return 0;
    }
    if (!IsSorted) {
        Sort();
    }
    return Binary_Search(IndexTable, IndexCount, id);
}

// game.exe 0x00510DD0 / 0x00510FF0
template <class T>
bool IndexClass<T>::Is_Present(int id)
{
    if (IndexCount == 0) {
        return false;
    }
    if (Archive != 0 && Archive->ID == id) {
        return true;
    }
    NodeElement *node = Search_For_Node(id);
    if (node == 0) {
        return false;
    }
    Archive = node;
    return true;
}

// game.exe 0x00510E70 / 0x00511090; a miss returns T() (the exe returns
// a static zero, 0x00B2B630 / 0x00B2B62C).
template <class T>
T IndexClass<T>::Fetch_Index(int id)
{
    if (Is_Present(id)) {
        return Archive->Data;
    }
    return T();
}

// game.exe 0x00510F10 (also inlined into INIClass::Clear and Put_String)
template <class T>
bool IndexClass<T>::Remove_Index(int id)
{
    NodeElement *node = Search_For_Node(id);
    if (node == 0) {
        return false;
    }
    int index = (int)(node - IndexTable);
    for (int i = index + 1; i < IndexCount; i++) {
        IndexTable[i - 1] = IndexTable[i];
    }
    IndexCount--;
    IndexTable[IndexCount].ID = 0;
    IndexTable[IndexCount].Data = T();
    Archive = 0;
    return true;
}

#endif
