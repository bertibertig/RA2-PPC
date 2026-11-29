// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The Mac build's operator new/delete. Retro68's malloc is one NewPtr per
// block, and the Memory Manager places a non-relocatable block by walking
// the heap from its bottom: with the tens of thousands of small blocks
// the game keeps (the type classes, INI entries, a map's 20,000 cells)
// every further block costs a walk over all of them. On the PowerBook G3
// Set_Map_Dimensions alone took about 580 s that way (2026-11-29). The
// exe ran on the Windows heap, which has no such cost, so this is port
// infrastructure, not game code (as Siedler 4 PPC's lua_alloc.c).
//
// Blocks up to 1 KB come from free lists per 16-byte size class, carved
// from 256 KB chunks that are never returned; larger ones go to malloc.
// Each block has an 8-byte header holding its class (0: malloc), so the
// user part stays 8-byte aligned. Not interrupt safe: the Sound Manager
// callbacks never allocate. Mac build only (the host keeps glibc's).

#include <new>
#include <stdlib.h>

namespace {

enum {
    GRAIN = 16,
    CLASSES = 64,       // 16 .. 1024 bytes
    HEADER = 8,
    CHUNK = 0x40000
};

union FreeBlock {
    FreeBlock *Next;
    double Align;
};

FreeBlock *FreeList[CLASSES + 1];
unsigned char *Chunk;
size_t ChunkLeft;

void *From_Chunk(size_t size)
{
    if (ChunkLeft < size) {
        Chunk = (unsigned char *)malloc(CHUNK);
        if (Chunk == 0) {
            ChunkLeft = 0;
            return 0;
        }
        ChunkLeft = CHUNK;
    }
    void *block = Chunk;
    Chunk += size;
    ChunkLeft -= size;
    return block;
}

void *Pool_Alloc(size_t size)
{
    size_t kind = (size + GRAIN - 1) / GRAIN;
    if (kind == 0)
        kind = 1;
    unsigned char *block;
    if (kind > CLASSES) {
        block = (unsigned char *)malloc(size + HEADER);
        kind = 0;
    } else if (FreeList[kind] != 0) {
        block = (unsigned char *)FreeList[kind];
        FreeList[kind] = FreeList[kind]->Next;
    } else {
        block = (unsigned char *)From_Chunk(kind * GRAIN + HEADER);
    }
    if (block == 0)
        return 0;
    *(size_t *)block = kind;
    return block + HEADER;
}

void Pool_Free(void *pointer)
{
    if (pointer == 0)
        return;
    unsigned char *block = (unsigned char *)pointer - HEADER;
    size_t kind = *(size_t *)block;
    if (kind == 0 || kind > CLASSES) {
        free(block);
        return;
    }
    FreeBlock *node = (FreeBlock *)block;
    node->Next = FreeList[kind];
    FreeList[kind] = node;
}

} // namespace

void *operator new(size_t size)
{
    void *p = Pool_Alloc(size);
    if (p == 0)
        throw std::bad_alloc();
    return p;
}

void *operator new[](size_t size)
{
    void *p = Pool_Alloc(size);
    if (p == 0)
        throw std::bad_alloc();
    return p;
}

void *operator new(size_t size, std::nothrow_t const &) throw()
{
    return Pool_Alloc(size);
}

void *operator new[](size_t size, std::nothrow_t const &) throw()
{
    return Pool_Alloc(size);
}

void operator delete(void *pointer) throw()
{
    Pool_Free(pointer);
}

void operator delete[](void *pointer) throw()
{
    Pool_Free(pointer);
}

void operator delete(void *pointer, size_t) throw()
{
    Pool_Free(pointer);
}

void operator delete[](void *pointer, size_t) throw()
{
    Pool_Free(pointer);
}
