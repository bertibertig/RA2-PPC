#!/usr/bin/env python3
"""Extracts the Windows mouse pointers from the user's own game.exe into
RA2Cursors.dat for retro68/Platform/cursor.c (build step, run by CMake and
host_run.sh; the file is game data and never enters the repository).
Taken over from Siedler 4 PPC.

    python3 -I tools/make_cursors.py game.exe OUT.dat

game.exe 1.006 holds one cursor group (RT_GROUP_CURSOR 104, RT_CURSOR 6:
a monochrome 32x32 arrow, hot spot 1,0), the main window's class cursor
(LoadCursorA in Create_Main_Window 0x00737BD0), which Windows shows in the
shell's menus. Windows draws such a pointer as
screen = (screen AND mask) XOR image.

File format (little-endian):
    "R2CU", u32 version 1, u16 cursor count
    per cursor: u16 group id, u16 hot spot x, u16 hot spot y, u16 0,
                u32 AND rows[32], u32 XOR rows[32]
                (top row first, bit 31 = the leftmost pixel; an XOR bit
                means white)
"""

import struct
import sys

import pefile

RT_CURSOR, RT_GROUP_CURSOR = 1, 12


def resources(pe):
    found = {}
    for kind in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        if kind.id not in (RT_CURSOR, RT_GROUP_CURSOR):
            continue
        for entry in kind.directory.entries:
            data = entry.directory.entries[0].data.struct
            found[(kind.id, entry.id)] = pe.get_data(data.OffsetToData, data.Size)
    return found


def cursor(data):
    """Hot spot and the masks of one RT_CURSOR (hot spot, then a DIB of
    the XOR image above the AND mask, bottom row first)."""
    hot_x, hot_y = struct.unpack_from("<HH", data, 0)
    header, width, height, planes, bits = struct.unpack_from("<IiiHH", data, 4)
    if (header, width, height, planes, bits) != (40, 32, 64, 1, 1):
        raise ValueError(f"unexpected cursor format {header} {width}x{height} {planes}/{bits}")
    palette = data[44:52]
    if palette != bytes.fromhex("00000000ffffff00"):
        raise ValueError(f"unexpected cursor palette {palette.hex()}")
    image, mask = data[52:180], data[180:308]
    rows = lambda block: [int.from_bytes(block[row * 4:row * 4 + 4], "big") for row in range(31, -1, -1)]
    return hot_x, hot_y, rows(mask), rows(image)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    pe = pefile.PE(sys.argv[1])
    found = resources(pe)
    groups = sorted(group for kind, group in found if kind == RT_GROUP_CURSOR)
    out = bytearray(b"R2CU" + struct.pack("<IH", 1, len(groups)))
    for group in groups:
        data = found[(RT_GROUP_CURSOR, group)]
        if struct.unpack_from("<H", data, 4)[0] != 1:
            raise ValueError(f"cursor group {group}: more than one image")
        hot_x, hot_y, mask, image = cursor(found[(RT_CURSOR, struct.unpack_from("<H", data, 18)[0])])
        out += struct.pack("<4H", group, hot_x, hot_y, 0)
        out += struct.pack("<32I", *mask) + struct.pack("<32I", *image)
    with open(sys.argv[2], "wb") as handle:
        handle.write(out)
    print(f"{len(groups)} cursors -> {sys.argv[2]}")


if __name__ == "__main__":
    main()
