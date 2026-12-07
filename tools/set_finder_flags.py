#!/usr/bin/env python3
"""Sets Finder flags in a MacBinary file (build step: Retro68's Rez
writes the flags as 0, so the Finder would ignore the application's BNDL
and show the generic icon).

    python3 -I tools/set_finder_flags.py FILE.bin 0x2000

The flags are ORed in (0x2000 = kHasBundle); the file is written as
MacBinary II with a header CRC.
"""

import struct
import sys


def crc16_xmodem(data):
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else (crc << 1)
            crc &= 0xFFFF
    return crc


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    path, add = sys.argv[1], int(sys.argv[2], 0)
    with open(path, "r+b") as f:
        header = bytearray(f.read(128))
        if len(header) != 128 or header[0] != 0 or header[74] != 0 or not 1 <= header[1] <= 63:
            sys.exit(f"{path}: not a MacBinary file")
        if header[122] >= 129 and crc16_xmodem(header[:124]) != struct.unpack(">H", header[124:126])[0]:
            sys.exit(f"{path}: MacBinary header CRC mismatch")
        header[122] = header[123] = 129  # Rez writes MacBinary I; the CRC makes it II
        flags = ((header[73] << 8) | header[101]) | add
        header[73], header[101] = flags >> 8, flags & 0xFF
        header[124:126] = struct.pack(">H", crc16_xmodem(header[:124]))
        f.seek(0)
        f.write(header)


if __name__ == "__main__":
    main()
