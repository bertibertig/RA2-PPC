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

## In game.exe (m4.1, verified in code)

- File names (`0x00529870`): `<FileName><nn><v>.<ext>`, `nn` = tile number
  in the set from 01 (`%02d`), `v` empty for the main tile and `a`, `b`, …
  (`'`' + n`) for its variants; the extension is the theater's suffix
  (theater.md), with the marble-madness suffix (`MMT`, `MMS`, `MMU`) as
  fallback when the set has `NonMarbleMadness`. Tiles load on demand: at
  init only `Is_Available` is checked and the file name kept; variants are
  created only if their file exists, chain off the main tile
  (`NextTile`), and are not in the tile list (the map's tile numbers count
  main tiles only). `VariantCount` on the main tile is the number of
  images in the chain.
- After the map is read, `0x0052B2E0` counts the tiles the cells use
  (picking the variant per cell, `0x004767A0`: a random 8×8 pattern
  without equal neighbours) and loads only those ("Loaded %d isometric
  tiles consuming %d Kb"); the rest are freed.
- Cell fields used by `CellClass::RecalcAttributes` (`0x00472540`): land
  type (byte 41, `& 15`, mapped through the table `0,8,8,8,8,10,9,3,3,2,6,
  1,1,0,7,3` to the LandType), ramp type (byte 42), height level (byte 40);
  the cell's height is `(cell size h − 30) / 15`. Flag bit 2 (damaged
  variant) picks the variant from the cell's flag bit 13 instead of the
  pattern.

Port check (host, MP02T2.MAP): TEMPERAT.INI 82 tile sets, 838 tiles plus
226 variants; 403 TMP images loaded (2362 KB).
