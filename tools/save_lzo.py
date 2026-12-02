#!/usr/bin/env python3
"""LZO1X block stream of a Red Alert 2 save game's CONTENTS stream.

    python3 -I tools/save_lzo.py FILE.sav OUT.bin

Writes the decompressed game state of FILE.sav to OUT.bin (keep OUT.bin
outside the repository: it is derived from game data). CONTENTS is a chain
of blocks `u32 compressed size, u32 uncompressed size, LZO1X data`
(re/formats/save.md). Used as a module by tools/save_walk.py.

The decompressor follows the LZO1X instruction set as described in
retro68/WWLib/Lzo.cpp (game.exe 0x0053E970).
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cfb_list import CompoundFile  # noqa: E402


def lzo1x_decompress(src, out_max=1 << 20):
    ip = 0
    out = bytearray()
    n = len(src)

    def copy_match(dist, length):
        start = len(out) - dist
        if start < 0:
            raise ValueError("LZO look-behind before the start")
        for i in range(length):
            out.append(out[start + i])

    state = 0  # literals copied by the last instruction (0, 1..3, 4 = long run)
    if src[ip] > 17:
        t = src[ip] - 17
        ip += 1
        out += src[ip:ip + t]
        ip += t
        state = 4 if t >= 4 else t
    while True:
        t = src[ip]
        ip += 1
        if t < 16:
            if state == 0:
                # literal run
                if t == 0:
                    while src[ip] == 0:
                        t += 255
                        ip += 1
                    t += 15 + src[ip]
                    ip += 1
                t += 3
                out += src[ip:ip + t]
                ip += t
                state = 4
                continue
            if state == 4:
                # M1 after a long literal run: 3 bytes, 0x801.. back
                dist = 1 + 0x0800 + (t >> 2) + (src[ip] << 2)
                ip += 1
                copy_match(dist, 3)
            else:
                # M1 after a short literal run: 2 bytes
                dist = 1 + (t >> 2) + (src[ip] << 2)
                ip += 1
                copy_match(dist, 2)
            s = t & 3
        elif t >= 64:
            # M2
            dist = 1 + ((t >> 2) & 7) + (src[ip] << 3)
            ip += 1
            copy_match(dist, (t >> 5) - 1 + 2)
            s = t & 3
        elif t >= 32:
            # M3
            length = t & 31
            if length == 0:
                while src[ip] == 0:
                    length += 255
                    ip += 1
                length += 31 + src[ip]
                ip += 1
            v = src[ip] | (src[ip + 1] << 8)
            ip += 2
            copy_match(1 + (v >> 2), length + 2)
            s = v & 3
        else:
            # M4 (16..31)
            length = t & 7
            if length == 0:
                while src[ip] == 0:
                    length += 255
                    ip += 1
                length += 7 + src[ip]
                ip += 1
            v = src[ip] | (src[ip + 1] << 8)
            ip += 2
            dist = ((t & 8) << 11) + (v >> 2)
            if dist == 0:
                return bytes(out), ip
            copy_match(dist + 0x4000, length + 2)
            s = v & 3
        if s:
            out += src[ip:ip + s]
            ip += s
            state = s
        else:
            state = 0
        if ip >= n:
            raise ValueError("LZO stream without an end marker")


def contents_blocks(data):
    """Yields (compressed size, uncompressed size, payload) per block."""
    off = 0
    while off + 8 <= len(data):
        csize, usize = struct.unpack_from("<II", data, off)
        off += 8
        yield csize, usize, data[off:off + csize]
        off += csize


def decompress_contents(data):
    out = bytearray()
    for csize, usize, payload in contents_blocks(data):
        block, _ = lzo1x_decompress(payload)
        out += block
    return bytes(out)


def read_save(path):
    with open(path, "rb") as f:
        cf = CompoundFile(f.read())
    streams = {}
    for i in cf.children(0):
        e = cf.entries[i]
        if e["type"] == 2:
            streams[e["name"]] = cf.stream_data(e)
    return streams


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    streams = read_save(argv[0])
    state = decompress_contents(streams["CONTENTS"])
    with open(argv[1], "wb") as f:
        f.write(state)
    print("%d bytes" % len(state))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
