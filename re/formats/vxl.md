# VXL voxels and HVA motion

Vehicles, aircraft, turrets and barrels are voxel models (`.vxl`) with
per-frame section transforms (`.hva`). `voxels.vpl` holds the voxel
lighting/remap tables. All integers little-endian, floats IEEE-754 single
(little-endian: byte-swap as u32 on the PPC).

## game.exe

- `VoxelAnimClass` (vtable `0x007AE3FC`, `VoxelAnim.cpp`) and
  `VoxelAnimTypeClass` (`VoxelAnimType.cpp`) for voxel debris/animations;
  `VoxClass` (vector `PAVVoxClass` in classes.csv).
- Loaders: `VoxLib` (constructor `0x00719080`, reader `0x00719160`;
  the exe's string "Failed to create VoxLib!"), `MotLib` (`0x0059EB70`,
  reader `0x0059EBC0`), voxels.vpl `0x00716F40` (reader `0x0071BDE0`).
  The renderer lies at `0x007170D0..0x0071BCE0`, its rasterizers
  (hand-written assembly) at `0x00798A00..0x00799160`. Port:
  `retro68/RA2/Voxlib.cpp`, `Motlib.cpp`, `Voxdraw.cpp`, `Voxel.h`;
  docs/findings.md "Voxels (Phase 4)".

## VXL

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | `"Voxel Animation\0"` |
| 16 | u32 | palette count (1) |
| 20 | u32 | limb (section) count `n` |
| 24 | u32 | tailer count (= `n`) |
| 28 | u32 | body size |
| 32 | u8 | remap start index (16) |
| 33 | u8 | remap end index (31) |
| 34 | 768 | palette (RGB) |
| 802 | 28 × n | limb headers |
| 802 + 28n | body size | body |
| … | 92 × n | limb tailers |

Limb header: `char name[16]`, `u32 number` (= index), `u32` (1), `u32` (0).

Limb tailer (92 bytes):

| Offset | Size | Field |
|---|---|---|
| 0 | u32 | span start table offset (into the limb's body part) |
| 4 | u32 | span end table offset |
| 8 | u32 | span data offset |
| 12 | f32 | scale (1/12 in all files) |
| 16 | 48 | 3×4 transform matrix, f32 |
| 64 | 12 | min bounds x, y, z (f32) |
| 76 | 12 | max bounds x, y, z (f32) |
| 88 | u8 | size x |
| 89 | u8 | size y |
| 90 | u8 | size z |
| 91 | u8 | normals mode (2 = TS normals table, 4 = RA2 normals table) |

The header's palette block is `palette count × 0x302` bytes (remap
start, remap end, 768 bytes RGB each); the exe skips it unless the loader
is asked to take the palette (no caller does). Limb header fields the exe
keeps: +16 `u32` limb number (`Section_Tailer(s, layer)` =
`tailers[header[s].number + layer]`), +20 `u32`, +24 `u8`.

Body per limb: `x·y` s32 span start offsets, `x·y` s32 span end offsets
(-1 = empty column; column index = y·x_size + x), then span data. A
column is a list of spans from z = 0 up: `u8 skip, u8 count, count ×
(u8 colour, u8 normal index), u8 count` (the trailing count lets the
renderer walk a column backwards from its end offset, which points at
the last span's trailing count). The spans of a column cover exactly
`size z` (sum of skips and counts). Normals mode 0 (no file uses it) has
one byte per voxel (colour only). Verified by the renderer: the x86
oracle's images equal the port's (docs/findings.md).

In memory (tailer 0xA4 bytes): +0 start table, +4 end table, +8 span data
(pointers = body + file offsets), +0xC scale (`HVAMultiplier`), +0x10
the matrix, +0x40 eight corners of the bounding box, +0xA0 sizes x, y,
z, +0xA3 normals mode. Corner order (k = 0..7): (max x, max y, min z),
(max x, min y, min z), (min x, min y, min z), (min x, max y, min z), then
the same four at max z. The renderer picks a walk direction from the
corner nearest the viewer.

Normals modes index a table of unit vectors in game.exe (pointers
`0x007F9F80`, counts `0x007F9F94`): mode 1: 16, mode 2: 36 (the TS
table), mode 3: 64, mode 4: 245 (the RA2 table). They are data, not
computable; the port copies them from the user's game.exe
(`tools/make_voxeldata.py` -> `RA2Voxel.dat`: "RA2VOX\0\0", u32 1, u32 4,
per mode u32 count and count × 3 f32, little-endian).

## HVA

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | name |
| 16 | u32 | frame count `f` |
| 20 | u32 | section count `s` |
| 24 | 16 × s | section names (match the VXL limb names) |
| 24 + 16s | 48 × f × s | 3×4 f32 matrices, frame-major |

The exe reads the frame and section counts, skips the names and keeps
the matrices (MotLib +4 sections, +8 frames, +0xC matrices); after
loading, `ObjectTypeClass::LoadVoxel` (0x005D6730) multiplies every
translation by the VXL's first tailer's scale (0x0059ED30). The unit draw
uses frame `frame % f`; the shadow draw always frame 0.

## VPL (`voxels.vpl`)

`u32 remap start (16), u32 remap end (31), u32 section count (32), u32
(fill)`, 768-byte palette, then `32 × 256` bytes lookup tables (shade
level × colour). Verified: file size 8976 = 16 + 768 + 32·256.
The renderer writes `table[shade × 256 + colour]` per voxel, shade 0..16
from the lighting (0x0071BAA0); the exe keeps the palette at 0x00AE3008
and the table at 0x00AF4608.

## Verified on the user's files (`local.mix`)

- 116 VXL: all sizes = `34 + 768 + 28n + body + 92n`, palette count 1,
  remap 16..31 in all; 113 with 1 limb, 2 with 2, 1 with 3 (120 limbs);
  limb numbers equal their index; for every limb
  `end − start = start-table length = x·y·4`; scale 1/12 everywhere;
  normals mode 2 in 60 limbs, 4 in 60; 110 files have empty columns (-1).
- 116 HVA: all sizes = `24 + 16s + 48fs`; 115 with 1 frame, 1 with 2;
  114 with 1 section, 1 with 2, 1 with 3.
