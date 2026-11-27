// RA2 PPC, GNU General Public License version 3 (LICENSE).

#include "Crc.h"

static WWUInt32 Table[256];
static bool TableReady = false;

static void Build_Table(void)
{
    for (WWUInt32 n = 0; n < 256; n++) {
        WWUInt32 c = n;
        for (int k = 0; k < 8; k++) {
            c = (c & 1) ? (0xEDB88320UL ^ (c >> 1)) : (c >> 1);
        }
        Table[n] = c;
    }
    TableReady = true;
}

// game.exe 0x00494190
WWUInt32 CRC32_Update(void const *data, int length, WWUInt32 crc)
{
    if (!TableReady) {
        Build_Table();
    }
    unsigned char const *p = (unsigned char const *)data;
    crc = ~crc;
    while (length-- > 0) {
        crc = Table[(crc ^ *p++) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

void CRCEngine::Add_Group(void)
{
    CRC = CRC32_Update(Staging, 4, CRC);
    Index = 0;
}

// game.exe 0x00493FC0
WWUInt32 CRCEngine::operator()(void const *buffer, int length)
{
    unsigned char const *p = (unsigned char const *)buffer;
    if (p != 0 && length > 0) {
        // Complete a group left over from an earlier call.
        while (Index != 0 && Index < 4 && length > 0) {
            Staging[Index++] = *p++;
            length--;
            if (Index == 4) {
                // The exe also stores the index byte at Staging[4] here
                // (one byte past the buffer); nothing reads it.
                Add_Group();
            }
        }
        int groups = length / 4;
        if (groups > 0) {
            CRC = CRC32_Update(p, groups * 4, CRC);
            p += groups * 4;
            length -= groups * 4;
        }
        while (length > 0) {
            if (Index == 0) {
                Staging[0] = Staging[1] = Staging[2] = Staging[3] = 0;
            }
            Staging[Index++] = *p++;
            length--;
            if (Index == 4) {
                Add_Group();
            }
        }
    }
    return Value();
}

WWUInt32 CRCEngine::Value(void) const
{
    if (Index == 0) {
        return CRC;
    }
    unsigned char group[4];
    for (int i = 0; i < 4; i++) {
        group[i] = Staging[i];
    }
    group[Index] = (unsigned char)Index;
    for (int i = Index + 1; i < 4; i++) {
        group[i] = group[0];
    }
    return CRC32_Update(group, 4, CRC);
}
