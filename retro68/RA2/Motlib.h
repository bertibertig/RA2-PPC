// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The motion library of game.exe 1.006: MotLib, one .HVA file (frames x
// sections 3x4 matrices; the class name from the exe's "Failed to create
// MotLib!"). File name inferred (0x0059EB70..0x0059EDC0 lie in an
// unnamed stretch of the module map). Format: re/formats/vxl.md.

#ifndef RA2_MOTLIB_H
#define RA2_MOTLIB_H

#include "Matrix3d.h"

class FileClass;

class MotLib
{
public:
    // game.exe 0x0059EB70 (thiscall file): LoadFailed when Read_File fails.
    MotLib(FileClass *file);
    // game.exe 0x0059EBA0
    ~MotLib(void);

    // game.exe 0x0059EBC0 (thiscall, ret 4): true on success.
    bool Read_File(FileClass *file);
    // game.exe 0x0059ED30 (thiscall float): every translation times
    // `scale` (ObjectTypeClass::LoadVoxel passes the VXL's first tailer's
    // HVAMultiplier).
    void Scale(float scale);

    // The matrix of `section` in `frame` (0x006D2565: frame % FrameCount).
    Matrix3D const &Get(unsigned frame, unsigned section) const
    {
        return Matrices[(frame % FrameCount) * SectionCount + section];
    }

    bool LoadFailed;            // +0x00
    unsigned long SectionCount; // +0x04
    unsigned long FrameCount;   // +0x08
    Matrix3D *Matrices;         // +0x0C, frame-major
};

#endif
