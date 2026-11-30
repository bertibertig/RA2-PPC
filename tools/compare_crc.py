#!/usr/bin/env python3
# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""Compares the per-frame sync hash and random state of the reference
(tools/ra2ref_crc.sh, tools/ra2ref-peek/ra2crc.c) with the port's log
(RA2_CRC_LOG=1: "CRC frame N hash H rnd NEXT1 NEXT2 ENTRY objs N counts
I U B L G draws D").

    tools/compare_crc.py REF.txt PORT.log [--frames N] [--offset K]

Frames are matched by number (the port's frame + K = the reference's).
Reports the frames both have, the first frame whose object hash differs
and the first whose generator state differs (Next1/Next2/Table[Next1]),
with the counts per section, and the reference's seed line. Exit status 0
when nothing differs."""

import argparse
import re
import sys

LINE = re.compile(r"CRC frame (-?\d+) hash ([0-9A-Fa-f]+) rnd (-?\d+) (-?\d+) ([0-9A-Fa-f]+) objs (\d+)"
                  r"(?: counts (\d+) (\d+) (\d+) (\d+) (\d+))?")


def read(path):
    frames = {}
    notes = []
    with open(path, errors="replace") as f:
        for line in f:
            m = LINE.search(line)
            if m:
                frame = int(m.group(1))
                counts = tuple(int(m.group(i)) for i in range(7, 12)) if m.group(7) else None
                frames.setdefault(frame, (m.group(2).upper(), (int(m.group(3)), int(m.group(4)),
                                                              m.group(5).upper()), int(m.group(6)), counts))
            elif line.startswith("#"):
                notes.append(line.strip())
    return frames, notes


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("ref")
    parser.add_argument("port")
    parser.add_argument("--frames", type=int, default=0, help="compare at most N frames")
    parser.add_argument("--offset", type=int, default=0, help="reference frame = port frame + K")
    args = parser.parse_args()
    ref, notes = read(args.ref)
    port, _ = read(args.port)
    for note in notes:
        print("ref", note)
    common = sorted(f for f in port if f + args.offset in ref)
    if args.frames:
        common = common[:args.frames]
    if not common:
        print("no common frames (ref %d, port %d lines)" % (len(ref), len(port)))
        return 2
    print("frames %d..%d (%d in both; ref %d, port %d)" % (common[0], common[-1], len(common), len(ref), len(port)))
    first_hash = first_rnd = None
    hash_diffs = rnd_diffs = 0
    for frame in common:
        r = ref[frame + args.offset]
        p = port[frame]
        if r[0] != p[0]:
            hash_diffs += 1
            if first_hash is None:
                first_hash = frame
        if r[1] != p[1]:
            rnd_diffs += 1
            if first_rnd is None:
                first_rnd = frame

    def show(frame):
        r = ref[frame + args.offset]
        p = port[frame]
        print("  ref  hash %s rnd %s objs %d counts %s" % (r[0], r[1], r[2], r[3]))
        print("  port hash %s rnd %s objs %d counts %s" % (p[0], p[1], p[2], p[3]))

    if first_hash is None:
        print("object hash: same in all %d frames" % len(common))
    else:
        print("object hash: first differs at frame %d (%d frames differ)" % (first_hash, hash_diffs))
        show(first_hash)
    if first_rnd is None:
        print("random state: same in all %d frames" % len(common))
    else:
        print("random state: first differs at frame %d (%d frames differ)" % (first_rnd, rnd_diffs))
        show(first_rnd)
        before = [f for f in common if f < first_rnd]
        if before:
            print("  last equal frame %d" % before[-1])
            show(before[-1])
    return 0 if first_hash is None and first_rnd is None else 1


if __name__ == "__main__":
    sys.exit(main())
