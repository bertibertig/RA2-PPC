#!/usr/bin/env python3
"""Turns the application icon of the user's own game.exe into the Finder
icon of the Mac application (build step, run by CMake; the output is game
data and never enters the repository).

    python3 -I tools/make_icon.py game.exe OUT.r CREATOR

game.exe 1.006 holds one application icon (RT_GROUP_ICON 93: 32x32 and
16x16, 256 colours, AND mask). The script writes a Rez file with the
Finder's icon family (ICN#, icl8, icl4, ics#, ics8, ics4, ID 128), the
FREF/BNDL pair and the owner resource for CREATOR. Colours map to the
nearest entry of the Mac OS standard 8-bit and 4-bit palettes; the
1-bit icon is a luminance threshold. The Finder only reads the bundle when
the file's kHasBundle flag is set: tools/set_finder_flags.py does that
on the built RA2PPC.bin.
"""

import struct
import sys

import pefile

RT_ICON, RT_GROUP_ICON = 3, 14
GROUP_ID = 93


def mac_clut8():
    steps = (0xFF, 0xCC, 0x99, 0x66, 0x33, 0x00)
    pal = [(r, g, b) for r in steps for g in steps for b in steps][:215]
    ramp = (0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11)
    pal += [(v, 0, 0) for v in ramp] + [(0, v, 0) for v in ramp] + [(0, 0, v) for v in ramp]
    pal += [(v, v, v) for v in ramp] + [(0, 0, 0)]
    return pal


MAC_CLUT4 = [
    (0xFF, 0xFF, 0xFF), (0xFC, 0xF3, 0x05), (0xFF, 0x64, 0x02), (0xDD, 0x08, 0x06),
    (0xF2, 0x08, 0x84), (0x46, 0x00, 0xA5), (0x00, 0x00, 0xD4), (0x02, 0xAB, 0xEA),
    (0x1F, 0xB7, 0x14), (0x00, 0x64, 0x11), (0x56, 0x2C, 0x05), (0x90, 0x71, 0x3A),
    (0xC0, 0xC0, 0xC0), (0x80, 0x80, 0x80), (0x40, 0x40, 0x40), (0x00, 0x00, 0x00),
]


def nearest(pal, rgb, skip_white=False):
    best, best_d = 0, None
    for i, (r, g, b) in enumerate(pal):
        if skip_white and i == 0:
            continue
        d = 2 * (r - rgb[0]) ** 2 + 4 * (g - rgb[1]) ** 2 + 3 * (b - rgb[2]) ** 2
        if best_d is None or d < best_d:
            best, best_d = i, d
    return best


def resource(pe, kind, ident):
    for k in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        if k.id != kind:
            continue
        for e in k.directory.entries:
            if e.id == ident:
                d = e.directory.entries[0].data.struct
                return pe.get_data(d.OffsetToData, d.Size)
    raise SystemExit(f"game.exe has no resource {kind}/{ident}")


def decode_dib(blob):
    """Windows icon DIB -> (size, rows of RGB tuples, rows of mask bits; top row first)."""
    hsize, w, h2, _planes, bpp = struct.unpack_from("<IiiHH", blob, 0)
    h = h2 // 2
    if bpp not in (4, 8):
        raise SystemExit(f"icon depth {bpp} not handled")
    ncol = struct.unpack_from("<I", blob, 32)[0] or (1 << bpp)
    pal = [(blob[hsize + 4 * i + 2], blob[hsize + 4 * i + 1], blob[hsize + 4 * i]) for i in range(ncol)]
    pos = hsize + 4 * ncol
    xor_stride = ((w * bpp + 31) // 32) * 4
    and_stride = ((w + 31) // 32) * 4
    and_pos = pos + xor_stride * h
    pixels, mask = [], []
    for y in range(h):
        src = h - 1 - y  # bottom-up
        row = blob[pos + src * xor_stride: pos + (src + 1) * xor_stride]
        arow = blob[and_pos + src * and_stride: and_pos + (src + 1) * and_stride]
        prow, mrow = [], []
        for x in range(w):
            if bpp == 8:
                idx = row[x]
            else:
                idx = (row[x // 2] >> (4 if x % 2 == 0 else 0)) & 15
            prow.append(pal[idx])
            mrow.append(0 if (arow[x // 8] >> (7 - x % 8)) & 1 else 1)  # AND 1 = transparent
        pixels.append(prow)
        mask.append(mrow)
    return w, pixels, mask


def pack_bits(rows):
    out = bytearray()
    for row in rows:
        for x in range(0, len(row), 8):
            v = 0
            for b in row[x:x + 8]:
                v = (v << 1) | b
            out.append(v)
    return bytes(out)


def family(w, pixels, mask, clut8):
    i8 = bytes(nearest(clut8, p) if m else 0 for row, mrow in zip(pixels, mask) for p, m in zip(row, mrow))
    i4 = bytearray()
    flat4 = [nearest(MAC_CLUT4, p) if m else 0 for row, mrow in zip(pixels, mask) for p, m in zip(row, mrow)]
    for x in range(0, len(flat4), 2):
        i4.append((flat4[x] << 4) | flat4[x + 1])
    bw = [[1 if m and (0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]) < 128 else 0
           for p, m in zip(row, mrow)] for row, mrow in zip(pixels, mask)]
    return i8, bytes(i4), pack_bits(bw) + pack_bits(mask)


def rez_data(kind, ident, data):
    lines = [f"data '{kind}' ({ident}) {{"]
    for x in range(0, len(data), 32):
        lines.append(f'    $"{data[x:x + 32].hex().upper()}"')
    lines.append("};")
    return "\n".join(lines)


def main():
    if len(sys.argv) != 4 or len(sys.argv[3]) != 4:
        sys.exit(__doc__)
    exe, out, creator = sys.argv[1], sys.argv[2], sys.argv[3]
    pe = pefile.PE(exe, fast_load=True)
    pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_RESOURCE"]])
    group = resource(pe, RT_GROUP_ICON, GROUP_ID)
    count = struct.unpack_from("<H", group, 4)[0]
    icons = {}
    for i in range(count):
        w, h, _c, _r, _planes, bpp, _size, ident = struct.unpack_from("<BBBBHHIH", group, 6 + 14 * i)
        w = w or 256
        # The deepest of at most 8 bits (the Steam exe adds 32-bit ones).
        if w in (16, 32) and bpp <= 8 and bpp > icons.get(w, (0, 0))[0]:
            icons[w] = (bpp, ident)
    if set(icons) != {16, 32}:
        raise SystemExit(f"group icon {GROUP_ID} lacks 16x16 or 32x32: {sorted(icons)}")
    clut8 = mac_clut8()
    res = []
    for w, (k8, k4, kbw) in ((32, ("icl8", "icl4", "ICN#")), (16, ("ics8", "ics4", "ics#"))):
        size, pixels, mask = decode_dib(resource(pe, RT_ICON, icons[w][1]))
        i8, i4, bw = family(size, pixels, mask, clut8)
        res += [rez_data(k8, 128, i8), rez_data(k4, 128, i4), rez_data(kbw, 128, bw)]
    with open(out, "w", encoding="ascii") as f:
        f.write(f"/* Generated by tools/make_icon.py from game.exe (RT_GROUP_ICON {GROUP_ID}); "
                "game data, never commit. */\n")
        f.write('#include "Types.r"\n\n')
        f.write("\n".join(res) + "\n\n")
        f.write("resource 'FREF' (128) { 'APPL', 0, \"\" };\n")
        f.write(f"resource 'BNDL' (128) {{ '{creator}', 0, {{\n"
                "    'ICN#', { 0, 128 },\n    'FREF', { 0, 128 }\n} };\n")
        f.write(f"data '{creator}' (0, \"Owner resource\") {{ $\"06524132505043\" }};  /* \"RA2PPC\" */\n")


if __name__ == "__main__":
    main()
