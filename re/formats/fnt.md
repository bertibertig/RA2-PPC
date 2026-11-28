# FNT Unicode bitmap fonts

`GAME.FNT` in `ra2.mix` → `local.mix` (German install; the ID is not in
`language.mix`, `langmd.mix` or `ra2md.mix`). It is the only font
of Red Alert 2: every text (menus, sidebar, messages, tooltips, the title
screen) is drawn with it. All integers little-endian.

## game.exe

- `BitText::BitText` (0x00432290), called in `Init_Game` (0x005116A0, at
  0x005117D1, right after `Init_Bootstrap_Mixfiles` mounted LANGUAGE.MIX,
  RA2.MIX and LOCAL.MIX), does `BitFont::Instance` (0x0084E9E8) =
  `new BitFont("GAME.FNT")`; the BitText goes to 0x0084E9D0. There is no
  other caller of the BitFont constructor except 0x00432C90 (same code,
  unreferenced).
- `BitFont::InternalData::Load` (0x00431150, `__fastcall`, name in ECX)
  reads the file through `CCFileClass` (MIX first, then disk).
- `BitFont::BitFont` (0x00431040) keeps the stride and line height and
  builds the replacement glyph (0x00431EC0): the glyph of `X` (U+0058)
  with every bitmap byte inverted. Codes without a glyph draw it in the
  font colour XOR 0x5555.

## Layout: `"fonT"` (GAME.FNT)

Header (0x1C bytes):

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | `"fonT"` (u32 0x546E6F66) |
| 0x04 | u32 | font width (widest glyph; not used for drawing) |
| 0x08 | u32 | stride: bytes per glyph row |
| 0x0C | u32 | glyph height (rows drawn) |
| 0x10 | u32 | line height (line advance, height of a text line) |
| 0x14 | u32 | glyph count |
| 0x18 | u32 | glyph size = 1 + stride × height |

Then the code table, 0x10000 × u16 (0x20000 bytes): for each UTF-16 code
unit the 1-based glyph number, 0 = no glyph. Then the glyphs, glyph count ×
glyph size bytes. A glyph is one byte of advance width `w` followed by
`height` rows of `stride` bytes; pixel `x` of a row (0 ≤ x < w) is bit
`0x80 >> (x & 7)` of byte `x >> 3` (most significant bit first). Set bits
are drawn in the font colour, clear bits are transparent.

## Layout: `"FoNt"` (read by the exe, not in the user's data)

Header (0x24 bytes): `"FoNt"` (u32 0x744E6F46), then u32 font width,
stride, height, line height (0x04–0x10 as above), u32 range count (0x14),
u32 glyph size (0x18), u32 offset of the range list (0x1C), u32 offset of
the glyphs (0x20). Each range is 12 bytes: u32 glyph number before the
first (only its low 16 bits are used), u32 first code, u32 last code; the
codes get consecutive glyph numbers. The glyph count is the number of
codes in all ranges.

## Text metrics (BitFont, game.exe)

- Advance per glyph: `w` + 1 (BitFont spacing, +0x2C, is 1; 2 in the
  "wide" width functions 0x004316B0/0x00431860 when +0x40 is set).
- Tab (9): to the next multiple of 64 (measuring: of the line x; drawing:
  counted from the x the print started at). CR/LF: new line when
  measuring (CR LF counts once); skipped when drawing (the print
  functions draw one line).
- `GetTextDimension` (0x004314B0): width = widest line, height = lines ×
  line height. With a maximum width a line breaks after the last space
  (the width is then the widest line before that space) or, without a
  space, before the character that does not fit.
- Drawing (0x004318E0) is clipped to the font's bounds (a left/top/right/
  bottom rectangle, inclusive), which `Lock` clips to the surface.
  `Simple_Text_Print_Wide` sets the bounds to the window as
  {X, Y, X + Width, Y + Height}. Pixels are written as 16-bit values only.

## Verified on the user's file (GAME.FNT, 1 584 195 bytes)

`"fonT"`, font width 20, stride 3, height 16, line height 17, 29 655
glyphs of 49 bytes, 34 112 codes mapped (several codes share glyphs);
0x1C + 0x20000 + 29 655 × 49 = the file size. `tests/font/run.sh`: the
port's BitFont and an independent Python renderer agree on every pixel and
width; the title screen's three texts match the Windows screenshot
(`ref-title.png`) pixel for pixel (text mask).
