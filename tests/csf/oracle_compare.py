# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""Which entry each label lookup finds, from the original x86 code of
game.exe 1.006 in the Unicorn oracle (tools/x86oracle): the label table is
built as StringTable::LoadFile builds it (0x28-byte entries in file order),
sorted with the exe's qsort 0x00781D46 and _strcmpi 0x00781F20, and every
label name is searched with its bsearch 0x00782025. RA2.CSF has labels that
differ only in case, so this decides which string they get. Prints the
digest of "value found" lines in file order (csf_test prints "MAP").

    uv run -q --with unicorn==2.1.1 --with pefile python -I tests/csf/oracle_compare.py INSTALL_DIR
"""

import hashlib
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, "tools", "x86oracle"))
sys.path.insert(0, HERE)
from oracle import Oracle  # noqa: E402
import compare  # noqa: E402

QSORT = 0x00781D46
BSEARCH = 0x00782025
STRCMPI = 0x00781F20


def main():
    _, _, _, _, labels, _ = compare.parse(compare.extract(sys.argv[1]))
    o = Oracle()
    n = len(labels)
    table = o.alloc(n * 0x28)
    blob = b"".join(name.encode("latin-1")[:31].ljust(0x20, b"\0") + struct.pack("<ii", count, first)
                    for name, first, count in labels)
    o.write(table, blob)
    o.call(QSORT, stack=[table, n, 0x28, STRCMPI], max_insns=500_000_000)
    key = o.alloc(0x40)
    h = hashlib.sha1()
    for name, first, count in labels:
        if count == 0:
            continue
        o.write(key, name.encode("latin-1") + b"\0")
        hit, _ = o.call(BSEARCH, stack=[key, table, n, 0x28, STRCMPI])
        found = struct.unpack("<i", o.read(hit + 0x24, 4))[0] if hit else -1
        h.update(("%d %d\n" % (first, found)).encode())
    print("MAP " + h.hexdigest())
    return 0


if __name__ == "__main__":
    sys.exit(main())
