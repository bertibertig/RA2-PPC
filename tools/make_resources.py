#!/usr/bin/env python3
"""Extracts the resources the port loads with FindResourceA from the user's
own game.exe into RA2Resources.dat for retro68/Platform/win32_window.c
(build step, run by CMake and host_run.sh; the file is game data and never
enters the repository).

    python3 -I tools/make_resources.py game.exe OUT.dat

game.exe 1.006 holds 97 dialog templates (RT_DIALOG, all language 1033);
the front end creates its menus from them (docs/findings.md "Front-end
dialogs"). The bytes are copied unchanged; the port reads them field by
field.

File format (little-endian):
    "R2RS", u32 version 1, u32 count
    per resource: u16 type, u16 id, u32 offset (from the file start), u32 size
    then the resource data
"""

import struct
import sys

import pefile

TYPES = (5,)  # RT_DIALOG


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    pe = pefile.PE(sys.argv[1], fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_RESOURCE"]])
    found = []
    for kind in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        if kind.id not in TYPES:
            continue
        for entry in kind.directory.entries:
            if entry.id is None:
                continue
            data = entry.directory.entries[0].data.struct
            found.append((kind.id, entry.id, pe.get_data(data.OffsetToData, data.Size)))
    found.sort()
    header = b"R2RS" + struct.pack("<II", 1, len(found))
    offset = len(header) + 12 * len(found)
    table = b""
    blob = b""
    for kind, ident, data in found:
        table += struct.pack("<HHII", kind, ident, offset + len(blob), len(data))
        blob += data
    with open(sys.argv[2], "wb") as out:
        out.write(header + table + blob)
    print("%d resources" % len(found))


if __name__ == "__main__":
    main()
