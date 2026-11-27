# TMP isometric terrain tiles (TS/RA2)

Theater tiles: extension per theater (`.tem` temperate, `.sno` snow, `.urb`
urban; YR adds `.des`, `.lun`, `.ubn`). Each file is one tile set entry of
the theater INI (`temperat.ini` etc.: `[TileSetNNNN] FileName=…`, names
`<FileName><nn>[a-h].<ext>`, the letter for variants). All integers
little-endian.

## game.exe

- `IsometricTileTypeClass` (vtable `0x007A517C`, `IsometricTileType.cpp`,
  65 functions) loads the tiles; `IsometricTileClass` (`0x007A47A4`) is the
  placed object; `PAUTileInsertType` vector of the type class.

## Layout

File header (16 bytes):

| Offset | Size | Field |
|---|---|---|
| 0 | u32 | tiles across `cx` (cells of the tile block) |
| 4 | u32 | tiles down `cy` |
| 8 | u32 | cell width (60) |
| 12 | u32 | cell height (30) |
| 16 | 4 × cx·cy | file offsets of the cell images, 0 = empty cell |

Cell image header (52 bytes, at its offset):

| Offset | Size | Field |
|---|---|---|
| 0 | s32 | x (pixel position of the cell in the block) |
| 4 | s32 | y |
| 8 | u32 | extra image offset (relative to cell header) |
| 12 | u32 | z data offset (relative; always 52 + 900 = 952) |
| 16 | u32 | extra z data offset (relative) |
| 20 | s32 | extra x |
| 24 | s32 | extra y |
| 28 | u32 | extra width |
| 32 | u32 | extra height |
| 36 | u32 | flags: bit 0 extra image, bit 1 z data, bit 2 damaged variant (reference for bit 2); upper bits MSVC fill `0xCC` |
| 40 | u8 | height level |
| 41 | u8 | terrain (land) type |
| 42 | u8 | ramp type |
| 43 | 3 | radar colour left (RGB) |
| 46 | 3 | radar colour right (RGB) |
| 49 | 3 | padding |

Then the diamond colour data (`60·30/2 = 900` bytes, rows of 4, 8, … 60 … 8, 4
pixels), z data (900 bytes), and, if flagged, the extra image
(`extra width × extra height` bytes) and its z data, at the given offsets.

## Verified on the user's files (`ra2.mix::isotemp.mix`)

- 754 `.tem` names resolved: 681 TMP + 73 SHP(TS) (theater animations with
  a theater extension).
- All 681 TMP: cell size 60×30; 2720 cells, 305 empty; z offset 952 in
  every cell; flag low bits: 2 (z only) 2074, 3 (z + extra) 486, 6 91,
  7 69; 555 cells with extra data, all inside the file; ramp types 0..20
  seen.
- Fields 40–51 and the extra fields of cells without extra data are often
  MSVC fill bytes (`0xCD`).
