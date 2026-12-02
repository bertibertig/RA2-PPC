// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The Mac build's allocator: operator new/delete and C's malloc family.
// Retro68's malloc (libretro/malloc.c) is one NewPtr per block, and the
// Memory Manager places a non-relocatable block by walking the heap from
// its bottom: with the hundreds of thousands of small blocks the game
// keeps (the type classes, the INI keys and values strdup makes, a map's
// 20,000 cells) every further block costs a walk over all of them. On the
// PowerBook G3 Set_Map_Dimensions alone took about 580 s that way, and
// with only operator new pooled the skirmish load still took ~110 s, most
// of it in NewPtr for the INI strings and the files' buffers (2026-11-29,
// docs/findings.md "Load time on the G3"). The exe ran on the Windows heap,
// which has no such cost, so this is port infrastructure, not game code
// (as Siedler 4 PPC's lua_alloc.c).
//
// Blocks up to 1 KB come from free lists per 16-byte size class, carved
// from 256 KB chunks that are never returned; larger ones are a NewPtr
// each (few enough that the heap walk stays short). Each block has an
// 8-byte header (size class or byte size, and a tag), so the user part
// stays 8-byte aligned. A pointer without the tag (a NewPtr someone hands
// to free) goes to DisposePtr. Not interrupt safe, like NewPtr: the Sound
// Manager callbacks never allocate. Mac build only (the host keeps
// glibc's). Defining every function of libretro's malloc.o keeps that
// object out of the link.

#include <new>
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include <reent.h>
#include <MacMemory.h>

#include "ra2_platform.h"

namespace {

enum {
    GRAIN = 16,
    CLASSES = 64,       // 16 .. 1024 bytes
    HEADER = 8,
    CHUNK = 0x40000
};

// Upper 16 bits of the header's second word; the lower 16 bits hold the
// size class (0: a NewPtr block whose byte size is in the first word).
const unsigned long TAG = 0x52A20000UL;

struct Header {
    unsigned long Size;     // class: its capacity; NewPtr: requested size
    unsigned long Tag;
};

union FreeBlock {
    FreeBlock *Next;
    double Align;
};

FreeBlock *FreeList[CLASSES + 1];
unsigned char *Chunk;
size_t ChunkLeft;

// The pool's book-keeping for RA2LogMemory: the chunks taken from the
// Memory Manager, the bytes of small blocks in use, the bytes of large
// blocks in use, and the last request that failed.
unsigned long ChunkBytes;
unsigned long SmallInUse;
unsigned long LargeInUse;
unsigned long FailedSize;

void *From_Chunk(size_t size)
{
    if (ChunkLeft < size) {
        // The rest of the old chunk is lost (at most 1 KB per chunk).
        Chunk = (unsigned char *)NewPtr(CHUNK);
        if (Chunk == 0) {
            ChunkLeft = 0;
            return 0;
        }
        ChunkLeft = CHUNK;
        ChunkBytes += CHUNK;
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
        if (size > 0x7FFFFFF0UL)
            return 0;
        block = (unsigned char *)NewPtr((Size)(size + HEADER));
        kind = 0;
    } else if (FreeList[kind] != 0) {
        block = (unsigned char *)FreeList[kind];
        FreeList[kind] = FreeList[kind]->Next;
    } else {
        block = (unsigned char *)From_Chunk(kind * GRAIN + HEADER);
    }
    if (block == 0) {
        FailedSize = (unsigned long)size;
        return 0;
    }
    if (kind)
        SmallInUse += (unsigned long)(kind * GRAIN + HEADER);
    else
        LargeInUse += (unsigned long)(size + HEADER);
    Header *header = (Header *)block;
    header->Size = kind ? (unsigned long)(kind * GRAIN) : (unsigned long)size;
    header->Tag = TAG | (unsigned long)kind;
    return block + HEADER;
}

Header *Header_Of(void *pointer)
{
    Header *header = (Header *)((unsigned char *)pointer - HEADER);
    if ((header->Tag & 0xFFFF0000UL) != TAG || (header->Tag & 0xFFFFUL) > CLASSES)
        return 0;
    return header;
}

void Pool_Free(void *pointer)
{
    if (pointer == 0)
        return;
    Header *header = Header_Of(pointer);
    if (header == 0) {
        DisposePtr((Ptr)pointer);
        return;
    }
    size_t kind = header->Tag & 0xFFFFUL;
    header->Tag = 0;
    if (kind == 0) {
        LargeInUse -= (unsigned long)(header->Size + HEADER);
        DisposePtr((Ptr)header);
        return;
    }
    SmallInUse -= (unsigned long)(kind * GRAIN + HEADER);
    FreeBlock *node = (FreeBlock *)header;
    node->Next = FreeList[kind];
    FreeList[kind] = node;
}

void *Pool_Realloc(void *pointer, size_t size)
{
    if (pointer == 0)
        return Pool_Alloc(size);
    if (size == 0) {
        Pool_Free(pointer);
        return 0;
    }
    Header *header = Header_Of(pointer);
    size_t old = header ? header->Size : (size_t)GetPtrSize((Ptr)pointer);
    if (header != 0 && (header->Tag & 0xFFFFUL) != 0 && size <= old)
        return pointer;
    void *fresh = Pool_Alloc(size);
    if (fresh == 0)
        return 0;
    memcpy(fresh, pointer, size < old ? size : old);
    Pool_Free(pointer);
    return fresh;
}

} // namespace

extern "C" {

void *_malloc_r(struct _reent *reent, size_t size)
{
    void *p = Pool_Alloc(size);
    if (p == 0)
        reent->_errno = ENOMEM;
    return p;
}

void *_calloc_r(struct _reent *reent, size_t count, size_t size)
{
    size_t total = count * size;
    if (size != 0 && total / size != count) {
        reent->_errno = ENOMEM;
        return 0;
    }
    void *p = Pool_Alloc(total);
    if (p == 0)
        reent->_errno = ENOMEM;
    else
        memset(p, 0, total);
    return p;
}

void _free_r(struct _reent *, void *pointer)
{
    Pool_Free(pointer);
}

void *_realloc_r(struct _reent *reent, void *pointer, size_t size)
{
    void *p = Pool_Realloc(pointer, size);
    if (p == 0 && size != 0)
        reent->_errno = ENOMEM;
    return p;
}

void *malloc(size_t size)
{
    return _malloc_r(_REENT, size);
}

void free(void *pointer)
{
    Pool_Free(pointer);
}

void *realloc(void *pointer, size_t size)
{
    return _realloc_r(_REENT, pointer, size);
}

void *calloc(size_t count, size_t size)
{
    return _calloc_r(_REENT, count, size);
}

// libretro's: the alignment is ignored (8 bytes; nothing asks for more).
void *memalign(size_t, size_t size)
{
    return malloc(size);
}

void referenceMyMalloc(void) {}

// The Memory Manager's view (free, largest block) and the pool's: the
// chunk bytes, the small blocks in use (the rest of the chunks sits on the
// free lists, usable only by blocks of its size class), the large blocks.
void RA2LogMemory(const char *where)
{
    RA2LogAlways("memory: %s: free %ld KB, max block %ld KB; pool chunks %lu KB, small in use %lu KB, "
                 "large in use %lu KB",
                 where, (long)(FreeMem() / 1024), (long)(MaxBlock() / 1024), ChunkBytes / 1024,
                 SmallInUse / 1024, LargeInUse / 1024);
}

// A request the Memory Manager could not satisfy: said in the log before
// operator new throws (options.cfg log_flush=line keeps it after a crash).
static void Out_Of_Memory(size_t size)
{
    RA2LogAlways("memory: out of memory: %lu bytes (free %ld KB, max block %ld KB, small in use %lu KB, "
                 "large in use %lu KB)",
                 (unsigned long)size, (long)(FreeMem() / 1024), (long)(MaxBlock() / 1024), SmallInUse / 1024,
                 LargeInUse / 1024);
}

} // extern "C"

void *operator new(size_t size)
{
    void *p = Pool_Alloc(size);
    if (p == 0) {
        Out_Of_Memory(size);
        throw std::bad_alloc();
    }
    return p;
}

void *operator new[](size_t size)
{
    void *p = Pool_Alloc(size);
    if (p == 0) {
        Out_Of_Memory(size);
        throw std::bad_alloc();
    }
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
