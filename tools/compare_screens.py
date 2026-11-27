#!/usr/bin/env python3
"""Compare port screenshots with the Windows reference (ra2ref).

    compare_screens.py WINDOWS.png MAC.png OUT_PREFIX [--ignore x0,y0,x1,y1 ...]

Both pictures in the game's own size (800x600 menus, 1024x768 ...; a
reference stretched by the screen is not comparable, take it with
RA2REF_RES at the game's size). Colours are compared at 5 bits per channel
(the port renders RGB555, the reference may run in 565), with a tolerance
of one 5-bit step per channel. --ignore leaves rectangles out of the
score (what a milestone does not draw yet; still marked in the mask, in
blue). Writes OUT_PREFIX-side.png (Windows | Mac | difference mask,
differing pixels in magenta) and prints the share of matching pixels plus
the coarse areas that differ.
"""

import sys

import numpy as np
from PIL import Image


def load(path):
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.int16)


def regions(mask, cell=32):
    """Coarse grid cells (32x32) that contain differences, merged per row."""
    found = []
    height, width = mask.shape
    for y in range(0, height, cell):
        row = [x for x in range(0, width, cell) if mask[y:y + cell, x:x + cell].mean() > 0.05]
        if row:
            found.append((y, row[0], row[-1] + cell))
    return found


def main():
    args = sys.argv[1:]
    ignore = []
    while "--ignore" in args:
        at = args.index("--ignore")
        ignore.append(tuple(int(v) for v in args[at + 1].split(",")))
        del args[at:at + 2]
    win_path, mac_path, prefix = args
    win, mac = load(win_path), load(mac_path)
    if win.shape != mac.shape:
        sys.exit(f"sizes differ: {win.shape[1]}x{win.shape[0]} vs {mac.shape[1]}x{mac.shape[0]}")
    height, width = win.shape[:2]
    diff = np.abs((win >> 3) - (mac >> 3)).max(axis=2) > 1
    counted = np.ones(diff.shape, dtype=bool)
    for x0, y0, x1, y1 in ignore:
        counted[y0:y1, x0:x1] = False
    share = 100.0 * (1.0 - diff[counted].mean())
    note = f" ({100.0 * counted.mean():.1f}% of the picture compared)" if ignore else ""
    print(f"{prefix}: {share:.2f}% of pixels match{note}")
    for y, x0, x1 in regions(diff & counted):
        print(f"  differs in rows {y}-{y + 31}, x {x0}-{x1}")
    side = np.zeros((height, width * 3, 3), dtype=np.uint8)
    side[:, :width] = win
    side[:, width:2 * width] = mac
    mask = (mac // 3).astype(np.uint8)
    mask[diff & ~counted] = (0, 0, 255)
    mask[diff & counted] = (255, 0, 255)
    side[:, 2 * width:] = mask
    Image.fromarray(side).save(prefix + "-side.png")


if __name__ == "__main__":
    main()
