// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Saving and loading games (Phase 7): ScenarioClass::SaveGame 0x006554A0,
// LoadGame 0x00656890, Put_All 0x006558B0, Get_All 0x00656B80 (all in
// Scenario.CPP in game.exe; Westwood's Tiberian Sun had them in
// SAVELOAD.CPP). Format: re/formats/save.md; objects: Persist.h.
//
// Skeleton: the container (summary property set and the streams of
// SavegameInformation 0x00659240) and the CONTENTS block stream
// (CStreamClass's LZO blocks). Put_All/Get_All follow in m7.1.

#include "Saveload.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "Lzo.h"
#include "Persist.h"
#include "ra2_platform.h"

// CONTENTS: blocks of u32 compressed size, u32 uncompressed size, LZO1X
// data; 65,536 bytes of state per block (re/formats/save.md).
bool Saveload_Unpack_Contents(unsigned char const *data, unsigned size, PersistStream &stream)
{
    unsigned offset = 0;
    unsigned char *block = (unsigned char *)malloc(0x10000);
    if (block == 0)
        return false;
    while (offset + 8 <= size) {
        unsigned csize = data[offset] | (data[offset + 1] << 8) | (data[offset + 2] << 16) | ((unsigned)data[offset + 3] << 24);
        offset += 8;
        if (csize > size - offset) {
            Persist_Log("CONTENTS block of %u bytes past the end", csize);
            free(block);
            return false;
        }
        unsigned got = 0;
        LZO1X_Decompress(data + offset, csize, block, &got, 0x10000);
        if (!stream.Write(block, got)) {
            free(block);
            return false;
        }
        offset += csize;
    }
    free(block);
    stream.Position = 0;
    return true;
}

bool Saveload_Pack_Contents(PersistStream const &stream, unsigned char **data, unsigned *size)
{
    unsigned blocks = (stream.Size + 0xFFFF) / 0x10000;
    unsigned max = blocks * (8 + 0x10000 + 0x10000 / 16 + 67) + 8;
    unsigned char *out = (unsigned char *)malloc(max);
    if (out == 0)
        return false;
    unsigned pos = 0;
    for (unsigned at = 0; at < stream.Size; at += 0x10000) {
        unsigned len = stream.Size - at < 0x10000 ? stream.Size - at : 0x10000;
        unsigned clen = LZO1X_Compress(stream.Data + at, len, out + pos + 8);
        unsigned char *h = out + pos;
        h[0] = (unsigned char)clen;
        h[1] = (unsigned char)(clen >> 8);
        h[2] = (unsigned char)(clen >> 16);
        h[3] = (unsigned char)(clen >> 24);
        h[4] = (unsigned char)len;
        h[5] = (unsigned char)(len >> 8);
        h[6] = (unsigned char)(len >> 16);
        h[7] = (unsigned char)(len >> 24);
        pos += 8 + clen;
    }
    *data = out;
    *size = pos;
    return true;
}

// Stand-ins until Put_All/Get_All are in (m7.1): logged, nothing saved.
bool Save_Game(char const *file, wchar_t const *description)
{
    RA2Log("unported: SaveGame %s (0x006554A0)", file);
    return false;
}

bool Load_Game(char const *file)
{
    RA2Log("unported: LoadGame %s (0x00656890)", file);
    return false;
}
