"""LCW (Westwood "Format80") against the original x86 code of game.exe 1.006.

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_lcw.py [CASES]

Functions (identified from the RTTI vtables of LCWStraw 0x007A547C and
LCWPipe 0x007A5464, re/symbols/classes.csv; both leaf functions):
- 0x00534B50 LCW_Uncompress(source, dest, length): __fastcall (ECX source,
  EDX dest, length on the stack and unused, `ret 4`), returns the number of
  bytes written. Called by LCWStraw::Get 0x00535380 and LCWPipe::Put
  0x00534F90; the C version of EA's REDALERT/LCWUNCMP.CPP.
- 0x00534D40 LCW_Comp(source, dest, length): __fastcall the same way,
  returns the compressed size. The only LCW call in LCWPipe::Flush
  0x005351C0.

Checks:
1. Random constructed streams that use every command (short relative copy
   0x00-0x7F incl. overlapping runs, literal copy 0x81-0xBF, medium
   absolute copy 0xC0-0xFD, long fill 0xFE, long absolute copy 0xFF, end
   0x80), at destination addresses of every alignment mod 8: the game's
   decompressor and the host reference (lcw_ref.py, port of EA's code) must
   leave the same bytes in the whole destination window (including the
   bytes the fill's word stores may write past the run) and return the
   same count.
2. Random structured data compressed by the game's own LCW_Comp, then
   decompressed by the game and the reference: both identical and equal to
   the input.
"""

import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402
from lcw_ref import lcw_uncompress  # noqa: E402

LCW_UNCOMPRESS = 0x00534B50
LCW_COMP = 0x00534D40

WINDOW = 0x20000        # destination window per case
MARGIN = 0x100          # bytes before the destination (slack for the window)
MAX_OUT = 60000         # absolute offsets are 16 bit


def build_stream(rng):
    """Returns (stream, used op kinds); output length stays below MAX_OUT."""
    out = 0
    s = bytearray()
    kinds = set()
    target = rng.choice([16, 200, 2000, 20000, MAX_OUT - 1000])
    while out < target:
        k = rng.choice(["lit", "short", "med", "fill", "long"]) if out else "lit"
        if k == "lit":
            n = rng.randint(1, 63)
            s.append(0x80 | n)
            s += bytes(rng.randrange(256) for _ in range(n))
            out += n
        elif k == "short":
            n = rng.randint(3, 10)
            off = rng.randint(1, min(out, 0xFFF))
            if rng.random() < 0.3:
                off = rng.randint(1, min(out, 4))     # overlapping run
            s += bytes([((n - 3) << 4) | (off >> 8), off & 0xFF])
            out += n
        elif k == "med":
            n = rng.randint(3, 64)
            off = rng.randrange(out)
            s += bytes([0xC0 | (n - 3), off & 0xFF, off >> 8])
            out += n
        elif k == "fill":
            n = rng.choice([4, 5, 6, 7, 8, 9, 11, 12, 13, rng.randint(4, 300),
                            rng.randint(300, 3000)])
            s += bytes([0xFE, n & 0xFF, n >> 8, rng.randrange(256)])
            out += n
        else:
            n = rng.choice([0, 1, 2, rng.randint(3, 100), rng.randint(100, 3000)])
            off = rng.randrange(out)
            s += bytes([0xFF, n & 0xFF, n >> 8, off & 0xFF, off >> 8])
            out += n
        kinds.add(k)
    s.append(0x80)
    return bytes(s), kinds


def structured_data(rng):
    # LCW_Comp mis-encodes inputs of 0 and 1 bytes (it reads past the
    # source end and emits a 0xFFFF-byte fill); the game never packs those.
    n = rng.choice([2, 3, 17, 300, 4096, rng.randint(2, 30000)])
    d = bytearray()
    while len(d) < n:
        k = rng.random()
        if k < 0.3:
            d += bytes([rng.randrange(256)]) * rng.randint(1, 500)
        elif k < 0.6 and d:
            a = rng.randrange(len(d))
            d += d[a:a + rng.randint(1, 300)]
        else:
            d += bytes(rng.randrange(256) for _ in range(rng.randint(1, 80)))
    return bytes(d[:n])


class Runner:
    def __init__(self, o):
        self.o = o
        self.src = o.alloc(0x40000)
        self.win = o.alloc(WINDOW + 2 * MARGIN)
        self.tmp = o.alloc(0x40000)

    def uncompress_both(self, stream, align, rng):
        o = self.o
        fill = bytes(rng.randrange(256) for _ in range(64)) * ((WINDOW + 2 * MARGIN) // 64)
        o.write(self.win, fill)
        o.write(self.src, stream)
        dest = self.win + MARGIN + align
        got, _ = o.call(LCW_UNCOMPRESS, ecx=self.src, edx=dest, stack=[0])
        mem = bytearray(fill)
        want = lcw_uncompress(stream, mem, MARGIN + align, dest)
        out = o.read(self.win, len(mem))
        if got != want or out != bytes(mem):
            diff = next((i for i in range(len(mem)) if out[i] != mem[i]), None)
            raise AssertionError(f"mismatch: count game {got} ref {want}, first byte diff "
                                 f"at window offset {diff}")
        return out[MARGIN + align:MARGIN + align + got]

    def compress(self, data):
        o = self.o
        o.write(self.src, data)
        n, _ = o.call(LCW_COMP, ecx=self.src, edx=self.tmp, stack=[len(data)],
                      max_insns=2_000_000_000)   # brute-force match search
        return o.read(self.tmp, n)


def main():
    cases = int(sys.argv[1]) if len(sys.argv) > 1 else 300
    rng = random.Random(0x4C4357)
    r = Runner(Oracle())

    kinds, total = set(), 0
    for i in range(cases):
        stream, k = build_stream(rng)
        kinds |= k
        total += len(r.uncompress_both(stream, i % 8, rng))
    assert kinds == {"lit", "short", "med", "fill", "long"}, kinds
    print(f"LCW_Uncompress {LCW_UNCOMPRESS:#010x}: {cases} constructed streams ok "
          f"({total} bytes out, all commands, dest alignments 0-7)")

    comp_cases = max(cases // 3, 1)
    raw = packed = 0
    for i in range(comp_cases):
        data = structured_data(rng)
        stream = r.compress(data)
        out = r.uncompress_both(stream, i % 4, rng)
        assert out == data, f"round trip differs for {len(data)} bytes"
        raw += len(data)
        packed += len(stream)
    print(f"LCW_Comp {LCW_COMP:#010x} -> LCW_Uncompress: {comp_cases} round trips ok "
          f"({raw} -> {packed} bytes)")


if __name__ == "__main__":
    main()
