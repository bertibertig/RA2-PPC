# Maps: .map, .mmx, .mpr

A map is an INI text file (CR LF, `;` comments) whose bulk data sections
are Base64 text of compressed binary packs. Campaign maps are in
`maps01.mix`/`maps02.mix` (`all01t.map`, …), multiplayer maps in
`multi.mix` and as `.mmx` files in the install folder; YR: `mapsmd03.mix`,
`multimd.mix`, `.yro`. `.mpr` are maps written by the random map generator
(`MapGen.cpp`, `MapSeed.cpp`; `rmg.ini`), same INI layout (reference;
no `.mpr` on the user's disk).

## game.exe

- INI parsing: `INIClass`/`CCINIClass` (vtables `0x007A2B34`, `0x0079AAE4`),
  see ini.md. Packs are read through `Base64Straw` (vtable `0x007A3BCC`), `LZOStraw` (`0x007A58CC`)
  and `LCWStraw` (`0x007A547C`); `LCW_Uncompress` at `0x00534B50`,
  `LCW_Comp` at `0x00534D40`.
- `Map.cpp` (378 functions), `Scenario.CPP`, `IsometricTile*.cpp`,
  `Overlay.cpp` consume the unpacked data.

## Pack sections

`[IsoMapPack5]`, `[OverlayPack]`, `[OverlayDataPack]`, `[PreviewPack]`:
keys `1=`, `2=`, … each a line of Base64 (≤ 70 characters, reference);
concatenate in key order and Base64-decode. The result is a chain of blocks:

| Size | Field |
|---|---|
| u16 | compressed size `c` |
| u16 | uncompressed size `u` |
| c | compressed data |

| Section | Codec | Unpacked content |
|---|---|---|
| IsoMapPack5 | LZO1X (`5` = LZO, reference) | 11-byte cell records, then 4 trailing bytes |
| OverlayPack | LCW (format 80) | 262 144 bytes = 512 × 512 overlay type per cell (0xFF none, reference) |
| OverlayDataPack | LCW | 262 144 bytes overlay frame/data per cell |
| PreviewPack | LZO1X | `[Preview] Size=0,0,w,h`: `w × h × 3` bytes RGB |

LCW blocks end with the `0x80` end code (1 byte after the output is
complete). Overlay arrays are indexed `x + y·512` (reference: XCC/OpenRA,
unverified against game.exe).

IsoMapPack5 cell record (11 bytes):

| Offset | Size | Field |
|---|---|---|
| 0 | s16 | x |
| 2 | s16 | y |
| 4 | s32 | tile index (into the theater's `IsometricTileTypeClass` list; -1/0xFFFF… = clear, reference) |
| 8 | u8 | sub-tile (cell inside the TMP block) |
| 9 | u8 | height level |
| 10 | u8 | ice growth / unused (reference) |

## Other sections

`[Basic]`, `[Map]` (`Size=x,y,w,h`, `LocalSize`, `Theater`), `[Header]`,
`[Preview]`, `[Digest]` (Base64 SHA-1 of the map, reference), `[Lighting]`,
`[SpecialFlags]`, `[Houses]` and one section per house, `[Waypoints]`,
`[Units]`, `[Infantry]`, `[Structures]`, `[Aircraft]`, `[Terrain]`,
`[Smudge]`, `[CellTags]`, `[Triggers]`, `[Events]`, `[Actions]`, `[Tags]`,
`[TaskForces]`, `[ScriptTypes]`, `[TeamTypes]`, `[AITriggerTypes]`,
`[VariableNames]`, plus rules overrides (any `rules.ini` section).

## .mmx / .yro

A MIX archive (flags `0x00030000`) with two entries: `<file>.pkt` (INI:
`[MultiMaps]` list → a section per map with description string label,
player counts, game modes) and `<section>.map` named after the `.pkt`'s
map section (e.g. `amazon.mmx` → `amazon.pkt` + `amazon01.map`, verified
by ID).

## Verified on the user's files

LZO1X and LCW decoders (scratch only) over 114 maps (96 from `multi.mix`,
17 campaign maps from `maps01.mix`, `amazon01.map`): all IsoMapPack5,
OverlayPack and OverlayDataPack sections decode with every block's
uncompressed size exact; IsoMapPack5 unpacks to `11·k + 4` bytes in all (the 4
trailing bytes zero in the map checked),
with `k = (2w − 1)·h` records for 113 of 114 maps (`w, h` from
`[Map] Size`); OverlayPack/OverlayDataPack 262 144 bytes in 32 blocks of
8192 in every map, every LCW block = data + 1-byte end code. PreviewPack
present in all 96 multiplayer maps and `amazon01.map` (+1 campaign map),
`w·h·3` bytes in all 98; preview sizes 78×79 … 308×83. The 17 maps01 maps
and `amazon01.map` all have `[Basic]`, `[Map]`, `[Digest]`, `[Houses]`, `[Lighting]`,
`[SpecialFlags]`, `[Waypoints]`, `[Units]`, `[Structures]`, `[Terrain]`.
