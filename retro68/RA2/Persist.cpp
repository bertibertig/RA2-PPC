// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Save game persistence (see Persist.h): the stream, the x86 image
// accessors, the swizzle manager (SwizzleManagerClass, game.exe 0x0069FB10
// .. 0x0069FDC0, SwizzleManager.cpp) and the class table.

#include "Persist.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "CoordTypes.h"
#include "Lzo.h"
#include "ra2_platform.h"

typedef char Persist_Pointer_Is_32_Bit[sizeof(void *) == 4 ? 1 : -1];

void Persist_Log(char const *format, ...)
{
    char line[512];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    RA2Log("Persist: %s", line);
}

// ---------------------------------------------------------------------
// PersistStream

PersistStream::PersistStream(bool loading) :
    Loading(loading), Failed(false), Data(0), Size(0), Capacity(0), Position(0), Packed(false), WindowStart(0),
    Window(0), Source(0), SourceSize(0), Blocks(0), BlockCount(0), Out(0), OutSize(0), OutCapacity(0)
{
}

PersistStream::~PersistStream(void)
{
    free(Data);
    free(Blocks);
    free(Out);
}

static unsigned Get_LE32(unsigned char const *p)
{
    return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24);
}

static void Put_LE32(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

enum { PACK_BLOCK = 0x10000 };

bool PersistStream::Open_Packed(unsigned char const *contents, unsigned size)
{
    Packed = true;
    Source = contents;
    SourceSize = size;
    Data = (unsigned char *)malloc(PACK_BLOCK);
    if (Data == 0)
        return false;
    Capacity = PACK_BLOCK;
    unsigned count = 0;
    for (unsigned at = 0; at + 8 <= size; at += 8 + Get_LE32(contents + at))
        count++;
    Blocks = (unsigned *)malloc(sizeof(unsigned) * (count ? count : 1));
    if (Blocks == 0)
        return false;
    BlockCount = 0;
    for (unsigned at = 0; at + 8 <= size; at += 8 + Get_LE32(contents + at)) {
        if (Get_LE32(contents + at) > size - at - 8) {
            Persist_Log("CONTENTS block of %u bytes past the end", Get_LE32(contents + at));
            return false;
        }
        Blocks[BlockCount++] = at;
    }
    if (BlockCount == 0)
        return false;
    // Every block but the last holds 65,536 bytes; the last one's header
    // may claim as much while its LZO data ends early (ALL01T.sav).
    if (!Load_Block(BlockCount - 1))
        return false;
    Size = (BlockCount - 1) * PACK_BLOCK + Window;
    Position = 0;
    return Load_Block(0);
}

bool PersistStream::Load_Block(unsigned index)
{
    if (index >= BlockCount)
        return false;
    unsigned at = Blocks[index];
    unsigned got = 0;
    LZO1X_Decompress(Source + at + 8, Get_LE32(Source + at), Data, &got, PACK_BLOCK);
    if (index + 1 < BlockCount && got != PACK_BLOCK) {
        Persist_Log("CONTENTS block %u unpacks to %u bytes", index, got);
        Window = 0;
        return false;
    }
    WindowStart = index * PACK_BLOCK;
    Window = got;
    return true;
}

void PersistStream::Begin_Packed(void)
{
    Packed = true;
    Data = (unsigned char *)malloc(PACK_BLOCK);
    Capacity = Data != 0 ? PACK_BLOCK : 0;
    if (Data == 0) {
        Persist_Log("out of memory (%u bytes)", (unsigned)PACK_BLOCK);
        Failed = true;
    }
    WindowStart = 0;
    Window = 0;
}

bool PersistStream::Flush_Block(void)
{
    if (Window == 0)
        return true;
    unsigned need = OutSize + 8 + Window + Window / 16 + 67;
    if (need > OutCapacity) {
        unsigned capacity = OutCapacity ? OutCapacity : 1u << 18;
        while (capacity < need)
            capacity += capacity / 2;
        unsigned char *out = (unsigned char *)realloc(Out, capacity);
        if (out == 0) {
            Persist_Log("out of memory (%u bytes of packed state)", capacity);
            Failed = true;
            return false;
        }
        Out = out;
        OutCapacity = capacity;
    }
    unsigned clen = LZO1X_Compress(Data, Window, Out + OutSize + 8);
    Put_LE32(Out + OutSize, clen);
    Put_LE32(Out + OutSize + 4, Window);
    OutSize += 8 + clen;
    WindowStart += Window;
    Window = 0;
    return true;
}

bool PersistStream::Finish_Packed(unsigned char **contents, unsigned *size)
{
    if (Failed || !Flush_Block())
        return false;
    *contents = Out;
    *size = OutSize;
    Out = 0;
    OutSize = OutCapacity = 0;
    return true;
}

bool PersistStream::Read(void *buffer, unsigned size)
{
    if (Failed || Position + size > Size || Position + size < Position) {
        if (!Failed)
            Persist_Log("read of %u bytes past the end (at %u of %u)", size, Position, Size);
        Failed = true;
        memset(buffer, 0, size);
        return false;
    }
    if (!Packed) {
        memcpy(buffer, Data + Position, size);
        Position += size;
        return true;
    }
    unsigned char *to = (unsigned char *)buffer;
    while (size > 0) {
        if (Position < WindowStart || Position >= WindowStart + Window) {
            if (!Load_Block(Position / PACK_BLOCK)) {
                Failed = true;
                memset(to, 0, size);
                return false;
            }
        }
        unsigned offset = Position - WindowStart;
        unsigned n = Window - offset < size ? Window - offset : size;
        memcpy(to, Data + offset, n);
        to += n;
        size -= n;
        Position += n;
    }
    return true;
}

bool PersistStream::Peek(unsigned position, void *buffer, unsigned size)
{
    if (!Loading || position + size > Size || position + size < position)
        return false;
    unsigned saved = Position;
    bool failed = Failed;
    Failed = false;
    Position = position;
    bool ok = Read(buffer, size);
    Position = saved;
    Failed = failed;
    return ok;
}

bool PersistStream::Write(void const *buffer, unsigned size)
{
    if (Failed)
        return false;
    if (Packed) {
        unsigned char const *from = (unsigned char const *)buffer;
        while (size > 0) {
            unsigned n = PACK_BLOCK - Window < size ? PACK_BLOCK - Window : size;
            memcpy(Data + Window, from, n);
            Window += n;
            Size += n;
            from += n;
            size -= n;
            if (Window == PACK_BLOCK && !Flush_Block())
                return false;
        }
        return true;
    }
    if (Size + size > Capacity) {
        unsigned capacity = Capacity ? Capacity : 1u << 20;
        while (capacity < Size + size)
            capacity *= 2;
        unsigned char *data = (unsigned char *)realloc(Data, capacity);
        if (data == 0) {
            Persist_Log("out of memory (%u bytes)", capacity);
            Failed = true;
            return false;
        }
        Data = data;
        Capacity = capacity;
    }
    memcpy(Data + Size, buffer, size);
    Size += size;
    return true;
}

bool PersistStream::Skip(unsigned size)
{
    if (Loading) {
        if (Failed || Position + size > Size) {
            Failed = true;
            return false;
        }
        Position += size;
        return true;
    }
    unsigned char zero[64];
    memset(zero, 0, sizeof(zero));
    while (size > 0) {
        unsigned n = size < sizeof(zero) ? size : (unsigned)sizeof(zero);
        if (!Write(zero, n))
            return false;
        size -= n;
    }
    return true;
}

bool PersistStream::U32(unsigned &value)
{
    unsigned char b[4];
    if (Loading) {
        if (!Read(b, 4))
            return false;
        value = (unsigned)b[0] | ((unsigned)b[1] << 8) | ((unsigned)b[2] << 16) | ((unsigned)b[3] << 24);
        return true;
    }
    b[0] = (unsigned char)value;
    b[1] = (unsigned char)(value >> 8);
    b[2] = (unsigned char)(value >> 16);
    b[3] = (unsigned char)(value >> 24);
    return Write(b, 4);
}

bool PersistStream::I32(int &value)
{
    unsigned v = (unsigned)value;
    bool ok = U32(v);
    value = (int)v;
    return ok;
}

bool PersistStream::I32(long &value)
{
    unsigned v = (unsigned)value;
    bool ok = U32(v);
    value = (long)(int)v;
    return ok;
}

bool PersistStream::I16(short &value)
{
    unsigned char b[2];
    if (Loading) {
        if (!Read(b, 2))
            return false;
        value = (short)((unsigned)b[0] | ((unsigned)b[1] << 8));
        return true;
    }
    b[0] = (unsigned char)value;
    b[1] = (unsigned char)((unsigned short)value >> 8);
    return Write(b, 2);
}

bool PersistStream::U8(unsigned char &value)
{
    return Bytes(&value, 1);
}

bool PersistStream::Bool(bool &value)
{
    unsigned char b = value ? 1 : 0;
    bool ok = U8(b);
    value = b != 0;
    return ok;
}

bool PersistStream::Ptr(void **slot)
{
    unsigned id = Loading ? 0 : Swizzle_Id(*slot);
    if (!U32(id))
        return false;
    if (Loading) {
        *slot = (void *)(size_t)id;
        Swizzle_Request(slot);
    }
    return true;
}

// ---------------------------------------------------------------------
// PersistImage

bool PersistImage::In_Range(int offset, int size) const
{
    if (offset < 0 || offset + size > Size) {
        Persist_Log("image access +0x%X (%d bytes) outside the %d-byte image", offset, size, Size);
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------
// RA2_PERSIST_TRACE (port only, m9.4): which fields the classes touch.

namespace {

struct TraceEntry {
    char const *Class;
    int Offset;
    int Size;  // the widest access; 0x1000 added: a pointer (Ptr)
};
TraceEntry *Traces = 0;
int *TraceNext = 0;
int TraceCount = 0, TraceMax = 0;
int TraceOn = -1;
int const TraceBuckets = 8192;
int TraceHeads[TraceBuckets];

void Trace(char const *cls, int offset, int size)
{
    if (TraceOn < 0) {
        char const *value = RA2GetEnv("RA2_PERSIST_TRACE");
        TraceOn = value != 0 && *value == '1' ? 1 : 0;
        for (int i = 0; i < TraceBuckets; i++)
            TraceHeads[i] = -1;
    }
    if (TraceOn == 0 || cls == 0)
        return;
    unsigned h = (unsigned)offset * 31u;
    for (char const *c = cls; *c; c++)
        h = h * 131u + (unsigned char)*c;
    h &= TraceBuckets - 1;
    for (int i = TraceHeads[h]; i >= 0; i = TraceNext[i])
        if (Traces[i].Offset == offset && strcmp(Traces[i].Class, cls) == 0) {
            int wide = (Traces[i].Size & 0xFFF) > (size & 0xFFF) ? (Traces[i].Size & 0xFFF) : (size & 0xFFF);
            Traces[i].Size = wide | ((Traces[i].Size | size) & 0x1000);
            return;
        }
    if (TraceCount >= TraceMax) {
        int max = TraceMax ? TraceMax * 2 : 4096;
        TraceEntry *t = (TraceEntry *)realloc(Traces, sizeof(TraceEntry) * (size_t)max);
        if (t == 0)
            return;
        Traces = t;
        int *n = (int *)realloc(TraceNext, sizeof(int) * (size_t)max);
        if (n == 0)
            return;
        TraceNext = n;
        TraceMax = max;
    }
    Traces[TraceCount].Class = cls;
    Traces[TraceCount].Offset = offset;
    Traces[TraceCount].Size = size;
    TraceNext[TraceCount] = TraceHeads[h];
    TraceHeads[h] = TraceCount++;
}

} // namespace

void Persist_Trace_Dump(void)
{
    for (int i = 0; i < TraceCount; i++)
        RA2LogAlways("Persist trace: %s +0x%X %d%s", Traces[i].Class, Traces[i].Offset, Traces[i].Size & 0xFFF,
                     (Traces[i].Size & 0x1000) ? " ptr" : "");
}

int PersistImage::At(int offset, int size) const
{
    Trace(Class, offset, size);
    if (Layout == 0)
        return offset;
    // The last field that starts at or before `offset`.
    int lo = 0, hi = Layout->Count - 1, found = -1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (Layout->Fields[mid].Ra <= offset) {
            found = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    if (found >= 0) {
        PersistField const &f = Layout->Fields[found];
        if (offset + size <= f.Ra + f.Size)
            return f.Yr < 0 ? -1 : f.Yr + (offset - f.Ra);
    }
    static int unmapped = 0;
    if (unmapped < 50) {
        unmapped++;
        Persist_Log("%s: game.exe's +0x%X (%d bytes) has no place in gamemd.exe's layout", Layout->Name, offset,
                    size);
    }
    return -1;
}

unsigned PersistImage::Get32(int offset) const
{
    offset = At(offset, 4);
    if (offset < 0 || !In_Range(offset, 4))
        return 0;
    unsigned char const *p = Data + offset;
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

unsigned short PersistImage::Get16(int offset) const
{
    offset = At(offset, 2);
    if (offset < 0 || !In_Range(offset, 2))
        return 0;
    unsigned char const *p = Data + offset;
    return (unsigned short)((unsigned)p[0] | ((unsigned)p[1] << 8));
}

unsigned char PersistImage::Get8(int offset) const
{
    offset = At(offset, 1);
    if (offset < 0 || !In_Range(offset, 1))
        return 0;
    return Data[offset];
}

void PersistImage::Put32(int offset, unsigned value)
{
    offset = At(offset, 4);
    if (offset < 0 || !In_Range(offset, 4))
        return;
    unsigned char *p = Data + offset;
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

void PersistImage::Put16(int offset, unsigned short value)
{
    offset = At(offset, 2);
    if (offset < 0 || !In_Range(offset, 2))
        return;
    Data[offset] = (unsigned char)value;
    Data[offset + 1] = (unsigned char)(value >> 8);
}

void PersistImage::Put8(int offset, unsigned char value)
{
    offset = At(offset, 1);
    if (offset < 0 || !In_Range(offset, 1))
        return;
    Data[offset] = value;
}

void PersistImage::I8(int offset, signed char &value)
{
    if (Loading)
        value = (signed char)Get8(offset);
    else
        Put8(offset, (unsigned char)value);
}

void PersistImage::U8(int offset, unsigned char &value)
{
    if (Loading)
        value = Get8(offset);
    else
        Put8(offset, value);
}

void PersistImage::Char(int offset, char &value)
{
    if (Loading)
        value = (char)Get8(offset);
    else
        Put8(offset, (unsigned char)value);
}

void PersistImage::Bool(int offset, bool &value)
{
    if (Loading)
        value = Get8(offset) != 0;
    else
        Put8(offset, value ? 1 : 0);
}

void PersistImage::I16(int offset, short &value)
{
    if (Loading)
        value = (short)Get16(offset);
    else
        Put16(offset, (unsigned short)value);
}

void PersistImage::U16(int offset, unsigned short &value)
{
    if (Loading)
        value = Get16(offset);
    else
        Put16(offset, value);
}

void PersistImage::I32(int offset, int &value)
{
    if (Loading)
        value = (int)Get32(offset);
    else
        Put32(offset, (unsigned)value);
}

void PersistImage::I32(int offset, long &value)
{
    if (Loading)
        value = (long)(int)Get32(offset);
    else
        Put32(offset, (unsigned)value);
}

void PersistImage::U32(int offset, unsigned &value)
{
    if (Loading)
        value = Get32(offset);
    else
        Put32(offset, value);
}

void PersistImage::U32(int offset, unsigned long &value)
{
    if (Loading)
        value = Get32(offset);
    else
        Put32(offset, (unsigned)value);
}

void PersistImage::Float(int offset, float &value)
{
    union {
        float f;
        unsigned u;
    } v;
    if (Loading) {
        v.u = Get32(offset);
        value = v.f;
    } else {
        v.f = value;
        Put32(offset, v.u);
    }
}

void PersistImage::Double(int offset, double &value)
{
    union {
        double d;
        unsigned long long u;
    } v;
    if (Loading) {
        v.u = (unsigned long long)Get32(offset) | ((unsigned long long)Get32(offset + 4) << 32);
        value = v.d;
    } else {
        v.d = value;
        Put32(offset, (unsigned)v.u);
        Put32(offset + 4, (unsigned)(v.u >> 32));
    }
}

void PersistImage::Bytes(int offset, void *buffer, int size)
{
    offset = At(offset, size);
    if (offset < 0) {
        if (Loading)
            memset(buffer, 0, (size_t)size);
        return;
    }
    if (!In_Range(offset, size))
        return;
    if (Loading)
        memcpy(buffer, Data + offset, (size_t)size);
    else
        memcpy(Data + offset, buffer, (size_t)size);
}

void PersistImage::WString(int offset, wchar_t *buffer, int count)
{
    for (int i = 0; i < count; i++) {
        if (Loading)
            buffer[i] = (wchar_t)Get16(offset + 2 * i);
        else
            Put16(offset + 2 * i, (unsigned short)buffer[i]);
    }
}

void PersistImage::Ptr(int offset, void **slot)
{
    Trace(Class, offset, 0x1000);
    if (Loading) {
        *slot = (void *)(size_t)Get32(offset);
        Swizzle_Request(slot);
    } else {
        Put32(offset, Swizzle_Id(*slot));
    }
}

void PersistImage::Coord(int offset, CoordStruct &coord)
{
    I32(offset, coord.X);
    I32(offset + 4, coord.Y);
    I32(offset + 8, coord.Z);
}

void PersistImage::Cell(int offset, CellStruct &cell)
{
    I16(offset, cell.X);
    I16(offset + 2, cell.Y);
}

// ---------------------------------------------------------------------
// The swizzle manager. The exe keeps two DynamicVectors of (ID, pointer)
// pairs and sorts them in Reset; the port keeps the announcements in a
// hash table and the requests in a vector.

namespace {

struct SwizzleAnnounce {
    unsigned Id;
    void *Object;
    int Next;
};

int const SwizzleBuckets = 4096;
int SwizzleHeads[SwizzleBuckets];
SwizzleAnnounce *Announces = 0;
int AnnounceCount = 0, AnnounceMax = 0;
void ***Requests = 0;
int RequestCount = 0, RequestMax = 0;
bool SwizzleReady = false;

void Swizzle_Init(void)
{
    if (!SwizzleReady) {
        for (int i = 0; i < SwizzleBuckets; i++)
            SwizzleHeads[i] = -1;
        SwizzleReady = true;
    }
}

int Bucket(unsigned id)
{
    return (int)((id >> 3) ^ (id >> 15)) & (SwizzleBuckets - 1);
}

} // namespace

void Swizzle_Reset(void)
{
    SwizzleReady = false;
    Swizzle_Init();
    AnnounceCount = 0;
    RequestCount = 0;
}

void Swizzle_Request(void **slot)
{
    if (slot == 0 || *slot == 0)
        return;
    if (RequestCount >= RequestMax) {
        int max = RequestMax ? RequestMax * 2 : 4096;
        void ***r = (void ***)realloc(Requests, sizeof(void **) * (size_t)max);
        if (r == 0)
            return;
        Requests = r;
        RequestMax = max;
    }
    Requests[RequestCount++] = slot;
}

void Swizzle_Here_I_Am(unsigned old_id, void *object)
{
    Swizzle_Init();
    if (old_id == 0)
        return;
    if (AnnounceCount >= AnnounceMax) {
        int max = AnnounceMax ? AnnounceMax * 2 : 4096;
        SwizzleAnnounce *a = (SwizzleAnnounce *)realloc(Announces, sizeof(SwizzleAnnounce) * (size_t)max);
        if (a == 0)
            return;
        Announces = a;
        AnnounceMax = max;
    }
    int b = Bucket(old_id);
    Announces[AnnounceCount].Id = old_id;
    Announces[AnnounceCount].Object = object;
    Announces[AnnounceCount].Next = SwizzleHeads[b];
    SwizzleHeads[b] = AnnounceCount++;
}

int Swizzle_Process(void)
{
    Swizzle_Init();
    int missing = 0;
    for (int r = 0; r < RequestCount; r++) {
        void **slot = Requests[r];
        unsigned id = (unsigned)(size_t)*slot;
        if (id == 0)
            continue;
        void *found = 0;
        bool known = false;
        for (int i = SwizzleHeads[Bucket(id)]; i >= 0; i = Announces[i].Next)
            if (Announces[i].Id == id) {
                found = Announces[i].Object;
                known = true;
                break;
            }
        if (!known) {
            if (missing < 20)
                Persist_Log("swizzle ID %08X announced by nobody", id);
            missing++;
        }
        *slot = found;
    }
    Persist_Log("swizzle: %d announced, %d pointers, %d unknown", AnnounceCount, RequestCount, missing);
    RequestCount = 0;
    return missing;
}

unsigned Swizzle_Id(void const *object)
{
    return (unsigned)(size_t)object;
}

// ---------------------------------------------------------------------
// The class table.

namespace {

// Size_Of() of game.exe's object, or in the Yuri's Revenge build of
// gamemd.exe's (Phase 9 m9.4; tools/save_classes.py --yr). The CLSIDs
// are the same in both exes.
#if RA2_YURI
#define PSIZE(ra, yr) (yr)
#else
#define PSIZE(ra, yr) (ra)
#endif

PersistClassEntry const PersistClasses[] = {
    {"AircraftClass", {{0xC2, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_AIRCRAFT, PSIZE(0x5C0, 0x6D8)},  // vtable 0x0079B12C
    {"AircraftTypeClass", {{0xD9, 0x33, 0x8B, 0xAE, 0x1C, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_AIRCRAFTTYPE, PSIZE(0xBA8, 0xE10)},  // vtable 0x0079B678
    {"AITriggerTypeClass", {{0x24, 0x35, 0x09, 0xBA, 0xF4, 0x4C, 0xD2, 0x11, 0xBC, 0x26, 0x00, 0x10, 0x4B, 0x8F, 0xB0, 0x4D}}, RTTI_AITRIGGERTYPE, 0x110},  // vtable 0x0079B780
    {"AlphaShapeClass", {{0x84, 0x75, 0x3C, 0x62, 0xE7, 0x74, 0xD2, 0x11, 0xB8, 0xF5, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}}, RTTI_ALPHASHAPE, 0x40},  // vtable 0x0079BFD4
    {"AnimClass", {{0xC3, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_ANIM, PSIZE(0x1A8, 0x1C8)},  // vtable 0x0079C084
    {"AnimTypeClass", {{0xDA, 0x33, 0x8B, 0xAE, 0x1C, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_ANIMTYPE, PSIZE(0x330, 0x378)},  // vtable 0x0079C318
    {"BuildingLightClass", {{0x58, 0x22, 0x82, 0x54, 0xA8, 0xD8, 0xD1, 0x11, 0xB4, 0x62, 0x00, 0x60, 0x97, 0xC6, 0xA9, 0x79}}, RTTI_BUILDINGLIGHT, PSIZE(0xD0, 0xE8)},  // vtable 0x0079C7E0
    {"BombClass", {{0x83, 0xE9, 0x79, 0x06, 0x9D, 0xAD, 0xD3, 0x11, 0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}, RTTI_BOMB, 0x5C},  // vtable 0x0079CA08
    {"NeuronClass", {{0x16, 0xB3, 0x1A, 0x24, 0xF5, 0x4C, 0xD2, 0x11, 0xBC, 0x26, 0x00, 0x10, 0x4B, 0x8F, 0xB0, 0x4D}}, RTTI_NEURON, 0x38},  // vtable 0x0079CAF0
    {"BuildingClass", {{0xC6, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_BUILDING, PSIZE(0x5E0, 0x720)},  // vtable 0x0079CBBC
    {"BuildingTypeClass", {{0xDB, 0x33, 0x8B, 0xAE, 0x1C, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_BUILDINGTYPE, PSIZE(0x1418, 0x1798)},  // vtable 0x0079D1F8
    {"BulletClass", {{0xC9, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_BULLET, PSIZE(0x148, 0x160)},  // vtable 0x0079D374
    {"BulletTypeClass", {{0x77, 0xCE, 0xF2, 0x5A, 0x34, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_BULLETTYPE, PSIZE(0x2C8, 0x2F8)},  // vtable 0x0079D5C0
    {"CampaignClass", {{0x48, 0xC8, 0xDA, 0xFF, 0x17, 0x15, 0xD2, 0x11, 0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_CAMPAIGN, 0x3A0},  // vtable 0x0079D6A0
    {"CaptureManagerClass", {{0x82, 0xE9, 0x79, 0x06, 0x9D, 0xAD, 0xD3, 0x11, 0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}, RTTI_CAPTUREMANAGER, PSIZE(0x30, 0x50)},  // vtable 0x0079D7B8
    {"CellClass", {{0xCE, 0x99, 0xBF, 0xC1, 0x8C, 0x1A, 0xD2, 0x11, 0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_CELL, 0x148},  // vtable 0x0079DB04
    {"DriveLocomotionClass", {{0x41, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_NONE, 0},  // vtable 0x007A0594
    {"DropPodLocomotionClass", {{0x45, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_NONE, 0},  // vtable 0x007A0958
    {"EMPulseClass", {{0x22, 0xCB, 0x25, 0xB8, 0x0E, 0x20, 0xD2, 0x11, 0x9F, 0xA9, 0x00, 0x60, 0x08, 0x9A, 0xD4, 0x58}}, RTTI_EMPULSE, 0x34},  // vtable 0x007A0DB8
    {"FactoryClass", {{0xA8, 0xD9, 0xEC, 0x34, 0xB0, 0x0A, 0xD2, 0x11, 0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_FACTORY, PSIZE(0x70, 0x74)},  // vtable 0x007A0EE0
    {"FlyLocomotionClass", {{0x46, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_NONE, 0},  // vtable 0x007A10CC
    {"FoggedObjectClass", {{0x0E, 0x0B, 0x47, 0x1C, 0xD7, 0x69, 0xD2, 0x11, 0xB8, 0xF2, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}}, RTTI_FOGGEDOBJECT, 0x78},  // vtable 0x007A1148
    {"HouseClass", {{0x10, 0xA9, 0xD4, 0xD9, 0xC6, 0x87, 0xD1, 0x11, 0xB7, 0x07, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_HOUSE, PSIZE(0x15F90, 0x160B8)},  // vtable 0x007A2DE0
    {"HouseTypeClass", {{0x28, 0x39, 0xD4, 0x1D, 0x6B, 0x04, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_HOUSETYPE, 0x1B0},  // vtable 0x007A3048
    {"HoverLocomotionClass", {{0x42, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_NONE, 0},  // vtable 0x007A32B4
    {"InfantryClass", {{0xC4, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_INFANTRY, PSIZE(0x5D8, 0x6F0)},  // vtable 0x007A3540
    {"InfantryTypeClass", {{0xD8, 0x33, 0x8B, 0xAE, 0x1C, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_INFANTRYTYPE, PSIZE(0xC18, 0xED0)},  // vtable 0x007A3A78
    {"IsometricTileClass", {{0xC0, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_ISOTILE, PSIZE(0x9C, 0xB0)},  // vtable 0x007A47D0
    {"IsometricTileTypeClass", {{0x7A, 0xCE, 0xF2, 0x5A, 0x34, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_ISOTILETYPE, PSIZE(0x2DC, 0x30C)},  // vtable 0x007A51A8
    {"JumpjetLocomotionClass", {{0x46, 0x2C, 0x61, 0x92, 0x1F, 0xF7, 0xD1, 0x11, 0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_NONE, 0},  // vtable 0x007A536C
    {"LightSourceClass", {{0xF0, 0x48, 0x9C, 0x6F, 0x07, 0x12, 0xD2, 0x11, 0x81, 0x74, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_LIGHTSOURCE, 0x4C},  // vtable 0x007A5560
    {"MechLocomotionClass", {{0xB8, 0x41, 0xD1, 0x55, 0x94, 0xDB, 0xD1, 0x11, 0xAC, 0x98, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_NONE, 0},  // vtable 0x007A6174
    {"OverlayClass", {{0xC7, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_OVERLAY, PSIZE(0x9C, 0xB0)},  // vtable 0x007A77F4
    {"OverlayTypeClass", {{0x79, 0xCE, 0xF2, 0x5A, 0x34, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_OVERLAYTYPE, PSIZE(0x288, 0x2BC)},  // vtable 0x007A7A08
    {"ParasiteClass", {{0x81, 0x6B, 0x01, 0x1D, 0x4B, 0xB2, 0xD3, 0x11, 0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}, RTTI_PARASITE, 0x58},  // vtable 0x007A7C98
    {"ParticleClass", {{0xCC, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_PARTICLE, PSIZE(0x128, 0x138)},  // vtable 0x007A7D5C
    {"ParticleSystemClass", {{0xC8, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_PARTICLESYSTEM, PSIZE(0xE8, 0x100)},  // vtable 0x007A7F8C
    {"ParticleSystemTypeClass", {{0x4A, 0x04, 0x3E, 0x70, 0xB1, 0x0F, 0xD2, 0x11, 0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_PARTICLESYSTEMTYPE, PSIZE(0x2E0, 0x310)},  // vtable 0x007A8480
    {"ParticleTypeClass", {{0x4B, 0x04, 0x3E, 0x70, 0xB1, 0x0F, 0xD2, 0x11, 0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_PARTICLETYPE, PSIZE(0x2E8, 0x318)},  // vtable 0x007A8560
    {"RadSiteClass", {{0x40, 0xD7, 0x04, 0x41, 0x07, 0xD5, 0xD3, 0x11, 0x8C, 0x38, 0x00, 0xA0, 0xC9, 0x33, 0xBE, 0x44}}, RTTI_RADSITE, 0x74},  // vtable 0x007A8BD0
    {"RocketLocomotionClass", {{0x66, 0x97, 0xB4, 0xB7, 0x76, 0xE5, 0xD3, 0x11, 0x9B, 0xD9, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}}, RTTI_NONE, 0},  // vtable 0x007A8FA4
    {"ScriptClass", {{0x46, 0xA6, 0xF3, 0x42, 0x89, 0x07, 0xD2, 0x11, 0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_SCRIPT, 0x30},  // vtable 0x007A9328
    {"ScriptTypeClass", {{0x47, 0xA6, 0xF3, 0x42, 0x89, 0x07, 0xD2, 0x11, 0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_SCRIPTTYPE, 0x234},  // vtable 0x007A93B8
    {"ShipLocomotionClass", {{0xE1, 0x74, 0xEA, 0x2B, 0xCA, 0x7C, 0xD3, 0x11, 0xBE, 0x14, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}, RTTI_NONE, 0},  // vtable 0x007AB204
    {"SideClass", {{0x72, 0xD3, 0x3D, 0xC5, 0x1E, 0x15, 0xD2, 0x11, 0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_SIDE, 0xB4},  // vtable 0x007AB270
    {"SmudgeClass", {{0xC5, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_SMUDGE, PSIZE(0x9C, 0xB0)},  // vtable 0x007AB58C
    {"SmudgeTypeClass", {{0x78, 0xCE, 0xF2, 0x5A, 0x34, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_SMUDGETYPE, PSIZE(0x274, 0x2A4)},  // vtable 0x007AB7A0
    {"SpawnManagerClass", {{0x81, 0xE9, 0x79, 0x06, 0x9D, 0xAD, 0xD3, 0x11, 0xBE, 0x16, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}, RTTI_SPAWNMANAGER, 0x74},  // vtable 0x007AB8C8
    {"SuperClass", {{0xC6, 0x54, 0xF7, 0xD7, 0x1C, 0x39, 0xD2, 0x11, 0x9B, 0x64, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}}, RTTI_SUPER, PSIZE(0x68, 0x80)},  // vtable 0x007AC210
    {"SuperWeaponTypeClass", {{0xE7, 0xBC, 0xF2, 0x0C, 0xE4, 0x36, 0xD2, 0x11, 0xB8, 0xD8, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}}, RTTI_SUPERWEAPONTYPE, PSIZE(0xEC, 0x100)},  // vtable 0x007AC2B8
    {"Tactical", {{0x8A, 0xB3, 0x56, 0xCF, 0x0D, 0x24, 0xD2, 0x11, 0x81, 0x7C, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TACTICALMAP, 0xE18},  // vtable 0x007AC570
    {"TActionClass", {{0x92, 0xC3, 0x0E, 0x4F, 0x55, 0x0A, 0xD2, 0x11, 0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_ACTION, PSIZE(0x78, 0x94)},  // vtable 0x007AC65C
    {"TagClass", {{0x32, 0xE4, 0xF6, 0x54, 0xED, 0x09, 0xD2, 0x11, 0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TAG, 0x38},  // vtable 0x007AC700
    {"TagTypeClass", {{0x33, 0xE4, 0xF6, 0x54, 0xED, 0x09, 0xD2, 0x11, 0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TAGTYPE, 0xA4},  // vtable 0x007AC7E4
    {"TaskForceClass", {{0x1E, 0x34, 0xDE, 0x61, 0x74, 0x07, 0xD2, 0x11, 0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TASKFORCE, 0xD4},  // vtable 0x007AC8A0
    {"TeamClass", {{0xCF, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_TEAM, PSIZE(0x9C, 0xA0)},  // vtable 0x007AC950
    {"TeamTypeClass", {{0x4E, 0xA6, 0xDB, 0xD1, 0x78, 0x07, 0xD2, 0x11, 0xAC, 0xA5, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TEAMTYPE, PSIZE(0xF0, 0xF8)},  // vtable 0x007AC9F0
    {"TeleportLocomotionClass", {{0x47, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_NONE, 0},  // vtable 0x007AD270
    {"TemporalClass", {{0x24, 0x24, 0x11, 0x94, 0x03, 0xE4, 0xD3, 0x11, 0x8E, 0x6E, 0x00, 0x50, 0x04, 0xAA, 0xB2, 0xFB}}, RTTI_TEMPORAL, 0x50},  // vtable 0x007AD320
    {"TerrainClass", {{0xCE, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_TERRAIN, PSIZE(0xC8, 0xE0)},  // vtable 0x007AD3CC
    {"TerrainTypeClass", {{0x7B, 0xCE, 0xF2, 0x5A, 0x34, 0x06, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TERRAINTYPE, PSIZE(0x28C, 0x2BC)},  // vtable 0x007AD5E0
    {"TEventClass", {{0x93, 0xC3, 0x0E, 0x4F, 0x55, 0x0A, 0xD2, 0x11, 0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_EVENT, PSIZE(0x38, 0x58)},  // vtable 0x007AD700
    {"TiberiumClass", {{0x73, 0xD3, 0x3D, 0xC5, 0x1E, 0x15, 0xD2, 0x11, 0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TIBERIUM, 0x128},  // vtable 0x007AD8B0
    {"TriggerClass", {{0x90, 0x15, 0x2D, 0xC0, 0x2A, 0x0A, 0xD2, 0x11, 0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TRIGGER, PSIZE(0x44, 0x48)},  // vtable 0x007AD9E0
    {"TriggerTypeClass", {{0x91, 0x15, 0x2D, 0xC0, 0x2A, 0x0A, 0xD2, 0x11, 0xAC, 0xA7, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_TRIGGERTYPE, 0xB4},  // vtable 0x007ADA8C
    {"TubeClass", {{0x1C, 0xA4, 0x4C, 0x0B, 0xA7, 0xB3, 0xD1, 0x11, 0xB4, 0x57, 0x00, 0x60, 0x97, 0xC6, 0xA9, 0x79}}, RTTI_TUBE, 0x1C4},  // vtable 0x007ADB38
    {"TunnelLocomotionClass", {{0x43, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_NONE, 0},  // vtable 0x007ADC74
    {"UnitClass", {{0xCA, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_UNIT, PSIZE(0x7D0, 0x8E8)},  // vtable 0x007ADDF8
    {"UnitTypeClass", {{0xEA, 0x42, 0xBD, 0xDC, 0x46, 0x05, 0xD2, 0x11, 0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_UNITTYPE, PSIZE(0xC10, 0xE78)},  // vtable 0x007AE328
    {"VoxelAnimClass", {{0xC1, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_VOXELANIM, PSIZE(0x130, 0x148)},  // vtable 0x007AE428
    {"VoxelAnimTypeClass", {{0x66, 0x6D, 0xBB, 0x2E, 0x4D, 0x0D, 0xD2, 0x11, 0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_VOXELANIMTYPE, PSIZE(0x2D8, 0x308)},  // vtable 0x007AE640
    {"VeinholeMonsterClass", {{0x6A, 0xD0, 0x92, 0x51, 0x32, 0xC6, 0xD2, 0x11, 0xB9, 0x0B, 0x00, 0x60, 0x08, 0xC8, 0x09, 0xED}}, RTTI_VEINHOLEMONSTER, PSIZE(0xF0, 0x108)},  // vtable 0x007AE7A0
    {"WalkLocomotionClass", {{0x44, 0x27, 0x58, 0x4A, 0x39, 0x98, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_NONE, 0},  // vtable 0x007AEBA0
    {"WarheadTypeClass", {{0xA4, 0x4D, 0xC5, 0xA8, 0x7B, 0x0F, 0xD2, 0x11, 0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_WARHEADTYPE, PSIZE(0x178, 0x1D0)},  // vtable 0x007AEC08
    {"WaveClass", {{0xCD, 0x2D, 0x27, 0x0E, 0x0F, 0x9C, 0xD1, 0x11, 0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}, RTTI_WAVE, PSIZE(0x208, 0x240)},  // vtable 0x007AECD0
    {"WaypointPathClass", {{0xBA, 0x25, 0x31, 0xF7, 0x54, 0x10, 0xD2, 0x11, 0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_WAYPOINT, 0x40},  // vtable 0x007AEF28
#if RA2_YURI
    // gamemd.exe's own classes.
    {"AirstrikeClass", {{0x21, 0x39, 0xDE, 0x70, 0x26, 0x1E, 0xD5, 0x11, 0x8F, 0x95, 0x00, 0xA0, 0x24, 0x83, 0x4B, 0x9C}}, RTTI_NONE, 0x60},  // Save 0x0041D780
    {"DiskLaserClass", {{0xA8, 0xC9, 0x30, 0x52, 0x6A, 0x84, 0xEC, 0x47, 0xBD, 0xA2, 0x7E, 0x95, 0x44, 0x5E, 0x1D, 0x49}}, RTTI_NONE, 0x40},  // Save 0x004A7C10
    {"SlaveManagerClass", {{0xE4, 0xAF, 0x5A, 0x33, 0xA6, 0x2D, 0xD5, 0x11, 0xBE, 0x22, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}}, RTTI_SLAVEMANAGER, 0x64},  // Save 0x006B1300
#endif
    {"WeaponTypeClass", {{0xCA, 0x19, 0xD2, 0x9F, 0x7B, 0x0F, 0xD2, 0x11, 0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}}, RTTI_WEAPONTYPE, PSIZE(0x130, 0x160)},  // vtable 0x007AF470
};

int const PersistClassCount = (int)(sizeof(PersistClasses) / sizeof(PersistClasses[0]));
PersistCreateFunc Creates[PersistClassCount];
PersistMatchFunc Matches[PersistClassCount];

int Class_Index(RTTIType rtti)
{
    for (int i = 0; i < PersistClassCount; i++)
        if (PersistClasses[i].RTTI == rtti)
            return i;
    return -1;
}

} // namespace

PersistClassEntry const *Persist_Class_By_CLSID(PersistCLSID const &clsid)
{
    for (int i = 0; i < PersistClassCount; i++)
        if (PersistClasses[i].CLSID == clsid)
            return &PersistClasses[i];
    return 0;
}

PersistClassEntry const *Persist_Class_By_RTTI(RTTIType rtti)
{
    int i = Class_Index(rtti);
    return i < 0 ? 0 : &PersistClasses[i];
}

PersistClassEntry const *Persist_Class_By_Name(char const *name)
{
    for (int i = 0; i < PersistClassCount; i++)
        if (strcmp(PersistClasses[i].Name, name) == 0)
            return &PersistClasses[i];
    return 0;
}

void Persist_Register_Factory(RTTIType rtti, PersistCreateFunc create, PersistMatchFunc match)
{
    int i = Class_Index(rtti);
    if (i >= 0) {
        Creates[i] = create;
        Matches[i] = match;
    }
}

void Persist_Image_ID(PersistImage const &image, char *id)
{
    for (int i = 0; i < 0x18; i++)
        id[i] = (char)image.Get8(0x24 + i);
    id[0x18] = 0;
}

void Persist_Type_Missing(char const *kind, char const *id)
{
    Persist_Log("%s \"%s\" not in the port's types", kind, id);
}

// ---------------------------------------------------------------------
// AbstractClass's part (0x00410120 Load / 0x004100C0 Save): +0x10 the
// unique ID. The COM fields (+0x14 flags, +0x1C reference count, +0x20
// dirty) are not kept by the port.

AbstractClass::AbstractClass(NoInitClass const &) :
    UniqueID(0)
{
}

void AbstractClass::Persist(PersistImage &image)
{
    image.I32(0x10, UniqueID);
}

void AbstractTypeClass::Persist(PersistImage &image)
{
    AbstractClass::Persist(image);
    if (!image.Loading)
        image.Bytes(0x24, ID, 0x18);
}

// ---------------------------------------------------------------------
// Objects in the stream.

bool Persist_Save_Object(PersistStream &stream, AbstractClass *object)
{
    PersistClassEntry const *entry = Persist_Class_By_RTTI(object->What_Am_I());
    if (entry == 0) {
        Persist_Log("no CLSID for RTTI %d", (int)object->What_Am_I());
        stream.Failed = true;
        return false;
    }
    PersistCLSID clsid = entry->CLSID;
    unsigned id = Swizzle_Id(object);
    stream.CLSID(clsid);
    stream.U32(id);
    int size = entry->Size;
    unsigned char *data = (unsigned char *)calloc(1, (size_t)size);
    if (data == 0) {
        stream.Failed = true;
        return false;
    }
    PersistImage image(data, size, false);
    image.Class = entry->Name;
    image.Layout = Persist_Layout(entry->Name);
    object->Persist(image);
    stream.Write(data, (unsigned)size);
    free(data);
    if (!object->Persist_Extra(stream))
        stream.Failed = true;
    return !stream.Failed;
}

static AbstractClass *Load_Record(PersistStream &stream, AbstractClass *into)
{
    PersistCLSID clsid;
    unsigned start = stream.Position;
    if (!stream.CLSID(clsid))
        return 0;
    PersistClassEntry const *entry = Persist_Class_By_CLSID(clsid);
    if (entry == 0 || entry->Size == 0) {
        Persist_Log("unknown CLSID at %u", start);
        stream.Failed = true;
        return 0;
    }
    int index = (int)(entry - PersistClasses);
    unsigned id = 0;
    stream.U32(id);
    unsigned char *data = (unsigned char *)malloc((size_t)entry->Size);
    if (data == 0 || !stream.Read(data, (unsigned)entry->Size)) {
        free(data);
        stream.Failed = true;
        return 0;
    }
    PersistImage image(data, entry->Size, true);
    image.Class = entry->Name;
    image.Layout = Persist_Layout(entry->Name);
    AbstractClass *object = into;
    bool scratch = false;
    if (object == 0 && Matches[index] != 0)
        object = Matches[index](image);
    if (object == 0) {
        if (Creates[index] == 0) {
            Persist_Log("%s at %u: class not ported", entry->Name, start);
            free(data);
            stream.Failed = true;
            return 0;
        }
        object = Creates[index]();
        scratch = Matches[index] != 0;
    }
    if (!scratch)
        Swizzle_Here_I_Am(id, object);
    object->Persist(image);
    free(data);
    if (!object->Persist_Extra(stream))
        stream.Failed = true;
    if (scratch) {
        delete object;
        object = 0;
    }
    return stream.Failed ? 0 : object;
}

AbstractClass *Persist_Load_Object(PersistStream &stream)
{
    return Load_Record(stream, 0);
}

bool Persist_Load_Into(PersistStream &stream, AbstractClass *object)
{
    return Load_Record(stream, object) != 0;
}
