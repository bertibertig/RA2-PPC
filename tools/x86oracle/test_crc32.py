"""CRC-32 update of game.exe 1.006 against Python's zlib.crc32.

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_crc32.py

0x00494190 (name inferred): __fastcall (ECX data, EDX length, previous CRC
on the stack, `ret 4`), returns the updated CRC; table-driven with the
standard reflected CRC-32 table (polynomial 0xEDB88320) at 0x007D5504 in
.data, pre- and post-inverted like zlib's crc32(). Only caller 0x00493FC0.
Proves the table and the update are the standard CRC-32, over random
buffers and chained calls.
"""

import os
import random
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402

CRC32_UPDATE = 0x00494190


def main():
    o = Oracle()
    rng = random.Random(0xC3C)
    buf = o.alloc(0x10000)
    cases = 0
    for n in [0, 1, 2, 3, 4, 7, 8, 255, 256, 4096] + [rng.randint(0, 0x10000) for _ in range(100)]:
        data = bytes(rng.randrange(256) for _ in range(n))
        o.write(buf, data)
        init = rng.choice([0, 0xFFFFFFFF, rng.getrandbits(32)])
        got, _ = o.call(CRC32_UPDATE, ecx=buf, edx=n, stack=[init])
        assert got == zlib.crc32(data, init), f"{n} bytes, init {init:#x}: {got:#x}"
        # chained: two halves give the CRC of the whole
        h = n // 2
        a, _ = o.call(CRC32_UPDATE, ecx=buf, edx=h, stack=[0])
        b, _ = o.call(CRC32_UPDATE, ecx=buf + h, edx=n - h, stack=[a])
        assert b == zlib.crc32(data), f"chained {n} bytes: {b:#x}"
        cases += 1
    print(f"CRC-32 {CRC32_UPDATE:#010x}: {cases} buffers ok (direct and chained)")


if __name__ == "__main__":
    main()
