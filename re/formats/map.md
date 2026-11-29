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

## The load in game.exe (m4.1, verified in code)

`Start_Scenario` (`0x0065BC70`) → `Read_Scenario` (`0x0065C7D0`, loading
screen) → `Read_Scenario_INI` (`0x0065E760`, loads the INI) →
`0x0065EB40` (inferred name `Read_Scenario_Data`), in this order:
`ScenarioClass::Init` (`0x0065B830`), `[Basic] InitTime/Official`, the
loading screen, `[Map] Theater` → `Init_Theater` (`0x00519E70`, theater.md),
`[VariableNames]` (`N=name,value`), rules overrides, `Scen.Read_INI`
(`0x00661980`: `[Basic]`, `[Lighting]`), houses/teams/triggers,
`DisplayClass::Read_INI` (`0x0049CFD0`), `OverlayClass::Read_INI`
(`0x005DB670`), then smudges, terrain and the objects. Loading progress
steps (`0x00672160`): 3, 8, 6, 12, 0x19, 0x1E, 0x1F, 0x23, 0x2D, 0x32,
0x37, 0x3A, 0x3C, 0x3F, 0x41, 0x43, 0x44, 0x45, 0x46 … 0x62, 100.

- `[Basic]`: every key's default is the field's current value (the
  `Init` defaults); `CarryOverMoney` capped at 1.0; `NewINIFormat` (global
  `0x00A40D24`) gates the overlay packs (`> 1`).
- `[Lighting]`: `Ambient`, `Red`, `Green`, `Blue` and the `Ion*` colours
  are doubles kept ×100, `Ground`, `Level`, `IonGround`, `IonLevel` ×1000,
  all truncated (x87 `ftol`); the defaults of `Ion*` are the normal values
  just read (`Ground`/`Level` defaults are the integer quotient
  `field / 1000`). `NukeAmbientChangeRate` as read. MP02T2.MAP
  `Ambient=0.85 … Level=0.008` → 85, 100/100/110, ground 0, level 8.
- `[Map] Size` through `INIClass::Get_Rect` (`0x0050DD50`, default
  `1,1,50,50`; X and Y are forced to 0 by `Set_Map_Dimensions`
  `0x005484E0`); `LocalSize` defaults to `Size`. The cell array is
  512 × 512 pointers; cells exist only inside the diamond
  `w < x+y`, `|x−y| < w`, `x+y ≤ w+2h` (`0x0054AAB0`).
- `[Waypoints]`: keys `0`..`100`, value `y·1000 + x`, 0 = none; a set
  waypoint marks its cell (flag bit 2). Waypoints 0–7 are the start
  positions. `HomeCell` (default 98) / `AltHomeCell` pick the start view;
  an unset home waypoint becomes `((w+h)/2, (w+h)/2)`.
- IsoMapPack5 (`0x0054E1E0`): records read until one has x = y = 0 (that
  is where the 4 trailing zero bytes end the list); the tile number goes
  through the theater's remap (`0x00529550`, tile-set starts) before it is
  stored; records outside the cell array go into a work cell.
- OverlayPack/OverlayDataPack (`0x005DB670`): unpacked into a 0x7D000-byte
  buffer, cell order y outer, x inner (index `y·512 + x`, confirming the
  reference); 0xFF = no overlay; the walls (overlay 0x18, 0x19, 0xED,
  0xEE) keep their OverlayData.

Port check (host build, MP02T2.MAP "Insel des Krieges", TEMPERATE,
Size 0,0,100,100, LocalSize 5,5,90,89): 19 900 cells in the diamond, all
19 900 set by IsoMapPack5 (= (2w−1)·h), 18 322 with a tile, 407 overlays,
start waypoints 0 (135,80) and 1 (71,118).
