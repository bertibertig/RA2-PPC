# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""Reconstructed WWLib functions (vectors.cpp) against the original x86 code
of game.exe 1.006 in the Unicorn oracle (tools/x86oracle).

    uv run -q --with unicorn==2.1.1 --with pefile python -I tests/wwlib/oracle_compare.py VECTORS [CASES]

Functions: LCW_Uncompress 0x00534B50 (every destination alignment, whole
window compared, so the fill's overrun of up to 4 bytes must match),
LCW_Comp 0x00534D40 (incl. 0- and 1-byte input with the same bytes after
the source end), CRC32_Update 0x00494190, CRCEngine::operator()
0x00493FC0 (chained, all tail lengths), MSVC qsort 0x00781D46 with the
index compare 0x00511300 (duplicate IDs: the order of equal keys
matters for INI lookups), strtrim 0x006EEF10 and Read_Line 0x00639670.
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
import test_lcw  # noqa: E402

LCW_UNCOMPRESS = 0x00534B50
LCW_COMP = 0x00534D40
CRC32_UPDATE = 0x00494190
CRC_ENGINE = 0x00493FC0
QSORT = 0x00781D46
INDEX_COMPARE = 0x00511300
STRTRIM = 0x006EEF10
READ_LINE = 0x00639670
STRAW_GET_STUB = 0x00638B30     # RawFileClass::Error (empty, unused here)

K_LCW_UNCOMP, K_LCW_COMP, K_CRC32, K_CRC_ENGINE, K_QSORT, K_STRTRIM, K_READLINE = range(1, 8)
WINDOW = 0x10000 + 0x200
MARGIN = 0x100


def record(kind, payload):
    return struct.pack("<II", kind, len(payload)) + payload


class Cases:
    def __init__(self, o, rng):
        self.o, self.rng = o, rng
        self.items = []         # (kind, payload, expected result bytes, label)
        self.src = o.alloc(0x40000)
        self.win = o.alloc(WINDOW)
        self.tmp = o.alloc(0x40000)
        self.obj = o.alloc(16)
        self.vtbl = o.alloc(16)
        self.eof = o.alloc(16)
        self.stream = b""
        self.pos = 0
        o.write(self.obj, struct.pack("<I", self.vtbl))
        o.write(self.vtbl, struct.pack("<III", 0, 0, STRAW_GET_STUB))
        o.stub(STRAW_GET_STUB, self._get, pop=8)

    def _get(self, o, args):
        buf, n = args[0], args[1]
        data = self.stream[self.pos:self.pos + n]
        self.pos += len(data)
        o.write(buf, data)
        return len(data)

    def lcw_uncomp(self, stream, align, label):
        o, rng = self.o, self.rng
        n_out = 0
        fill = bytes(rng.randrange(256) for _ in range(64)) * (WINDOW // 64)
        o.write(self.win, fill)
        o.write(self.src, stream)
        count, _ = o.call(LCW_UNCOMPRESS, ecx=self.src, edx=self.win + MARGIN + align, stack=[0])
        expect = struct.pack("<I", count) + o.read(self.win, WINDOW)
        payload = struct.pack("<II", MARGIN + align, WINDOW) + fill + stream
        self.items.append((K_LCW_UNCOMP, payload, expect, label))
        return n_out

    def lcw_comp(self, data, trailing, label):
        o = self.o
        o.write(self.src, data + trailing)
        n, _ = o.call(LCW_COMP, ecx=self.src, edx=self.tmp, stack=[len(data)],
                      max_insns=2_000_000_000)
        self.items.append((K_LCW_COMP, struct.pack("<I", len(data)) + data + trailing,
                           o.read(self.tmp, n), label))

    def crc32(self, data, init):
        o = self.o
        o.write(self.src, data)
        got, _ = o.call(CRC32_UPDATE, ecx=self.src, edx=len(data), stack=[init])
        self.items.append((K_CRC32, struct.pack("<I", init) + data, struct.pack("<I", got), "crc32"))

    def crc_engine(self, chunks):
        o = self.o
        o.write(self.tmp, b"\0" * 12)
        results = b""
        payload = struct.pack("<I", len(chunks))
        for c in chunks:
            o.write(self.src, c)
            got, _ = o.call(CRC_ENGINE, ecx=self.tmp, stack=[self.src, len(c)])
            results += struct.pack("<I", got)
            payload += struct.pack("<I", len(c)) + c
        self.items.append((K_CRC_ENGINE, payload, results, "crcengine"))

    def qsort(self, nodes):
        o = self.o
        blob = b"".join(struct.pack("<iI", i, d) for i, d in nodes)
        o.write(self.src, blob)
        o.call(QSORT, stack=[self.src, len(nodes), 8, INDEX_COMPARE])
        self.items.append((K_QSORT, struct.pack("<I", len(nodes)) + blob,
                           o.read(self.src, len(blob)), "qsort"))

    def strtrim(self, text):
        o = self.o
        buf = (text + b"\0" * 0x200)[:0x200]
        o.write(self.src, buf)
        o.call(STRTRIM, ecx=self.src)
        self.items.append((K_STRTRIM, buf, o.read(self.src, 0x200), "strtrim"))

    def read_line(self, stream, size, calls):
        o = self.o
        self.stream, self.pos = stream, 0
        out = b""
        for _ in range(calls):
            o.write(self.tmp, b"\xCC" * size)
            o.write(self.eof, b"\0" * 4)
            got, _ = o.call(READ_LINE, ecx=self.obj, edx=self.tmp, stack=[size, self.eof])
            out += struct.pack("<I", got) + bytes([o.read(self.eof, 1)[0] & 1]) + b"\0\0\0"
            out += o.read(self.tmp, size)
        self.items.append((K_READLINE, struct.pack("<II", size, calls) + stream, out, "readline"))


def main():
    vectors = sys.argv[1]
    lcw_cases = int(sys.argv[2]) if len(sys.argv) > 2 else 64
    rng = random.Random(0x57574C)
    o = Oracle()
    c = Cases(o, rng)

    # LCW_Uncompress: constructed streams at every alignment mod 8.
    for i in range(lcw_cases):
        stream, _ = test_lcw.build_stream(rng)
        c.lcw_uncomp(stream, i % 8, "lcw_uncomp")
    # Fill runs that end at every alignment (the word-store overrun).
    for align in range(8):
        for n in range(1, 13):
            stream = bytes([0x81, 0x55, 0xFE, n, 0, 0xA7, 0x80])
            c.lcw_uncomp(stream, align, "lcw_fill_overrun")
    # LCW_Comp: structured data, plus 0/1/2-byte inputs.
    for i in range(lcw_cases // 2):
        c.lcw_comp(test_lcw.structured_data(rng), bytes(rng.randrange(256) for _ in range(64)), "lcw_comp")
    for n in (0, 1, 2):
        for t in range(4):
            trailing = bytes(rng.randrange(256) for _ in range(64)) if t else b"\0" * 64
            c.lcw_comp(bytes(rng.randrange(256) for _ in range(n)), trailing, "lcw_comp_%d" % n)
    # CRC.
    for n in [0, 1, 2, 3, 4, 5, 7, 8, 9, 255, 4096] + [rng.randint(0, 5000) for _ in range(20)]:
        c.crc32(bytes(rng.randrange(256) for _ in range(n)), rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32)]))
    for _ in range(40):
        c.crc_engine([bytes(rng.randrange(256) for _ in range(rng.choice([0, 1, 2, 3, 4, 5, 6, 7, rng.randint(0, 600)])))
                      for _ in range(rng.randint(1, 6))])
    for name in [b"General", b"PublicKey", b"Digest", b"RULES.INI", b"LOCAL.MIX", b"a", b"ab", b"abc"]:
        c.crc_engine([name])
    # qsort with duplicates (INI index order of equal IDs).
    for n in [0, 1, 2, 3, 7, 8, 9, 10, 15, 16, 31, 100, 500, 1165]:
        for dup in (False, True):
            ids = [rng.getrandbits(32) - (1 << 31) for _ in range(n)]
            if dup and n:
                pool = ids[:max(1, n // 4)]
                ids = [rng.choice(pool) for _ in range(n)]
            c.qsort([(i, k) for k, i in enumerate(ids)])
    sorted_ids = list(range(-50, 50))
    c.qsort([(i, k) for k, i in enumerate(sorted_ids)])
    c.qsort([(i, k) for k, i in enumerate(reversed(sorted_ids))])
    # strtrim, incl. the quirk inputs.
    for text in [b"", b" ", b"   ", b"abc", b"  abc", b"abc  ", b"  abc  ", b"\tx\t", b" a b ", b"  a",
                 b"   ab  ", b" \x01\x7f\xff ", b"x" * 0x1ff, b" " * 0x1ff]:
        c.strtrim(text)
    for _ in range(60):
        c.strtrim(bytes(rng.choice(b" \t\r\nab=;\x01\xa0") for _ in range(rng.randint(0, 40))))
    # Read_Line: short and long lines, CR/LF mixes, no final newline.
    for stream in [b"", b"abc", b"abc\n", b"a\r\nb\r\n\r\nc", b"\n\n\n", b"x" * 700 + b"\nshort\n",
                   b"\r\r\n", b"key=value ; c\n[S]\n"]:
        for size in (2, 5, 0x200):
            c.read_line(stream, size, 6)
    for _ in range(20):
        stream = bytes(rng.choice(b"ab =;[]\r\n\n") for _ in range(rng.randint(0, 300)))
        c.read_line(stream, rng.choice([3, 16, 0x200]), 12)

    with tempfile.TemporaryDirectory() as tmp:
        cases_path = os.path.join(tmp, "cases.bin")
        results_path = os.path.join(tmp, "results.bin")
        with open(cases_path, "wb") as f:
            for kind, payload, _, _ in c.items:
                f.write(record(kind, payload))
        subprocess.run([vectors, cases_path, results_path], check=True, timeout=600)
        with open(results_path, "rb") as f:
            results = f.read()
    pos = 0
    tally = {}
    failures = 0
    for kind, _, expect, label in c.items:
        rk, rl = struct.unpack_from("<II", results, pos)
        got = results[pos + 8:pos + 8 + rl]
        pos += 8 + rl
        ok = rk == kind and got == expect
        t = tally.setdefault(label, [0, 0])
        t[0] += 1
        if not ok:
            t[1] += 1
            failures += 1
    for label, (n, bad) in tally.items():
        print("%s %-18s %4d cases%s" % ("ok  " if not bad else "FAIL", label, n, "" if not bad else ", %d differ" % bad))
    print("wwlib oracle: %d cases, %d failures" % (len(c.items), failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
