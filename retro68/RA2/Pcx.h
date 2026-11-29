// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The PCX pictures of game.exe 1.006: the reader (0x0060D110) and the
// cache of loaded pictures by file name (YRpp's PCX class; the exe's one
// instance at 0x00A76378). The front end's dialog art (check boxes,
// trackbars, scroll bars, arrows, the plain dialog background) is PCX;
// Preload_Dialog_Background (Ownrdraw.cpp, 0x005FC8A0) loads it all on
// the first dialog. docs/findings.md "PCX".

#ifndef RA2_PCX_H
#define RA2_PCX_H

class BSurface;
class CCFileClass;
class Surface;
struct Rect;

// game.exe 0x0060D110 (inferred name Read_PCX_File, __fastcall file,
// palette; stack buffer, size): a new surface with the picture of the
// open-able `file`, NULL when it is not a PCX the exe reads. 8-bit
// pictures (one plane) keep their indices (1 byte per pixel) and fill
// `palette` (768 bytes, 8-bit RGB) from the file's end; 24-bit ones
// (three planes) become 16-bit pixels of the primary's format. The
// buffer (the exe's optional storage for the pixels) is not used by the
// port.
BSurface *Read_PCX_File(CCFileClass &file, unsigned char *palette);

class PCX
{
public:
    // game.exe 0x0068C600 (YRpp PCX::ForceLoadFile, thiscall): load
    // `name` into the cache, replacing an entry of that name. `mode` 2
    // converts an 8-bit picture to 16-bit pixels through its palette;
    // mode 1 keeps the indices (and the palette); `remap` with mode 1
    // turns each index into its colour's red value (the alpha masks,
    // DLGSYSA.PCX). False when the file cannot be read.
    bool ForceLoadFile(char const *name, int mode, int remap);
    // game.exe 0x0068CA20 (thiscall): ForceLoadFile(name, 1, 1).
    bool LoadFile(char const *name);
    // game.exe 0x0068CA40 (YRpp PCX::GetSurface, thiscall): the cached
    // picture `name`, NULL when it is not loaded; its palette into
    // `palette` (768 bytes) when not NULL.
    BSurface *GetSurface(char const *name, unsigned char *palette = 0);

    // game.exe 0x0068CCE0 (inferred name Blit_Tiled, stdcall): `source`
    // repeated over `dest` of `surface` (16-bit), starting at
    // (`x`, `y`) of the source; a source larger than the rectangle is
    // centred on it.
    static bool Blit_Tiled(Rect const &dest, Surface &surface, Surface &source, int x, int y);

    // game.exe 0x0068CE80 (YRpp PCX::BlitToSurface, stdcall): every
    // pixel of `source` (16-bit) that is not `key` to `dest`'s origin on
    // `surface`; no clipping (the callers keep it inside).
    static bool BlitToSurface(Rect const &dest, Surface &surface, Surface &source, unsigned short key);

    // The one cache (0x00A76378; YRpp PCX::Instance).
    static PCX Instance;

private:
    struct Entry
    {
        char Name[32];
        BSurface *Picture;
        unsigned char Palette[768];
        Entry *Next;
    };
    Entry *Find(char const *name) const;

    static const int kBuckets = 64;
    Entry *Buckets[kBuckets];
};

#endif
