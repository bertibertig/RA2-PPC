#!/usr/bin/env python3
"""The name a game file gets on an HFS volume (31 characters at most).

    python3 tools/hfs_name.py "screen (Battle End - Victory).cfg"   # prints the short name
    python3 tools/hfs_name.py --check <bundle dir>                  # collisions?

Names of up to 31 characters stay as they are. A longer one keeps its
start and its extension (up to 4 characters after the dot) and gets '#'
and 4 hex digits of the 32-bit FNV-1a hash of the whole name in lower
case (ASCII letters only, bytes as Latin-1) in between, so that it is
exactly 31 characters long. retro68/Platform/win32_file.c (HfsName)
computes the same, so the game finds a file under its Windows name.
"""

import os
import sys


def hfs_name(name):
    if len(name.encode("latin-1")) <= 31:
        return name
    data = name.encode("latin-1")
    dot = data.rfind(b".")
    extension = data[dot:] if dot >= 0 and len(data) - dot <= 5 else b""
    value = 0x811C9DC5
    for byte in data:
        if 0x41 <= byte <= 0x5A:
            byte += 0x20
        value = ((value ^ byte) * 0x01000193) & 0xFFFFFFFF
    keep = 31 - 5 - len(extension)
    return (data[:keep] + b"#%04X" % (value & 0xFFFF) + extension).decode("latin-1")


def check(root):
    clashes = 0
    for directory, folders, files in os.walk(root):
        seen = {}
        for name in folders + files:
            short = hfs_name(name).lower()
            if short in seen:
                clashes += 1
                print("clash in %s: %r and %r" % (directory, seen[short], name))
            seen[short] = name
    return clashes


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--check":
        sys.exit(1 if check(sys.argv[2]) else 0)
    print(hfs_name(sys.argv[1]))
