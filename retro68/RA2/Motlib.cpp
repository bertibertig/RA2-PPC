// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The .HVA reader of game.exe 1.006 (Motlib.h): a 16-byte name, the frame
// and section counts, the section names (skipped), then the matrices,
// frame-major, 12 little-endian floats each.

#include "Motlib.h"

#include <string.h>

#include "Wwfile.h"

namespace {

inline unsigned long LE32(unsigned char const *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) |
           ((unsigned long)p[3] << 24);
}

}  // namespace

// game.exe 0x0059EB70
MotLib::MotLib(FileClass *file) : LoadFailed(false), SectionCount(0), FrameCount(0), Matrices(0)
{
    if (!Read_File(file))
        LoadFailed = true;
}

// game.exe 0x0059EBA0
MotLib::~MotLib(void)
{
    delete[] Matrices;
    Matrices = 0;
}

// game.exe 0x0059EBC0. The header read is not checked, as in the exe.
bool MotLib::Read_File(FileClass *file)
{
    delete[] Matrices;
    Matrices = 0;
    if (!file->Open(1))
        return false;
    unsigned char header[0x18];
    memset(header, 0, sizeof(header));
    file->Read(header, 0x18);
    SectionCount = LE32(header + 0x14);
    FrameCount = LE32(header + 0x10);
    Matrices = new Matrix3D[FrameCount * SectionCount];
    if (Matrices == 0) {
        file->Close();
        return false;
    }
    file->Seek((long)(SectionCount << 4), SEEK_CUR);
    for (unsigned long frame = 0; frame < FrameCount; frame++) {
        for (unsigned long section = 0; section < SectionCount; section++) {
            unsigned char raw[0x30];
            if (file->Read(raw, 0x30) != 0x30) {
                file->Close();
                delete[] Matrices;
                Matrices = 0;
                return false;
            }
            Matrix3D &m = Matrices[SectionCount * frame + section];
            for (int r = 0; r < 3; r++) {
                for (int c = 0; c < 4; c++) {
                    unsigned long bits = LE32(raw + 16 * r + 4 * c);
                    memcpy(&m.Row[r][c], &bits, 4);
                }
            }
        }
    }
    file->Close();
    return true;
}

// game.exe 0x0059ED30
void MotLib::Scale(float scale)
{
    for (unsigned long frame = 0; frame < FrameCount; frame++)
        for (unsigned long section = 0; section < SectionCount; section++)
            Matrices[SectionCount * frame + section].Scale_Translation(scale);
}
