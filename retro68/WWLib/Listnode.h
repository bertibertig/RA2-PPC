//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection
//
// Modified for RA2 PPC: EA's LISTNODE.H as game.exe 1.006 has it: the node
// has a vtable (GenericNode__vftable; +4 next, +8 prev) and a virtual
// destructor that unlinks. Is_Valid's "this != NULL" test is done by the
// static Valid() so the compiler cannot drop it.

#ifndef WWLIB_LISTNODE_H
#define WWLIB_LISTNODE_H

class GenericList;

class GenericNode
{
public:
    GenericNode(void) : NextNode(0), PrevNode(0) {}
    virtual ~GenericNode(void) { Unlink(); }

    void Unlink(void)
    {
        if (NextNode != 0 && PrevNode != 0) {
            PrevNode->NextNode = NextNode;
            NextNode->PrevNode = PrevNode;
            PrevNode = 0;
            NextNode = 0;
        }
    }
    void Link(GenericNode *node)
    {
        node->Unlink();
        node->NextNode = NextNode;
        node->PrevNode = this;
        if (NextNode != 0) {
            NextNode->PrevNode = node;
        }
        NextNode = node;
    }
    GenericNode *Next(void) const { return NextNode; }
    GenericNode *Prev(void) const { return PrevNode; }
    static bool Valid(GenericNode const *node)
    {
        return node != 0 && node->NextNode != 0 && node->PrevNode != 0;
    }
    bool Is_Valid(void) const { return Valid(this); }

protected:
    GenericNode *NextNode;
    GenericNode *PrevNode;

private:
    GenericNode(GenericNode const &);
    GenericNode &operator=(GenericNode const &);
};

class GenericList
{
public:
    GenericList(void) { FirstNode.Link(&LastNode); }
    virtual ~GenericList(void) {}

    GenericNode *First(void) const { return FirstNode.Next(); }
    GenericNode *Last(void) const { return LastNode.Prev(); }
    bool Is_Empty(void) const { return !GenericNode::Valid(FirstNode.Next()); }
    void Add_Head(GenericNode *node) { FirstNode.Link(node); }
    void Add_Tail(GenericNode *node) { LastNode.Prev()->Link(node); }
    void Delete(void)
    {
        while (GenericNode::Valid(FirstNode.Next())) {
            delete FirstNode.Next();
        }
    }

protected:
    GenericNode FirstNode;
    GenericNode LastNode;

private:
    GenericList(GenericList const &);
    GenericList &operator=(GenericList const &);
};

template <class T>
class Node : public GenericNode
{
public:
    T *Next(void) const { return (T *)GenericNode::Next(); }
    T *Prev(void) const { return (T *)GenericNode::Prev(); }
};

template <class T>
class List : public GenericList
{
public:
    T *First(void) const { return (T *)GenericList::First(); }
    T *Last(void) const { return (T *)GenericList::Last(); }
};

#endif
