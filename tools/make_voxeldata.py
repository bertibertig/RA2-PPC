#!/usr/bin/env python3
"""Copies the voxel normal tables from the user's own game.exe into
RA2Voxel.dat for retro68/RA2/Voxdraw.cpp (build step, run by CMake and
host_run.sh; the file is derived from game data and never enters the
repository).

    python3 -I tools/make_voxeldata.py game.exe OUT.dat

game.exe 1.006 keeps the tables of the VXL normals modes 1..4 as float
triples: the pointers at 0x007F9F80 (index = mode), the counts at
0x007F9F94 (16, 36, 64 and 245). The shade table (0x0071BAA0) lights each
normal; the tables are measured data, not computable, so they come from
the user's exe like the cursors (make_cursors.py).

File format (little-endian):
    "RA2VOX\\0\\0", u32 version 1, u32 set count 4
    per set (modes 1..4): u32 count, count x (f32 x, f32 y, f32 z)
    then (m5.3, Combat.cpp) "ATAN", f32 step (0x00817DF8), u32 count 0x1001,
    count x f32: the arc tangent table of Fast_Atan2 (0x004BA600, table
    0x00813DF4); it is not a plain atan(i * step) (rounded or truncated, it
    differs in most entries), so it comes from the exe as well.

Yuri's Revenge (Phase 9): the same tables in gamemd.exe 1.001 at other
addresses (pointers 0x008469E0, counts 0x008469F4, atan step 0x008650B8,
table 0x008610B4; found by their bytes). The layout whose counts match is
taken.
"""

import struct
import sys

import pefile

# (name, pointers, counts, atan step, atan table)
LAYOUTS = (
    ("game.exe 1.006", 0x007F9F80, 0x007F9F94, 0x00817DF8, 0x00813DF4),
    ("gamemd.exe 1.001", 0x008469E0, 0x008469F4, 0x008650B8, 0x008610B4),
)
ATAN_COUNT = 0x1001
EXPECTED = {1: 16, 2: 36, 3: 64, 4: 245}


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    pe = pefile.PE(sys.argv[1], fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase

    def read(va, size):
        return pe.get_data(va - base, size)

    def u32(va):
        return struct.unpack("<I", read(va, 4))[0]

    for layout in LAYOUTS:
        try:
            if all(u32(layout[2] + 4 * mode) == EXPECTED[mode] for mode in EXPECTED):
                break
        except pefile.PEFormatError:
            continue
    else:
        sys.exit(f"{sys.argv[1]}: no voxel normal tables found (not game.exe 1.006 or gamemd.exe 1.001?)")
    _, POINTERS, COUNTS, ATAN_STEP, ATAN_TABLE = layout

    out = [b"RA2VOX\0\0", struct.pack("<II", 1, 4)]
    for mode in range(1, 5):
        pointer = struct.unpack("<I", read(POINTERS + 4 * mode, 4))[0]
        count = struct.unpack("<I", read(COUNTS + 4 * mode, 4))[0]
        out.append(struct.pack("<I", count))
        out.append(read(pointer, 12 * count))
    out.append(b"ATAN")
    out.append(read(ATAN_STEP, 4))
    out.append(struct.pack("<I", ATAN_COUNT))
    out.append(read(ATAN_TABLE, 4 * ATAN_COUNT))
    with open(sys.argv[2], "wb") as f:
        f.write(b"".join(out))


if __name__ == "__main__":
    main()
