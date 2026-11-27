#!/usr/bin/env python3
"""List the storages and streams of an OLE compound file (Red Alert 2 saves).

    python3 -I tools/cfb_list.py FILE.sav [--head N]

Prints the header facts, then the directory tree: type, stream size,
CLSID of storages, start sector, and whether the sector chain (FAT or
mini FAT) covers the size. --head N adds the first N bytes of each stream
in hex (numbers only; never print save contents into the repository).

Written from Microsoft's published [MS-CFB] specification; nothing is
written to disk.
"""

import struct
import sys
import uuid

SIGNATURE = bytes.fromhex("D0CF11E0A1B11AE1")
FREESECT, ENDOFCHAIN, FATSECT, DIFSECT = 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFD, 0xFFFFFFFC
NOSTREAM = 0xFFFFFFFF
TYPES = {0: "empty", 1: "storage", 2: "stream", 5: "root"}


class CompoundFile:
    def __init__(self, data):
        if data[:8] != SIGNATURE:
            raise ValueError("not a compound file")
        self.data = data
        (self.minor, self.major, self.byte_order, sector_shift, mini_shift) = \
            struct.unpack_from("<5H", data, 0x18)
        if self.byte_order != 0xFFFE:
            raise ValueError("byte order mark %04X" % self.byte_order)
        self.sector_size = 1 << sector_shift
        self.mini_size = 1 << mini_shift
        (self.n_dir_sectors, self.n_fat_sectors, self.first_dir, self.txn,
         self.mini_cutoff, self.first_minifat, self.n_minifat, self.first_difat,
         self.n_difat) = struct.unpack_from("<9I", data, 0x28)
        difat = list(struct.unpack_from("<109I", data, 0x4C))
        sect = self.first_difat
        for _ in range(self.n_difat):
            words = struct.unpack_from("<%dI" % (self.sector_size // 4), self.sector(sect))
            difat += words[:-1]
            sect = words[-1]
        self.fat = []
        for s in difat[:self.n_fat_sectors]:
            self.fat += struct.unpack_from("<%dI" % (self.sector_size // 4), self.sector(s))
        self.minifat = []
        for s in self.chain(self.first_minifat):
            self.minifat += struct.unpack_from("<%dI" % (self.sector_size // 4), self.sector(s))
        dir_data = b"".join(self.sector(s) for s in self.chain(self.first_dir))
        self.entries = [self._entry(dir_data, off) for off in range(0, len(dir_data), 128)]
        root = self.entries[0]
        self.mini_stream = b"".join(self.sector(s) for s in self.chain(root["start"]))

    def sector(self, index):
        off = (index + 1) * self.sector_size
        return self.data[off:off + self.sector_size]

    def chain(self, start, table=None):
        table = self.fat if table is None else table
        out, seen = [], set()
        while start not in (ENDOFCHAIN, FREESECT) and start < len(table):
            if start in seen:
                raise ValueError("sector chain loop")
            seen.add(start)
            out.append(start)
            start = table[start]
        return out

    def _entry(self, d, off):
        name_len, = struct.unpack_from("<H", d, off + 0x40)
        name = d[off:off + max(0, name_len - 2)].decode("utf-16-le", "replace")
        kind, color = d[off + 0x42], d[off + 0x43]
        left, right, child = struct.unpack_from("<3I", d, off + 0x44)
        clsid = uuid.UUID(bytes_le=d[off + 0x50:off + 0x60])
        start, = struct.unpack_from("<I", d, off + 0x74)
        size, = struct.unpack_from("<Q", d, off + 0x78)
        if self.major == 3:
            size &= 0xFFFFFFFF
        return {"name": name, "type": kind, "left": left, "right": right, "child": child,
                "clsid": clsid, "start": start, "size": size}

    def stream_data(self, e):
        if e["size"] < self.mini_cutoff and e["type"] == 2:
            chunks = [self.mini_stream[s * self.mini_size:(s + 1) * self.mini_size]
                      for s in self.chain(e["start"], self.minifat)]
        else:
            chunks = [self.sector(s) for s in self.chain(e["start"])]
        return b"".join(chunks)[:e["size"]]

    def chain_ok(self, e):
        if e["type"] != 2:
            return True
        if e["size"] < self.mini_cutoff:
            n, unit = len(self.chain(e["start"], self.minifat)), self.mini_size
        else:
            n, unit = len(self.chain(e["start"])), self.sector_size
        return n == (e["size"] + unit - 1) // unit

    def children(self, index):
        """Directory entries of a storage, in red-black tree (sorted) order."""
        out = []

        def walk(i):
            if i == NOSTREAM or i >= len(self.entries):
                return
            walk(self.entries[i]["left"])
            out.append(i)
            walk(self.entries[i]["right"])

        walk(self.entries[index]["child"])
        return out


def main(argv):
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__)
        return 0
    head = 0
    if "--head" in argv:
        i = argv.index("--head")
        head = int(argv[i + 1])
        del argv[i:i + 2]
    with open(argv[0], "rb") as f:
        cf = CompoundFile(f.read())
    print("version %d.%d, sector %d, mini sector %d, mini cutoff %d"
          % (cf.major, cf.minor, cf.sector_size, cf.mini_size, cf.mini_cutoff))
    print("FAT sectors %d, directory sectors %d (chain %d), mini FAT sectors %d, DIFAT sectors %d"
          % (cf.n_fat_sectors, cf.n_dir_sectors, len(cf.chain(cf.first_dir)), cf.n_minifat,
             cf.n_difat))
    counts = {"storage": 0, "stream": 0}
    total = 0

    def show(index, depth):
        nonlocal total
        e = cf.entries[index]
        kind = TYPES.get(e["type"], "type%d" % e["type"])
        line = "%s%-8s %-32r" % ("  " * depth, kind, e["name"])
        if e["type"] == 2:
            counts["stream"] += 1
            total += e["size"]
            line += " size %8d start %6d%s" % (e["size"], e["start"],
                                              "" if cf.chain_ok(e) else "  CHAIN MISMATCH")
            if head:
                line += "  " + cf.stream_data(e)[:head].hex(" ")
        else:
            if e["type"] == 1:
                counts["storage"] += 1
            if e["clsid"].int:
                line += " clsid {%s}" % e["clsid"]
        print(line)
        if e["type"] in (1, 5):
            for c in cf.children(index):
                show(c, depth + 1)

    show(0, 0)
    print("%d storages, %d streams, %d stream bytes" % (counts["storage"], counts["stream"], total))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
