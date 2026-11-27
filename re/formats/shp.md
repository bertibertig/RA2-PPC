# SHP (TS) shapes

8-bit paletted sprites of TS/RA2 (units' infantry, buildings, animations,
cameos, sidebar, overlays, terrain objects, theater-specific `.tem`/`.sno`/
`.urb` animations). All integers little-endian.

## game.exe

- `SHPStruct` (no vtable; `SHPStruct::GetFrameBounds` at `0x0045ED50`,
  name from YRpp, unverified).
- Drawn through `ConvertClass` (vtable `0x0079DF70`;
  `ConvertClass::SelectPlainBlitter` `0x00485AA0`,
  `ConvertClass::SelectRLEBlitter` `0x00485D60`) and its blitter templates
  (`BlitTrans*`, `RLEBlitTrans*` in classes.csv; `RLEBlitter` vtable
  `0x0079E53C`), `LightConvertClass` for lit/tinted palettes.
- `AlphaShapeClass` for alpha (lighting) shapes.

## Layout

File header (8 bytes):

| Offset | Size | Field |
|---|---|---|
| 0 | u16 | 0 (distinguishes it from the old TD/RA1 SHP) |
| 2 | u16 | full width |
| 4 | u16 | full height |
| 6 | u16 | frame count |

Frame headers, 24 bytes each, starting at 8:

| Offset | Size | Field |
|---|---|---|
| 0 | u16 | x of the frame's rectangle inside the full image |
| 2 | u16 | y |
| 4 | u16 | width |
| 6 | u16 | height |
| 8 | u32 | flags; low byte = compression (see below); upper bytes uninitialized |
| 12 | u32 | colour (radar/average colour, RGB + 0) (reference, unverified meaning) |
| 16 | u32 | reserved, normally 0 |
| 20 | u32 | file offset of the pixel data; 0 for an empty frame |

Compression (low byte of flags):

- 0, 1: raw `width × height` bytes.
- 2: per line `u16 length` (including the 2 bytes) then raw bytes
  (reference; not seen in the sample).
- 3: per line `u16 length` (including itself), then bytes; `0x00 n` = `n`
  transparent pixels, any other byte = one pixel.

Index 0 is transparent. Shadow frames are the second half of the frame list
(units/buildings; reference, unverified).

## Verified on the user's files

290 SHP(TS) files from `conquer.mix`, `local.mix`, `cache.mix`: 30 087
frames, 12 327 empty (w = h = 0, offset 0), 24 195 frames format 3, 5 175
format 1, 702 format 0, no format 2. All frames lie inside the full image;
all data offsets/lengths fit the file.

- Format 3: the final transparent run of a line is often 1 pixel longer than
  needed (397 773 of 467 717 lines decode to `width + 1`, always in a
  trailing `00 n` run). Decoders must clip per line, as Westwood's do
  (OpenRA also restarts each line at `y × width`).
- The flag dword's upper three bytes and sometimes the colour/reserved
  fields hold MSVC fill bytes (`0xCC`, 1 044 frames `0xCCCC00xx`): only the
  low byte is meaningful. 14 frames have a non-zero reserved field.
- 73 of the `.tem` names in `isotemp.mix` are SHP(TS), not TMP.
