#
# Copyright 2020 Electronic Arts Inc.
#
# TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
# software: you can redistribute it and/or modify it under the terms of
# the GNU General Public License as published by the Free Software Foundation,
# either version 3 of the License, or (at your option) any later version.

# TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
# in the hope that it will be useful, but with permitted additional restrictions
# under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
# distributed with this program. You should have received a copy of the
# GNU General Public License along with permitted additional restrictions
# with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection
#
# Modified for RA2 PPC: Python port of LCW_Uncompress from REDALERT/LCWUNCMP.CPP
# (Ian M. Leslie, Westwood Studios 1995), used as the host reference in the
# x86 oracle test tools/x86oracle/test_lcw.py. Works on a bytearray that
# stands for memory, so the long-run fill's word stores (aligned to the
# destination address, two words per step, which may store up to four bytes
# past the run) behave exactly as in the C code.

"""Reference LCW (Format80) decompressor, a port of EA's LCWUNCMP.CPP."""


def lcw_uncompress(src, mem, dest, dest_addr):
    """Decompresses `src` (bytes) into `mem` (bytearray) at index `dest`.
    `dest_addr` is the address the destination has in the emulated memory
    (its low two bits steer the fill's alignment). Returns the number of
    destination bytes written, as LCW_Uncompress does."""
    s = 0
    d = dest
    while True:
        op = src[s]
        s += 1
        if not op & 0x80:
            # Short copy from destination, relative: 0cccpppp pppppppp.
            count = (op >> 4) + 3
            c = d - (src[s] + ((op & 0x0F) << 8))
            s += 1
            for _ in range(count):
                mem[d] = mem[c]
                d += 1
                c += 1
        elif not op & 0x40:
            if op == 0x80:
                return d - dest
            # Medium copy from source: 10cccccc, then c bytes.
            count = op & 0x3F
            mem[d:d + count] = src[s:s + count]
            d += count
            s += count
        elif op == 0xFE:
            # Long run: 0xFE, count (word), byte.
            count = src[s] | (src[s + 1] << 8)
            data = src[s + 2]
            s += 3
            addr = dest_addr + (d - dest)
            pad = 4 - (addr & 3)                  # 1..4 bytes to the next word
            count = (count - pad) & 0xFFFFFFFF    # unsigned, as in the C code
            for _ in range(pad):
                mem[d] = data
                d += 1
            end = d + (count & 0xFFFFFFFC)
            w = d
            while w < end:                         # two words per step
                mem[w:w + 8] = bytes([data]) * 8
                w += 8
            d = end
            for _ in range(count & 3):
                mem[d] = data
                d += 1
        elif op == 0xFF:
            # Long copy from destination, absolute: 0xFF, count, offset (words).
            count = src[s] | (src[s + 1] << 8)
            c = dest + (src[s + 2] | (src[s + 3] << 8))
            s += 4
            for _ in range(count):
                mem[d] = mem[c]
                d += 1
                c += 1
        else:
            # Medium copy from destination, absolute: 11cccccc, offset (word).
            count = (op & 0x3F) + 3
            c = dest + (src[s] | (src[s + 1] << 8))
            s += 2
            for _ in range(count):
                mem[d] = mem[c]
                d += 1
                c += 1
