#!/usr/bin/env python3
"""Inventory of the Westwood modules (game.exe, gamemd.exe) straight from the PE files.

    python3 -I tools/pe_inventory.py imports  > re/symbols/imports.txt
    python3 -I tools/pe_inventory.py classes  > re/symbols/classes.csv

imports: per module the imported functions (by DLL) and the exports, names
only (the API surface Platform/ and the engine interfaces must provide).

classes: MSVC RTTI. Every type descriptor (".?AV<name>@@" / ".?AU...")
referenced by a complete object locator (signature 0, offset, cd offset,
type descriptor, class hierarchy descriptor) gives a class with a vtable:
the vtable starts right after the pointer to the locator. Output columns:
module,class,vtable,offset,base_classes (base names from the hierarchy
descriptor, most derived first). Classes without a locator (no vtable,
used only for exceptions/typeid) get an empty vtable.

The module list and the install path come from tools/ghidra_headless.sh and
local.env (RA2_INSTALL_DIR).
"""

import os
import struct
import subprocess
import sys

import pefile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def install_dir():
    if os.environ.get("RA2_INSTALL_DIR"):
        return os.environ["RA2_INSTALL_DIR"]
    out = subprocess.run(["bash", "-c", ". tools/local-env.sh; printf %s \"$RA2_INSTALL_DIR\""],
                         cwd=ROOT, capture_output=True, text=True).stdout
    return out


def modules():
    out = subprocess.run([os.path.join(ROOT, "tools/ghidra_headless.sh"), "modules"],
                         capture_output=True, text=True, check=True).stdout
    return out.split()


class Image:
    def __init__(self, path):
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.mem = self.pe.get_memory_mapped_image()

    def u32(self, va):
        rva = va - self.base
        if rva < 0 or rva + 4 > len(self.mem):
            return None
        return struct.unpack_from("<I", self.mem, rva)[0]

    def cstr(self, va):
        rva = va - self.base
        end = self.mem.find(b"\0", rva)
        return self.mem[rva:end].decode("latin-1")

    def valid(self, va):
        return va is not None and 0 <= va - self.base < len(self.mem)


def cmd_imports():
    root = install_dir()
    for m in modules():
        pe = pefile.PE(os.path.join(root, m))
        print(f"## {m}")
        for e in getattr(pe, "DIRECTORY_ENTRY_IMPORT", []):
            names = sorted((i.name or b"#%d" % i.ordinal).decode() for i in e.imports)
            print(f"import {e.dll.decode()} ({len(names)})")
            for n in names:
                print(f"  {n}")
        if hasattr(pe, "DIRECTORY_ENTRY_EXPORT"):
            ex = sorted((s.name or b"#%d" % s.ordinal).decode() for s in pe.DIRECTORY_ENTRY_EXPORT.symbols)
            print(f"export ({len(ex)})")
            for n in ex:
                print(f"  {n}")
        print()


def class_name(td_name):
    # ".?AVCFoo@@" -> "CFoo"; nested ".?AVBar@Foo@@" -> "Foo::Bar"
    body = td_name[4:]
    if body.endswith("@@"):
        body = body[:-2]
    parts = [p for p in body.split("@") if p]
    return "::".join(reversed(parts)) if parts else td_name


def cmd_classes():
    root = install_dir()
    print("module,class,vtable,offset,base_classes")
    for m in modules():
        img = Image(os.path.join(root, m))
        mem, base = img.mem, img.base
        # Type descriptors: pVFTable, spare, name ".?A..."
        tds = {}
        pos = mem.find(b".?A")
        while pos >= 0:
            va = base + pos - 8
            name = img.cstr(base + pos)
            if name.endswith("@@"):
                tds[va] = name
            pos = mem.find(b".?A", pos + 3)
        rows = {}
        # Complete object locators: 0, offset, cdOffset, pTypeDescriptor, pClassHierarchy
        for off in range(0, len(mem) - 20, 4):
            sig, voff, cd, td, chd = struct.unpack_from("<5I", mem, off)
            if sig != 0 or td not in tds or not img.valid(chd):
                continue
            col = base + off
            # vtable: a pointer to this locator, the vtable follows it.
            needle = struct.pack("<I", col)
            p = mem.find(needle)
            while p >= 0:
                if p % 4 == 0:
                    vt = base + p + 4
                    bases = []
                    n, arr = img.u32(chd + 8), img.u32(chd + 12)
                    if n is not None and n < 64 and img.valid(arr):
                        for i in range(n):
                            bcd = img.u32(arr + 4 * i)
                            if img.valid(bcd):
                                btd = img.u32(bcd)
                                if btd in tds:
                                    bases.append(class_name(tds[btd]))
                    rows[(tds[td], vt)] = (voff, bases[1:])
                p = mem.find(needle, p + 1)
        seen = set()
        for (td, vt), (voff, bases) in sorted(rows.items(), key=lambda r: r[0][1]):
            seen.add(td)
            print(f"{m},{class_name(td)},0x{vt:08x},{voff},{' '.join(bases)}")
        for td in sorted(set(tds.values()) - seen):
            print(f"{m},{class_name(td)},,,")


if __name__ == "__main__":
    {"imports": cmd_imports, "classes": cmd_classes}[sys.argv[1]]()
