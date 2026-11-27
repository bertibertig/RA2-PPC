#!/usr/bin/env python3
"""Lists every code address a vtable of re/symbols/classes.csv points to.

    python3 -I tools/vtable_targets.py game.exe > re/ghidra/game.exe.vtargets

A vtable runs from the address in classes.csv until the first entry that is
not inside .text. Ghidra's auto-analysis misses functions reached only
through vtables (most virtual functions of Westwood's classes);
re/scripts/CreateFunctions.java creates them from this list. Output: one
hex address per line (no game data; keep it under re/ghidra/ anyway).
"""

import csv
import os
import struct
import subprocess
import sys

import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def install_dir():
    if os.environ.get("RA2_INSTALL_DIR"):
        return os.environ["RA2_INSTALL_DIR"]
    return subprocess.run(["bash", "-c", '. tools/local-env.sh; printf %s "$RA2_INSTALL_DIR"'],
                          cwd=ROOT, capture_output=True, text=True).stdout


def slot_names(module):
    """address -> "<Class>::vf<N>" for every function a vtable points to,
    base classes first (as re/scripts/ApplyRtti.java does), so an inherited
    function keeps the name of the class that introduced it."""
    pe = pefile.PE(os.path.join(install_dir(), module), fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    text = next(s for s in pe.sections if s.Name.startswith(b".text"))
    lo = base + text.VirtualAddress
    hi = lo + text.Misc_VirtualSize
    with open(os.path.join(ROOT, "re/symbols/classes.csv")) as f:
        rows = [r for r in csv.DictReader(f) if r["module"] == module and r["vtable"]]
    rows.sort(key=lambda r: len(r["base_classes"].split()) if r["base_classes"] else 0)
    out = {}
    for row in rows:
        cls = "".join(c if c.isalnum() or c in "_:" else "_" for c in row["class"])
        va = int(row["vtable"], 16)
        for i in range(4096):
            rva = va - base + 4 * i
            if rva + 4 > len(img):
                break
            a = struct.unpack_from("<I", img, rva)[0]
            if not lo <= a < hi:
                break
            out.setdefault(a, f"{cls}::vf{i:x}")
    return out


def main():
    module = sys.argv[1]
    pe = pefile.PE(os.path.join(install_dir(), module))
    base = pe.OPTIONAL_HEADER.ImageBase
    img = pe.get_memory_mapped_image()
    text = next(s for s in pe.sections if s.Name.startswith(b".text"))
    lo = base + text.VirtualAddress
    hi = lo + text.Misc_VirtualSize
    targets = set()
    with open(os.path.join(ROOT, "re/symbols/classes.csv")) as f:
        for row in csv.DictReader(f):
            if row["module"] != module or not row["vtable"]:
                continue
            va = int(row["vtable"], 16)
            for i in range(4096):
                rva = va - base + 4 * i
                if rva + 4 > len(img):
                    break
                a = struct.unpack_from("<I", img, rva)[0]
                if not lo <= a < hi:
                    break
                targets.add(a)
    for a in sorted(targets):
        print(f"{a:08x}")


if __name__ == "__main__":
    main()
