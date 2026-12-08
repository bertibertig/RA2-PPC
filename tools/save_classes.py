#!/usr/bin/env python3
"""Lists the persistent (IPersistStream) classes of game.exe: CLSID, the
IPersistStream slots and the object size.

    python3 -I tools/save_classes.py [--csv] [--yr]

--yr lists gamemd.exe's (Yuri's Revenge 1.001) classes instead.

For every class of re/symbols/classes.csv whose primary base chain has
IPersistStream (vtable at offset 0): slot 3 GetClassID (the CLSID is read
from the data address its `mov ecx, [addr]` loads), slot 5 Load, slot 6
Save, slot 7 GetSizeMax and, for AbstractClass descendants, slot 12
Size_Of (`mov eax, imm32; ret`). Facts only (addresses, numbers).
"""

import csv
import os
import struct
import sys
import uuid

import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from vtable_targets import install_dir  # noqa: E402


def load(module="game.exe"):
    pe = pefile.PE(os.path.join(install_dir(), module), fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    return base, img


def classes(module="game.exe"):
    base, img = load(module)

    def u32(a):
        return struct.unpack_from("<I", img, a - base)[0]

    def code(a, n=64):
        return img[a - base:a - base + n]

    out = []
    for row in csv.DictReader(open(os.path.join(ROOT, "re/symbols/classes.csv"))):
        if row["module"] != module or row["offset"] != "0" or "IPersistStream" not in row["base_classes"].split():
            continue
        vt = int(row["vtable"], 16)
        slots = [u32(vt + 4 * i) for i in range(13)]
        c = code(slots[3])
        clsid = None
        i = c.find(b"\x8b\x0d")
        if i >= 0:
            a = struct.unpack_from("<I", c, i + 2)[0]
            clsid = uuid.UUID(bytes_le=bytes(img[a - base:a - base + 16]))
        size = None
        abstract = "AbstractClass" in row["base_classes"].split()
        if abstract:
            s = code(slots[12], 8)
            if len(s) == 8 and s[0] == 0xB8 and s[5] == 0xC3:
                size = struct.unpack_from("<I", s, 1)[0]
        out.append({"class": row["class"], "vtable": vt, "clsid": clsid, "load": slots[5],
                    "save": slots[6], "sizemax": slots[7], "size": size, "abstract": abstract})
    return out


def main(argv):
    rows = classes("gamemd.exe" if "--yr" in argv else "game.exe")
    if "--csv" in argv:
        w = csv.writer(sys.stdout)
        w.writerow(["class", "vtable", "clsid", "load", "save", "getsizemax", "size"])
        for r in rows:
            w.writerow([r["class"], "0x%08X" % r["vtable"], r["clsid"], "0x%08X" % r["load"],
                        "0x%08X" % r["save"], "0x%08X" % r["sizemax"],
                        "" if r["size"] is None else "0x%X" % r["size"]])
        return 0
    for r in rows:
        print("%-28s %s load %08X save %08X size %s" % (
            r["class"], r["clsid"], r["load"], r["save"],
            "-" if r["size"] is None else "0x%X" % r["size"]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
