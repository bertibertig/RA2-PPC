// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// TypeList<T>: the growable vector game.exe 1.006 keeps its type heaps in
// (DynamicVectorClass<T *>: vtable, Vector at +0x04, VectorMax +0x08,
// IsAllocated +0x0C, ActiveCount +0x10, GrowthStep +0x14) and the type
// lists of the INI readers in (TypeList<T>, a DynamicVectorClass). Only
// what the port uses: append in order (the order is the type index the
// simulation uses), find, remove, clear. Hand-written for the port.

#ifndef RA2_TYPELIST_H
#define RA2_TYPELIST_H

#include <stdlib.h>
#include <string.h>

template<class T>
class TypeList
{
public:
    TypeList(void) : Vector(0), Max(0), Active(0) {}
    ~TypeList(void) { free(Vector); }

    TypeList(TypeList const &other) : Vector(0), Max(0), Active(0) { *this = other; }
    TypeList &operator=(TypeList const &other)
    {
        if (this != &other) {
            Clear();
            for (int i = 0; i < other.Active; i++)
                Add(other.Vector[i]);
        }
        return *this;
    }

    int Count(void) const { return Active; }
    T &operator[](int index) { return Vector[index]; }
    T const &operator[](int index) const { return Vector[index]; }

    // DynamicVectorClass::Add: at the end; the growth step does not matter
    // for the order.
    int Add(T const &item)
    {
        if (Active >= Max) {
            int max = Max < 16 ? 16 : Max * 2;
            T *vector = (T *)realloc(Vector, sizeof(T) * (size_t)max);
            if (vector == 0)
                return -1;
            Vector = vector;
            Max = max;
        }
        Vector[Active] = item;
        return Active++;
    }

    int Index_Of(T const &item) const
    {
        for (int i = 0; i < Active; i++)
            if (Vector[i] == item)
                return i;
        return -1;
    }

    // DynamicVectorClass::Delete: the later items move down by one.
    bool Remove(T const &item)
    {
        int index = Index_Of(item);
        if (index < 0)
            return false;
        memmove(Vector + index, Vector + index + 1, sizeof(T) * (size_t)(Active - index - 1));
        Active--;
        return true;
    }

    // The item at `index`; the later ones move up by one (LayerClass's
    // sorted insert 0x00534980).
    bool Insert(int index, T const &item)
    {
        if (Add(item) < 0)
            return false;
        memmove(Vector + index + 1, Vector + index, sizeof(T) * (size_t)(Active - 1 - index));
        Vector[index] = item;
        return true;
    }

    void Clear(void) { Active = 0; }

    // ---- Phase 5 m5.1 ----
    // DynamicVectorClass::Delete by index: the later items move down.
    void Delete(int index)
    {
        if (index < 0 || index >= Active)
            return;
        memmove(Vector + index, Vector + index + 1, sizeof(T) * (size_t)(Active - index - 1));
        Active--;
    }
    // ---- end m5.1 ----

private:
    T *Vector;
    int Max;
    int Active;
};

#endif
