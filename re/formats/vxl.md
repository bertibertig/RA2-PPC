# VXL voxels and HVA motion

Vehicles, aircraft, turrets and barrels are voxel models (`.vxl`) with
per-frame section transforms (`.hva`). `voxels.vpl` holds the voxel
lighting/remap tables. All integers little-endian, floats IEEE-754 single
(little-endian: byte-swap as u32 on the PPC).

## game.exe

- `VoxelAnimClass` (vtable `0x007AE3FC`, `VoxelAnim.cpp`) and
  `VoxelAnimTypeClass` (`VoxelAnimType.cpp`) for voxel debris/animations;
  `VoxClass` (vector `PAVVoxClass` in classes.csv). The voxel library /
  motion library and the renderer are not yet named in `functions.csv`
  (YRpp calls them `VoxLib`/`MotLib`, reference, unverified).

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

Body per limb: `x·y` s32 span start offsets, `x·y` s32 span end offsets
(-1 = empty column), then span data: per column a run list of
`u8 skip, u8 count, count × (u8 colour, u8 normal index), u8 count`
(reference, unverified; not decoded yet).

## HVA

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | name |
| 16 | u32 | frame count `f` |
| 20 | u32 | section count `s` |
| 24 | 16 × s | section names (match the VXL limb names) |
| 24 + 16s | 48 × f × s | 3×4 f32 matrices, frame-major |

## VPL (`voxels.vpl`)

`u32 remap start (16), u32 remap end (31), u32 section count (32), u32
(fill)`, 768-byte palette, then `32 × 256` bytes lookup tables (shade
level × colour). Verified: file size 8976 = 16 + 768 + 32·256.

## Verified on the user's files (`local.mix`)

- 116 VXL: all sizes = `34 + 768 + 28n + body + 92n`, palette count 1,
  remap 16..31 in all; 113 with 1 limb, 2 with 2, 1 with 3 (120 limbs);
  limb numbers equal their index; for every limb
  `end − start = start-table length = x·y·4`; scale 1/12 everywhere;
  normals mode 2 in 60 limbs, 4 in 60; 110 files have empty columns (-1).
- 116 HVA: all sizes = `24 + 16s + 48fs`; 115 with 1 frame, 1 with 2;
  114 with 1 section, 1 with 2, 1 with 3.
