# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""ConvertClass shade tables and the 16-bit span blitters (vectors.cpp)
against the original x86 code of game.exe 1.006 in the Unicorn oracle
(tools/x86oracle).

    uv run -q --with unicorn==2.1.1 --with pefile python -I tests/shape/oracle_compare.py VECTORS

Functions: the shade table builder 0x004ABA00 (RGB565 and RGB555, 1..9
shades, random palettes), BlitPlainXlat<unsigned short>::Blit_Copy
0x00486E90, BlitTransXlat 0x004861C0, BlitTransDarken 0x00486F80,
RLEBlitTransXlat 0x00489810 and RLEBlitTransDarken 0x00489940 (random rows,
lead skips into and across transparent runs, whole window around the span
compared).
"""

import os
import random
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools", "x86oracle"))
from oracle import Oracle  # noqa: E402

SHADE_TABLES = 0x004ABA00
BLITTERS = [0x00486E90, 0x004861C0, 0x00486F80, 0x00489810, 0x00489940]
NAMES = ["BlitPlainXlat", "BlitTransXlat", "BlitTransDarken", "RLEBlitTransXlat", "RLEBlitTransDarken"]
FORMATS = {0: (11, 3, 5, 2, 0, 3), 1: (10, 3, 5, 3, 0, 3)}  # red L/R, green L/R, blue L/R
MARGIN = 24


def rle_row(rng, pixels):
    out, n = bytearray(), 0
    while n < pixels:
        if rng.random() < 0.35:
            run = rng.choice([0, 1, 2, 3, rng.randint(1, 40)])
            out += bytes((0, run))
            n += run
        else:
            out.append(rng.randint(1, 255))
            n += 1
    return bytes(out)


def main():
    vectors = sys.argv[1]
    rng = random.Random(0x5348504C)
    o = Oracle()
    table = o.alloc(9 * 512)
    pal = o.alloc(768)
    obj = o.alloc(16)
    win = o.alloc(0x4000)
    src = o.alloc(0x4000)
    items = []  # (kind, payload, expected, label)

    for fmt, (rl, rr, gl, gr, bl, br) in FORMATS.items():
        for addr, v in ((0x852FB8, rl), (0x852FBC, rr), (0x852FC8, gl), (0x852FCC, gr),
                        (0x852FC0, bl), (0x852FC4, br)):
            o.write_u32(addr, v)
        for shades in (1, 2, 3, 4, 5, 8, 9):
            for _ in range(3):
                palette = bytes(rng.choice([0, 252, rng.randrange(256)]) for _ in range(768))
                o.write(pal, palette)
                o.call(SHADE_TABLES, ecx=table, edx=shades, stack=[pal])
                items.append((1, struct.pack("<II", fmt, shades) + palette,
                              o.read(table, shades * 512), "shade %d/%d" % (fmt, shades)))

    for which, addr in enumerate(BLITTERS):
        for _ in range(60):
            length = rng.choice([0, 1, 2, 3, rng.randint(1, 300)])
            rle = which >= 3
            leadskip = rng.choice([0, 0, 1, 2, rng.randint(0, 60)]) if rle else 0
            data = rle_row(rng, length + leadskip + rng.randint(0, 3)) if rle else \
                bytes(rng.choice([0, 0, rng.randint(1, 255)]) for _ in range(max(length, 0)))
            tab = [rng.getrandbits(16) for _ in range(256)]
            mask = rng.choice([0x7BEF, 0x3DEF, rng.getrandbits(16)])
            pixels = length + 2 * MARGIN + 80
            window = [rng.getrandbits(16) for _ in range(pixels)]
            o.write(win, struct.pack("<%dH" % pixels, *window))
            o.write(src, data + b"\0" * 8)
            o.write(table, struct.pack("<256H", *tab))
            o.write(obj, struct.pack("<II", 0, mask if which in (2, 4) else table))
            dest = win + 2 * MARGIN
            if rle:
                o.call(addr, ecx=obj, stack=[dest, src, length, leadskip, 0, 0, 0, 1000, 0, 0])
            else:
                o.call(addr, ecx=obj, stack=[dest, src, length, 0, 0, 0, 1000, 0])
            expect = o.read(win, 2 * pixels)
            payload = struct.pack("<IIIII", which, length, leadskip, MARGIN, mask)
            payload += struct.pack("<256H", *tab) + struct.pack("<I", pixels)
            payload += struct.pack("<%dH" % pixels, *window) + struct.pack("<I", len(data)) + data
            items.append((2, payload, expect, NAMES[which]))

    with tempfile.TemporaryDirectory() as tmp:
        cases_path = os.path.join(tmp, "cases.bin")
        results_path = os.path.join(tmp, "results.bin")
        with open(cases_path, "wb") as f:
            for kind, payload, _, _ in items:
                f.write(struct.pack("<II", kind, len(payload)) + payload)
        subprocess.run([vectors, cases_path, results_path], check=True, timeout=600)
        with open(results_path, "rb") as f:
            results = f.read()
    pos, failures, counts = 0, {}, {}
    for kind, _, expect, label in items:
        (n,) = struct.unpack_from("<I", results, pos)
        got = results[pos + 4:pos + 4 + n]
        pos += 4 + n
        key = label.split()[0]
        counts[key] = counts.get(key, 0) + 1
        if got != expect:
            failures[key] = failures.get(key, 0) + 1
    for key in counts:
        bad = failures.get(key, 0)
        print("%s oracle %s: %d cases%s" % ("ok  " if not bad else "FAIL", key, counts[key],
                                              ", %d differ" % bad if bad else ""))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
