#!/usr/bin/env python3
"""Compares the objects of two Red Alert 2 save games field by field.

    python3 -I tools/save_compare.py A.sav B.sav [--class NAME ...] [--all]

Yuri's Revenge saves (save version 0x2B898) are recognized; compare two
of them with --all (FIELDS holds game.exe's offsets).

A is usually a Windows save (game.exe 1.006) and B the port's save of the
same state (RA2_LOAD_FILE=A with RA2_RESAVE_FILE=B: the port loads A and
saves at once, before any frame runs), or two port saves of one state.
Both are parsed with tools/save_walk.py; the objects of each class are
paired in stream order (and the GasSystem pointer and the tagged cell
list, Map +0x1158, are compared). For every pair the fields the port keeps (the
FIELDS table below: offset, size, kind) are compared; a pointer field is
compared by what it points at (the class and the index among that class's
objects in its own save; types by their ID), not by its address. --all
compares every word of the image instead (port saves against each other;
a word that is an object's address in both saves is compared by what it
points at). Without --class the classes of FIELDS are compared (with
--all every class in the saves).

Prints per class the object counts and the differing fields (at most 10
lines per class); exits 1 when anything differs. Numbers only.
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from save_lzo import decompress_contents, read_save  # noqa: E402
from save_walk import Desync, Walk, WalkYR  # noqa: E402

V, P = "v", "p"  # a value; a pointer (swizzle ID)

OBJECT = [(0x10, 4, V), (0x2C, 4, V), (0x30, 4, P), (0x34, 4, P), (0x6C, 4, V),
          (0x74, 1, V), (0x76, 2, V), (0x78, 3, V), (0x7C, 2, V), (0x80, 4, V),
          (0x88, 12, V)]

# The fields the port keeps (agent J's m7.2 classes; each class's Persist).
FIELDS = {
    "TerrainClass": OBJECT + [(0x98, 4, V), (0x9C, 4, V), (0xA4, 12, V), (0xB0, 4, P),
                              (0xB4, 2, V), (0xC0, 8, V)],
    "AnimClass": OBJECT + [(0x98, 8, V), (0xA4, 12, V), (0xB0, 4, P), (0xB4, 4, P),
                           (0xE4, 12, V), (0x159, 1, V), (0x164, 4, V), (0x168, 8, V),
                           (0x170, 4, V), (0x175, 1, V), (0x178, 1, V), (0x17B, 3, V)],
    "BulletClass": OBJECT + [(0x98, 4, P), (0x9C, 4, P), (0xA0, 1, V), (0xB0, 4, V),
                             (0xB8, 4, V), (0xBC, 16, V), (0xCC, 1, V), (0xD0, 24, V),
                             (0xF4, 4, P), (0xF8, 4, V), (0x110, 4, P), (0x118, 4, P),
                             (0x11C, 24, V), (0x138, 4, V), (0x140, 1, V)],
    "ParticleClass": OBJECT + [(0x98, 4, P), (0x9C, 3, V), (0xA0, 4, V), (0xA8, 0x20, V),
                               (0xD4, 0x40, V), (0x114, 4, P), (0x118, 5, V),
                               (0x11E, 2, V), (0x121, 1, V)],
    "ParticleSystemClass": OBJECT + [(0x98, 4, P), (0x9C, 12, V), (0xC0, 12, V),
                                     (0xCC, 4, P), (0xD0, 4, P), (0xD4, 12, V), (0xE4, 1, V)],
    "LightSourceClass": [(0x10, 4, V), (0x24, 0x24, V), (0x48, 1, V)],
    "ParasiteClass": [(0x10, 4, V), (0x24, 4, P), (0x28, 4, P), (0x2C, 4, V), (0x34, 8, V),
                      (0x40, 4, V), (0x44, 4, P), (0x48, 13, V)],
}


def load(path):
    streams = read_save(path)
    state = decompress_contents(streams["CONTENTS"])
    gametype, = struct.unpack_from("<I", streams["GameType"]) if "GameType" in streams else (0,)
    # Yuri's Revenge saves (gamemd.exe, save version 0x2B898) have their
    # own layout; FIELDS are game.exe offsets, so compare those with --all.
    yr = "Internal Version" in streams and struct.unpack_from("<I", streams["Internal Version"])[0] == 0x2B898
    w = (WalkYR if yr else Walk)(state, gametype)
    try:
        w.walk()
    except Desync as e:
        sys.exit("%s: DESYNC: %s" % (path, e))
    by_class = {}
    ident = {}
    extra_data = {}
    # The tagged cells (Map +0x1158) follow the last cell; GasSystem is the
    # first u32 of the globals block.
    cells = [o for o in w.objects if o[1] == "CellClass"]
    if cells:
        at = cells[-1][0] + 20 + cells[-1][3] + cells[-1][4]
        n, = struct.unpack_from("<I", state, at)
        extra_data["tagged cells"] = state[at + 4:at + 4 + 4 * n].hex()
    for name, start, end, count in w.blocks:
        if name.startswith("globals"):
            extra_data["GasSystem"] = struct.unpack_from("<I", state, start)[0]
    for at, name, old, size, extra in w.objects:
        lst = by_class.setdefault(name, [])
        image = state[at + 20:at + 20 + size]
        if name.endswith("TypeClass") and size >= 0x3D:
            key = (name, image[0x24:0x3D].split(b"\0")[0].decode("latin-1"))
        else:
            key = (name, len(lst))
        ident[old] = key
        lst.append((old, image))
    gas = extra_data.get("GasSystem", 0)
    extra_data["GasSystem"] = ident.get(gas, "0" if gas == 0 else "unannounced")
    return by_class, ident, extra_data


def compare(a, b, names, every):
    (ca, ia, xa), (cb, ib, xb) = a, b
    bad = False
    for key in sorted(xa):
        same = xa[key] == xb.get(key)
        bad = bad or not same
        def show(v):
            return v if key == "GasSystem" or v is None else "%d entries" % (len(v) // 8)
        print("%-22s %s  %s" % (key, show(xa[key]), "same" if same else "differs: %s" % (show(xb.get(key)),)))
    for name in names:
        la, lb = ca.get(name, []), cb.get(name, [])
        fields = FIELDS.get(name, [])
        if every and la:
            # Word by word; a word that is an announced address in both
            # saves is compared by what it points at.
            fields = [(off, 4, "w") for off in range(0x10, len(la[0][1]) & ~3, 4)]
        lines = []
        if len(la) != len(lb):
            lines.append("count %d vs %d" % (len(la), len(lb)))
        for i, ((_, ima), (_, imb)) in enumerate(zip(la, lb)):
            for off, size, kind in fields:
                if kind == "w":
                    pa, = struct.unpack_from("<I", ima, off)
                    pb, = struct.unpack_from("<I", imb, off)
                    va, vb = (ia[pa], ib[pb]) if pa in ia and pb in ib else (pa, pb)
                elif kind == P:
                    pa, = struct.unpack_from("<I", ima, off)
                    pb, = struct.unpack_from("<I", imb, off)
                    va = ia.get(pa, "0" if pa == 0 else "unannounced")
                    vb = ib.get(pb, "0" if pb == 0 else "unannounced")
                else:
                    va, vb = ima[off:off + size].hex(), imb[off:off + size].hex()
                if va != vb:
                    lines.append("object %d +0x%X: %s vs %s" % (i, off, va, vb))
        bad = bad or bool(lines)
        print("%-22s %5d %5d  %s" % (name, len(la), len(lb), "same" if not lines else "%d differences" % len(lines)))
        for line in lines[:10]:
            print("    " + line)
    return bad


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    a, b = load(argv[0]), load(argv[1])
    names = [argv[i + 1] for i, x in enumerate(argv) if x == "--class"]
    if not names:
        names = sorted(set(a[0]) | set(b[0])) if "--all" in argv else list(FIELDS)
    bad = compare(a, b, names, "--all" in argv)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
