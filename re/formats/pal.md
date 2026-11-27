# PAL palettes

768 bytes: 256 × (R, G, B), 6-bit values (0..63), no header. The game
expands them to its 16-bit surface format (RGB565 on Windows) through
`ConvertClass` / `LightConvertClass` (vtables `0x0079DF70`, `0x007A55DC`),
which build the per-palette 16-bit lookup and the remap/shade tables.

Kinds (by name): theater palettes `isotem.pal`/`isosno.pal`/`isourb.pal`
(terrain), `unittem.pal`/… (units, house remap range 16..31),
`temperat.pal`/… (overlay/terrain objects), `anim.pal`, `cameo.pal`,
`mousepal.pal`, shell/sidebar palettes in `cache.mix`, `load.mix`,
`sidec0N.mix`. The house colour remap range 16..31 matches the VXL/VPL
remap bytes (vxl.md). Index 0 is transparent for shapes.

The voxel palette inside each VXL and `voxels.vpl` use the same 768-byte
layout (vxl.md).

## Verified on the user's files

4 palettes in `local.mix`, 19 in `cache.mix` (3 checked in detail): all 768
bytes, maximum component value 63 (6-bit). Every VXL embeds one 768-byte
palette.
