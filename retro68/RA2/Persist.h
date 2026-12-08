// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Save game persistence (Phase 7): the port's side of game.exe 1.006's
// IPersistStream objects, CStreamClass (CStream.cpp, the LZO block stream
// over the "CONTENTS" stream) and SwizzleManagerClass (0x00ABD868,
// SwizzleManager.cpp). Format: re/formats/save.md.
//
// The exe saves every object as OleSaveToStream does: the 16-byte CLSID
// (WriteClassStm), then the class's IPersistStream::Save. AbstractClass's
// part (0x004100C0) writes the object's address as a u32 (the "swizzle
// ID" the loader maps old pointers through) and then Size_Of() bytes of
// the object itself, its x86 memory image; a class may append more data
// after it (a cell's fogged objects, a foot's locomotor, ...).
//
// The port's classes do not have the exe's memory layout. Each class
// maps its x86 image to its members with Persist(PersistImage &): one
// function for both directions, field by field at the exe's offsets, with
// explicit little-endian byte order (AGENTS.md). Pointers in the image
// are swizzle IDs; PersistImage::Ptr requests the fix-up on load and
// writes the port's object address (its swizzle ID) on save.
//
// Port saves are written in the same container and stream format. Fields
// the port does not keep are written as zero, and type classes are written
// with their ID only (the port re-creates types from the INI files and
// maps the save's types by ID), so a port save loads in the port; loading
// a port save in the Windows game is not a goal.

#ifndef RA2_PERSIST_H
#define RA2_PERSIST_H

#include <string.h>

#include "Abstract.h"

struct CoordStruct;
struct CellStruct;

// The tag of the "load constructors": like the exe's NoInitClass
// constructors (vtable only), they build an empty object that Load then
// fills. They must not register the object anywhere, take a unique ID or
// draw a random number.
struct NoInitClass {
};

// 16-byte CLSID in Windows byte order (Data1..3 little-endian, as in the
// file and in the exe's data).
struct PersistCLSID {
    unsigned char Bytes[16];
    bool operator==(PersistCLSID const &other) const { return memcmp(Bytes, other.Bytes, 16) == 0; }
};

// ---------------------------------------------------------------------
// PersistStream: the decompressed game state (CStreamClass in the exe;
// its Read/Write are IStream +0x0C / +0x10). The port keeps the whole
// state in memory: Get_All reads it after the LZO blocks are unpacked,
// Put_All writes into it before they are packed (Cstream.cpp).
class PersistStream
{
public:
    explicit PersistStream(bool loading);
    ~PersistStream(void);

    bool Loading;   // true: Get_All (read), false: Put_All (write)
    bool Failed;    // a read past the end or an allocation failure

    // Raw bytes (the exe's Read/Write with a size).
    bool Read(void *buffer, unsigned size);
    bool Write(void const *buffer, unsigned size);
    // Both directions: reads into or writes from `buffer`.
    bool Bytes(void *buffer, unsigned size) { return Loading ? Read(buffer, size) : Write(buffer, size); }

    // Little-endian scalars, both directions.
    bool I32(int &value);
    bool I32(long &value);
    bool U32(unsigned &value);
    bool I16(short &value);
    bool U8(unsigned char &value);
    bool Bool(bool &value);   // one byte
    // A pointer as a u32 swizzle ID (both directions; on load the fix-up
    // is requested for `slot`).
    bool Ptr(void **slot);
    template<class T>
    bool Ptr(T *&slot) { return Ptr((void **)&slot); }

    bool CLSID(PersistCLSID &clsid) { return Bytes(clsid.Bytes, 16); }

    // The whole buffer (Cstream.cpp packs/unpacks it).
    unsigned char *Data;
    unsigned Size;      // valid bytes
    unsigned Capacity;  // allocated (write side)
    unsigned Position;  // read cursor

    // Skips `size` bytes on load (unported class data, logged by the
    // caller); writes `size` zero bytes on save.
    bool Skip(unsigned size);

    // Copies `size` bytes at `position` without moving the read cursor
    // (load only; false past the end).
    bool Peek(unsigned position, void *buffer, unsigned size);

    // Packed mode (Save_Game / Load_Game; CStreamClass in the exe): the
    // state lives as the CONTENTS stream's LZO blocks (u32 compressed
    // size, u32 size, LZO1X data; 65,536 bytes of state per block) and
    // only one block is unpacked at a time, so a 5..11 MB state costs
    // its compressed size plus 64 KB (the Mac's heap). Data then holds
    // the current block (Window bytes from WindowStart); Size is the
    // whole state's size and Position the cursor in it, as in the plain
    // mode. The test aids keep the plain mode (the whole state in Data).
    // Load: `contents` must stay valid while the stream is read.
    bool Open_Packed(unsigned char const *contents, unsigned size);
    // Save: Put_All writes block by block; Finish_Packed packs the last
    // one and hands over the CONTENTS bytes (malloc'd).
    void Begin_Packed(void);
    bool Finish_Packed(unsigned char **contents, unsigned *size);

private:
    PersistStream(PersistStream const &);
    PersistStream &operator=(PersistStream const &);

    bool Packed;
    unsigned WindowStart;            // state offset of Data[0]
    unsigned Window;                 // valid bytes in Data
    unsigned char const *Source;     // load: CONTENTS
    unsigned SourceSize;
    unsigned *Blocks;                // load: offset of block i's header in Source
    unsigned BlockCount;
    unsigned char *Out;              // save: the packed blocks so far
    unsigned OutSize;
    unsigned OutCapacity;
    bool Load_Block(unsigned index);
    bool Flush_Block(void);
};

// ---------------------------------------------------------------------
// Phase 9 m9.4: gamemd.exe's object layouts. The classes map their
// fields at game.exe's offsets; in the Yuri's Revenge build an image of a
// class whose layout changed carries the table of where each of those
// fields lies in gamemd.exe's object (PersistYR.cpp, field by field,
// found by aligning the two exes' methods and checked against
// YR_SKIRMISH.SAV). Size bytes at game.exe's Ra are at Yr in gamemd.exe's
// image; Yr < 0: gamemd.exe has no such field (read as zero, not
// written). Sorted by Ra, no overlaps.
struct PersistField {
    int Ra;
    int Size;
    int Yr;
};
struct PersistLayout {
    char const *Name;
    PersistField const *Fields;
    int Count;
};
// The layout of a class (by the exe's class name; 0: gamemd.exe has the
// same offsets as game.exe, or the class maps gamemd.exe's offsets
// itself). Always 0 in the Red Alert 2 build.
PersistLayout const *Persist_Layout(char const *name);

// ---------------------------------------------------------------------
// PersistImage: the x86 memory image of one object (Size_Of() bytes).
// Persist(PersistImage &) calls one accessor per field at the exe's
// offset; on load it fills the member from the image, on save it writes
// the member into the image (which starts zeroed).
class PersistImage
{
public:
    PersistImage(unsigned char *data, int size, bool loading) :
        Data(data), Size(size), Loading(loading), Layout(0), Class(0)
    {
    }

    unsigned char *Data;
    int Size;
    bool Loading;
    // m9.4: game.exe's offsets -> gamemd.exe's (0: none; Persist_Layout).
    PersistLayout const *Layout;
    char const *Class;  // the exe's class name (logs, RA2_PERSIST_TRACE)

    // The same image without the offset table: the accessors then take
    // gamemd.exe's own offsets (the fields only Yuri's Revenge has).
    PersistImage Raw(void) const
    {
        PersistImage raw(Data, Size, Loading);
        raw.Class = Class;
        return raw;
    }

    // Raw little-endian accessors (no direction).
    unsigned Get32(int offset) const;
    unsigned short Get16(int offset) const;
    unsigned char Get8(int offset) const;
    void Put32(int offset, unsigned value);
    void Put16(int offset, unsigned short value);
    void Put8(int offset, unsigned char value);

    // Both directions; `offset` is the field's offset in the exe's object.
    void I8(int offset, signed char &value);
    void U8(int offset, unsigned char &value);
    void Char(int offset, char &value);
    void Bool(int offset, bool &value);   // one byte, nonzero = true
    void I16(int offset, short &value);
    void U16(int offset, unsigned short &value);
    void I32(int offset, int &value);
    void I32(int offset, long &value);
    void U32(int offset, unsigned &value);
    void U32(int offset, unsigned long &value);
    void Float(int offset, float &value);    // IEEE single, little-endian
    void Double(int offset, double &value);  // IEEE double, little-endian
    // An enum or narrower/wider member stored as an x86 int (or byte/short).
    template<class E>
    void Enum32(int offset, E &value)
    {
        int v = (int)value;
        I32(offset, v);
        value = (E)v;
    }
    template<class E>
    void Enum8(int offset, E &value)
    {
        signed char v = (signed char)value;
        I8(offset, v);
        value = (E)v;
    }
    template<class E>
    void Enum16(int offset, E &value)
    {
        short v = (short)value;
        I16(offset, v);
        value = (E)v;
    }
    // Bytes copied as they are (char strings).
    void Bytes(int offset, void *buffer, int size);
    // A UTF-16 string of `count` characters (wchar_t members are 32-bit in
    // Retro68's GCC; the exe's are 16-bit).
    void WString(int offset, wchar_t *buffer, int count);

    // A pointer to another persisted object: the swizzle ID. Load: the old
    // address goes into the slot and the fix-up is requested (resolved by
    // Swizzle_Process to the loaded object, or 0 when nothing announced
    // that ID); save: the port object's address.
    void Ptr(int offset, void **slot);
    template<class T>
    void Ptr(int offset, T *&slot) { Ptr(offset, (void **)&slot); }

    // Common structs of the exe.
    void Coord(int offset, CoordStruct &coord);  // 3 x int
    void Cell(int offset, CellStruct &cell);     // 2 x short

private:
    bool In_Range(int offset, int size) const;
    // The image offset of `size` bytes at the class's `offset` (through
    // Layout; -1 when the field has no place in this image).
    int At(int offset, int size) const;
};

// Port only (m9.4 test aid): RA2_PERSIST_TRACE=1 records every image
// field a save or load touches (class, game.exe offset, size);
// Persist_Trace_Dump writes them to the log ("Persist trace: ...").
void Persist_Trace_Dump(void);

// ---------------------------------------------------------------------
// The swizzle manager (SwizzleManagerClass, 0x00ABD868; vtable +0x0C
// Reset 0x0069FB10, +0x10 Swizzle 0x0069FB20, +0x18 Here_I_Am 0x0069FBA0).
// Every loaded object announces (old address -> new object); every
// pointer slot that held an old address is fixed after the whole load.

// 0x0069FB10: forget all requests and announcements.
void Swizzle_Reset(void);
// 0x0069FB20: `slot` holds an old address (or 0); fix it later.
void Swizzle_Request(void **slot);
// 0x0069FBA0: the object saved at `old_id` is now `object`.
void Swizzle_Here_I_Am(unsigned old_id, void *object);
// Resolves every request (the exe does this in Reset after the load).
// Returns the number of IDs nobody announced (their slots become 0).
int Swizzle_Process(void);
// The ID a pointer is saved as (the port's address; 0 for 0).
unsigned Swizzle_Id(void const *object);

// ---------------------------------------------------------------------
// The class registry: CLSID -> the port's factories for OleLoadFromStream.
// Create makes a new load-constructed object (`new cls(NoInitClass())`).
// Match, for objects the port re-creates from the scenario's INI files
// (types and trigger/team types: by ID; cells: by coordinates), returns
// the existing object the loaded image belongs to, or 0 when the port has
// none (then a scratch object from Create reads the record and is
// deleted, and pointers to it become 0). Persist and Persist_Extra then
// run on the object.
typedef AbstractClass *(*PersistCreateFunc)(void);
typedef AbstractClass *(*PersistMatchFunc)(PersistImage &image);

struct PersistClassEntry {
    char const *Name;     // the exe's RTTI class name
    PersistCLSID CLSID;
    RTTIType RTTI;
    int Size;             // Size_Of() of the exe's object
};

// The table of every persisted class of game.exe (Persist.cpp; CLSIDs
// from each class's GetClassID, vtable +0x0C; sizes from Size_Of +0x30;
// tools/save_classes.py lists them).
PersistClassEntry const *Persist_Class_By_CLSID(PersistCLSID const &clsid);
PersistClassEntry const *Persist_Class_By_RTTI(RTTIType rtti);
// By the exe's class name (the locomotors, which have no RTTI).
PersistClassEntry const *Persist_Class_By_Name(char const *name);
// Registers the factories of a ported class (each class file does it with
// a static initializer: PERSIST_FACTORY or PERSIST_TYPE_FACTORY).
void Persist_Register_Factory(RTTIType rtti, PersistCreateFunc create, PersistMatchFunc match);

struct PersistFactoryRegistrar {
    PersistFactoryRegistrar(RTTIType rtti, PersistCreateFunc create, PersistMatchFunc match)
    {
        Persist_Register_Factory(rtti, create, match);
    }
};
#define PERSIST_FACTORY(cls, rtti) \
    static AbstractClass *Persist_Create_##cls(void) { return new cls(NoInitClass()); } \
    static PersistFactoryRegistrar Persist_Registrar_##cls(rtti, Persist_Create_##cls, 0)
#define PERSIST_MATCH_FACTORY(cls, rtti, match) \
    static AbstractClass *Persist_Create_##cls(void) { return new cls(NoInitClass()); } \
    static PersistFactoryRegistrar Persist_Registrar_##cls(rtti, Persist_Create_##cls, match)

// The ID of a type image (+0x24, 0x19 characters).
void Persist_Image_ID(PersistImage const &image, char *id);
void Persist_Type_Missing(char const *kind, char const *id);
// A type: matched by ID in `list` (a TypeList<cls *> the INI readers
// filled).
#define PERSIST_TYPE_FACTORY(cls, rtti, list) \
    static AbstractClass *Persist_Match_##cls(PersistImage &image) \
    { \
        char id[0x19]; \
        Persist_Image_ID(image, id); \
        for (int i = 0; i < (list).Count(); i++) \
            if ((list)[i]->Is_Named(id)) \
                return (list)[i]; \
        Persist_Type_Missing(#cls, id); \
        return 0; \
    } \
    PERSIST_MATCH_FACTORY(cls, rtti, Persist_Match_##cls)

// ---------------------------------------------------------------------
// One object in the stream (OleSaveToStream / OleLoadFromStream for the
// AbstractClass family).
// Save: CLSID, swizzle ID, the image built by object->Persist, then
// object->Persist_Extra.
bool Persist_Save_Object(PersistStream &stream, AbstractClass *object);
// Load: CLSID, factory, swizzle ID (announced), image, Persist,
// Persist_Extra. Returns 0 on failure (unknown or unported class: logged).
AbstractClass *Persist_Load_Object(PersistStream &stream);
// Load into an object that already exists (the Tactical, the house types
// matched by ID): reads CLSID, ID and image into `object`.
bool Persist_Load_Into(PersistStream &stream, AbstractClass *object);

// A vector of objects as Put_All writes it: u32 count, then each object.
// (FUN_006580C0 and the inlined loops of 0x006558B0.)
template<class T, class L>
bool Persist_Save_List(PersistStream &stream, L &list)
{
    int count = list.Count();
    if (!stream.I32(count))
        return false;
    for (int i = 0; i < count; i++)
        if (!Persist_Save_Object(stream, list[i]))
            return false;
    return true;
}

// Logs "Persist: ..." lines (RA2PPC-Debug.log).
void Persist_Log(char const *format, ...);

#endif
