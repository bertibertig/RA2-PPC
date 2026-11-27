#!/usr/bin/env python3
"""Rasterises the "Arial" the game asks for into RA2Fonts.dat for
retro68/Platform/gdi_text.c (build step, run by CMake and host_run.sh).

    python3 -I tools/make_fonts.py OUT.dat

Taken over from Siedler 4 PPC, whose game creates only Arial fonts (cell
heights 12-29 pixels, weights 100-800, ANTIALIASED_QUALITY). Red Alert 2
draws its own game text with Westwood fonts (game.fnt); GDI text is what
the Windows dialogs and the port's test frame use (GDI32 CreateFontIndirectA/
TextOutA). Which faces and heights game.exe asks for is still open
(docs/todo.md); until then these Arial heights stand in. The port draws them from pre-rasterised glyphs of Liberation Sans (SIL OFL,
metric-compatible with Arial; retro68/third_party/liberation), so text
looks the same on the host and every Mac, needs no Mac fonts and costs
only an alpha blend per pixel. The template heights are generated,
regular (weight <= 550) and bold.

GDI sizing (measured: tools/make_fonts.py's GDI table comes from
GetTextMetrics/GetTextExtentPoint32 on Windows 98 with Arial,
2026-11-02, Siedler 4 PPC docs/findings.md "Windows Arial metrics"): a cell height h
selects a pixel size (ppem) with its own ascent and descent, so the line
height (tmHeight = ascent + descent) can be smaller than h (20 -> 19,
29 -> 28). Glyphs are hinted with FreeType's v35 TrueType interpreter,
whose integer advances are Windows' (Arial's hdmx) for Liberation Sans as
well.

File format (little-endian):
    "R2FN", u32 version 1, u16 font count
    per font: u16 cell height (the request), u8 bold, u8 ppem, i16 ascent, i16 descent,
              i16 average width, i16 maximum width, u16 glyph count (224:
              cp1252 0x20..0xFF), then per glyph i16 left, i16 top
              (relative to the baseline, negative = above), u16 width,
              u16 height, i16 advance, u32 offset into the coverage block,
              then u32 block size and the 8-bit coverage block.
"""

import os
import struct
import sys

# Windows' bi-level hinting (before FreeType loads).
os.environ["FREETYPE_PROPERTIES"] = "truetype:interpreter-version=35"

from PIL import ImageFont  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FACES = [(0, "LiberationSans-Regular.ttf"), (1, "LiberationSans-Bold.ttf")]
# The cell heights of Siedler 4's Arial templates (see above); other requests use the
# nearest one (gdi_text.c). Fewer sizes = a smaller file to load on start.
HEIGHTS = (12, 14, 15, 16, 18, 20, 23, 25, 29)
FIRST, LAST = 0x20, 0xFF
# Windows 98 GDI, Arial, positive cell heights, ANTIALIASED_QUALITY:
# (bold, cell height) -> (ppem, tmAscent, tmDescent, tmAveCharWidth,
# tmMaxCharWidth). The ppem is the one whose advances give Windows'
# GetTextExtentPoint32 widths.
GDI = {
    (0, 12): (9, 9, 3, 4, 24),
    (0, 14): (11, 11, 3, 5, 30),
    (0, 15): (12, 12, 3, 5, 32),
    (0, 16): (13, 13, 3, 6, 35),
    (0, 18): (16, 15, 3, 7, 43),
    (0, 20): (17, 15, 4, 8, 46),
    (0, 23): (20, 19, 4, 9, 54),
    (0, 25): (22, 20, 5, 10, 59),
    (0, 29): (25, 23, 5, 11, 67),
    (1, 12): (10, 10, 2, 5, 27),
    (1, 14): (11, 11, 3, 5, 29),
    (1, 15): (12, 12, 3, 6, 32),
    (1, 16): (13, 13, 3, 6, 35),
    (1, 18): (15, 14, 4, 7, 40),
    (1, 20): (17, 15, 4, 8, 45),
    (1, 23): (19, 18, 4, 9, 51),
    (1, 25): (21, 19, 5, 10, 56),
    (1, 29): (24, 23, 6, 11, 64),
}


def font_file(name):
    return os.path.join(ROOT, "retro68", "third_party", "liberation", name)


def make_font(path, bold, height):
    ppem, ascent, descent, average, maximum = GDI[(bold, height)]
    face = ImageFont.truetype(path, size=ppem, layout_engine=ImageFont.Layout.BASIC)
    glyphs, block = [], bytearray()
    for code in range(FIRST, LAST + 1):
        try:
            char = bytes([code]).decode("cp1252")
        except UnicodeDecodeError:
            char = "?"
        mask, (left, top) = face.getmask2(char, mode="L", anchor="ls")
        width, rows = mask.size
        advance = int(face.getlength(char) + 0.5)
        offset = len(block)
        if width and rows:
            block += bytes(mask)
        glyphs.append((left, top, width, rows, advance, offset))
    header = struct.pack("<HBBhhhhH", height, bold, ppem, ascent, descent, average, maximum, len(glyphs))
    table = b"".join(struct.pack("<hhHHhI", *g) for g in glyphs)
    return header + table + struct.pack("<I", len(block)) + bytes(block)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    fonts = [make_font(font_file(name), bold, height) for bold, name in FACES for height in HEIGHTS]
    with open(sys.argv[1], "wb") as out:
        out.write(b"R2FN" + struct.pack("<IH", 1, len(fonts)))
        for font in fonts:
            out.write(font)
    print(f"{sys.argv[1]}: {len(fonts)} fonts, {os.path.getsize(sys.argv[1])} bytes")


if __name__ == "__main__":
    main()
