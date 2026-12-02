#!/usr/bin/env python3
"""Walks the object stream of a Red Alert 2 save game (game.exe 1.006).

    python3 -I tools/save_walk.py FILE.sav [--objects] [--class NAME]

Decompresses CONTENTS (tools/save_lzo.py) and finds every persisted object:
16-byte CLSID (OleSaveToStream), then AbstractClass::Save's u32 old
address and the class's Size_Of bytes (tools/save_classes.py). Bytes
between one object's image and the next CLSID are reported as "gap"
(counts, class extras such as a cell's fogged objects or a foot's
locomotor). Prints a summary per class; --objects lists each object
(offset, class, old address, gap). Numbers only; nothing is written.
"""

import os
import struct
import sys
import uuid
from collections import OrderedDict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from save_classes import classes  # noqa: E402
from save_lzo import decompress_contents, read_save  # noqa: E402


def table():
    out = {}
    for r in classes():
        if r["clsid"] is None or r["clsid"].bytes_le in out:
            continue
        out[r["clsid"].bytes_le] = r
    return out


def walk(state, known):
    """Yields (offset, class row, old address, image offset, gap before)."""
    # Every occurrence of a known CLSID, in order.
    hits = []
    import re
    pat = re.compile(b"|".join(re.escape(k) for k in known))
    for m in pat.finditer(state):
        hits.append(m.start())
    last_end = 0
    for off in hits:
        if off < last_end:
            continue  # inside an image
        row = known[state[off:off + 16]]
        old, = struct.unpack_from("<I", state, off + 16)
        size = row["size"] or 0
        yield off, row, old, off + 20, off - last_end
        last_end = off + 20 + size


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    streams = read_save(argv[0])
    state = decompress_contents(streams["CONTENTS"])
    known = table()
    only = None
    if "--class" in argv:
        only = argv[argv.index("--class") + 1]
    summary = OrderedDict()
    prev = None
    for off, row, old, img, gap in walk(state, known):
        name = row["class"]
        s = summary.setdefault(name, {"count": 0, "first": off, "gaps": {}})
        s["count"] += 1
        if prev is not None:
            g = summary[prev]["gaps"]
            g[gap] = g.get(gap, 0) + 1
        prev = name
        if "--objects" in argv and (only is None or only == name):
            print("%08X %-24s old %08X gap-before %d" % (off, name, old, gap))
    print("%d bytes of state" % len(state))
    for name, s in summary.items():
        gaps = ", ".join("%d x%d" % (k, v) for k, v in sorted(s["gaps"].items())[:8])
        print("%-26s %6d first %08X  gaps after: %s" % (name, s["count"], s["first"], gaps))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
